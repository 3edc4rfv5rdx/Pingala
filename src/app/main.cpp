#include "appsettings.h"
#include "language.h"
#include "mainwindow.h"
#include "theme.h"
#include "version.h"

#include <QApplication>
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

    // "netmon some.json" shows another map than the user's own.
    const QStringList arguments = QCoreApplication::arguments();
    netmon::MainWindow window;
    window.openMap(arguments.size() > 1 ? arguments.at(1) : netmon::AppSettings::mapFile());
    window.show();
    return app.exec();
}
