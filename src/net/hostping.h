#pragma once

#include "pinger.h"
#include "statetracker.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QTime>
#include <QTimer>

#include <memory>

namespace pingala {

// Asks one host and the routers on the way to it again and again, apart from
// the monitor: neither the states nor the alarms know of it.
class HostPing : public QObject
{
    Q_OBJECT

public:
    // Of the requests that have ended.
    struct Totals
    {
        int asked = 0;
        int answered = 0;
        // Of the answers, in milliseconds.
        double last = 0.0;
        double least = 0.0;
        double sum = 0.0;
        double greatest = 0.0;

        void addAnswer(double rttMs);
        void addMiss() { ++asked; }
        int lossPercent() const;
        double average() const { return answered > 0 ? sum / answered : 0.0; }
    };

    // A router on the way.
    struct Hop
    {
        // IPv4, of the last answer; 0 while it is silent.
        quint32 address = 0;
        Totals totals;
    };

    HostPing(const QString &host, int timeoutMs, std::unique_ptr<Pinger> pinger,
             QObject *parent = nullptr, int intervalMs = MS_PER_SECOND);

    // The first requests go at once.
    void start();
    QString host() const { return m_host; }
    const Totals &totals() const { return m_totals; }
    // The routers known, the nearest first; without the host itself.
    QList<Hop> hops() const;
    // How many steps away the host is; 0 while it is not known.
    int distance() const { return m_distance; }

signals:
    // A request to the host has ended, the 'number'th one, sent at this time;
    // totals() count it already.
    void ended(int number, const QTime &sentAt, pingala::PingOutcome outcome, double rttMs);
    // Nothing can be asked; told once for each reason, and tried on.
    void failed(const QString &error);

private:
    // A request on its way.
    struct Request
    {
        QTime sentAt;
        // How many steps it may go; DEFAULT_TTL for one to the host itself.
        int ttl = DEFAULT_TTL;
        // Of those to the host, from 1 on; 0 for one to a router.
        int number = 0;
    };

    void ask();
    void send(int ttl);
    void lookUp();
    // The farthest step a router has answered from; 0 for none.
    int farthestHop() const;
    void takeOutcome(int token, pingala::PingOutcome outcome, double rttMs, quint32 from);
    // The end of a request that could go 'ttl' steps only.
    void takeHop(int ttl, PingOutcome outcome, double rttMs, quint32 from);
    void setError(const QString &error);

    QString m_host;
    int m_timeoutMs;
    std::unique_ptr<Pinger> m_pinger;
    // IPv4; 0 while the name is not resolved.
    quint32 m_address = 0;
    bool m_lookingUp = false;
    QString m_error;
    Totals m_totals;
    int m_distance = 0;
    // Of the steps asked; the last ones may lie beyond the host while the
    // distance is not known.
    QList<Hop> m_hops;
    QHash<int, Request> m_requests; // by token
    int m_lastToken = 0;
    // How many requests to the host have gone.
    int m_sent = 0;
    QTimer m_timer;
};

} // namespace pingala
