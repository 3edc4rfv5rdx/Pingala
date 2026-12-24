#include "pingdialog.h"

#include "appsettings.h"
#include "datatable.h"
#include "jsonio.h"
#include "statetext.h"

#include <QDialogButtonBox>
#include <QHostAddress>
#include <QPlainTextEdit>
#include <QSplitter>
#include <QTableWidget>
#include <QTime>
#include <QVBoxLayout>

namespace pingala {

namespace {

const QSize DIALOG_SIZE(960, 600);
// The oldest lines go: the window may stay open for days.
const int KEPT_LINES = 1000;
const char LINE_TIME_FORMAT[] = "HH:mm:ss";
const char GAP[] = "   ";

} // namespace

PingDialog::PingDialog(const QString &name, const QString &host, int timeoutMs,
                       const QHash<QString, QString> &names, QWidget *parent)
    : QDialog(parent)
    , m_name(name)
    , m_names(names)
    , m_ping(new HostPing(host, timeoutMs, Pinger::create(), this))
    , m_route(newDataTable({tr("Step"), tr("Address"), tr("Node"), tr("Sent"), tr("Loss, %"),
                            tr("Last"), tr("Min / average / max")}))
    , m_lines(new QPlainTextEdit)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(withPlace(name, host));
    m_lines->setReadOnly(true);
    m_lines->setMaximumBlockCount(KEPT_LINES);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    QSplitter *parts = new QSplitter(Qt::Vertical);
    parts->addWidget(m_route);
    parts->addWidget(m_lines);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(parts, 1);
    layout->addWidget(buttons);
    const QSize kept = AppSettings::pingSize();
    resize(kept.isValid() ? kept : DIALOG_SIZE);

    connect(m_ping, &HostPing::ended, this,
            [this](int number, const QTime &sentAt, PingOutcome outcome, double rttMs) {
                const QString result = outcome == PingOutcome::Reply
                                           ? StateText::milliseconds(rttMs)
                                       : outcome == PingOutcome::NoNetwork ? tr("no network")
                                                                           : tr("no answer");
                // An answer that is missing is told after those sent later.
                addLine(sentAt, QString::number(number) + QLatin1String(GAP) + result);
                showRoute();
            });
    connect(m_ping, &HostPing::failed, this,
            [this](const QString &error) { addLine(QTime::currentTime(), error); });
    showRoute();
    m_ping->start();
}

PingDialog::~PingDialog()
{
    AppSettings::setPingSize(size());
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

void PingDialog::showRoute()
{
    const QList<HostPing::Hop> hops = m_ping->hops();
    const int count = int(hops.size());
    m_route->setRowCount(count + 1);
    for (int i = 0; i < count; ++i) {
        const HostPing::Hop &hop = hops.at(i);
        const QString address =
            hop.address != 0 ? QHostAddress(hop.address).toString() : tr("no answer");
        showStep(i, i + 1, address, m_names.value(address), hop.totals);
    }
    showStep(count, m_ping->distance(), m_ping->host(), m_name, m_ping->totals());
    m_route->resizeColumnsToContents();
}

void PingDialog::showStep(int row, int step, const QString &address, const QString &name,
                          const HostPing::Totals &totals)
{
    const bool answered = totals.answered > 0;
    const QStringList cells{
        step > 0 ? QString::number(step) : QString(),
        address,
        name,
        QString::number(totals.asked),
        QString::number(totals.lossPercent()),
        answered ? StateText::milliseconds(totals.last) : QString(),
        answered ? StateText::times(totals.least, totals.average(), totals.greatest) : QString(),
    };
    for (int column = 0; column < int(cells.size()); ++column) {
        QTableWidgetItem *item = m_route->item(row, column);
        if (!item) {
            item = new QTableWidgetItem;
            m_route->setItem(row, column, item);
        }
        item->setText(cells.at(column));
    }
}

} // namespace pingala
