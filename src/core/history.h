#pragma once

#include "nodestate.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace pingala {

// Where a node of the joined map is drawn, and its address. The history
// tells nodes apart by all three: a node given another address is another one,
// and nodes of one name with no address are one.
struct HistoryPlace
{
    QString map;
    QString node;
    QString host;
};

bool operator==(const HistoryPlace &a, const HistoryPlace &b);
bool operator<(const HistoryPlace &a, const HistoryPlace &b);
size_t qHash(const HistoryPlace &place, size_t seed = 0);

// One line of the history: a node has changed its state, or the program has
// started or stopped.
struct HistoryEvent
{
    enum class Kind {
        State,
        Started,
        Stopped,
    };

    QDateTime time;
    Kind kind = Kind::State;
    // Of a change of state only.
    QString map;
    QString node;
    QString host;
    NodeState from = NodeState::Unknown;
    NodeState to = NodeState::Unknown;
    // How long the state before has lasted; -1 when that is not known.
    qint64 lastedSeconds = -1;
    // Why the node is in 'to', as reasonCode() writes it; may be empty.
    QString reason;

    HistoryPlace place() const { return {map, node, host}; }
};

bool operator==(const HistoryEvent &a, const HistoryEvent &b);

// What a state is called in the files, the same in every language.
QString stateCode(NodeState state);
std::optional<NodeState> stateFromCode(const QString &code);

// A reason in the files, the same in every language: "loss=15;rtt=142",
// "misses=3", "no-route", "silent-behind" or "behind=Core". 'behind' is the
// name of the node of StateReason::behind.
QString reasonCode(const StateReason &reason, const QString &behind);

// Fields of a line of CSV, RFC 4180: those with a comma, a quote or a line
// break are quoted, with a quote doubled inside.
QString csvLine(const QStringList &fields);
// A line read back; false when a quote is not closed.
bool parseCsvLine(const QString &line, QStringList &fields);

// Tells what has changed since the states were seen last.
class HistoryRecorder
{
public:
    // The changes of state, with how long the state before has lasted. A
    // node seen for the first time gives none; one that is gone is forgotten.
    // One that was down when it went, or was given another place, becomes
    // unknown at the place it had, and goes down anew at the other one.
    QList<HistoryEvent> update(const QHash<int, NodeState> &states,
                               const QHash<int, HistoryPlace> &places, const QDateTime &now,
                               const QHash<int, StateReason> &reasons = {});
    // Nobody has watched since 'lastSeen', as while the computer slept: those
    // down become unknown then, and go down anew when found so again.
    QList<HistoryEvent> interrupt(const QDateTime &lastSeen);

private:
    struct Seen
    {
        NodeState state = NodeState::Unknown;
        QDateTime since;
        HistoryPlace place;
    };
    QHash<int, Seen> m_seen;
};

// How often a node went down in a period, and for how long in all.
struct NodeSummary
{
    HistoryPlace place;
    int falls = 0;
    qint64 downSeconds = 0;
};
// Of the nodes that went down or were down from 'begin' to 'end', the longest
// down first. The events are given in their order, with those before and after:
// they tell what was down when the period began, and whether the program was
// there when it ended. Down counts until the node works again or is no longer
// watched, or the program stops. Of a program that started with no stop
// before, nothing is known after its last event.
QList<NodeSummary> summarize(const QList<HistoryEvent> &events, const QDateTime &begin,
                             const QDateTime &end);

// The history is kept in a folder as a CSV file for each day,
// "2026-12-22.csv", for HISTORY_DAYS days before today. The files of whole
// months, "2026-12.csv", were written before; they are read until they are as
// old.
constexpr int HISTORY_DAYS = 30;
class HistoryFiles
{
    Q_DECLARE_TR_FUNCTIONS(pingala::HistoryFiles)

public:
    static QString pathFor(const QString &folder, const QDate &date);

    // Adds the event to the file of its day. A new file is made with its
    // header, and those too old by then are removed. False when it could not
    // be written, with the reason in 'error'.
    static bool append(const QString &folder, const HistoryEvent &event, QString &error);
    // The events from 'from' to 'to', those days included, in the order of
    // the files. What cannot be read goes to 'errors'.
    static QList<HistoryEvent> read(const QString &folder, const QDate &from, const QDate &to,
                                    QStringList &errors);
    // The first of the days kept.
    static QDate oldestKept(const QDate &today);
    // Removes the files with no day that is kept.
    static void prune(const QString &folder, const QDate &today);
};

} // namespace pingala
