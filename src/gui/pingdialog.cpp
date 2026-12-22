#include "pingdialog.h"

#include "hostping.h"
#include "jsonio.h"
#include "statetext.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QTime>
#include <QVBoxLayout>

namespace pingala {

namespace {

const QSize DIALOG_SIZE(620, 460);
// The oldest lines go: the window may stay open for days.
const int KEPT_LINES = 1000;
const char LINE_TIME_FORMAT[] = "HH:mm:ss";
const char GAP[] = "   ";

} // namespace

PingDialog::PingDialog(const QString &name, const QString &host, int timeoutMs, QWidget *parent)
    : QDialog(parent)
    , m_ping(new HostPing(host, timeoutMs, Pinger::create(), this))
    , m_lines(new QPlainTextEdit)
    , m_totals(new QLabel)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(withPlace(name, host));
    m_lines->setReadOnly(true);
    m_lines->setMaximumBlockCount(KEPT_LINES);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(m_lines, 1);
    layout->addWidget(m_totals);
    layout->addWidget(buttons);
    resize(DIALOG_SIZE);

    connect(m_ping, &HostPing::ended, this,
            [this](const QTime &sentAt, PingOutcome outcome, double rttMs) {
                if (outcome == PingOutcome::Reply)
                    addLine(sentAt, StateText::milliseconds(rttMs));
                else
                    addLine(sentAt, outcome == PingOutcome::NoNetwork ? tr("no network")
                                                                      : tr("no answer"));
                showTotals();
            });
    connect(m_ping, &HostPing::failed, this,
            [this](const QString &error) { addLine(QTime::currentTime(), error); });
    showTotals();
    m_ping->start();
}

QString PingDialog::host() const
{
    return m_ping->host();
}

void PingDialog::addLine(const QTime &time, const QString &text)
{
    m_lines->appendPlainText(time.toString(QLatin1String(LINE_TIME_FORMAT))
                             + QLatin1String(GAP) + text);
}

void PingDialog::showTotals()
{
    const HostPing::Totals &totals = m_ping->totals();
    QStringList parts{tr("sent %1").arg(totals.asked), StateText::losses(totals.lossPercent())};
    if (totals.answered > 0)
        parts.append(StateText::times(totals.least, totals.average(), totals.greatest));
    m_totals->setText(parts.join(QLatin1String(GAP)));
}

} // namespace pingala
