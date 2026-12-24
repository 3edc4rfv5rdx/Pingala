#include "hostping.h"

#include "localnetwork.h"
#include "networkmap.h"

#include <QHostInfo>

#include <algorithm>
#include <utility>

namespace pingala {

namespace {

// The farthest a router is looked for.
const int MAX_HOPS = 30;
// While the distance is not known, so many steps beyond the farthest answer
// are asked at once: some routers are silent.
const int SEARCH_HOPS = 5;

} // namespace

void HostPing::Totals::addAnswer(double rttMs)
{
    last = rttMs;
    least = answered > 0 ? std::min(least, rttMs) : rttMs;
    greatest = std::max(greatest, rttMs);
    sum += rttMs;
    ++asked;
    ++answered;
}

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
    send(DEFAULT_TTL);
    // The step of the host itself is asked too: a router that answers there
    // tells that the way has become longer.
    const int farthest =
        m_distance > 0 ? m_distance : std::min(farthestHop() + SEARCH_HOPS, MAX_HOPS);
    for (int ttl = 1; ttl <= farthest; ++ttl)
        send(ttl);
}

void HostPing::send(int ttl)
{
    const int token = ++m_lastToken;
    const int number = ttl == DEFAULT_TTL ? ++m_sent : 0;
    m_requests.insert(token, Request{QTime::currentTime(), ttl, number});
    m_pinger->ping(token, m_address, m_timeoutMs, ttl);
}

int HostPing::farthestHop() const
{
    int farthest = int(m_hops.size());
    while (farthest > 0 && m_hops.at(farthest - 1).address == 0)
        --farthest;
    return farthest;
}

QList<HostPing::Hop> HostPing::hops() const
{
    return m_hops.mid(0, m_distance > 0 ? m_distance - 1 : farthestHop());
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

void HostPing::takeOutcome(int token, PingOutcome outcome, double rttMs, quint32 from)
{
    const Request request = m_requests.take(token);
    if (request.ttl != DEFAULT_TTL) {
        takeHop(request.ttl, outcome, rttMs, from);
        return;
    }
    if (outcome == PingOutcome::Timeout && !isCarrierOn(m_address))
        outcome = PingOutcome::NoNetwork;
    if (outcome == PingOutcome::Reply)
        m_totals.addAnswer(rttMs);
    else
        m_totals.addMiss();
    emit ended(request.number, request.sentAt, outcome, rttMs);
}

void HostPing::takeHop(int ttl, PingOutcome outcome, double rttMs, quint32 from)
{
    if (outcome == PingOutcome::Reply) {
        // The host itself: the nearest step it answers from is its distance.
        if (m_distance == 0 || ttl < m_distance) {
            m_distance = ttl;
            m_hops.resize(ttl - 1);
        }
        return;
    }
    if (outcome == PingOutcome::Expired && ttl == m_distance)
        m_distance = 0; // the way is longer now
    if (m_distance > 0 && ttl >= m_distance)
        return;
    if (ttl > m_hops.size())
        m_hops.resize(ttl);
    Hop &hop = m_hops[ttl - 1];
    if (outcome == PingOutcome::Expired) {
        hop.address = from;
        hop.totals.addAnswer(rttMs);
    } else {
        hop.totals.addMiss();
    }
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
