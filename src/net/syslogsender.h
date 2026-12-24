#pragma once

#include "syslog.h"

#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QUdpSocket>

namespace pingala {

// Sends messages to a syslog server over UDP. Nothing answers there, so only
// what keeps a message from leaving this computer is known.
class SyslogSender : public QObject
{
    Q_OBJECT

public:
    explicit SyslogSender(QObject *parent = nullptr);

    // As parseSyslogServer() reads it; empty: nothing is sent.
    void setServer(const QString &text);
    // Kept while the address of the server is looked for.
    void send(const QByteArray &message);

    // Why the last message was not sent; empty when it was.
    QString error() const { return m_error; }

signals:
    void errorChanged();
    // A message has left, or cannot; error() tells which.
    void finished();

private:
    void lookUp();
    void write(const QByteArray &message);
    void setError(const QString &reason);

    QString m_text;
    std::optional<SyslogServer> m_server;
    // Null until known.
    QHostAddress m_address;
    bool m_lookingUp = false;
    QList<QByteArray> m_waiting;
    QString m_error;
    QUdpSocket m_socket;
};

} // namespace pingala
