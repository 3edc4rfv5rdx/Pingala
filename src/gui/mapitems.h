#pragma once

#include "networkmap.h"
#include "nodeicons.h"
#include "nodestate.h"
#include "statetracker.h"

#include <QFont>
#include <QGraphicsItem>
#include <QLineF>
#include <QPainterPath>

namespace pingala {

// Half of the side of the filled square of a node that is down: the drawing
// fits into it.
constexpr double SQUARE_HALF = ICON_RADIUS + 2.0;

// The room the drawing of the node takes around its centre, at the usual size:
// the square of a node that is down, or the pill of one leading to a branch.
QRectF nodeDrawingRect(const MapNode &node);

// Where things of a map are drawn; 'scale' is that of its drawings and texts.
// The points of the part of a link that is seen; empty when its nodes are too
// close. It stops just short of the body of a node, and at the edge of a pill.
QList<QPointF> visibleLink(const NetworkMap &map, const MapLink &link);
// The arrow up from a node, in the place of its link to the way back: that one
// is kept in a corner of the view, and lines to it would cover the map.
QList<QPointF> uplinkArrow(const NetworkMap &map, const MapNode &node);
// The straight pieces of the line through the points.
QList<QLineF> piecesOf(const QList<QPointF> &path);
// Null when there is no text.
QRectF linkLabelRect(const MapLink &link, const QList<QPointF> &visible, double scale);
QRectF areaTitleRect(const MapArea &area, double scale);
// Where 'line' crosses the edges of 'frame'.
QList<QPointF> frameCrossings(const QRectF &frame, const QLineF &line);
// The areas 'visible', the seen part of 'link', goes through with neither of
// its nodes inside.
QList<QRectF> passedAreas(const NetworkMap &map, const MapLink &link,
                          const QList<QPointF> &visible);
// Put the text as near as it can stand to where its left top corner is wanted.
void placeLinkLabel(MapLink &link, const QList<QPointF> &visible, double scale,
                    const QPointF &corner);
void placeAreaTitle(MapArea &area, double scale, const QPointF &corner);

// The drawing of a node with its name, its note and its time of answer below
// it, and its address over the lower part of the drawing when that is asked
// for; that of a node with parts goes under them. A node leading to a branch is a pill with its name and time inside,
// the address under its note. A part under its node is a low drawing alone.
class NodeItem : public QGraphicsItem
{
public:
    // 'parts': how many nodes stand under this one as the lower parts of its
    // body; the texts go under them.
    explicit NodeItem(const MapNode &node, int parts = 0);

    bool isPart() const { return m_isPart; }

    // Its own state, told in the tool tip.
    NodeState state() const { return m_state; }
    // What it is drawn as: its own state, or for a pill what it gathers from
    // the branch behind it.
    NodeState shownState() const { return m_shown; }
    void setState(NodeState state, NodeState shown);
    // Said in the tool tip of a shortcut, with the next setStats().
    void setOrigin(const QString &origin) { m_origin = origin; }
    // The numbers under the drawing and in the tool tip.
    void setStats(const NodeStats &stats);
    void setAddressShown(bool shown);
    // The square of a node that is down is darker, in turn with the bright one.
    void setDim(bool dim);

    QRectF boundingRect() const override { return m_bounds; }
    // The same without the room left for the width of the lines.
    QRectF drawnRect() const;
    // Where its drawing is on the map, without the texts and any room round it.
    QRectF bodyOnMap() const;
    // How far the place of the map is from its drawing and the texts under it;
    // 0 on them.
    double distanceTo(const QPointF &position) const;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;

private:
    // Puts the note under 'top'; returns where it ends.
    double placeNote(double top);

