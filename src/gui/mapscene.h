#pragma once

#include "networkmap.h"
#include "nodestate.h"
#include "statetracker.h"

#include <QGraphicsScene>
#include <QHash>
#include <QList>
#include <QSet>

namespace pingala {

class AreaItem;
class LinkItem;
class MarkItem;
class NodeItem;

// A mark as it is drawn: at which node, what it says, and its tool tip.
struct SceneMark
{
    int node = NO_NODE;
    QString text;
    QString tip;
};

// The drawing of a map.
class MapScene : public QGraphicsScene
{
    Q_OBJECT

public:
    explicit MapScene(QObject *parent = nullptr);

    // The marks at the nodes, from the next setMap() on.
    void setMarks(const QList<SceneMark> &marks) { m_marks = marks; }
    // The state of the node at the other end of the mark, by its place in
    // the list.
    void setMarkState(int mark, pingala::NodeState state);
    // The place in the list of the mark drawn at 'position'; -1 when none is.
    int markAt(const QPointF &position) const;
    QString markTip(int mark) const { return m_marks.value(mark).tip; }
    int markNode(int mark) const { return m_marks.value(mark).node; }

    // Replaces what is shown; every node starts in its initial state.
    void setMap(const NetworkMap &map);
    // Repaints the node and its link towards the root. Ignores a number that
    // is not on the map.
    void setNodeState(int id, pingala::NodeState state)
    {
        setNodeState(id, state, state, state);
    }
    // The same for a node shown otherwise than its own state says, as a pill
    // is, with its link in the state 'link'.
    void setNodeState(int id, pingala::NodeState state, pingala::NodeState shown,
                      pingala::NodeState link);

    void setNodeStats(int id, const NodeStats &stats);
    // What the tool tip of a shortcut says of its node, with the next
    // setNodeStats().
    void setNodeOrigin(int id, const QString &origin);
    QList<int> nodeIds() const { return m_nodes.keys(); }

    // The nodes that blink, in this map and the next ones, and whether they
    // are dim now.
    void setBlinking(const QSet<int> &ids);
    void setDim(bool dim);

    // The node drawn at 'position'; NO_NODE when there is none.
    int nodeAt(const QPointF &position) const;
    // What is known of the node, as its tool tip says it; empty when it is
    // not on the map.
    QString nodeText(int id) const;
    // Where the node is drawn with its texts; empty when it is not on the map.
    QRectF nodeBounds(int id) const;
    // Of its drawing alone.
    QRectF nodeBody(int id) const;

    // All addresses, in this map and the next ones, while this is on.
    void setAllAddressesShown(bool shown);
    bool areAddressesShown() const { return m_allAddressesShown; }

    // The nodes a click on which leads to another map; until the next map.
    void setDoors(const QSet<int> &ids) { m_doors = ids; }
    // The door drawn at 'position'; NO_NODE when there is none.
    int doorAt(const QPointF &position) const;

    // The links to the way back, in this map and the next ones: thin lines
    // while this is on, to be edited, otherwise arrows at the nodes.
    void setUplinkLinesShown(bool shown);

    // Whether the links that are up are thinner than the others, in this map
    // and the next ones.
    void setThinLinks(bool thin);

    // The part of the scene the map takes without the way back and the lines
    // to it, which the view keeps in its corner; empty when there is nothing
    // else.
    QRectF contentRect() const { return m_contentRect; }

    // What the way back takes around its position; null when there is none.
    QRectF uplinkRect() const;
    // Moves the way back with its links; the states stay.
    void placeUplink(const QPointF &position);

private:
    void showBlinking();
    // Draws the frames of the areas anew, open where the links cross them.
    void drawFrames();
    // Draws the link, in the place and the state of the one drawn before.
    void drawLink(const MapLink &link);
    void drawUplinkLinks();
    void drawMarks();
    bool isOfUplink(const MapLink &link) const;
    // The number of its end farther from the root.
    int farEnd(const MapLink &link) const;
    void measure();

    NetworkMap m_map;
    int m_uplink = NO_NODE;
    QHash<int, int> m_parents;
    QList<AreaItem *> m_frames;
    QHash<int, NodeItem *> m_nodes;
    // By the number of the link's end that is farther from the root.
    QHash<int, LinkItem *> m_links;
    QList<SceneMark> m_marks;
    // By the places in m_marks; null for a mark of no node here.
    QList<MarkItem *> m_markItems;
    bool m_allAddressesShown = false;
    bool m_uplinkLinesShown = false;
    bool m_thinLinks = true;
    QSet<int> m_doors;
    QSet<int> m_blinking;
    bool m_dim = false;
    QRectF m_contentRect;
};

} // namespace pingala
