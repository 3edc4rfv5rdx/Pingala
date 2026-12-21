#include "pinger.h"

#include "jsonio.h"

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QSocketNotifier>
#include <QTimer>

#include <cerrno>
#include <cstring>
#include <utility>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/ip_icmp.h>
#include <sys/socket.h>
#include <unistd.h>

namespace pingala {

namespace {

const int PAYLOAD_SIZE = 32;
const int RECEIVE_SIZE = 1500;
// How often requests without an answer are looked through.
const int SWEEP_MS = 50;
const double NS_PER_MS = 1000000.0;

// Lets every group use ICMP sockets, from now on and after a restart.
const char PERMISSION_COMMAND[] =
    "echo 'net.ipv4.ping_group_range = 0 2147483647'"
    " | sudo tee /etc/sysctl.d/60-pingala-ping.conf && sudo sysctl --system";

// Whether sendto() failed because there is no network to send into.
bool isNoNetwork(int error)
{
    return error == ENETUNREACH || error == ENETDOWN || error == EHOSTUNREACH
           || error == EADDRNOTAVAIL || error == ENODEV;
}

// An ICMP socket that needs no root: the kernel gives it the answers to its
// own requests only, and fills in the identifier and the checksum.
class LinuxPinger : public Pinger
{
public:
    LinuxPinger()
    {
        m_clock.start();
        m_sweep.setInterval(SWEEP_MS);
        connect(&m_sweep, &QTimer::timeout, this, [this] { dropExpired(); });
    }

    ~LinuxPinger() override
    {
        delete m_notifier;
        if (m_socket >= 0)
            ::close(m_socket);
    }

    bool open(QString &error) override
    {
        if (m_socket >= 0)
            return true;
        m_socket = ::socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_ICMP);
        if (m_socket < 0) {
            const int code = errno;
            error = code == EACCES || code == EPERM
                        ? withPlace(Pinger::tr("ping is not allowed, run once"),
                                    QLatin1String(PERMISSION_COMMAND))
                        : withPlace(Pinger::tr("ping does not work"), qt_error_string(code));
            return false;
        }
        m_notifier = new QSocketNotifier(m_socket, QSocketNotifier::Read);
        connect(m_notifier, &QSocketNotifier::activated, this, [this] { receive(); });
        return true;
    }

    void ping(int token, quint32 address, int timeoutMs) override
    {
        const quint16 sequence = m_nextSequence++;

        char packet[sizeof(icmphdr) + PAYLOAD_SIZE] = {};
        icmphdr header = {};
        header.type = ICMP_ECHO;
        header.un.echo.sequence = htons(sequence);
        std::memcpy(packet, &header, sizeof(header));

        sockaddr_in to = {};
        to.sin_family = AF_INET;
        to.sin_addr.s_addr = htonl(address);

        const Request request{token, address, m_clock.nsecsElapsed(),
                              m_clock.elapsed() + timeoutMs};
        const ssize_t sent = ::sendto(m_socket, packet, sizeof(packet), 0,
                                      reinterpret_cast<const sockaddr *>(&to), sizeof(to));
        if (sent < 0 && isNoNetwork(errno)) {
            QMetaObject::invokeMethod(
                this, [this, token] { emit finished(token, PingOutcome::NoNetwork, 0.0); },
                Qt::QueuedConnection);
            return;
        }
        // Any other failure (a firewall, a full queue) is a request without an
        // answer: it times out like one.
        m_waiting.insert(sequence, request);
        if (!m_sweep.isActive())
            m_sweep.start();
    }

private:
    struct Request
    {
        int token;
        quint32 address;
        qint64 sentNs;
        qint64 deadlineMs;
    };

    // Takes every answer that has come.
    void receive()
    {
        char buffer[RECEIVE_SIZE];
        while (true) {
            sockaddr_in from = {};
            socklen_t fromSize = sizeof(from);
            const ssize_t size = ::recvfrom(m_socket, buffer, sizeof(buffer), 0,
                                            reinterpret_cast<sockaddr *>(&from), &fromSize);
            if (size < 0) {
                if (errno == EINTR)
                    continue;
                return; // nothing more
            }
            if (size < ssize_t(sizeof(icmphdr)))
                continue;
            icmphdr header;
            std::memcpy(&header, buffer, sizeof(header));
            if (header.type != ICMP_ECHOREPLY)
                continue;
            const auto it = m_waiting.find(ntohs(header.un.echo.sequence));
            // Not waited for any more, or somebody else's answer.
            if (it == m_waiting.end() || it->address != ntohl(from.sin_addr.s_addr))
                continue;
            const Request request = it.value();
            m_waiting.erase(it);
            emit finished(request.token, PingOutcome::Reply,
                          (m_clock.nsecsElapsed() - request.sentNs) / NS_PER_MS);
        }
    }

    void dropExpired()
    {
        // After a hold-up of the program the answers may be here already.
        receive();
        const qint64 now = m_clock.elapsed();
        QList<int> expired;
        for (auto it = m_waiting.begin(); it != m_waiting.end();) {
            if (it->deadlineMs <= now) {
                expired.append(it->token);
                it = m_waiting.erase(it);
            } else {
                ++it;
            }
        }
        if (m_waiting.isEmpty())
            m_sweep.stop();
        for (int token : std::as_const(expired))
            emit finished(token, PingOutcome::Timeout, 0.0);
    }

    int m_socket = -1;
    QSocketNotifier *m_notifier = nullptr;
    QElapsedTimer m_clock;
    QTimer m_sweep;
    quint16 m_nextSequence = 0;
    QHash<quint16, Request> m_waiting;
};

} // namespace

std::unique_ptr<Pinger> Pinger::create()
{
    return std::make_unique<LinuxPinger>();
}

} // namespace pingala
