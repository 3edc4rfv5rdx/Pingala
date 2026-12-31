#include "mapeditor.h"

#include "mapitems.h"
#include "theme.h"

#include <QApplication>
#include <QLineF>
#include <QPainter>
#include <QPen>
#include <QUndoCommand>

#include <algorithm>
#include <cmath>
#include <limits>

namespace pingala {

namespace {

// How near to a line a press counts as on it, in screen pixels.
const double LINE_REACH_PIXELS = 16.0;
const double HANDLE_PIXELS = 24.0;
// A grid denser than this on screen is thinned out.
const double MIN_GRID_PIXELS = 16.0;
const int GRID_THINNING = 5;
const double GRID_LINE_PIXELS = 1.0;
// The frame of a door to drop on stands this far from its drawing.
const double DROP_MARGIN = 6.0;
const double DROP_CORNER = 12.0;
// The text under a node is pressed on like the node itself.
const double NODE_TEXT_HEIGHT = 60.0;
// A new area is made this large, to be resized then.
const QSizeF NEW_AREA_SIZE(12 * MapEditor::GRID_STEP, 8 * MapEditor::GRID_STEP);
// A shortcut is put this far from its node.
const QPointF SHORTCUT_SHIFT(6 * MapEditor::GRID_STEP, 0);
// Copies are put this far from the originals.
const QPointF COPY_SHIFT(2 * MapEditor::GRID_STEP, 2 * MapEditor::GRID_STEP);

// One step of the size of drawings and texts, in percent.
const int ITEM_PERCENT_STEP = 25;
// The same for a pill that is dragged: pills are easily made equal.
const int PILL_PERCENT_STEP = 5;
// A bend this near to the straight way is none.
const double STRAIGHT_REACH = MapEditor::GRID_STEP / 2.0;

// What a press on the node falls into; 'scale' is that of the map's items.
QRectF nodeRect(const MapNode &node, double scale)
{
    const QRectF drawing = nodeDrawingRect(node);
    const QRectF scaled(drawing.topLeft() * scale,
                        QSizeF(drawing.width(), drawing.height() + NODE_TEXT_HEIGHT) * scale);
    return scaled.translated(node.position);
}

// The drawing of the node where it stands on the map.
QRectF drawingOnMap(const NetworkMap &map, const MapNode &node)
{
    const QRectF drawing = nodeDrawingRect(node);
    const double scale = map.itemScale();
    return QRectF(drawing.topLeft() * scale, drawing.size() * scale).translated(node.position);
}

double onGrid(double value)
{
    const double snapped = std::round(value / MapEditor::GRID_STEP) * MapEditor::GRID_STEP;
    return std::clamp<double>(snapped, -MAX_COORDINATE, MAX_COORDINATE);
}

QPointF onGrid(const QPointF &point)
{
    return QPointF(onGrid(point.x()), onGrid(point.y()));
}

double distanceToLine(const QPointF &point, const QLineF &line)
{
    const QPointF along = line.p2() - line.p1();
    const double square = QPointF::dotProduct(along, along);
    const double share =
        square > 0 ? QPointF::dotProduct(point - line.p1(), along) / square : 0.0;
    return QLineF(point, line.pointAt(std::clamp(share, 0.0, 1.0))).length();
}

// The number of the piece of the path that is nearest to the point.
int nearestPiece(const QPointF &point, const QList<QPointF> &path)
{
    const QList<QLineF> pieces = piecesOf(path);
    int nearest = 0;
    for (int i = 1; i < int(pieces.size()); ++i) {
        if (distanceToLine(point, pieces.at(i)) < distanceToLine(point, pieces.at(nearest)))
            nearest = i;
    }
    return nearest;
}

double distanceToPath(const QPointF &point, const QList<QPointF> &path)
{
    return path.size() < 2
               ? std::numeric_limits<double>::infinity()
               : distanceToLine(point, piecesOf(path).at(nearestPiece(point, path)));
}

} // namespace

// The whole map before and after: a map is small.
class MapEditor::Step : public QUndoCommand
{
public:
    Step(MapEditor *editor, const NetworkMap &after, const MapSelection &selectionAfter)
        : m_editor(editor)
        , m_before(editor->m_map)
        , m_after(after)
        , m_selectionBefore(editor->m_selection)
        , m_selectionAfter(selectionAfter)
    {
    }

