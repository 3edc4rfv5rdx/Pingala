#pragma once

#include "nodestate.h"

#include <QCoreApplication>
#include <QString>

namespace pingala {

// What is said of a node in words.
class StateText
{
    Q_DECLARE_TR_FUNCTIONS(pingala::StateText)

public:
    static QString name(NodeState state);
    static QString maintenance();
    static QString noAlarm();
    static QString roundTheClock();
    // "0.4 ms", "25 ms"
    static QString milliseconds(double ms);
    // "40 s", "5 min", "2 h 10 min", "3 d 4 h"
    static QString duration(qint64 ms);
    static QString losses(int percent);
    // A reason of the history, as reasonCode() writes it, in words.
    static QString reason(const QString &code);
    // The least, the average and the greatest time of an answer.
    static QString times(double least, double average, double greatest);
};

} // namespace pingala
