#include "appsettings.h"
#include "language.h"
#include "mainwindow.h"
#include "theme.h"
#include "version.h"

#include <QApplication>
#include <QDir>
#include <QStringList>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("NetMon"));
    QApplication::setApplicationVersion(QLatin1String(netmon::appVersion()));
    QApplication::setDesktopFileName(QStringLiteral("netmon"));
    // The same dark look on every system, whatever its theme.
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication::setPalette(netmon::darkPalette());
    netmon::installLanguage();

    // The folder for the maps is there from the start.
    QDir().mkpath(netmon::AppSettings::mapsFolder());

    // "netmon some.json" shows that map this time only.
    const QStringList arguments = QCoreApplication::arguments();
    netmon::MainWindow window;
    if (arguments.size() > 1)
        window.openMap(arguments.at(1));
    else
        window.openCurrentMap();
    window.show();
    return app.exec();
}
