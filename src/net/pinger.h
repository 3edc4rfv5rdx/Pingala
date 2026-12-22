#pragma once

#include <QObject>
#include <QString>

#include <memory>

namespace pingala {

enum class PingOutcome {
    Reply,
    Timeout,
    Expired, // a router on the way answered: the request may not go farther
    NoNetwork, // the request could not leave this computer
};

// A request goes as far as the system lets it.
constexpr int DEFAULT_TTL = 0;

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
    // 'token', never before this call has returned. It goes 'ttl' steps at
    // most; the router it ends at answers in place of the host.
    virtual void ping(int token, quint32 address, int timeoutMs, int ttl = DEFAULT_TTL) = 0;

signals:
    // 'rttMs' and 'from', the IPv4 address that answered, are meant for
    // Reply and Expired only.
    void finished(int token, pingala::PingOutcome outcome, double rttMs, quint32 from);
};

} // namespace pingala
