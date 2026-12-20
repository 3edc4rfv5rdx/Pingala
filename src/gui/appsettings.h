#pragma once

#include <QByteArray>
#include <QString>

namespace netmon {

// The settings of the program, in ~/.NetMon/settings.ini, and the places of
// the user's files.
class AppSettings
{
public:
    // The folder of everything that is the user's own.
    static QString dataFolder();
    static QString mapFile();

    // Code of the interface language; empty: follow the system.
    static QString language();
    static void setLanguage(const QString &code);

    static QByteArray windowGeometry();
    static void setWindowGeometry(const QByteArray &geometry);
};

} // namespace netmon
