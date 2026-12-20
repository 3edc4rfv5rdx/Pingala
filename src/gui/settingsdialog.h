#pragma once

#include "formdialog.h"
#include "statetracker.h"

class QComboBox;

namespace netmon {

// The settings of the program. It only lets them be typed in: whoever opens
// it takes them from here once it is accepted.
class SettingsDialog : public FormDialog
{
    Q_OBJECT

public:
    // 'language' is a code; empty: follow the system.
    SettingsDialog(const MonitorConfig &config, const QString &language,
                   QWidget *parent = nullptr);

    const MonitorConfig &config() const { return m_config; }
    QString language() const;

    void accept() override;

private:
    MonitorConfig m_config;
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
};

} // namespace netmon
