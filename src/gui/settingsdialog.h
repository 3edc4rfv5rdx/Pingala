#pragma once

#include "alarmtracker.h"
#include "formdialog.h"
#include "screenschedule.h"
#include "statetracker.h"
#include "webserver.h"

#include <functional>

class QCheckBox;
class QComboBox;
class QPushButton;
class QSlider;
class QTimeEdit;

namespace pingala {

class AlarmSound;
class ScriptNotifier;
class SyslogSender;

// The settings of the program. It only lets them be typed in: whoever opens
// it takes them from here once it is accepted.
class SettingsDialog : public FormDialog
{
    Q_OBJECT

public:
    // 'language' is a code; empty: follow the system.
    SettingsDialog(const MonitorConfig &config, const AlarmConfig &alarms,
                   const ScreenSchedule &schedule, const QString &language,
                   bool confirmQuit, bool pingPaused, bool thinLinks,
                   bool showAddresses,
                   bool oneCopy, bool syslogSend, const QString &syslogServer,
                   const WebConfig &web,
                   QWidget *parent = nullptr);

    const MonitorConfig &config() const { return m_config; }
    const AlarmConfig &alarms() const { return m_alarms; }
    const ScreenSchedule &schedule() const { return m_schedule; }
    QString language() const;
    bool confirmQuit() const;
    bool pingPaused() const;
    bool thinLinks() const;
    bool showAddresses() const;
    bool oneCopy() const;
    bool syslogSend() const;
    QString syslogServer() const;
    const WebConfig &web() const { return m_web; }

    void accept() override;

private:
    QString problemOf(const QWidget *field) const override;
    void addSound();
    // A switch that lets a sound be played, the file to play instead of the
    // built-in one and a button to hear it.
    QLineEdit *addSoundFile(const QString &label, bool AlarmConfig::*sound, const QString &path,
                            QCheckBox *&toggle);
    // What is chosen of the sound now, accepted or not.
    void readSound(AlarmConfig &config) const;
    // Plays one of the sounds as chosen now; what is wrong is said of 'row'.
    void testSound(QWidget *row, bool AlarmConfig::*sound);
    void addSchedule();
    // A field with a button that tries what is typed; 'forget' drops the
    // last try when that changes. 'before' stands in front of the field.
    QPushButton *addTested(const QString &label, QLineEdit *field,
                           const std::function<void()> &forget,
                           QWidget *before = nullptr);
    void showSending(QPushButton *button);
    // 'error' is empty when it was sent; otherwise it is said of 'row'.
    void showSent(QPushButton *button, QWidget *row, const QString &error);
    void addScript();
    void addSyslog(bool send, const QString &server);
    // Sends a test message to the server typed now.
    void testSyslog();
    // Sends a test message by the script typed now.
    void testScript();
    void addWeb();
    // Where the files are; nothing to change there.
    void addFiles();

    MonitorConfig m_config;
    AlarmConfig m_alarms;
    ScreenSchedule m_schedule;
    WebConfig m_web;
    QComboBox *m_language;
    QCheckBox *m_confirmQuit;
    QCheckBox *m_oneCopy;
    QCheckBox *m_pingPaused;
    QCheckBox *m_thinLinks;
    QCheckBox *m_showAddresses;
    QLineEdit *m_interval;
    QLineEdit *m_timeout;
    QLineEdit *m_downAfter;
    QLineEdit *m_upAfter;
    QLineEdit *m_loss;
    QLineEdit *m_slow;
    // In whole seconds.
    QLineEdit *m_recover;
    QLineEdit *m_grace;
    QLineEdit *m_repeat;
    QCheckBox *m_flash;
    QCheckBox *m_sound;
    QSlider *m_volume;
    // Null until a sound is tried.
    AlarmSound *m_preview = nullptr;
    QComboBox *m_soundDevice;
    QCheckBox *m_fallOn;
    QLineEdit *m_fallSound;
    QCheckBox *m_riseOn;
    QLineEdit *m_riseSound;
    QCheckBox *m_warningOn;
    QLineEdit *m_warningSound;
    QCheckBox *m_alwaysWork;
    QCheckBox *m_screensaver;
    QCheckBox *m_keepScreenOn;
    // From Monday on.
    QList<QCheckBox *> m_workDays;
    QWidget *m_workHours;
    QTimeEdit *m_from;
    QTimeEdit *m_to;
    QLineEdit *m_idle;
    QCheckBox *m_onlyRoundTheClock;
    QLineEdit *m_notifyScript;
    QPushButton *m_testScript;
    // Null until the script is tried.
    ScriptNotifier *m_notifier = nullptr;
    QCheckBox *m_notifyAtWork;
    QCheckBox *m_webOn;
    QLineEdit *m_webPort;
    QLineEdit *m_webPassword;
    QCheckBox *m_syslogSend;
    // Null until made: problemOf() is asked of other fields before.
    QLineEdit *m_syslogServer = nullptr;
    QPushButton *m_testSyslog;
    // Null until the server is tried.
    SyslogSender *m_syslogTry = nullptr;
};

} // namespace pingala
