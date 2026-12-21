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
    QApplication::setApplicationName(QStringLiteral("Pingala"));
    QApplication::setApplicationVersion(QLatin1String(pingala::appVersion()));
    QApplication::setDesktopFileName(QStringLiteral("pingala"));
    // The same dark look on every system, whatever its theme.
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication::setPalette(pingala::darkPalette());
    pingala::installLanguage();

    // The folder for the maps is there from the start.
    QDir().mkpath(pingala::AppSettings::mapsFolder());

    // "pingala some.json" shows that map this time only.
    const QStringList arguments = QCoreApplication::arguments();
    pingala::MainWindow window;
    if (arguments.size() > 1)
        window.openMap(arguments.at(1));
    else
        window.openCurrentMap();
    window.show();
    return app.exec();
}
