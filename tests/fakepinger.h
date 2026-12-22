#pragma once

#include "pinger.h"

#include <QList>

// Gives every request the same outcome.
class FakePinger : public pingala::Pinger
{
public:
    bool open(QString &error) override
    {
        if (!allowed)
            error = QStringLiteral("no");
        return allowed;
    }

    void ping(int token, quint32 address, int timeoutMs) override
    {
        Q_UNUSED(timeoutMs);
        asked.append(address);
        QMetaObject::invokeMethod(
            this, [this, token] { emit finished(token, outcome, rttMs); }, Qt::QueuedConnection);
    }

    bool allowed = true;
    pingala::PingOutcome outcome = pingala::PingOutcome::Reply;
    double rttMs = 1.0;
    QList<quint32> asked;
};
