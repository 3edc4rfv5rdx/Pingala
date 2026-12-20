#include "monitor.h"

#include "localnetwork.h"

#include <QDateTime>
#include <QHostAddress>
#include <QHostInfo>
#include <QSet>

#include <algorithm>
#include <utility>

namespace netmon {

namespace {

// How often a pinger that does not open is tried again.
const int OPEN_RETRY_MS = 5000;
// How often names are looked up again.
const int RESOLVE_MS = 60000;
// A pause between two requests this much longer than it should be means that
// the computer slept or the program hung.
const int HOLD_UP_MS = 5000;

quint32 addressFromText(const QString &text)
{
    const QHostAddress address(text);
    return address.protocol() == QAbstractSocket::IPv4Protocol ? address.toIPv4Address() : 0;
}

} // namespace

Monitor::Monitor(const MonitorConfig &config, std::unique_ptr<Pinger> pinger, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_pinger(std::move(pinger))
    , m_tracker(config)
{
    m_clock.start();
    connect(m_pinger.get(), &Pinger::finished, this, &Monitor::takeOutcome);
    m_askTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_askTimer, &QTimer::timeout, this, &Monitor::askNext);
    m_openTimer.setInterval(OPEN_RETRY_MS);
    connect(&m_openTimer, &QTimer::timeout, this, &Monitor::openPinger);
    m_resolveTimer.setInterval(RESOLVE_MS);
    connect(&m_resolveTimer, &QTimer::timeout, this, &Monitor::resolveNames);
}

void Monitor::setMap(const NetworkMap &map)
{
    m_askTimer.stop();
    m_requests.clear();
    m_targets.clear();
    m_next = 0;
    m_lastAskedAt = -1;
    m_tracker.setMap(map, m_clock.elapsed());
    takeTargets(map);
}

void Monitor::updateMap(const NetworkMap &map)
{
    m_tracker.updateMap(map, m_clock.elapsed());
    takeTargets(map);
}

void Monitor::takeTargets(const NetworkMap &map)
{
    // The names looked up now are found by their places in the old list.
    ++m_mapNumber;
    const QList<Target> before = m_targets;
    m_targets.clear();
    QSet<int> kept; // nodes asked on at the same address
    bool unresolved = false;
    for (const MapNode &node : map.nodes) {
        if (node.host.isEmpty())
            continue;
        Target target{node.id, node.host, addressFromText(node.host)};
        for (const Target &old : before) {
            if (old.id == node.id && old.host == node.host) {
                target.address = old.address;
                kept.insert(node.id);
            }
        }
        unresolved = unresolved || target.address == 0;
        m_targets.append(target);
    }
    // An answer to a request to the former address says nothing of the node.
    for (auto it = m_requests.begin(); it != m_requests.end();) {
        if (kept.contains(it->id))
            ++it;
        else
            it = m_requests.erase(it);
    }

    if (m_targets.isEmpty()) {
        m_askTimer.stop();
        m_resolveTimer.stop();
        m_openTimer.stop();
        m_next = 0;
        m_lastAskedAt = -1;
    } else {
        m_next %= int(m_targets.size());
        const int interval = std::max(1, m_config.intervalMs / int(m_targets.size()));
        if (interval != m_askTimer.interval())
            m_askTimer.setInterval(interval);
        if (!m_resolveTimer.isActive())
            m_resolveTimer.start();
        if (unresolved)
            resolveNames();
        if (!m_open)
            openPinger();
        else if (!m_askTimer.isActive())
            m_askTimer.start();
    }
    report();
}

void Monitor::openPinger()
{
    QString error;
    m_open = m_pinger->open(error);
    if (m_open) {
        m_openTimer.stop();
        m_askTimer.start();
    } else {
        m_openTimer.start();
    }
    if (error != m_error) {
        m_error = error;
        emit conditionChanged();
    }
}

void Monitor::resolveNames()
{
    for (int i = 0; i < int(m_targets.size()); ++i) {
        const QString host = m_targets.at(i).host;
        if (addressFromText(host) != 0)
            continue;
        const int mapNumber = m_mapNumber;
        QHostInfo::lookupHost(host, this, [this, i, mapNumber](const QHostInfo &info) {
            if (mapNumber != m_mapNumber)
                return;
            const QList<QHostAddress> addresses = info.addresses();
            for (const QHostAddress &address : addresses) {
                if (address.protocol() == QAbstractSocket::IPv4Protocol) {
                    m_targets[i].address = address.toIPv4Address();
                    return;
                }
            }
            // The name service may be what is down: an address known before
            // stays in use.
        });
    }
}

void Monitor::askNext()
{
    // The time of the day, since the other clock may stand while the computer
    // sleeps.
    const qint64 wallTime = QDateTime::currentMSecsSinceEpoch();
    const bool heldUp =
        m_lastAskedAt >= 0 && wallTime - m_lastAskedAt > m_askTimer.interval() + HOLD_UP_MS;
    m_lastAskedAt = wallTime;
    if (heldUp) {
        m_requests.clear();
        m_tracker.reset(m_clock.elapsed());
        report();
    }

    const Target target = m_targets.at(m_next);
    m_next = (m_next + 1) % int(m_targets.size());
    if (target.address == 0)
        return;
    const int token = ++m_lastToken;
    m_requests.insert(token, Request{target.id, target.address, m_clock.elapsed()});
    m_pinger->ping(token, target.address, m_config.timeoutMs);
}

void Monitor::takeOutcome(int token, PingOutcome outcome, double rttMs)
{
    const auto it = m_requests.constFind(token);
    if (it == m_requests.constEnd())
        return; // sent before the last reset, or for another map
    const Request request = it.value();
    m_requests.erase(it);

    const qint64 now = m_clock.elapsed();
    if (outcome == PingOutcome::Reply)
        m_tracker.addReply(request.id, rttMs, request.sentAt, now);
    else if (outcome == PingOutcome::NoNetwork || !isCarrierOn(request.address))
        m_tracker.addNoNetwork(request.id, request.sentAt, now);
    else
        m_tracker.addMiss(request.id, request.sentAt, now);
    report();
}

void Monitor::report()
{
    const QList<int> changed = m_tracker.takeChanged();
    for (int id : changed)
        emit stateChanged(id, m_tracker.state(id));
    if (m_tracker.isOnline() != m_wasOnline) {
        m_wasOnline = m_tracker.isOnline();
        emit conditionChanged();
    }
}

} // namespace netmon
