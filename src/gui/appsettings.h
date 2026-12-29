#pragma once

#include "alarmtracker.h"
#include "screenschedule.h"
#include "statetracker.h"
#include "webserver.h"

#include <QByteArray>
#include <QSize>
#include <QString>

namespace pingala {

// How the window of the history was left; a part is empty when not kept yet.
struct HistoryLayout
{
    // Of the window: where it was and how large.
    QByteArray geometry;
    // Between the two tables.
    QByteArray splitter;
    // The columns of the upper and of the lower table.
    QByteArray summaries;
    QByteArray events;
};

// The settings of the program, in settings.ini, and the places of the user's
// files.
class AppSettings
{
public:
    // The folder of everything that is the user's own: that of the program
    // when settings.ini or maps is there at the start, otherwise ~/.Pingala.
    static QString dataFolder();
    static QString dataFolderFor(const QString &programFolder);
    static QString settingsFile();
    // Whether what was to be written last did not reach the file.
    static bool cannotWrite();
    // Nothing is written to the settings file from now on.
    static void leaveUnwritten();
    // The folder whose files the menu offers as maps.
    static QString mapsFolder();
    // The folder of the history, a file for each day.
    static QString historyFolder();
    // The help in 'language', or in English when it has none in that one.
    static QString helpFile(const QString &language);

    // The map to show at start; empty when none was chosen yet.
    static QString currentMap();
    static void setCurrentMap(const QString &path);

    // Code of the interface language; empty: follow the system.
    static QString language();
    static void setLanguage(const QString &code);

    // The user is asked before the program quits; written down as those below.
    // Whether a second start of the program leaves at once.
    static bool oneCopy();
    static void setOneCopy(bool one);
    static bool confirmQuit();
    static void setConfirmQuit(bool confirm);
    // Whether links with nothing wrong are thinner than the others.
    static bool thinLinks();
    // "host" or "host:port"; empty: the history is not sent.
    static QString syslogServer();
    static void setSyslogServer(const QString &server);
    // Whether the history is sent there.
    static bool syslogSend();
    static void setSyslogSend(bool send);
    static void setThinLinks(bool thin);
    // Whether the addresses are on the locked map too.
    static bool showAddresses();
    static void setShowAddresses(bool show);
    // The web page of the map.
    static WebConfig webConfig();
    static void setWebConfig(const WebConfig &config);

    // No node is asked, as while the maps are being drawn.
    static bool pingPaused();
    static void setPingPaused(bool paused);

    // Those not in the file yet are written there with their usual values, to
    // be seen and edited.
    static MonitorConfig monitorConfig();
    static void setMonitorConfig(const MonitorConfig &config);
    static AlarmConfig alarmConfig();
    static void setAlarmConfig(const AlarmConfig &config);
    static ScreenSchedule screenSchedule();
    static void setScreenSchedule(const ScreenSchedule &schedule);

    static QByteArray windowGeometry();
    static void setWindowGeometry(const QByteArray &geometry);
    // Of the windows of Ping and of the history, as they were closed last;
    // not valid before that.
    static QSize pingSize();
    static void setPingSize(const QSize &size);
    static HistoryLayout historyLayout();
    static void setHistoryLayout(const HistoryLayout &layout);
};

} // namespace pingala
