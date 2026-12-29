#include "appsettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QVariant>

#include <cmath>

namespace pingala {

namespace {

const char DATA_FOLDER[] = ".Pingala";
const char SETTINGS_FILE[] = "settings.ini";
const char MAPS_FOLDER[] = "maps";
const char HISTORY_FOLDER[] = "history";

const char KEY_CURRENT_MAP[] = "map/current";
const char KEY_LANGUAGE[] = "interface/language";
const char KEY_CONFIRM_QUIT[] = "interface/confirmQuit";
const char KEY_THIN_LINKS[] = "interface/thinLinks";
const char KEY_SHOW_ADDRESSES[] = "interface/showAddresses";
const char KEY_ONE_COPY[] = "interface/oneCopy";
const char KEY_SYSLOG_SERVER[] = "syslog/server";
const char KEY_SYSLOG_SEND[] = "syslog/send";
const char KEY_WEB_ON[] = "web/on";
const char KEY_WEB_PORT[] = "web/port";
const char KEY_WEB_PASSWORD[] = "web/password";
const char KEY_PING_PAUSED[] = "ping/paused";
const char KEY_INTERVAL[] = "ping/intervalSeconds";
const char KEY_TIMEOUT[] = "ping/timeoutSeconds";
const char KEY_DOWN_AFTER[] = "ping/downAfter";
const char KEY_UP_AFTER[] = "ping/upAfter";
const char KEY_LOSS[] = "ping/lossPercent";
const char KEY_SLOW[] = "ping/slowMs";
const char KEY_RECOVER[] = "ping/recoverSeconds";
const char KEY_GRACE[] = "ping/graceSeconds";
const char KEY_FLASH[] = "alarm/flash";
const char KEY_REPEAT[] = "alarm/repeatSeconds";
const char KEY_SOUND[] = "alarm/sound";
const char KEY_SOUND_DEVICE[] = "alarm/soundDevice";
const char KEY_VOLUME[] = "alarm/volume";
const char KEY_FALL_SOUND[] = "alarm/fallSound";
const char KEY_RISE_SOUND[] = "alarm/riseSound";
const char KEY_WARNING_SOUND[] = "alarm/warningSound";
const char KEY_FALL_ON[] = "alarm/fallOn";
const char KEY_RISE_ON[] = "alarm/riseOn";
const char KEY_WARNING_ON[] = "alarm/warningOn";
const char KEY_SCREENSAVER[] = "screen/screensaver";
const char KEY_KEEP_SCREEN_ON[] = "screen/keepOn";
const char KEY_ALWAYS_WORK[] = "screen/alwaysWork";
// The numbers of the days in a row, 1 is Monday: 12345.
const char KEY_WORK_DAYS[] = "screen/workDays";
const char KEY_WORK_FROM[] = "screen/workFrom";
const char KEY_WORK_TO[] = "screen/workTo";
const char KEY_IDLE[] = "screen/idleMinutes";
const char KEY_ONLY_ROUND_THE_CLOCK[] = "offHours/onlyRoundTheClock";
const char KEY_NOTIFY_SCRIPT[] = "offHours/notifyScript";
const char KEY_NOTIFY_AT_WORK[] = "offHours/notifyAtWork";
const char TIME_FORMAT[] = "H:mm";
const char KEY_WINDOW_GEOMETRY[] = "window/geometry";
const char KEY_PING_SIZE[] = "window/pingSize";
const char KEY_HISTORY_GEOMETRY[] = "window/historyGeometry";
const char KEY_HISTORY_SPLITTER[] = "window/historySplitter";
const char KEY_HISTORY_SUMMARIES[] = "window/historySummaries";
const char KEY_HISTORY_EVENTS[] = "window/historyEvents";
// Where the install puts the help, from the folder of the program.
const char INSTALLED_HELP_FILE[] = "../share/pingala/help/help.html";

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

bool lastWriteFailed = false;
bool unwritten = false;

void writeValue(const char *key, const QVariant &value)
{
    if (unwritten)
        return;
    QSettings settings(pathInDataFolder(SETTINGS_FILE), QSettings::IniFormat);
    settings.setValue(QLatin1String(key), value);
    settings.sync();
    lastWriteFailed = settings.status() != QSettings::NoError;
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

void writeSeconds(const char *key, int ms)
{
    writeValue(key, ms / double(MS_PER_SECOND));
}

// The same for a time that is in seconds in the file, "0.5" too; 'usualMs',
// the range and the result are in milliseconds.
int readSeconds(const char *key, int usualMs, const Range &rangeMs)
{
    const QVariant value = readValue(key);
    if (!value.isValid())
        writeSeconds(key, usualMs);
    // "0,5" typed into the file is read as a list of two; what this program has
    // just written is still a number.
    const QString text = value.typeId() == QMetaType::QStringList
                             ? value.toStringList().join(QLatin1Char('.'))
                             : value.toString();
    bool ok = false;
    const double ms = text.toDouble(&ok) * MS_PER_SECOND;
    if (!ok || std::isnan(ms))
        return usualMs;
    return qRound(qBound(double(rangeMs.least), ms, double(rangeMs.most)));
}

// A text; 'usual' when there is none, and it is written down then.
QString readText(const char *key, const QString &usual)
{
    const QVariant value = readValue(key);
    if (!value.isValid())
        writeValue(key, usual);
    return value.isValid() ? value.toString() : usual;
}

bool readFlag(const char *key, bool usual)
{
    const QVariant value = readValue(key);
    if (!value.isValid())
        writeValue(key, usual);
    return value.isValid() ? value.toBool() : usual;
}

void writeTime(const char *key, const QTime &time)
{
    writeValue(key, time.toString(QLatin1String(TIME_FORMAT)));
}

// Not valid when there is none, or something else.
QTime readTime(const char *key)
{
    return QTime::fromString(readValue(key).toString(), QLatin1String(TIME_FORMAT));
}

void writeDays(const QSet<int> &days)
{
    QString text;
    for (int day = Qt::Monday; day <= Qt::Sunday; ++day) {
        if (days.contains(day))
            text += QString::number(day);
    }
    writeValue(KEY_WORK_DAYS, text);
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

void AppSettings::leaveUnwritten()
{
    unwritten = true;
}

bool AppSettings::cannotWrite()
{
    return lastWriteFailed;
}

QString AppSettings::mapsFolder()
{
    return pathInDataFolder(MAPS_FOLDER);
}

QString AppSettings::settingsFile()
{
    return pathInDataFolder(SETTINGS_FILE);
}

QString AppSettings::historyFolder()
{
    return pathInDataFolder(HISTORY_FOLDER);
}

QString AppSettings::helpFile(const QString &language)
{
    const QString installed = QDir(QCoreApplication::applicationDirPath())
                                  .filePath(QLatin1String(INSTALLED_HELP_FILE));
    const QString english = QFileInfo(installed).isFile()
                                ? QDir::cleanPath(installed)
                                : QStringLiteral(PINGALA_BUILD_HELP_FILE);
    // help.html gives help_ru.html beside it.
    const QFileInfo info(english);
    const QString translated = info.dir().filePath(info.completeBaseName() + QLatin1Char('_')
                                                   + language + QLatin1Char('.') + info.suffix());
    return !language.isEmpty() && QFileInfo(translated).isFile() ? translated : english;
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

bool AppSettings::confirmQuit()
{
    return readFlag(KEY_CONFIRM_QUIT, true);
}

void AppSettings::setConfirmQuit(bool confirm)
{
    writeValue(KEY_CONFIRM_QUIT, confirm);
}

QString AppSettings::syslogServer()
{
    return readText(KEY_SYSLOG_SERVER, QString());
}

void AppSettings::setSyslogServer(const QString &server)
{
    writeValue(KEY_SYSLOG_SERVER, server);
}

bool AppSettings::syslogSend()
{
    return readFlag(KEY_SYSLOG_SEND, true);
}

void AppSettings::setSyslogSend(bool send)
{
    writeValue(KEY_SYSLOG_SEND, send);
}

bool AppSettings::oneCopy()
{
    return readFlag(KEY_ONE_COPY, true);
}

void AppSettings::setOneCopy(bool one)
{
    writeValue(KEY_ONE_COPY, one);
}

bool AppSettings::thinLinks()
{
    return readFlag(KEY_THIN_LINKS, true);
}

void AppSettings::setThinLinks(bool thin)
{
    writeValue(KEY_THIN_LINKS, thin);
}

bool AppSettings::showAddresses()
{
    return readValue(KEY_SHOW_ADDRESSES).toBool();
}

void AppSettings::setShowAddresses(bool show)
{
    writeValue(KEY_SHOW_ADDRESSES, show);
}

WebConfig AppSettings::webConfig()
{
    WebConfig config;
    config.on = readFlag(KEY_WEB_ON, config.on);
    config.port = readNumber(KEY_WEB_PORT, config.port, WEB_PORT_RANGE);
    config.password = readText(KEY_WEB_PASSWORD, config.password);
    return config;
}

void AppSettings::setWebConfig(const WebConfig &config)
{
    writeValue(KEY_WEB_ON, config.on);
    writeValue(KEY_WEB_PORT, config.port);
    writeValue(KEY_WEB_PASSWORD, config.password);
}

bool AppSettings::pingPaused()
{
    return readFlag(KEY_PING_PAUSED, false);
}

void AppSettings::setPingPaused(bool paused)
{
    writeValue(KEY_PING_PAUSED, paused);
}

MonitorConfig AppSettings::monitorConfig()
{
    MonitorConfig config;
    config.intervalMs =
        readSeconds(KEY_INTERVAL, config.intervalMs, INTERVAL_MS_RANGE);
    // An answer is not waited for longer than until the next request.
    config.timeoutMs = qMin(
        readSeconds(KEY_TIMEOUT, config.timeoutMs, TIMEOUT_MS_RANGE),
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
    writeSeconds(KEY_INTERVAL, config.intervalMs);
    writeSeconds(KEY_TIMEOUT, config.timeoutMs);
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
    config.flash = readFlag(KEY_FLASH, config.flash);
    config.repeatSeconds =
        readNumber(KEY_REPEAT, config.repeatSeconds, REPEAT_SECONDS_RANGE);
    config.sound = readFlag(KEY_SOUND, config.sound);
    config.soundDevice = readText(KEY_SOUND_DEVICE, config.soundDevice);
    config.volumePercent =
        readNumber(KEY_VOLUME, config.volumePercent, VOLUME_PERCENT_RANGE);
    config.fallSound = readText(KEY_FALL_SOUND, config.fallSound);
    config.riseSound = readText(KEY_RISE_SOUND, config.riseSound);
    config.warningSound = readText(KEY_WARNING_SOUND, config.warningSound);
    config.fallOn = readFlag(KEY_FALL_ON, config.fallOn);
    config.riseOn = readFlag(KEY_RISE_ON, config.riseOn);
    config.warningOn = readFlag(KEY_WARNING_ON, config.warningOn);
    return config;
}

void AppSettings::setAlarmConfig(const AlarmConfig &config)
{
    writeValue(KEY_FLASH, config.flash);
    writeValue(KEY_REPEAT, config.repeatSeconds);
    writeValue(KEY_SOUND, config.sound);
    writeValue(KEY_SOUND_DEVICE, config.soundDevice);
    writeValue(KEY_VOLUME, config.volumePercent);
    writeValue(KEY_FALL_SOUND, config.fallSound);
    writeValue(KEY_RISE_SOUND, config.riseSound);
    writeValue(KEY_WARNING_SOUND, config.warningSound);
    writeValue(KEY_FALL_ON, config.fallOn);
    writeValue(KEY_RISE_ON, config.riseOn);
    writeValue(KEY_WARNING_ON, config.warningOn);
}

ScreenSchedule AppSettings::screenSchedule()
{
    ScreenSchedule schedule;
    schedule.screensaver = readFlag(KEY_SCREENSAVER, schedule.screensaver);
    schedule.keepScreenOn = readFlag(KEY_KEEP_SCREEN_ON, schedule.keepScreenOn);
    schedule.alwaysWork = readFlag(KEY_ALWAYS_WORK, schedule.alwaysWork);

    const QVariant days = readValue(KEY_WORK_DAYS);
    if (days.isValid()) {
        schedule.workDays.clear();
        const QString text = days.toString();
        for (const QChar &day : text) {
            const int number = day.digitValue();
            if (number >= Qt::Monday && number <= Qt::Sunday)
                schedule.workDays.insert(number);
        }
    } else {
        writeDays(schedule.workDays);
    }

    const QTime from = readTime(KEY_WORK_FROM);
    const QTime to = readTime(KEY_WORK_TO);
    if (from.isValid() && to.isValid() && from < to) {
        schedule.from = from;
        schedule.to = to;
    } else {
        writeTime(KEY_WORK_FROM, schedule.from);
        writeTime(KEY_WORK_TO, schedule.to);
    }
    schedule.idleMinutes = readNumber(KEY_IDLE, schedule.idleMinutes, IDLE_MINUTES_RANGE);
    schedule.onlyRoundTheClock =
        readFlag(KEY_ONLY_ROUND_THE_CLOCK, schedule.onlyRoundTheClock);
    schedule.notifyScript = readText(KEY_NOTIFY_SCRIPT, schedule.notifyScript);
    schedule.notifyAtWork = readFlag(KEY_NOTIFY_AT_WORK, schedule.notifyAtWork);
    return schedule;
}

void AppSettings::setScreenSchedule(const ScreenSchedule &schedule)
{
    writeValue(KEY_SCREENSAVER, schedule.screensaver);
    writeValue(KEY_KEEP_SCREEN_ON, schedule.keepScreenOn);
    writeValue(KEY_ALWAYS_WORK, schedule.alwaysWork);
    writeDays(schedule.workDays);
    writeTime(KEY_WORK_FROM, schedule.from);
    writeTime(KEY_WORK_TO, schedule.to);
    writeValue(KEY_IDLE, schedule.idleMinutes);
    writeValue(KEY_ONLY_ROUND_THE_CLOCK, schedule.onlyRoundTheClock);
    writeValue(KEY_NOTIFY_SCRIPT, schedule.notifyScript);
    writeValue(KEY_NOTIFY_AT_WORK, schedule.notifyAtWork);
}

QByteArray AppSettings::windowGeometry()
{
    return readValue(KEY_WINDOW_GEOMETRY).toByteArray();
}

void AppSettings::setWindowGeometry(const QByteArray &geometry)
{
    writeValue(KEY_WINDOW_GEOMETRY, geometry);
}

QSize AppSettings::pingSize()
{
    return readValue(KEY_PING_SIZE).toSize();
}

void AppSettings::setPingSize(const QSize &size)
{
    writeValue(KEY_PING_SIZE, size);
}

HistoryLayout AppSettings::historyLayout()
{
    return {readValue(KEY_HISTORY_GEOMETRY).toByteArray(),
            readValue(KEY_HISTORY_SPLITTER).toByteArray(),
            readValue(KEY_HISTORY_SUMMARIES).toByteArray(),
            readValue(KEY_HISTORY_EVENTS).toByteArray()};
}

void AppSettings::setHistoryLayout(const HistoryLayout &layout)
{
    writeValue(KEY_HISTORY_GEOMETRY, layout.geometry);
    writeValue(KEY_HISTORY_SPLITTER, layout.splitter);
    writeValue(KEY_HISTORY_SUMMARIES, layout.summaries);
    writeValue(KEY_HISTORY_EVENTS, layout.events);
}

} // namespace pingala
