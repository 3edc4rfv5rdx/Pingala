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
const char KEY_FLASH[] = "alarm/flash";
const char KEY_REPEAT[] = "alarm/repeatSeconds";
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

// A whole number kept within the limits; 'usual' when there is none, and it
// is written down then.
int readNumber(const char *key, int usual, const Range &range)
{
    const QVariant value = readValue(key);
    if (!value.isValid())
        writeValue(key, usual);
    bool ok = false;
    const int number = value.toInt(&ok);
    return ok ? qBound(range.least, number, range.most) : usual;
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
        readNumber(KEY_INTERVAL, config.intervalMs, INTERVAL_MS_RANGE);
    // An answer is not waited for longer than until the next request.
    config.timeoutMs = qMin(
        readNumber(KEY_TIMEOUT, config.timeoutMs, TIMEOUT_MS_RANGE),
        config.intervalMs);
    config.downAfter = readNumber(KEY_DOWN_AFTER, config.downAfter, DOWN_AFTER_RANGE);
    config.upAfter = readNumber(KEY_UP_AFTER, config.upAfter, UP_AFTER_RANGE);
    config.lossPercent = readNumber(KEY_LOSS, config.lossPercent, LOSS_PERCENT_RANGE);
    config.slowMs = readNumber(KEY_SLOW, config.slowMs, SLOW_MS_RANGE);
    config.recoverMs = MS_PER_SECOND
                       * readNumber(KEY_RECOVER, config.recoverMs / MS_PER_SECOND, SECONDS_RANGE);
    config.graceMs = MS_PER_SECOND
                     * readNumber(KEY_GRACE, config.graceMs / MS_PER_SECOND, SECONDS_RANGE);
    return config;
}

void AppSettings::setMonitorConfig(const MonitorConfig &config)
{
    writeValue(KEY_INTERVAL, config.intervalMs);
    writeValue(KEY_TIMEOUT, config.timeoutMs);
    writeValue(KEY_DOWN_AFTER, config.downAfter);
    writeValue(KEY_UP_AFTER, config.upAfter);
    writeValue(KEY_LOSS, config.lossPercent);
    writeValue(KEY_SLOW, config.slowMs);
    writeValue(KEY_RECOVER, config.recoverMs / MS_PER_SECOND);
    writeValue(KEY_GRACE, config.graceMs / MS_PER_SECOND);
}

AlarmConfig AppSettings::alarmConfig()
{
    AlarmConfig config;
    const QVariant flash = readValue(KEY_FLASH);
    if (flash.isValid())
        config.flash = flash.toBool();
    else
        writeValue(KEY_FLASH, config.flash);
    config.repeatSeconds =
        readNumber(KEY_REPEAT, config.repeatSeconds, REPEAT_SECONDS_RANGE);
    return config;
}

void AppSettings::setAlarmConfig(const AlarmConfig &config)
{
    writeValue(KEY_FLASH, config.flash);
    writeValue(KEY_REPEAT, config.repeatSeconds);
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
