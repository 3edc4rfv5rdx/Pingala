#pragma once

#include "networkmap.h"
#include "nodestate.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>

namespace pingala {

constexpr int MS_PER_SECOND = 1000;
// What the numbers below may be, beside those a node can have of its own.
constexpr Range TIMEOUT_MS_RANGE{50, INTERVAL_MS_RANGE.most};
constexpr Range UP_AFTER_RANGE{1, 100};
// Of the times that are set in seconds.
constexpr Range SECONDS_RANGE{0, 3600};

// When a node counts as down, and when as working badly.
struct MonitorConfig
{
    // The pause between two requests to one node, and how long an answer is
    // waited for.
    int intervalMs = 10000;
    int timeoutMs = 1000;
    // Missed answers in a row that make a node silent, and answers in a row
    // that bring it back.
    int downAfter = 3;
    int upAfter = 2;
    // Over this share of lost requests, or over this average time of an
    // answer, a node works badly.
    int lossPercent = 10;
    int slowMs = 100;
    // How long everything must be well before it works well again.
    int recoverMs = 30000;
    // How long nodes may stay silent after the way to them is back: they are
    // still starting, after the switch before them.
    int graceMs = 30000;

    // What holds for a node with these limits of its own: those come first.
    MonitorConfig forNode(const NodeLimits &limits) const;
};

// The last requests of a node are judged together; this many of them.
constexpr int WINDOW_SIZE = 20;

struct NodeStats
{
    // Times of the answers in milliseconds; negative when there is none.
    double lastRtt = -1;
    double minRtt = -1;
    double averageRtt = -1;
    double maxRtt = -1;
    int lossPercent = 0;
    // How long the node has been in its state.
    qint64 stateAgeMs = 0;
};

// Turns the outcomes of the requests into the states of the nodes, so that
// one failure makes one node red: what is silent behind it is Unreachable.
//
// Times are milliseconds of any clock that never goes back, not negative.
// Outcomes of one node come in the order of their requests; one that comes
// after the outcome of a later request is ignored.
class StateTracker
{
public:
    explicit StateTracker(const MonitorConfig &config = MonitorConfig());

    // Holds from the next setMap() or updateMap() on.
    void setConfig(const MonitorConfig &config) { m_config = config; }
    void setMap(const NetworkMap &map, qint64 now);
    // The map was edited: a node that keeps its number and address keeps what
    // is known of it.
    void updateMap(const NetworkMap &map, qint64 now);
    // Forgets all outcomes: nothing is known of the time that has passed.
    void reset(qint64 now);
    // Whether requests are sent to the node, as none are while its name is not
    // found. Till the first outcome of one that is asked, what is behind it
    // waits.
    void setAsked(int id, bool asked);

    void addReply(int id, double rttMs, qint64 sentAt, qint64 now);
    void addMiss(int id, qint64 sentAt, qint64 now);
    // The request could not leave this computer. While others can, it is a
    // miss like any other: there is no route to this node.
    void addNoNetwork(int id, qint64 sentAt, qint64 now);

    // False while no request at all can leave this computer.
    bool isOnline() const { return m_online; }
    NodeState state(int id) const { return m_nodes.value(id).state; }
    NodeStats stats(int id, qint64 now) const;
    StateReason reason(int id) const;

    // The nodes whose state has changed since the last call.
    QList<int> takeChanged();

private:
    // What the outcomes of a node alone say.
    enum class Health { Unknown, Alive, Silent };

    // The way from the root to a node.
    enum class Path {
        Open,    // proved to work after the node went silent
        Blocked, // something on it is silent
        Pending, // not known yet
    };

    struct Node
    {
        int parent = NO_NODE;
        QString host;
        MonitorConfig config;
        // How long it may stay silent after the way to it is back.
        int graceMs = 0;
        bool hasAddress = false;
        // As told by setAsked().
        bool asked = false;
        // Of a node with no address: the nearest nodes with one behind it.
        QList<int> witnesses;

        Health health = Health::Unknown;
        // At least one request has had an outcome.
        bool heard = false;
        // When the first of the last requests in a row that could not leave
        // this computer was made; negative when the last one could.
        qint64 noNetworkSince = -1;
        int missesInRow = 0;
        int repliesInRow = 0;
        // When the last request with an outcome was sent.
        qint64 lastSent = -1;
        // When the last answered request was sent.
        qint64 lastAnswered = -1;
        // When the first of the missed requests in a row was sent.
        qint64 silentSince = -1;
        // Times of the last answers, negative for a miss; newest at the end.
        QList<double> window;
        bool degraded = false;
        qint64 wellSince = -1;

        NodeState state = NodeState::Unknown;
        qint64 stateSince = 0;
        // When the way to an Unreachable node was found open again.
        qint64 pathOpenSince = -1;
    };

    static void forget(Node &node);
    // The node to add an outcome to; null when it is to be ignored.
    Node *outcomeOf(int id, qint64 sentAt);
    void addLoss(int id, qint64 sentAt, qint64 now, bool noNetwork);
    void addToWindow(Node &node, double rttMs, qint64 now);
    static int lossesIn(const Node &node);
    static bool isLossy(const Node &node);
    // The average time of an answer when it is over the limit, or else 0.
    static double slowAverage(const Node &node);

    void evaluate(qint64 now);
    void setState(int id, Node &node, NodeState state, qint64 now);
    NodeState stateWithAddress(Node &node, qint64 now) const;
    NodeState stateWithoutAddress(Node &node, qint64 now) const;
    // The state of a silent node the way to which is open.
    NodeState fallenState(Node &node, NodeState fallen, qint64 now) const;

    // Those of the node's witnesses that requests are sent to.
    QList<int> heardWitnesses(const Node &node) const;
    Path pathTo(const Node &node, qint64 since) const;
    // Whether the first outcome of the node is still to come.
    static bool isAwaited(const Node &node) { return node.asked && !node.heard; }
    bool hasAwaitedWitness(const Node &node) const;
    // Whether the node has answered a request sent at 'since' or later, and
    // none was missed after that.
    bool isAliveSince(const Node &node, qint64 since) const;

    MonitorConfig m_config;
    QHash<int, Node> m_nodes;
    QSet<int> m_changed;
    bool m_online = true;
};

} // namespace pingala
