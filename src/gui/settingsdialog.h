#pragma once

#include "alarmtracker.h"
#include "formdialog.h"
#include "screenschedule.h"
#include "statetracker.h"

class QCheckBox;
class QComboBox;
class QPushButton;
class QSlider;
class QTimeEdit;

namespace pingala {

class AlarmSound;
class ScriptNotifier;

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
                   const QString &syslogServer,
                   QWidget *parent = nullptr);

    const MonitorConfig &config() const { return m_config; }
    const AlarmConfig &alarms() const { return m_alarms; }
    const ScreenSchedule &schedule() const { return m_schedule; }
    QString language() const;
    bool confirmQuit() const;
    bool pingPaused() const;
    bool thinLinks() const;
    QString syslogServer() const;

    void accept() override;

private:
    QString problemOf(const QWidget *field) const override;
    void addSound();
    // What is chosen of the sound now, accepted or not.
    void readSound(AlarmConfig &config) const;
    // Plays the sound of a fall as chosen now.
    void testSound(QWidget *button);
    void addSchedule();
    // The path of the script, and the button that tries it.
    void addScript();
    // Sends a test message by the script typed now.
    void testScript();
    // Where the files are; nothing to change there.
    void addFiles();

    MonitorConfig m_config;
    AlarmConfig m_alarms;
    ScreenSchedule m_schedule;
    QComboBox *m_language;
    QCheckBox *m_confirmQuit;
    QCheckBox *m_pingPaused;
    QCheckBox *m_thinLinks;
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
    QLineEdit *m_fallSound;
    QLineEdit *m_riseSound;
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
    QLineEdit *m_syslogServer;
};

} // namespace pingala
