#include "hostping.h"

#include "localnetwork.h"
#include "networkmap.h"

#include <QHostInfo>

#include <algorithm>
#include <utility>

namespace pingala {

int HostPing::Totals::lossPercent() const
{
    return asked > 0 ? qRound(100.0 * (asked - answered) / asked) : 0;
}

HostPing::HostPing(const QString &host, int timeoutMs, std::unique_ptr<Pinger> pinger,
                   QObject *parent, int intervalMs)
    : QObject(parent)
    , m_host(host)
    , m_timeoutMs(timeoutMs)
    , m_pinger(std::move(pinger))
    , m_address(ipv4Of(host))
{
    connect(m_pinger.get(), &Pinger::finished, this, &HostPing::takeOutcome);
    m_timer.setInterval(intervalMs);
    connect(&m_timer, &QTimer::timeout, this, &HostPing::ask);
}

void HostPing::start()
{
    m_timer.start();
    ask();
}

void HostPing::ask()
{
    if (m_address == 0) {
        lookUp();
        return;
    }
    QString error;
    const bool open = m_pinger->open(error);
    setError(error);
    if (!open)
        return;
    const int token = ++m_lastToken;
    m_requests.insert(token, QTime::currentTime());
    m_pinger->ping(token, m_address, m_timeoutMs);
}

void HostPing::lookUp()
{
    if (m_lookingUp)
        return;
    m_lookingUp = true;
    QHostInfo::lookupHost(m_host, this, [this](const QHostInfo &info) {
        m_lookingUp = false;
        m_address = firstIpv4(info);
        if (m_address != 0)
            ask();
        else
            setError(tr("name not found"));
    });
}

void HostPing::takeOutcome(int token, PingOutcome outcome, double rttMs)
{
    const QTime sentAt = m_requests.take(token);
    if (outcome == PingOutcome::Timeout && !isCarrierOn(m_address))
        outcome = PingOutcome::NoNetwork;
    ++m_totals.asked;
    if (outcome == PingOutcome::Reply) {
        m_totals.least = m_totals.answered > 0 ? std::min(m_totals.least, rttMs) : rttMs;
        m_totals.greatest = std::max(m_totals.greatest, rttMs);
        m_totals.sum += rttMs;
        ++m_totals.answered;
    }
    emit ended(sentAt, outcome, rttMs);
}

void HostPing::setError(const QString &error)
{
    if (error == m_error)
        return;
    m_error = error;
    if (!error.isEmpty())
        emit failed(error);
}

} // namespace pingala
