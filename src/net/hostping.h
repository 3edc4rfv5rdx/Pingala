#pragma once

#include "pinger.h"
#include "statetracker.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QTime>
#include <QTimer>

#include <memory>

namespace pingala {

// Asks one host again and again, apart from the monitor: neither the states
// nor the alarms know of it.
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
        double least = 0.0;
        double sum = 0.0;
        double greatest = 0.0;

        int lossPercent() const;
        double average() const { return answered > 0 ? sum / answered : 0.0; }
    };

    HostPing(const QString &host, int timeoutMs, std::unique_ptr<Pinger> pinger,
             QObject *parent = nullptr, int intervalMs = MS_PER_SECOND);

    // The first request goes at once.
    void start();
    QString host() const { return m_host; }
    const Totals &totals() const { return m_totals; }

signals:
    // A request sent at this time has ended; totals() count it already.
    void ended(const QTime &sentAt, pingala::PingOutcome outcome, double rttMs);
    // Nothing can be asked; told once for each reason, and tried on.
    void failed(const QString &error);

private:
    void ask();
    void lookUp();
    void takeOutcome(int token, pingala::PingOutcome outcome, double rttMs);
    void setError(const QString &error);

    QString m_host;
    int m_timeoutMs;
    std::unique_ptr<Pinger> m_pinger;
    // IPv4; 0 while the name is not resolved.
    quint32 m_address = 0;
    bool m_lookingUp = false;
    QString m_error;
    Totals m_totals;
    QHash<int, QTime> m_requests; // when each was sent, by token
    int m_lastToken = 0;
    QTimer m_timer;
};

} // namespace pingala
