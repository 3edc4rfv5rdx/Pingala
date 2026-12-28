#include "webserver.h"

#include "theme.h"

#include <QDateTime>
#include <QHash>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

namespace pingala {

namespace {

// A browser sends less; what is longer is not listened to.
const int MAX_REQUEST_BYTES = 16 * 1024;
// A connection that has not asked by then is dropped.
const int REQUEST_TIMEOUT_MS = 10000;
const int REFRESH_SECONDS = 5;

void answer(QTcpSocket *socket, const QByteArray &status, const QByteArray &type,
            const QByteArray &body, const QByteArray &headers = QByteArray())
{
    socket->write("HTTP/1.1 " + status + "\r\nContent-Type: " + type
                  + "\r\nContent-Length: " + QByteArray::number(body.size())
                  + "\r\nCache-Control: no-store\r\nConnection: close\r\n" + headers + "\r\n"
                  + body);
    socket->disconnectFromHost();
}

} // namespace

WebServer::WebServer(std::function<WebStatus()> status, std::function<QByteArray()> picture,
                     QObject *parent)
    : QObject(parent)
    , m_status(std::move(status))
    , m_picture(std::move(picture))
    , m_server(new QTcpServer(this))
{
    connect(m_server, &QTcpServer::newConnection, this, &WebServer::takeConnections);
}

void WebServer::setConfig(const WebConfig &config)
{
    if (config == m_config && m_server->isListening() == config.on)
        return;
    m_config = config;
    m_server->close();
    QString error;
    if (config.on && !m_server->listen(QHostAddress::Any, quint16(config.port)))
        error = tr("The web page is not served") + QStringLiteral(": ") + m_server->errorString();
    if (error != m_error) {
        m_error = error;
        emit errorChanged();
    }
}

void WebServer::takeConnections()
{
    while (QTcpSocket *socket = m_server->nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { readRequest(socket); });
        QTimer::singleShot(REQUEST_TIMEOUT_MS, socket, [socket] { socket->abort(); });
    }
}

void WebServer::readRequest(QTcpSocket *socket)
{
    // Looked at without being taken, until all of it is here.
    const QByteArray request = socket->peek(MAX_REQUEST_BYTES);
    const qsizetype end = request.indexOf("\r\n\r\n");
    if (end < 0) {
        if (request.size() >= MAX_REQUEST_BYTES)
            socket->abort();
        return;
    }
    const QList<QByteArray> lines = request.left(end).split('\n');
    QHash<QByteArray, QByteArray> headers;
    for (const QByteArray &line : lines) {
        const qsizetype colon = line.indexOf(':');
        if (colon > 0)
            headers.insert(line.left(colon).toLower(), line.mid(colon + 1).trimmed());
    }
    const qint64 length = end + 4 + headers.value("content-length").toLongLong();
    if (length > MAX_REQUEST_BYTES || length < end + 4) {
        socket->abort();
        return;
    }
    if (request.size() < length)
        return;
    socket->readAll();
    disconnect(socket, &QTcpSocket::readyRead, this, nullptr);

    const QList<QByteArray> first = lines.first().trimmed().split(' ');
    const QByteArray method = first.value(0);
    const QByteArray path = first.value(1).split('?').first();
    const QByteArray plain = "text/plain; charset=utf-8";
    if (!m_config.password.isEmpty()) {
        // Any user name will do.
        const QByteArray given = headers.value("authorization");
        const QByteArray pair =
            given.startsWith("Basic ") ? QByteArray::fromBase64(given.mid(6)) : QByteArray();
        const qsizetype colon = pair.indexOf(':');
        if (colon < 0 || pair.mid(colon + 1) != m_config.password.toUtf8()) {
            answer(socket, "401 Unauthorized", plain, QByteArray(),
                   "WWW-Authenticate: Basic realm=\"Pingala\", charset=\"UTF-8\"\r\n");
            return;
        }
    }
    if (method == "GET" && path == "/") {
        answer(socket, "200 OK", "text/html; charset=utf-8", page());
    } else if (method == "GET" && path == "/map.png") {
        answer(socket, "200 OK", "image/png", m_picture());
    } else if (method == "POST" && path == "/acknowledge") {
        // A page of another site must not press the button.
        const QByteArray origin = headers.value("origin");
        if (!origin.isEmpty() && !origin.endsWith("//" + headers.value("host"))) {
            answer(socket, "403 Forbidden", plain, QByteArray());
            return;
        }
        emit acknowledgeWanted();
        answer(socket, "303 See Other", plain, QByteArray(), "Location: /\r\n");
    } else {
        answer(socket, "404 Not Found", plain, QByteArray());
    }
}

QByteArray WebServer::page() const
{
    const WebStatus status = m_status();
    QString html =
        QStringLiteral("<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
                       "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
                       "<meta http-equiv=\"refresh\" content=\"%1\"><title>%2</title><style>"
                       // The picture takes what the texts leave of the window.
                       "body{margin:0;padding:12px;box-sizing:border-box;height:100vh;"
                       "display:flex;flex-direction:column;background:%3;color:%4;"
                       "font:22px sans-serif}img{flex:1;min-height:50vh;width:100%;"
                       "object-fit:contain;margin-top:12px}"
                       "button{font:bold 28px sans-serif;padding:12px 32px;border:0;"
                       "border-radius:8px;background:%4;color:%3}</style></head><body>")
            .arg(QString::number(REFRESH_SECONDS), status.title.toHtmlEscaped(),
                 color::BACKGROUND.name(), color::TEXT.name());
    html += QStringLiteral("<div><b>%1</b>&nbsp;&nbsp; %2</div>")
                .arg(status.title.toHtmlEscaped(), status.counts);
    for (const QString &warning : status.warnings)
        html += QStringLiteral("<div><b>%1</b></div>").arg(warning.toHtmlEscaped());
    if (!status.acknowledge.isEmpty())
        html += QStringLiteral("<form method=\"post\" action=\"/acknowledge\">"
                               "<p><button>%1</button></p></form>")
                    .arg(status.acknowledge.toHtmlEscaped());
    for (const QString &problem : status.problems)
        html += QStringLiteral("<div>%1</div>").arg(problem.toHtmlEscaped());
    // Another address each time, for the picture not to be an old one.
    html += QStringLiteral("<img alt=\"\" src=\"map.png?%1\"></body></html>")
                .arg(QDateTime::currentMSecsSinceEpoch());
    return html.toUtf8();
}

} // namespace pingala
