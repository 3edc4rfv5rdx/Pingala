#pragma once

#include "networkmap.h"
#include "pinger.h"
#include "statetracker.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

#include <memory>

namespace pingala {

// Asks every node of a map once per its interval, the requests spread evenly,
// and tells how the states of the nodes change.
class Monitor : public QObject
{
    Q_OBJECT

public:
    Monitor(const MonitorConfig &config, std::unique_ptr<Pinger> pinger,
            QObject *parent = nullptr);

    // Starts anew with this map; an empty one stops the requests.
    void setMap(const NetworkMap &map);
    // The map was edited: the requests go on, and a node that keeps its
    // number and address keeps its state.
    void updateMap(const NetworkMap &map);

    // The limits have changed; 'map' is the one watched now. What is known of
    // its nodes stays.
    void setConfig(const MonitorConfig &config, const NetworkMap &map);

    NodeState state(int id) const { return m_tracker.state(id); }
    NodeStats stats(int id) const { return m_tracker.stats(id, m_clock.elapsed()); }
    StateReason reason(int id) const { return m_tracker.reason(id); }
    // The limits of the nodes that have none of their own.
    const MonitorConfig &config() const { return m_config; }
    bool isOnline() const { return m_tracker.isOnline(); }
    // Why no requests can be sent; empty when they can.
    QString error() const { return m_error; }

signals:
    void stateChanged(int id, pingala::NodeState state);
    // isOnline() or error() has changed.
    void conditionChanged();
    // All that has changed at once has been told of.
    void reported();
    // Nothing was asked after 'lastSeen' for long, as while the computer
    // slept; what is known is forgotten, and told of after this.
    void heldUp(const QDateTime &lastSeen);

private:
    // A node requests are sent to.
    struct Target
    {
        int id = NO_NODE;
        QString host;
        // IPv4; 0 while the name is not resolved.
        quint32 address = 0;
        int intervalMs = 0;
        int timeoutMs = 0;
        // When the next request goes out, by m_clock.
        qint64 dueAt = 0;
    };
    // A request on its way.
    struct Request
    {
        int id = NO_NODE;
        quint32 address = 0;
        qint64 sentAt = 0;
    };

    // Sends the requests to the nodes of this map from now on.
    void takeTargets(const NetworkMap &map);
    void openPinger();
    // Looks up the addresses of all nodes given by name.
    void resolveNames();
    // Spreads the next requests evenly: each target in its own part of its
    // interval.
    void spreadRequests();
    // Wakes askNext() for the earliest request.
    void waitForNext();
    void askNext();
    void takeOutcome(int token, pingala::PingOutcome outcome, double rttMs);
    void report();

    MonitorConfig m_config;
    std::unique_ptr<Pinger> m_pinger;
    StateTracker m_tracker;
    bool m_open = false;
    QString m_error;
    bool m_wasOnline = true;

    QList<Target> m_targets;
    // Grows with every map, so that names looked up for an earlier one are
    // told from those of this.
    int m_mapNumber = 0;
    QHash<int, Request> m_requests; // by token
    int m_lastToken = 0;

    QElapsedTimer m_clock;
    // The time of the day the next request is planned for, in milliseconds.
    qint64 m_wakeAt = 0;
    QTimer m_askTimer; // runs once, until the earliest request
    QTimer m_openTimer;
    QTimer m_resolveTimer;
};

} // namespace pingala
