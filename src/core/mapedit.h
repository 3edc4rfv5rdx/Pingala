#pragma once

#include "networkmap.h"

#include <QHash>
#include <QPointF>
#include <QSet>
#include <QString>

namespace pingala {

// Parts of a map: nodes by number, links and areas by their place in the
// lists.
struct MapSelection
{
    QSet<int> nodes;
    QSet<int> links;
    QSet<int> areas;

    int count() const { return int(nodes.size() + links.size() + areas.size()); }
    bool isEmpty() const { return count() == 0; }
    bool contains(const MapSelection &other) const;
    void add(const MapSelection &other);
    void remove(const MapSelection &other);
};

bool operator==(const MapSelection &a, const MapSelection &b);

// The place of the node in the list, or -1.
int nodeIndex(const NetworkMap &map, int id);

// The way back of a branch, the node that the pill leading to it stands for;
// NO_NODE when there is none.
int uplinkNode(const NetworkMap &map);

// Whether the map has its way back and no other node of its own.
bool hasOnlyWayBack(const NetworkMap &map);

// Whether a shortcut of the node can be made: it is no way back, no pill and
// no shortcut itself.
bool canHaveShortcut(const NetworkMap &map, int id);

// The key of the node, given to it when it has none.
QString ensureKey(MapNode &node);

// Adds a shortcut of the node at 'position', giving the node a key when it has
// none; returns the number of the shortcut.
int addShortcut(NetworkMap &map, int id, const QPointF &position);

// Whether other nodes are parts of this one.
bool hasParts(const NetworkMap &map, int id);

// Whether the node can lead to a branch of its own: it leads to none yet, is
// no way back and no board, and has no parts, which a pill has no place for.
bool canLeadToBranch(const NetworkMap &map, int id);

// Whether the node can be given this kind, or has it already: a map has one way
// back, which has no parts, and a pill, which does not show its kind, keeps it.
bool canBeOfKind(const NetworkMap &map, int id, NodeKind kind);

// Whether copyParts() would copy anything of the selection.
bool hasCopyable(const NetworkMap &map, const MapSelection &parts);

// Adds the node under a new number, which is returned. The first node of a
// map becomes its root.
int addNode(NetworkMap &map, MapNode node);

// Whether a link between the two would join two parts of the map: links never
// close a ring. Nor may it give a part a second way to the root, by a mark.
bool canLink(const NetworkMap &map, int from, int to);

// Removes the selected parts, the links of the removed nodes and the shortcuts
// of them on this map. When the root goes, the first node left takes its place; a part of a node removed
// is left as a node of its own.
void removeParts(NetworkMap &map, const MapSelection &parts);

// The selection with all that stands inside its areas: nodes by their middles,
// other areas when they are inside as a whole.
MapSelection withContents(const NetworkMap &map, const MapSelection &selection);

// The selection with the other half of each node that has one: the whole of
// a part, the part of a whole.
MapSelection withHalves(const NetworkMap &map, const MapSelection &selection);

// Moves the selected nodes and areas together, not beyond the limits of the
// coordinates; a node and its part go together, and so do the bends of a link
// with both its nodes.
void moveParts(NetworkMap &map, const MapSelection &parts, QPointF delta);

// Adds copies of the selected nodes, the links between them and the selected
// areas, shifted by 'delta'; returns the copies. A part copied without its
// node is a node of its own. The way back is not copied: a map has one. A copy
// leads to no branch,
// and of an IPv4 address it keeps all but the last number: "10.0.0."; of a
// name, nothing.
// A copy whose original is linked towards the root to a node not copied is
// linked to that node too, with the same label; that link is not among the
// copies returned.
MapSelection copyParts(NetworkMap &map, const MapSelection &parts, const QPointF &delta);

// What of the selection goes to another map: its nodes and areas, with all that
// stands inside the areas and the other halves of the nodes. The way back stays:
// every map has its own.
MapSelection movableParts(const NetworkMap &map, const MapSelection &selection);

struct Transfer
{
    // The new numbers of the nodes by their former ones.
    QHash<int, int> numbers;
    // The links that could not be kept.
    int cutLinks = 0;
};

// Takes movableParts() from one map to another, with the links between them.
// A link with one end among the parts becomes a pair of marks; one that
// comes to lie within the branch 'toBranch' or its pill, out of 'fromBranch',
// stays a link. The nodes get new numbers. Where they would cover what is there, they go below
// it, by whole steps of 'grid'. In a branch that had only its way back, the top
// one of them is linked to it, as the first node added there would be.
Transfer transferParts(NetworkMap &from, NetworkMap &to, const MapSelection &parts,
                       double grid, int fromBranch = NO_BRANCH, int toBranch = NO_BRANCH);

// Whether what stands in the area can be made a map of its own: there is a
// node there, and the root is not.
bool canSplitArea(const NetworkMap &map, int area);

struct AreaSplit
{
    // The number of the pill left in the place of the area.
    int pill = NO_NODE;
    // The links that could not be kept.
    int cutLinks = 0;
};

// Takes what stands in the area to 'to', the new map of the branch 'branch',
// which has its way back and nothing else. A pill named 'name' stays in the
// place of the area, linked to the first node outside that a node of the area
// hung on; in 'to' the nodes that hung on that one hang on the way back. The
// other links across the frame become pairs of marks.
AreaSplit splitArea(NetworkMap &from, NetworkMap &to, int area, int branch, const QString &name,
                    double grid);

} // namespace pingala
