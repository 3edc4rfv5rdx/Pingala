#include "appsettings.h"
#include "language.h"
#include "mainwindow.h"
#include "systemend.h"
#include "theme.h"
#include "version.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QLockFile>
#include <QStandardPaths>
#include <QStringList>

namespace {

const int RESTART_WAIT_MS = 30000;

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Pingala"));
    QApplication::setApplicationVersion(QLatin1String(pingala::appVersion()));
    QApplication::setDesktopFileName(QStringLiteral("pingala"));
    // The same dark look on every system, whatever its theme.
    QApplication::setStyle(pingala::createStyle());
    QApplication::setPalette(pingala::darkPalette());
    pingala::installLanguage();

    // The folder for the maps is there from the start.
    QDir().mkpath(pingala::AppSettings::mapsFolder());

    // "pingala some.json" shows that map this time only; "--fullscreen" is
    // for a start with the system, with no one to press F11.
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption fullScreen(QStringLiteral("fullscreen"),
                                        QCoreApplication::translate("main", "Start in full screen"));
    parser.addOption(fullScreen);
    const QCommandLineOption drawOnly(
        QStringLiteral("draw"),
        QCoreApplication::translate("main", "Draw maps: ping nothing and keep no settings"));
    parser.addOption(drawOnly);
    QCommandLineOption restarted{QLatin1String(pingala::RESTARTED_OPTION)};
    restarted.setFlags(QCommandLineOption::HiddenFromHelp);
    parser.addOption(restarted);
    parser.addPositionalArgument(QStringLiteral("map"),
                                 QCoreApplication::translate("main", "A map to show this time only"));
    parser.process(app);
    const QStringList maps = parser.positionalArguments();

    // Such a copy is for drawing maps beside the watching one, whose settings
    // it must not change.
    if (parser.isSet(drawOnly))
        pingala::AppSettings::leaveUnwritten();

    // One copy per user, unless the settings allow more: a second start leaves
    // at once. The lock is taken in either case, for the setting to work when
    // turned on again. That of a copy that crashed is taken over, its age alone
    // never makes it stale. A copy that pings nothing runs beside another one
    // and takes no lock, not to keep a watching one from starting.
    QLockFile instanceLock(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
                           + QStringLiteral("/pingala.lock"));
    instanceLock.setStaleLockTime(0);
    // The copy that has started this one may not have ended yet: it holds the
    // lock, and the port of the web page.
    const int lockWaitMs = parser.isSet(restarted) ? RESTART_WAIT_MS : 0;
    if (!parser.isSet(drawOnly) && !instanceLock.tryLock(lockWaitMs)
        && pingala::AppSettings::oneCopy())
        return 0;

    pingala::MainWindow window(parser.isSet(drawOnly));
    if (!maps.isEmpty())
        window.openMap(maps.first());
    else
        window.openCurrentMap();
    if (parser.isSet(fullScreen))
        window.showFullScreen(); // on the monitor the window was on last
    else
        window.show();
    watchSystemEnd(&window, [&window] {
        window.endBySystem();
        // Also out of the dialogs that run a loop of their own.
        QCoreApplication::exit(0);
    });
    return app.exec();
}
