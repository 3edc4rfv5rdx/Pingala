#pragma once

#include "networkmap.h"

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

class QTcpServer;
class QTcpSocket;

namespace pingala {

inline constexpr Range WEB_PORT_RANGE = PORT_RANGE;

struct WebConfig
{
    bool on = false;
    int port = 8080;
    // Empty: nothing is asked.
    QString password;

    bool operator==(const WebConfig &other) const
    {
        return on == other.on && port == other.port && password == other.password;
    }
};

// What the page says beside the picture.
struct WebStatus
{
    QString title;
    // Rich text of the counts and the clock.
    QString counts;
    // What is wrong with the program, and the nodes down or poor.
    QStringList warnings;
    QStringList problems;
    // The text of the button that acknowledges; empty while there is nothing
    // to acknowledge.
    QString acknowledge;
};

// The map as a web page, to be seen from another computer: a picture that is
// loaded anew, what is wrong, and the button that acknowledges.
class WebServer : public QObject
{
    Q_OBJECT

public:
    WebServer(std::function<WebStatus()> status, std::function<QByteArray()> picture,
              QObject *parent = nullptr);

    void setConfig(const WebConfig &config);
    // Why the page is not served; empty when it is, or is not wanted.
    const QString &error() const { return m_error; }

signals:
    void acknowledgeWanted();
    void errorChanged();

private:
    void takeConnections();
    // Answers once the whole request has come.
    void readRequest(QTcpSocket *socket);
    QByteArray page() const;

    std::function<WebStatus()> m_status;
    std::function<QByteArray()> m_picture;
    QTcpServer *m_server;
    WebConfig m_config;
    QString m_error;
};

} // namespace pingala
