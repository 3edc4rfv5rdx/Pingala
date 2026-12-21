#pragma once

#include <QObject>
#include <QString>

#include <memory>

namespace pingala {

enum class PingOutcome {
    Reply,
    Timeout,
    NoNetwork, // the request could not leave this computer
};

// Sends ICMP echo requests; one implementation for each system.
class Pinger : public QObject
{
    Q_OBJECT

public:
    static std::unique_ptr<Pinger> create();

    // Must succeed before the first ping(). On failure puts a message for the
    // user into 'error'; may be tried again.
    virtual bool open(QString &error) = 0;
    // Sends a request to an IPv4 address; finished() comes with the same
    // 'token', never before this call has returned.
    virtual void ping(int token, quint32 address, int timeoutMs) = 0;

signals:
    // 'rttMs' is meant for a reply only.
    void finished(int token, pingala::PingOutcome outcome, double rttMs);
};

} // namespace pingala
