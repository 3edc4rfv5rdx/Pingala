#include "pinger.h"

#include "jsonio.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QWinEventNotifier>

// The order matters: winsock2.h before windows.h.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <windows.h>

#include <utility>

namespace pingala {

namespace {

const int PAYLOAD_SIZE = 32;
// What IcmpSendEcho2 asks for beside the reply itself: room for an ICMP error
// and for an IO_STATUS_BLOCK.
const int REPLY_EXTRA_SIZE = 8 + 16;
// Given to the last requests above their timeout when the program closes.
const DWORD CLOSE_WAIT_MS = 5000;
const double NS_PER_MS = 1000000.0;

// The system's own ping, which needs no administrator.
class WindowsPinger : public Pinger
{
public:
    ~WindowsPinger() override
    {
        // The system writes into the buffers until the requests end.
        for (Request *request : std::as_const(m_waiting)) {
            request->notifier->setEnabled(false);
            WaitForSingleObject(request->event, CLOSE_WAIT_MS);
            release(request);
        }
        if (m_icmp != INVALID_HANDLE_VALUE)
            IcmpCloseHandle(m_icmp);
    }

    bool open(QString &error) override
    {
        if (m_icmp != INVALID_HANDLE_VALUE)
            return true;
        m_icmp = IcmpCreateFile();
        if (m_icmp != INVALID_HANDLE_VALUE)
            return true;
        error = withPlace(Pinger::tr("ping does not work"), qt_error_string(int(GetLastError())));
        return false;
    }

    void ping(int token, quint32 address, int timeoutMs, int ttl) override
    {
        QByteArray payload(PAYLOAD_SIZE, '\0');
        Request *request = new Request;
        request->reply.resize(int(sizeof(ICMP_ECHO_REPLY)) + PAYLOAD_SIZE + REPLY_EXTRA_SIZE);
        request->reply.fill('\0');
        request->event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        request->notifier = new QWinEventNotifier(request->event);
        connect(request->notifier, &QWinEventNotifier::activated, this,
                [this, token] { complete(token); });
        m_waiting.insert(token, request);
        IP_OPTION_INFORMATION options = {};
        options.Ttl = UCHAR(ttl);
        request->clock.start();

        const DWORD count = IcmpSendEcho2(m_icmp, request->event, nullptr, nullptr,
                                          htonl(address), payload.data(), WORD(payload.size()),
                                          ttl == DEFAULT_TTL ? nullptr : &options,
                                          request->reply.data(),
                                          DWORD(request->reply.size()), DWORD(timeoutMs));
        const DWORD code = GetLastError();
        if (count != 0 || code == ERROR_IO_PENDING)
            return;
        // Not sent at all: the event will never come.
        m_waiting.remove(token);
        release(request);
        const bool noNetwork = code == ERROR_NETWORK_UNREACHABLE || code == ERROR_HOST_UNREACHABLE
                               || code == IP_DEST_NET_UNREACHABLE
                               || code == IP_DEST_HOST_UNREACHABLE;
        const PingOutcome outcome = noNetwork ? PingOutcome::NoNetwork : PingOutcome::Timeout;
        QMetaObject::invokeMethod(
            this, [this, token, outcome] { emit finished(token, outcome, 0.0, 0); },
            Qt::QueuedConnection);
    }

private:
    struct Request
    {
        HANDLE event = nullptr;
        QWinEventNotifier *notifier = nullptr;
        QByteArray reply;
        QElapsedTimer clock;
    };

    void complete(int token)
    {
        Request *request = m_waiting.take(token);
        if (!request)
            return;
        request->notifier->setEnabled(false);
        PingOutcome outcome = PingOutcome::Timeout;
        double rttMs = 0.0;
        const bool parsed =
            IcmpParseReplies(request->reply.data(), DWORD(request->reply.size())) > 0;
        const auto *reply = reinterpret_cast<const ICMP_ECHO_REPLY *>(request->reply.constData());
        const quint32 from = ntohl(reply->Address);
        if (parsed && reply->Status == IP_SUCCESS) {
            outcome = PingOutcome::Reply;
            rttMs = reply->RoundTripTime;
        } else if (reply->Status == IP_TTL_EXPIRED_TRANSIT) {
            outcome = PingOutcome::Expired;
            // The system gives no time for these.
            rttMs = request->clock.nsecsElapsed() / NS_PER_MS;
        }
        release(request);
        emit finished(token, outcome, rttMs, from);
    }

    static void release(Request *request)
    {
        // Later: this may run inside a signal of the notifier itself.
        request->notifier->deleteLater();
        CloseHandle(request->event);
        delete request;
    }

    HANDLE m_icmp = INVALID_HANDLE_VALUE;
    QHash<int, Request *> m_waiting;
};

} // namespace

std::unique_ptr<Pinger> Pinger::create()
{
    return std::make_unique<WindowsPinger>();
}

} // namespace pingala
