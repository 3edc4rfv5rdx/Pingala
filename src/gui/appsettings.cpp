#include "appsettings.h"

#include <QDir>
#include <QSettings>
#include <QVariant>

namespace netmon {

namespace {

const char DATA_FOLDER[] = ".NetMon";
const char SETTINGS_FILE[] = "settings.ini";
const char MAPS_FOLDER[] = "maps";

const char KEY_CURRENT_MAP[] = "map/current";
const char KEY_LANGUAGE[] = "interface/language";
const char KEY_WINDOW_GEOMETRY[] = "window/geometry";

QString pathInDataFolder(const char *name)
{
    return QDir(AppSettings::dataFolder()).filePath(QLatin1String(name));
}

QVariant readValue(const char *key)
{
    return QSettings(pathInDataFolder(SETTINGS_FILE), QSettings::IniFormat)
        .value(QLatin1String(key));
}

void writeValue(const char *key, const QVariant &value)
{
    QSettings(pathInDataFolder(SETTINGS_FILE), QSettings::IniFormat)
        .setValue(QLatin1String(key), value);
}

} // namespace

QString AppSettings::dataFolder()
{
    return QDir::home().filePath(QLatin1String(DATA_FOLDER));
}

QString AppSettings::mapsFolder()
{
    return pathInDataFolder(MAPS_FOLDER);
}

QString AppSettings::currentMap()
{
    return readValue(KEY_CURRENT_MAP).toString();
}

void AppSettings::setCurrentMap(const QString &path)
{
    writeValue(KEY_CURRENT_MAP, path);
}

QString AppSettings::language()
{
    return readValue(KEY_LANGUAGE).toString();
}

void AppSettings::setLanguage(const QString &code)
{
    writeValue(KEY_LANGUAGE, code);
}

QByteArray AppSettings::windowGeometry()
{
    return readValue(KEY_WINDOW_GEOMETRY).toByteArray();
}

void AppSettings::setWindowGeometry(const QByteArray &geometry)
{
    writeValue(KEY_WINDOW_GEOMETRY, geometry);
}

} // namespace netmon