    QPainterPath m_icon;
    // Its insides; none for a pill.
    QList<QPolygonF> m_body;
    QString m_name;
    // Written on the board of an interface.
    QString m_boardText;
    QString m_host;
    QString m_note;
    QString m_origin;
    QString m_rtt;
    // Null for a node that is no pill.
    QRectF m_pill;
    // Of the pill and the texts inside it.
    double m_pillScale = 1.0;
    // Filled when the node is down; null for a pill.
    QRectF m_square;
    QRectF m_nameRect;
    // Null for a node with no note.
    QRectF m_noteRect;
    // Where the texts under the note begin.
    double m_textTop = 0;
    QRectF m_hostRect;
    // The most room the time of answer takes, under the note or inside a
    // pill; null for a node with no address.
    QRectF m_rttRect;
    QRectF m_bounds;
    NodeState m_state;
    NodeState m_shown;
    bool m_addressShown = false;
    bool m_addressUnderParts = false;
    bool m_maintenance;
    bool m_noAlarm;
    bool m_roundTheClock;
    // Drawn with an arrow in its upper right corner.
    bool m_shortcut;
    bool m_dim = false;
    bool m_isPart = false;
};

// The other end of a link that is no line: a tag beside its node, on a short
// stub from it, with the name of the node there.
class MarkItem : public QGraphicsItem
{
public:
    // Its position is where the stub leaves the node; the tag stands
    // 'offset' lower than that, 'scale' being that of the map's items.
    MarkItem(const QString &text, double offset, double scale);

    // The room between the middles of two tags of one node, at the usual size.
    static constexpr double STEP = 30.0;

    // Of the node at the other end.
    void setState(NodeState state);
    bool isAt(const QPointF &position) const
    {
        return mapRectToScene(m_tag).contains(position);
    }

    QRectF boundingRect() const override { return m_bounds; }
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;

private:
    QString m_text;
    QFont m_font;
    QRectF m_tag;
    QRectF m_bounds;
    NodeState m_state = NodeState::Unknown;
};

// A link between two nodes; it stops short of their drawings.
class LinkItem : public QGraphicsItem
{
public:
    // An arrow has its head at the end of the line, and no label.
    enum class Look { Line, Thin, Arrow };

    // 'visible' as visibleLink() gives it; inside the areas of 'passed' it is
    // dashed, as it only goes by.
    LinkItem(const QList<QPointF> &visible, const MapLink &link, double scale,
             const QList<QRectF> &passed = {}, Look look = Look::Line);

    NodeState state() const { return m_state; }
    // The state of the link's end that is farther from the root.
    void setState(NodeState state);
    // The node of the link has No alarm: the line is coloured as that node.
    void setNoAlarm(bool noAlarm) { m_noAlarm = noAlarm; }
    void setThinWhenUp(bool thin);

    QRectF boundingRect() const override { return m_bounds; }
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;

private:
    Look m_look;
    bool m_noAlarm = false;
    bool m_thinWhenUp = true;
    QList<QPointF> m_path; // empty when the nodes are too close to show it
    // Of an arrow; null otherwise.
    QPainterPath m_head;
    QString m_label;
    QFont m_labelFont;
    QRectF m_labelRect;
    QRectF m_bounds;
    // Empty when it passes no area.
    QPainterPath m_passed;
    NodeState m_state = NodeState::Unknown;
};

// The frame of an area, open where the links in 'lines' cross it; its title is
// an item of its own, drawn over the links.
class AreaItem : public QGraphicsItem
{
public:
    AreaItem(const MapArea &area, const QList<QLineF> &lines, double scale);

    QRectF boundingRect() const override { return m_bounds; }
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;

private:
    QRectF m_frame;
    QRectF m_bounds;
    // What is drawn: the bounds without a circle round each crossing.
    QPainterPath m_clip;
};

// The title of an area, on a patch of the background: a link under it is cut.
class AreaTitleItem : public QGraphicsItem
{
public:
    AreaTitleItem(const MapArea &area, double scale);

    QRectF boundingRect() const override { return m_rect; }
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;

private:
    QString m_title;
    QFont m_font;
    QRectF m_rect;
};

} // namespace pingala
