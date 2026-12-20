#include "appsettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QVariant>

namespace netmon {

namespace {

const char DATA_FOLDER[] = ".NetMon";
const char SETTINGS_FILE[] = "settings.ini";
const char MAPS_FOLDER[] = "maps";

const char KEY_CURRENT_MAP[] = "map/current";
const char KEY_LANGUAGE[] = "interface/language";
const char KEY_INTERVAL[] = "ping/intervalMs";
const char KEY_TIMEOUT[] = "ping/timeoutMs";
const char KEY_DOWN_AFTER[] = "ping/downAfter";
const char KEY_UP_AFTER[] = "ping/upAfter";
const char KEY_LOSS[] = "ping/lossPercent";
const char KEY_SLOW[] = "ping/slowMs";
const char KEY_RECOVER[] = "ping/recoverSeconds";
const char KEY_GRACE[] = "ping/graceSeconds";
const char KEY_WINDOW_GEOMETRY[] = "window/geometry";

// Where the user sees the program.
QString programFolder()
{
    const QString folder = QCoreApplication::applicationDirPath();
    // An AppImage runs from a folder mounted for the time being; its file is
    // elsewhere. The variables may also come from another AppImage that has
    // started this program.
    const QString mounted = qEnvironmentVariable("APPDIR");
    const QString image = qEnvironmentVariable("APPIMAGE");
    if (!image.isEmpty() && !mounted.isEmpty() && folder.startsWith(mounted + QLatin1Char('/')))
        return QFileInfo(image).absolutePath();
    return folder;
}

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

const int MS_PER_SECOND = 1000;
const int MIN_INTERVAL_MS = 200;
const int MIN_TIMEOUT_MS = 50;
const int MAX_INTERVAL_MS = 600000;
const int MAX_COUNT = 100;
const int MAX_SECONDS = 3600;

// A whole number kept within the limits; 'usual' when there is none, and it
// is written down then.
int readNumber(const char *key, int usual, int minimum, int maximum)
{
    const QVariant value = readValue(key);
    if (!value.isValid())
        writeValue(key, usual);
    bool ok = false;
    const int number = value.toInt(&ok);
    return ok ? qBound(minimum, number, maximum) : usual;
}

} // namespace

QString AppSettings::dataFolder()
{
    // Chosen once: files that appear later must not split the data in two.
    static const QString folder = dataFolderFor(programFolder());
    return folder;
}

QString AppSettings::dataFolderFor(const QString &programFolder)
{
    const QDir beside(programFolder);
    if (QFileInfo(beside.filePath(QLatin1String(SETTINGS_FILE))).isFile()
        || QFileInfo(beside.filePath(QLatin1String(MAPS_FOLDER))).isDir())
        return programFolder;
    return QDir::home().filePath(QLatin1String(DATA_FOLDER));
}

QString AppSettings::mapsFolder()
{
    return pathInDataFolder(MAPS_FOLDER);
}

QString AppSettings::currentMap()
{
    const QString path = readValue(KEY_CURRENT_MAP).toString();
    return path.isEmpty() ? path : QDir(dataFolder()).filePath(path);
}

void AppSettings::setCurrentMap(const QString &path)
{
    // Relative inside the data folder, so that the folder can be moved.
    const QString relative = QDir(dataFolder()).relativeFilePath(path);
    const bool inside =
        !path.isEmpty() && QDir::isRelativePath(relative) && !relative.startsWith(QLatin1String(".."));
    writeValue(KEY_CURRENT_MAP, inside ? relative : path);
}

QString AppSettings::language()
{
    return readValue(KEY_LANGUAGE).toString();
}

void AppSettings::setLanguage(const QString &code)
{
    writeValue(KEY_LANGUAGE, code);
}

MonitorConfig AppSettings::monitorConfig()
{
    MonitorConfig config;
    config.intervalMs =
        readNumber(KEY_INTERVAL, config.intervalMs, MIN_INTERVAL_MS, MAX_INTERVAL_MS);
    // An answer is not waited for longer than until the next request.
    config.timeoutMs = qMin(
        readNumber(KEY_TIMEOUT, config.timeoutMs, MIN_TIMEOUT_MS, MAX_INTERVAL_MS),
        config.intervalMs);
    // One miss alone is never a failure.
    config.downAfter = readNumber(KEY_DOWN_AFTER, config.downAfter, 2, MAX_COUNT);
    config.upAfter = readNumber(KEY_UP_AFTER, config.upAfter, 1, MAX_COUNT);
    config.lossPercent = readNumber(KEY_LOSS, config.lossPercent, 0, 100);
    config.slowMs = readNumber(KEY_SLOW, config.slowMs, 1, MAX_INTERVAL_MS);
    config.recoverMs = MS_PER_SECOND
                       * readNumber(KEY_RECOVER, config.recoverMs / MS_PER_SECOND, 0, MAX_SECONDS);
    config.graceMs = MS_PER_SECOND
                     * readNumber(KEY_GRACE, config.graceMs / MS_PER_SECOND, 0, MAX_SECONDS);
    return config;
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
