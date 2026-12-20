#pragma once

#include "alarmtracker.h"
#include "formdialog.h"
#include "statetracker.h"

class QCheckBox;
class QComboBox;

namespace netmon {

// The settings of the program. It only lets them be typed in: whoever opens
// it takes them from here once it is accepted.
class SettingsDialog : public FormDialog
{
    Q_OBJECT

public:
    // 'language' is a code; empty: follow the system.
    SettingsDialog(const MonitorConfig &config, const AlarmConfig &alarms,
                   const QString &language, QWidget *parent = nullptr);

    const MonitorConfig &config() const { return m_config; }
    const AlarmConfig &alarms() const { return m_alarms; }
    QString language() const;

    void accept() override;

private:
    MonitorConfig m_config;
    AlarmConfig m_alarms;
    QComboBox *m_language;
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
};

} // namespace netmon
