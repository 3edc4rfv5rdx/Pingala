#pragma once

#include "mapedit.h"
#include "networkmap.h"

#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QUndoStack>

class QPainter;

namespace pingala {

// Edits a map: turns presses and drags over it, and the actions of a menu, into
// steps that can be undone. Positions are in map units.
class MapEditor : public QObject
{
    Q_OBJECT

public:
    // Nodes and areas stand on a grid of this step.
    static constexpr int GRID_STEP = 20;

    explicit MapEditor(QObject *parent = nullptr);

    // Starts afresh with this map, nothing to undo.
    void open(const NetworkMap &map);
    const NetworkMap &map() const { return m_map; }
    // The map with the drag going on now, if any.
    const NetworkMap &shownMap() const { return m_shown; }
    // The way back stands where the view keeps it, whatever is done to it:
    // that is no step.
    void placeUplink(const QPointF &position);
    const QUndoStack &undoStack() const { return m_undoStack; }

    // A locked map is not to be changed, but for the marks of its nodes:
    // the view gives the editor no presses, the window offers no changes, and
    // nothing is selected outside a menu.
    bool isLocked() const { return m_locked; }
    void setLocked(bool locked);

    const MapSelection &selection() const { return m_selection; }
    // The nodes leading to other maps: what is dragged can be dropped on them.
    void setDoors(const QSet<int> &ids) { m_doors = ids; }

    void press(const QPointF &position, double unitsPerPixel, Qt::KeyboardModifiers modifiers);
    void move(const QPointF &position);
    void release();
    void doubleClick(const QPointF &position, double unitsPerPixel,
                     Qt::KeyboardModifiers modifiers);

    // Adds a shortcut of the node beside it and selects it.
    void makeShortcut(int node);
    // Links the node to the one with the key by a pair of marks, or, for an
    // empty key, takes its mark away.
    void setMark(int node, const QString &key);
    // The same to a node of this map, which is given a key when it has none.
    void addMark(int node, int target);
    // Selects what a menu opened at the position is about; it has no handles
    // until the menu is done with.
    void selectForMenu(const QPointF &position, double unitsPerPixel);
    // With nothing chosen, what was selected before the menu is so again. A
    // press on the map ends the menu by itself.
    void endMenu(bool chosen);
    // Add a new one where the menu was opened. The first node of a branch is
    // linked to its way back: that is how the branch is known to be cut off.
    void addNodeAtMenu();
    // A node leading to the branch; the map becomes a main one with it when
    // 'makeMain' says so. Returns the number of the node.
    int addBranchAtMenu(int branch, const QString &name, bool makeMain);
    // The same of a node there is: it keeps its address and its links.
    void makeBranch(int node, int branch, const QString &name, bool makeMain);
    void addAreaAtMenu();
    // Draws a link from the selected node after the pointer; the next click
    // on a node puts it there.
    void startLink();

    // One step each; nothing happens when nothing would change.
    void setFlag(const QSet<int> &nodes, bool MapNode::*flag, bool on);
    void changeNode(const MapNode &node, bool isRoot);
    void changeLinkLabel(int index, const QString &label);
    void changeAreaTitle(int index, const QString &title);
    // Takes the bends of a link away.
    void straightenLink(int index);

    // Drawings and texts of the whole map; 'steps' up or, when negative, down.
    void enlargeItems(int steps);
    // The map is the root of its branches, or not; a step that can be undone.
    void setMain(bool main);
    // Undoes the last step for good, as one that has failed: not to be redone.
    void takeBack();

    void paintGrid(QPainter *painter, const QRectF &visible, double unitsPerPixel) const;
    // The selection and what is being dragged, over the map.
    void paintMarks(QPainter *painter, double unitsPerPixel) const;

public slots:
    void undo() { m_undoStack.undo(); }
    void redo() { m_undoStack.redo(); }
    void clearSelection() { select(MapSelection()); }
    void removeSelected();
    void copySelected();
    // Drops the drag; with none, the selection. False when there was neither.
    bool cancel();

signals:
    // A step was made, undone or redone: map() has changed.
    void mapEdited();
    // Only shownMap() has changed.
    void dragged();
    void selectionChanged();
    // The marks over the map have changed.
    void marksChanged();
    // The properties of the one part selected are to be typed in.
    void propertiesWanted();
    // The selection was dragged and let go on this door: it has not moved.
    void droppedOnDoor(int id);

private:
    class Step;
    enum class Drag { None, Move, Resize, Band, Link, Label, Bend };

