#pragma once

#include "pinger.h"

#include <QList>

// Gives every request the same outcome, but for those that end at a router.
class FakePinger : public pingala::Pinger
{
public:
    bool open(QString &error) override
    {
        if (!allowed)
            error = QStringLiteral("no");
        return allowed;
    }

    void ping(int token, quint32 address, int timeoutMs, int ttl) override
    {
        Q_UNUSED(timeoutMs);
        asked.append(address);
        if (ttl != pingala::DEFAULT_TTL && ttl <= routers.size()) {
            const quint32 router = routers.at(ttl - 1);
            QMetaObject::invokeMethod(
                this,
                [this, token, router] {
                    // 0 stands for a silent one.
                    emit finished(token,
                                  router != 0 ? pingala::PingOutcome::Expired
                                              : pingala::PingOutcome::Timeout,
                                  rttMs, router);
                },
                Qt::QueuedConnection);
            return;
        }
        QMetaObject::invokeMethod(
            this, [this, token, address] { emit finished(token, outcome, rttMs, address); },
            Qt::QueuedConnection);
    }

    bool allowed = true;
    pingala::PingOutcome outcome = pingala::PingOutcome::Reply;
    double rttMs = 1.0;
    QList<quint32> asked;
    // On the way to every address, the nearest first.
    QList<quint32> routers;
};
