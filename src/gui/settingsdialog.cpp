#include "settingsdialog.h"

#include "language.h"

#include <QComboBox>
#include <QLineEdit>

namespace netmon {

SettingsDialog::SettingsDialog(const MonitorConfig &config, const QString &language,
                               QWidget *parent)
    : FormDialog(parent)
    , m_config(config)
    , m_language(new QComboBox)
{
    setWindowTitle(tr("Settings"));
    m_language->addItem(tr("System"), QString());
    const QStringList codes = supportedLanguages();
    for (const QString &code : codes)
        m_language->addItem(languageName(code), code);
    // One that is not known is the same as none.
    m_language->setCurrentIndex(qMax(0, m_language->findData(language)));
    addRow(tr("Language"), m_language);

    const MonitorConfig usual;
    m_interval =
        addNumber(tr("Interval, s"), config.intervalMs, usual.intervalMs, MS_PER_SECOND);
    m_timeout = addNumber(tr("Timeout, s"), config.timeoutMs, usual.timeoutMs, MS_PER_SECOND);
    m_downAfter = addNumber(tr("Down after misses"), config.downAfter, usual.downAfter);
    m_upAfter = addNumber(tr("Up after answers"), config.upAfter, usual.upAfter);
    m_loss = addNumber(tr("Poor: loss, %"), config.lossPercent, usual.lossPercent);
    m_slow = addNumber(tr("Poor: RTT, ms"), config.slowMs, usual.slowMs);
    m_recover = addNumber(tr("Good again after, s"), config.recoverMs / MS_PER_SECOND,
                          usual.recoverMs / MS_PER_SECOND);
    m_grace = addNumber(tr("Grace after outage, s"), config.graceMs / MS_PER_SECOND,
                        usual.graceMs / MS_PER_SECOND);
    m_interval->setFocus();
    m_interval->selectAll();
}

QString SettingsDialog::language() const
{
    return m_language->currentData().toString();
}

void SettingsDialog::accept()
{
    const MonitorConfig usual;
    MonitorConfig config;
    int recoverSeconds = 0;
    int graceSeconds = 0;
    if (!readNumber(m_interval, INTERVAL_MS_RANGE, usual.intervalMs, config.intervalMs,
                    MS_PER_SECOND))
        return;
    // An answer is not waited for longer than until the next request.
    const Range timeoutRange{TIMEOUT_MS_RANGE.least, config.intervalMs};
    if (!readNumber(m_timeout, timeoutRange, qMin(usual.timeoutMs, config.intervalMs),
                    config.timeoutMs, MS_PER_SECOND)
        || !readNumber(m_downAfter, DOWN_AFTER_RANGE, usual.downAfter, config.downAfter)
        || !readNumber(m_upAfter, UP_AFTER_RANGE, usual.upAfter, config.upAfter)
        || !readNumber(m_loss, LOSS_PERCENT_RANGE, usual.lossPercent, config.lossPercent)
        || !readNumber(m_slow, SLOW_MS_RANGE, usual.slowMs, config.slowMs)
        || !readNumber(m_recover, SECONDS_RANGE, usual.recoverMs / MS_PER_SECOND,
                       recoverSeconds)
        || !readNumber(m_grace, SECONDS_RANGE, usual.graceMs / MS_PER_SECOND, graceSeconds))
        return;
    config.recoverMs = recoverSeconds * MS_PER_SECOND;
    config.graceMs = graceSeconds * MS_PER_SECOND;
    m_config = config;
    FormDialog::accept();
}

} // namespace netmon