    void pressToSelect(const QPointF &position, Qt::KeyboardModifiers modifiers);
    void commit(const NetworkMap &after, const MapSelection &selection);
    // The door under the pointer that what is dragged may go through; NO_NODE
    // when there is none.
    int dropDoor() const;
    void show(const NetworkMap &map, const MapSelection &selection);
    void select(const MapSelection &selection);
    bool cancelDrag();

    // What is drawn at the position: one part or none.
    MapSelection partAt(const QPointF &position) const;
    int nodeAt(const QPointF &position) const;
    // The link or the area whose text is at the position.
    MapSelection labelAt(const QPointF &position) const;
    // Where the text of this link or area is drawn.
    QRectF labelRect(const MapSelection &part) const;
    // Puts the text of the part pressed on with its corner there.
    void moveLabel(NetworkMap &map, const QPointF &corner) const;
    MapSelection partsInBand() const;
    // Where the one part selected can be taken to change its shape.
    QList<QPointF> handles(const NetworkMap &map) const;
    // Starts the drag of the handle at the position, if there is one and no
    // middle of a node or a text is nearer.
    bool pressOnHandle(const QPointF &position);
    // A new link follows the pointer with no button down.
    bool isDrawingNewLink() const { return m_drag == Drag::Link && m_movedLink < 0; }
    // The single area selected, or -1.
    int resizableArea() const;
    // The place in the list of the single pill selected, or -1.
    int resizablePill() const;
    bool isOnFrame(const QRectF &area, const QPointF &position) const;
    // A drag of the line of the only link selected bends it there. That of a
    // link to the way back does not: it is seen as an arrow.
    bool startNewBend(const QPointF &position);
    // Puts the bend dragged there; one nearly on the straight way between its
    // neighbours goes away.
    void moveBend(NetworkMap &map, const QPointF &position) const;
    // Whether the link being drawn may end at the node. One that is moved to
    // another node does not stand in its own way.
    bool mayLinkTo(int node) const;
    void resizeArea(QRectF &area, const QPointF &shift) const;
    // The corner taken goes by 'shift', the middle stays.
    void resizePill(MapNode &pill, const QPointF &shift) const;

    NetworkMap m_map;
    NetworkMap m_shown;
    MapSelection m_selection;
    QSet<int> m_doors;
    bool m_locked = false;
    QUndoStack m_undoStack;
    // The kind the next new node gets: that of the last one.
    NodeKind m_lastKind = NodeKind::Switch;

    Drag m_drag = Drag::None;
    // The pointer has gone far enough from the press to drag.
    bool m_moved = false;
    QPointF m_pressed;
    QPointF m_pointer;
    double m_unitsPerPixel = 1.0;
    // The part pressed on, and the point of it that is kept on the grid.
    MapSelection m_grabbed;
    QPointF m_anchor;
    // The sides of the area being resized that follow the pointer.
    Qt::Edges m_sides;
    // The corner of the pill being resized, from its middle.
    QPointF m_pillCorner;
    // A click without a drag leaves only the part pressed on selected, or
    // nothing when there is none.
    bool m_narrow = false;
    // The end of the link being drawn that stays.
    int m_linkFrom = NO_NODE;
    // The link whose other end is being moved; -1 for a new link.
    int m_movedLink = -1;
    // The place of the bend being dragged among those of the link, and
    // whether it is a new one there.
    int m_bend = 0;
    bool m_isNewBend = false;
    // The properties are asked for when the button goes up: a dialog opened
    // before would take the release away.
    bool m_propertiesOnRelease = false;
    QPointF m_menuAt;
    bool m_inMenu = false;
    MapSelection m_beforeMenu;
};

} // namespace pingala