    void undo() override
    {
        m_editor->show(m_before, m_selectionBefore);
        // The stack drops an obsolete step.
        if (m_forget)
            setObsolete(true);
    }
    void redo() override { m_editor->show(m_after, m_selectionAfter); }
    void forget() { m_forget = true; }

private:
    MapEditor *m_editor;
    NetworkMap m_before;
    NetworkMap m_after;
    MapSelection m_selectionBefore;
    MapSelection m_selectionAfter;
    bool m_forget = false;
};

MapEditor::MapEditor(QObject *parent)
    : QObject(parent)
{
}

void MapEditor::open(const NetworkMap &map)
{
    m_undoStack.clear();
    cancelDrag();
    m_map = map;
    m_shown = map;
    clearSelection();
}

void MapEditor::placeUplink(const QPointF &position)
{
    for (NetworkMap *map : {&m_map, &m_shown}) {
        const int index = nodeIndex(*map, uplinkNode(*map));
        if (index >= 0)
            map->nodes[index].position = position;
    }
}

void MapEditor::setLocked(bool locked)
{
    cancelDrag();
    m_locked = locked;
    if (m_locked)
        clearSelection();
    emit marksChanged();
}

void MapEditor::commit(const NetworkMap &after, const MapSelection &selection)
{
    m_undoStack.push(new Step(this, after, selection)); // shows 'after'
}

void MapEditor::takeBack()
{
    const QUndoCommand *last = m_undoStack.command(m_undoStack.index() - 1);
    if (!last)
        return;
    // All commands of this stack are steps.
    static_cast<Step *>(const_cast<QUndoCommand *>(last))->forget();
    m_undoStack.undo();
}

void MapEditor::show(const NetworkMap &map, const MapSelection &selection)
{
    m_drag = Drag::None;
    m_map = map;
    m_shown = map;
    m_selection = selection;
    emit mapEdited();
    emit selectionChanged();
    emit marksChanged();
}

void MapEditor::select(const MapSelection &selection)
{
    if (selection == m_selection)
        return;
    m_selection = selection;
    emit selectionChanged();
    emit marksChanged();
}

bool MapEditor::cancelDrag()
{
    if (m_drag == Drag::None)
        return false;
    m_drag = Drag::None;
    m_shown = m_map;
    emit dragged();
    emit marksChanged();
    return true;
}

bool MapEditor::cancel()
{
    if (cancelDrag())
        return true;
    const bool wasSelected = !m_selection.isEmpty();
    select(MapSelection());
    return wasSelected;
}

void MapEditor::removeSelected()
{
    if (m_selection.isEmpty())
        return;
    NetworkMap after = m_map;
    removeParts(after, m_selection);
    commit(after, MapSelection());
}

void MapEditor::copySelected()
{
    NetworkMap after = m_map;
    const MapSelection copies = copyParts(after, m_selection, COPY_SHIFT);
    if (!copies.isEmpty())
        commit(after, copies);
}

void MapEditor::changeNode(const MapNode &node, bool isRoot)
{
    const int index = nodeIndex(m_map, node.id);
    if (index < 0)
        return;
    NetworkMap after = m_map;
    after.nodes[index] = node;
    // What its shortcuts here are called when it is not found.
    for (MapNode &other : after.nodes) {
        if (other.isShortcut() && other.shortcutOf == node.key) {
            other.name = node.name;
            other.kind = node.kind;
        }
    }
    placeParts(after);
    if (isRoot)
        after.root = node.id;
    // A map has one way back.
    if (node.kind != NodeKind::Uplink)
        m_lastKind = node.kind;
    if (!(after.nodes == m_map.nodes) || after.root != m_map.root)
        commit(after, m_selection);
}

void MapEditor::setFlag(const QSet<int> &nodes, bool MapNode::*flag, bool on)
{
    NetworkMap after = m_map;
    for (MapNode &node : after.nodes) {
        if (nodes.contains(node.id))
            node.*flag = on;
    }
    if (!(after.nodes == m_map.nodes))
        commit(after, m_selection);
}

void MapEditor::changeLinkLabel(int index, const QString &label)
{
    if (index < 0 || index >= m_map.links.size() || m_map.links.at(index).label == label)
        return;
    NetworkMap after = m_map;
    after.links[index].label = label;
    commit(after, m_selection);
}

void MapEditor::changeAreaTitle(int index, const QString &title)
{
    if (index < 0 || index >= m_map.areas.size() || m_map.areas.at(index).title == title)
        return;
    NetworkMap after = m_map;
    after.areas[index].title = title;
    commit(after, m_selection);
}

void MapEditor::straightenLink(int index)
{
    if (index < 0 || index >= m_map.links.size() || m_map.links.at(index).bends.isEmpty())
        return;
    NetworkMap after = m_map;
    after.links[index].bends.clear();
    commit(after, m_selection);
}

void MapEditor::enlargeItems(int steps)
{
    NetworkMap after = m_map;
    after.itemPercent = qBound(MIN_ITEM_PERCENT, m_map.itemPercent + steps * ITEM_PERCENT_STEP,
                               MAX_ITEM_PERCENT);
    placeParts(after); // farther off at a larger size
    if (after.itemPercent != m_map.itemPercent)
        commit(after, m_selection);
}

void MapEditor::setMain(bool main)
{
    if (main == m_map.isMain)
        return;
    NetworkMap after = m_map;
    after.isMain = main;
    commit(after, m_selection);
}

int MapEditor::nodeAt(const QPointF &position) const
{
    // The last one is drawn on top; a part goes first, under its whole.
    for (const bool parts : {true, false}) {
        for (int i = int(m_map.nodes.size()) - 1; i >= 0; --i) {
            const MapNode &node = m_map.nodes.at(i);
            // A part has no texts under it, but maybe another part.
            if ((node.partOf != NO_NODE) == parts
                && (parts ? drawingOnMap(m_map, node) : nodeRect(node, m_map.itemScale()))
                       .contains(position))
                return node.id;
        }
    }
    return NO_NODE;
}

MapSelection MapEditor::partAt(const QPointF &position) const
{
    MapSelection part;
    const int node = nodeAt(position);
    if (node != NO_NODE) {
        part.nodes.insert(node);
        return part;
    }
    part = labelAt(position);
    if (!part.isEmpty())
        return part;
    const double reach = LINE_REACH_PIXELS * m_unitsPerPixel;
    for (int i = int(m_map.links.size()) - 1; i >= 0; --i) {
        if (distanceToPath(position, linkPath(m_map, m_map.links.at(i))) <= reach) {
            part.links.insert(i);
            return part;
        }
    }
    // Only the frame of an area: its inside is for what stands in it.
    for (int i = int(m_map.areas.size()) - 1; i >= 0; --i) {
        if (isOnFrame(m_map.areas.at(i).rect, position)) {
            part.areas.insert(i);
            return part;
        }
    }
    return part;
}

MapSelection MapEditor::labelAt(const QPointF &position) const
{
    for (int i = int(m_map.links.size()) - 1; i >= 0; --i) {
        MapSelection part;
        part.links.insert(i);
        if (labelRect(part).contains(position))
            return part;
    }
    for (int i = int(m_map.areas.size()) - 1; i >= 0; --i) {
        MapSelection part;
        part.areas.insert(i);
        if (labelRect(part).contains(position))
            return part;
    }
    return MapSelection();
}

QRectF MapEditor::labelRect(const MapSelection &part) const
{
    const double scale = m_map.itemScale();
    if (!part.links.isEmpty()) {
        const MapLink &link = m_map.links.at(*part.links.constBegin());
        return linkLabelRect(link, visibleLink(m_map, link), scale);
    }
    return areaTitleRect(m_map.areas.at(*part.areas.constBegin()), scale);
}

void MapEditor::moveLabel(NetworkMap &map, const QPointF &corner) const
{
    const double scale = map.itemScale();
    if (!m_grabbed.links.isEmpty()) {
        MapLink &link = map.links[*m_grabbed.links.constBegin()];
        placeLinkLabel(link, visibleLink(map, link), scale, corner);
    } else {
        placeAreaTitle(map.areas[*m_grabbed.areas.constBegin()], scale, corner);
    }
}

int MapEditor::resizableArea() const
{
    return m_selection.count() == 1 && !m_selection.areas.isEmpty()
               ? *m_selection.areas.constBegin()
               : -1;
}

int MapEditor::resizablePill() const
{
    if (m_selection.count() != 1 || m_selection.nodes.isEmpty())
        return -1;
    const int index = nodeIndex(m_map, *m_selection.nodes.constBegin());
    return index >= 0 && m_map.nodes.at(index).branch != NO_BRANCH ? index : -1;
}

QList<QPointF> MapEditor::handles(const NetworkMap &map) const
{
    QList<QPointF> points;
    const int area = resizableArea();
    if (area >= 0) {
        // The corners and the middles of the sides.
        const QRectF rect = map.areas.at(area).rect;
        for (double x : {rect.left(), rect.center().x(), rect.right()}) {
            for (double y : {rect.top(), rect.center().y(), rect.bottom()}) {
                if (QPointF(x, y) != rect.center())
                    points.append(QPointF(x, y));
            }
        }
    } else if (const int pill = resizablePill(); pill >= 0) {
        const QRectF rect = drawingOnMap(map, map.nodes.at(pill));
        points = {rect.topLeft(), rect.topRight(), rect.bottomLeft(), rect.bottomRight()};
    } else if (m_selection.count() == 1 && !m_selection.links.isEmpty()) {
        // The ends, then the bends.
        const MapLink &link = map.links.at(*m_selection.links.constBegin());
        const QList<QPointF> visible = visibleLink(map, link);
        if (!visible.isEmpty())
            points = QList<QPointF>{visible.first(), visible.last()} + link.bends;
    }
    return points;
}

bool MapEditor::pressOnHandle(const QPointF &position)
{
    const auto distanceTo = [&position](const QPointF &point) {
        return QLineF(position, point).length();
    };
    const QList<QPointF> points = handles(m_map);
    double nearest = LINE_REACH_PIXELS * m_unitsPerPixel;
    int found = -1;
    for (int i = 0; i < int(points.size()); ++i) {
        if (distanceTo(points.at(i)) <= nearest) {
            nearest = distanceTo(points.at(i));
            found = i;
        }
    }
    if (found < 0)
        return false;
    const QPointF handle = points.at(found);
    // Zoomed out, a handle covers more than the frame or the line.
    const int node = nodeAt(position);
    const MapSelection label = labelAt(position);
    if (node != NO_NODE
        && distanceTo(m_map.nodes.at(nodeIndex(m_map, node)).position) < nearest)
        return false;
    if (node == NO_NODE && !label.isEmpty() && distanceTo(labelRect(label).center()) < nearest)
        return false;
    m_grabbed = m_selection;
    if (!m_grabbed.links.isEmpty() && found > 1) {
        m_bend = found - 2;
        m_isNewBend = false;
        m_anchor = handle;
        m_drag = Drag::Bend;
        return true;
    }
    if (!m_grabbed.links.isEmpty()) {
        m_movedLink = *m_grabbed.links.constBegin();
        const MapLink &link = m_map.links.at(m_movedLink);
        const bool atFrom = found == 0;
        m_linkFrom = atFrom ? link.to : link.from;
        m_drag = Drag::Link;
        return true;
    }
    m_drag = Drag::Resize;
    if (const int pill = resizablePill(); pill >= 0) {
        m_pillCorner = handle - m_map.nodes.at(pill).position;
        return true;
    }
    const QRectF rect = m_map.areas.at(resizableArea()).rect;
    m_sides = Qt::Edges();
    m_sides.setFlag(Qt::LeftEdge, handle.x() == rect.left());
    m_sides.setFlag(Qt::RightEdge, handle.x() == rect.right());
    m_sides.setFlag(Qt::TopEdge, handle.y() == rect.top());
    m_sides.setFlag(Qt::BottomEdge, handle.y() == rect.bottom());
    return true;
}

bool MapEditor::isOnFrame(const QRectF &area, const QPointF &position) const
{
    const double reach = LINE_REACH_PIXELS * m_unitsPerPixel;
    return area.adjusted(-reach, -reach, reach, reach).contains(position)
           && (std::abs(position.x() - area.left()) <= reach
               || std::abs(position.x() - area.right()) <= reach
               || std::abs(position.y() - area.top()) <= reach
               || std::abs(position.y() - area.bottom()) <= reach);
}

bool MapEditor::mayLinkTo(int node) const
{
    NetworkMap map = m_map;
    if (m_movedLink >= 0)
        map.links.removeAt(m_movedLink);
    return canLink(map, m_linkFrom, node);
}

void MapEditor::resizeArea(QRectF &area, const QPointF &shift) const
{
    // Neither turned inside out nor larger than a file may hold.
    const auto before = [](double side, double opposite) {
        return std::clamp<double>(onGrid(side), opposite - MAX_COORDINATE, opposite - GRID_STEP);
    };
    const auto after = [](double side, double opposite) {
        return std::clamp<double>(onGrid(side), opposite + GRID_STEP, opposite + MAX_COORDINATE);
    };
    if (m_sides & Qt::LeftEdge)
        area.setLeft(before(area.left() + shift.x(), area.right()));
    if (m_sides & Qt::RightEdge)
        area.setRight(after(area.right() + shift.x(), area.left()));
    if (m_sides & Qt::TopEdge)
        area.setTop(before(area.top() + shift.y(), area.bottom()));
    if (m_sides & Qt::BottomEdge)
        area.setBottom(after(area.bottom() + shift.y(), area.top()));
}

void MapEditor::resizePill(MapNode &pill, const QPointF &shift) const
{
    // As far along the way from the middle to the corner as the pointer is.
    const double share = QPointF::dotProduct(m_pillCorner + shift, m_pillCorner)
                         / QPointF::dotProduct(m_pillCorner, m_pillCorner);
    const double steps = std::clamp<double>(pill.pillPercent * share, MIN_ITEM_PERCENT,
                                            MAX_ITEM_PERCENT)
                         / PILL_PERCENT_STEP;
    pill.pillPercent = qRound(steps) * PILL_PERCENT_STEP;
}

bool MapEditor::startNewBend(const QPointF &position)
{
    if (m_grabbed.links.isEmpty() || !(m_selection == m_grabbed))
        return false;
    const MapLink &link = m_map.links.at(*m_grabbed.links.constBegin());
    const int uplink = uplinkNode(m_map);
    if (uplink != NO_NODE && (link.from == uplink || link.to == uplink))
        return false;
    m_bend = nearestPiece(position, linkPath(m_map, link));
    m_isNewBend = true;
    m_anchor = position;
    m_drag = Drag::Bend;
    return true;
}

void MapEditor::moveBend(NetworkMap &map, const QPointF &position) const
{
    MapLink &link = map.links[*m_grabbed.links.constBegin()];
    if (m_isNewBend)
        link.bends.insert(m_bend, position);
    else
        link.bends[m_bend] = position;
    // The bend is one farther here: the path begins with the node.
    const QList<QPointF> path = linkPath(map, link);
    if (distanceToLine(position, QLineF(path.at(m_bend), path.at(m_bend + 2))) < STRAIGHT_REACH)
        link.bends.removeAt(m_bend);
}

MapSelection MapEditor::partsInBand() const
{
    const QRectF band = QRectF(m_pressed, m_pointer).normalized();
    MapSelection parts;
    for (const MapNode &node : m_map.nodes) {
        if (band.contains(node.position))
            parts.nodes.insert(node.id);
    }
    for (int i = 0; i < int(m_map.areas.size()); ++i) {
        if (band.contains(m_map.areas.at(i).rect))
            parts.areas.insert(i);
    }
    return parts;
}

void MapEditor::press(const QPointF &position, double unitsPerPixel,
                      Qt::KeyboardModifiers modifiers)
{
    // The press that closes a menu comes here before the menu is done with.
    endMenu(false);
    if (isDrawingNewLink()) {
        m_pointer = position; // the new link ends here when the button goes up
        return;
    }
    cancelDrag();
    m_unitsPerPixel = unitsPerPixel;
    m_pressed = position;
    m_pointer = position;
    m_moved = false;
    m_propertiesOnRelease = false;
    pressToSelect(position, modifiers);
    emit marksChanged();
}

void MapEditor::pressToSelect(const QPointF &position, Qt::KeyboardModifiers modifiers)
{
    const bool adding = modifiers & (Qt::ControlModifier | Qt::ShiftModifier);
    // Handles are drawn over all else, and are taken before it.
    if (!adding && pressOnHandle(position))
        return;
    m_grabbed = partAt(position);

    const bool onLabel =
        m_grabbed.nodes.isEmpty() && !m_grabbed.isEmpty() && labelAt(position) == m_grabbed;
    // The selected area is moved by its empty inside too.
    const int area = resizableArea();
    if (!adding && !onLabel && area >= 0 && m_grabbed.nodes.isEmpty()
        && m_grabbed.links.isEmpty()) {
        const QRectF rect = m_map.areas.at(area).rect;
        // Its frame comes before that of another one at the same place.
        if (isOnFrame(rect, position))
            m_grabbed = m_selection;
        if (m_grabbed.isEmpty() && rect.contains(position)) {
            m_anchor = rect.topLeft();
            m_narrow = true;
            m_drag = Drag::Move;
            return;
        }
    }

    if (m_grabbed.isEmpty()) {
        if (!adding)
            select(MapSelection());
        m_drag = Drag::Band;
        return;
    }
    const bool wasSelected = m_selection.contains(m_grabbed);
    m_narrow = wasSelected && !adding;
    if (adding) {
        MapSelection selection = m_selection;
        if (wasSelected)
            selection.remove(m_grabbed);
        else
            selection.add(m_grabbed);
        select(selection);
        if (wasSelected)
            return;
    } else if (!wasSelected) {
        select(m_grabbed);
    }

    if (!adding && onLabel) {
        m_anchor = labelRect(m_grabbed).topLeft();
        m_drag = Drag::Label;
        return;
    }

    if (!adding && startNewBend(position))
        return;

    m_anchor = QPointF();
    if (!m_grabbed.nodes.isEmpty())
        m_anchor = m_map.nodes.at(nodeIndex(m_map, *m_grabbed.nodes.constBegin())).position;
    else if (!m_grabbed.areas.isEmpty())
        m_anchor = m_map.areas.at(*m_grabbed.areas.constBegin()).rect.topLeft();
    // The way back stands off the grid; what is selected with it does not.
    if (m_grabbed.nodes.contains(uplinkNode(m_map)))
        m_anchor = onGrid(m_anchor);
    m_drag = Drag::Move;
}

void MapEditor::move(const QPointF &position)
{
    if (m_drag == Drag::None)
        return;
    m_pointer = position;
    if (!m_moved
        && (position - m_pressed).manhattanLength()
               < QApplication::startDragDistance() * m_unitsPerPixel)
        return;
    m_moved = true;
    if (m_drag == Drag::Move) {
        m_shown = m_map;
        // An area goes with what stands in it.
        moveParts(m_shown, withContents(m_map, m_selection),
                  onGrid(m_anchor + position - m_pressed) - m_anchor);
        emit dragged();
    } else if (m_drag == Drag::Resize) {
        m_shown = m_map;
        if (const int pill = resizablePill(); pill >= 0)
            resizePill(m_shown.nodes[pill], position - m_pressed);
        else
            resizeArea(m_shown.areas[resizableArea()].rect, position - m_pressed);
        emit dragged();
    } else if (m_drag == Drag::Label) {
        m_shown = m_map;
        moveLabel(m_shown, m_anchor + position - m_pressed);
        emit dragged();
    } else if (m_drag == Drag::Bend) {
        m_shown = m_map;
        moveBend(m_shown, onGrid(m_anchor + position - m_pressed));
        emit dragged();
    }
    emit marksChanged();
}

int MapEditor::dropDoor() const
{
    const MapSelection moved = movableParts(m_map, m_selection);
    if (moved.isEmpty())
        return NO_NODE;
    for (const MapNode &node : m_map.nodes) {
        // Not the one taken: the pointer is on it from the start.
        if (m_doors.contains(node.id) && !moved.nodes.contains(node.id)
            && !m_grabbed.nodes.contains(node.id)
            && drawingOnMap(m_map, node).contains(m_pointer))
            return node.id;
    }
    return NO_NODE;
}

void MapEditor::release()
{
    const Drag drag = m_drag;
    m_drag = Drag::None;
    if (drag == Drag::Move && m_moved) {
        const int door = dropDoor();
        if (door != NO_NODE) {
            m_propertiesOnRelease = false;
            m_shown = m_map; // back until the other map has it
            emit dragged();
            emit marksChanged();
            emit droppedOnDoor(door);
            return;
        }
    }
    switch (drag) {
    case Drag::None:
        break;
    case Drag::Move:
    case Drag::Resize:
    case Drag::Label:
    case Drag::Bend:
        if (m_moved) {
            m_propertiesOnRelease = false; // dragged, not double-clicked
            // Back where it was: not a step.
            if (m_shown.nodes == m_map.nodes && m_shown.links == m_map.links
                && m_shown.areas == m_map.areas)
                break;
            const NetworkMap after = m_shown;
            commit(after, m_selection);
        } else if (drag != Drag::Resize && m_narrow) {
            select(m_grabbed);
        }
        break;
    case Drag::Band:
        if (m_moved) {
            MapSelection selection = m_selection;
            selection.add(partsInBand());
            select(selection);
        }
        break;
    case Drag::Link: {
        const int to = nodeAt(m_pointer);
        if (m_movedLink >= 0) {
            NetworkMap after = m_map;
            MapLink &link = after.links[m_movedLink];
            (link.from == m_linkFrom ? link.to : link.from) = to;
            if (m_moved) {
                m_propertiesOnRelease = false; // dragged, not double-clicked
                if (mayLinkTo(to) && !(link == m_map.links.at(m_movedLink)))
                    commit(after, m_selection);
            }
        } else if (mayLinkTo(to)) {
            NetworkMap after = m_map;
            MapSelection selection;
            selection.links.insert(int(after.links.size()));
            after.links.append(MapLink{m_linkFrom, to, QString()});
            commit(after, selection);
        }
        break;
    }
    }
    emit marksChanged();
    if (m_propertiesOnRelease && m_selection.count() == 1)
        emit propertiesWanted();
    m_propertiesOnRelease = false;
}

void MapEditor::doubleClick(const QPointF &position, double unitsPerPixel,
                            Qt::KeyboardModifiers modifiers)
{
    press(position, unitsPerPixel, modifiers);
    m_propertiesOnRelease =
        m_drag != Drag::None && m_drag != Drag::Band && !isDrawingNewLink();
}

void MapEditor::selectForMenu(const QPointF &position, double unitsPerPixel)
{
    endMenu(false);
    cancelDrag();
    m_unitsPerPixel = unitsPerPixel;
    m_menuAt = position;
    m_inMenu = true;
    m_beforeMenu = m_selection;
    MapSelection part = partAt(position);
    // Here the inside of an area counts too, when nothing else is there.
    for (int i = int(m_map.areas.size()) - 1; i >= 0 && part.isEmpty(); --i) {
        if (m_map.areas.at(i).rect.contains(position))
            part.areas.insert(i);
    }
    // A press on one of several selected is about them all.
    if (part.isEmpty() || !m_selection.contains(part))
        select(part);
}

void MapEditor::endMenu(bool chosen)
{
    if (!m_inMenu)
        return;
    m_inMenu = false;
    if (!chosen)
        select(m_beforeMenu);
    emit marksChanged();
}

void MapEditor::addNodeAtMenu()
{
    NetworkMap after = m_map;
    MapNode node;
    node.kind = m_lastKind;
    node.position = onGrid(m_menuAt);
    node.name = tr("Node");
    const int uplink = uplinkNode(after);
    const bool isFirst = hasOnlyWayBack(after);
    const int id = addNode(after, node);
    if (isFirst)
        after.links.append(MapLink{uplink, id, QString()});
    MapSelection selection;
    selection.nodes.insert(id);
    commit(after, selection);
}

int MapEditor::addBranchAtMenu(int branch, const QString &name, bool makeMain)
{
    NetworkMap after = m_map;
    after.isMain = after.isMain || makeMain;
    MapNode node;
    node.kind = NodeKind::Router;
    node.position = onGrid(m_menuAt);
    node.name = name;
    node.branch = branch;
    const int id = addNode(after, node);
    MapSelection selection;
    selection.nodes.insert(id);
    commit(after, selection);
    return id;
}

void MapEditor::makeBranch(int node, int branch, const QString &name, bool makeMain)
{
    if (!canLeadToBranch(m_map, node))
        return;
    NetworkMap after = m_map;
    after.isMain = after.isMain || makeMain;
    MapNode &door = after.nodes[nodeIndex(after, node)];
    door.branch = branch;
    door.name = name;
    commit(after, m_selection);
}

void MapEditor::makeShortcut(int node)
{
    if (!canHaveShortcut(m_map, node))
        return;
    NetworkMap after = m_map;
    const QPointF place = m_map.nodes.at(nodeIndex(m_map, node)).position + SHORTCUT_SHIFT;
    MapSelection selection;
    selection.nodes.insert(addShortcut(after, node, onGrid(place)));
    commit(after, selection);
}

void MapEditor::setMark(int node, const QString &key)
{
    const int index = nodeIndex(m_map, node);
    if (index < 0 || m_map.nodes.at(index).markTo == key)
        return;
    NetworkMap after = m_map;
    after.nodes[index].markTo = key;
    after.nodes[index].markLabel.clear();
    commit(after, m_selection);
}

void MapEditor::addMark(int node, int target)
{
    const int index = nodeIndex(m_map, node);
    const int other = nodeIndex(m_map, target);
    if (index < 0 || other < 0 || index == other)
        return;
    NetworkMap after = m_map;
    after.nodes[index].markTo = ensureKey(after.nodes[other]);
    after.nodes[index].markLabel.clear();
    commit(after, m_selection);
}

void MapEditor::addAreaAtMenu()
{
    NetworkMap after = m_map;
    MapArea area;
    area.rect = QRectF(onGrid(m_menuAt), NEW_AREA_SIZE);
    MapSelection selection;
    selection.areas.insert(int(after.areas.size()));
    after.areas.append(area);
    commit(after, selection);
}

void MapEditor::startLink()
{
    if (m_selection.count() != 1 || m_selection.nodes.isEmpty())
        return;
    cancelDrag();
    m_linkFrom = *m_selection.nodes.constBegin();
    m_pressed = m_map.nodes.at(nodeIndex(m_map, m_linkFrom)).position;
    m_pointer = m_pressed;
    m_moved = false;
    m_movedLink = -1;
    m_drag = Drag::Link;
    emit marksChanged();
}

void MapEditor::paintGrid(QPainter *painter, const QRectF &visible, double unitsPerPixel) const
{
    double step = GRID_STEP;
    while (step < MIN_GRID_PIXELS * unitsPerPixel)
        step *= GRID_THINNING;
    painter->setPen(linePen(color::GRID, GRID_LINE_PIXELS));
    for (double x = std::ceil(visible.left() / step) * step; x <= visible.right(); x += step)
        painter->drawLine(QPointF(x, visible.top()), QPointF(x, visible.bottom()));
    for (double y = std::ceil(visible.top() / step) * step; y <= visible.bottom(); y += step)
        painter->drawLine(QPointF(visible.left(), y), QPointF(visible.right(), y));
}

void MapEditor::paintMarks(QPainter *painter, double unitsPerPixel) const
{
    const QPen markPen = linePen(color::SELECTION, LINE_PIXELS);
    painter->setPen(markPen);
    painter->setBrush(Qt::NoBrush);
    for (const MapNode &node : m_shown.nodes) {
        if (m_selection.nodes.contains(node.id))
            painter->drawRect(nodeRect(node, m_shown.itemScale()));
    }
    for (int index : m_selection.links) {
        const QList<QPointF> path = linkPath(m_shown, m_shown.links.at(index));
        painter->drawPolyline(path.constData(), int(path.size()));
    }
    for (int index : m_selection.areas)
        painter->drawRect(m_shown.areas.at(index).rect);
    const double size = HANDLE_PIXELS * unitsPerPixel;
    const QList<QPointF> points = m_inMenu ? QList<QPointF>() : handles(m_shown);
    for (const QPointF &point : points) {
        painter->fillRect(QRectF(point.x() - size / 2, point.y() - size / 2, size, size),
                          color::SELECTION);
    }

    if (m_drag == Drag::Move && m_moved) {
        const int door = dropDoor();
        if (door != NO_NODE) {
            painter->setPen(linePen(stateStyle(NodeState::Up).color, THICK_LINE_PIXELS));
            const QRectF rect = drawingOnMap(m_map, m_map.nodes.at(nodeIndex(m_map, door)));
            painter->drawRoundedRect(
                rect.adjusted(-DROP_MARGIN, -DROP_MARGIN, DROP_MARGIN, DROP_MARGIN), DROP_CORNER,
                DROP_CORNER);
        }
    }

    if (m_drag == Drag::Band) {
        painter->drawRect(QRectF(m_pressed, m_pointer).normalized());
    } else if (m_drag == Drag::Link) {
        // Green over a node it may go to, red over one where it would close a
        // ring.
        const int to = nodeAt(m_pointer);
        if (to != NO_NODE && to != m_linkFrom) {
            const NodeState sign =
                mayLinkTo(to) ? NodeState::Up : NodeState::Down;
            painter->setPen(linePen(stateStyle(sign).color, THICK_LINE_PIXELS));
        }
        painter->drawLine(m_map.nodes.at(nodeIndex(m_map, m_linkFrom)).position, m_pointer);
    }
}

} // namespace pingala
