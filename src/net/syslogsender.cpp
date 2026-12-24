#include "syslogsender.h"

#include "jsonio.h"

#include <QHostInfo>

namespace pingala {

namespace {

// So many wait for the address; the oldest go first.
const int MOST_WAITING = 100;

} // namespace

SyslogSender::SyslogSender(QObject *parent)
    : QObject(parent)
{
}

void SyslogSender::setServer(const QString &text)
{
    if (text == m_text)
        return;
    m_text = text;
    m_server = parseSyslogServer(text);
    m_address = QHostAddress();
    m_lookingUp = false;
    m_waiting.clear();
    setError(QString());
    if (!m_server) {
        if (!text.isEmpty())
            setError(tr("wrong address"));
        return;
    }
    // An address is known at once: the last message of the program leaves.
    if (!m_address.setAddress(m_server->host))
        lookUp();
}

void SyslogSender::send(const QByteArray &message)
{
    if (!m_server)
        return;
    if (!m_address.isNull()) {
        write(message);
        return;
    }
    m_waiting.append(message);
    if (m_waiting.size() > MOST_WAITING)
        m_waiting.removeFirst();
    lookUp();
}

void SyslogSender::lookUp()
{
    if (m_lookingUp)
        return;
    m_lookingUp = true;
    const QString text = m_text;
    QHostInfo::lookupHost(m_server->host, this, [this, text](const QHostInfo &info) {
        // Another server has been set meanwhile.
        if (text != m_text)
            return;
        m_lookingUp = false;
        if (info.addresses().isEmpty()) {
            setError(info.errorString());
            emit finished();
            return;
        }
        m_address = info.addresses().constFirst();
        setError(QString());
        for (const QByteArray &message : std::as_const(m_waiting))
            write(message);
        m_waiting.clear();
    });
}

void SyslogSender::write(const QByteArray &message)
{
    const bool sent =
        m_socket.writeDatagram(message, m_address, quint16(m_server->port)) == message.size();
    setError(sent ? QString() : m_socket.errorString());
    emit finished();
}

void SyslogSender::setError(const QString &reason)
{
    const QString error =
        reason.isEmpty() ? QString() : withPlace(QLatin1String("syslog ") + m_text, reason);
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

} // namespace pingala
