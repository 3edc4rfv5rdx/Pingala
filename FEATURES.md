# Features

The full list of what Pingala does. How to use it is told by Help in the main menu (F1).

## Map

- A full map of routers, switches, other nodes, links and areas, made to stay on the screen.
- Node kinds: router, Wi-Fi router, switch, access point, server, computer, hypervisor, virtual machine, backup server, NAS, TV, internet, uplink, other.
- iLO and interface parts stacked under the node they belong to.
- Links with labels and bends, areas with titles.
- Zoom with the wheel, drag with the right or middle button, Fit, full screen.
- The picture glides a little once a minute, so that it does not burn into the screen.
- A click on a node tells what is known of it, a second click closes that.
- IP addresses under a switch in the settings, always on the map.
- Counts of nodes by state and a clock in the corner.
- Several maps in one folder, chosen in the main menu; Open reads a map from anywhere; Reload maps reads files changed by another program.

## States

- Up, poor, down, unreachable behind a node that is down, not checked.
- Down after a number of missed answers in a row, up again after a number of answers.
- Poor by loss or by answer time.
- Interval, misses, loss and time limits, common or of one node.
- Maintenance: the node is pinged, its failure is no alarm.
- No alarm: a node that may go away is light blue while it answers and yellow when down.
- Always: a node pinged out of work hours too.
- A lost network of this computer is told apart from failures of nodes.

## Alarms

- The background flashes red when a node goes down, green when it comes back, violet when the network is lost, yellow when a node turns orange or yellow.
- The failed node blinks and a frame stays until Acknowledge or the space key.
- The alarm repeats until acknowledged.
- Sounds of a fall, a rise and a warning (three short beeps), built in or WAV files of your own, each with its own switch, and a choice of the output and the volume.
- A script of yours is run with a message when a node goes down or works again, out of work hours or at any time.
- A message the script fails to send is sent again later.

## Editor

- A locked map cannot be changed; Unlock starts editing.
- New, edit, link, duplicate and delete; undo and redo.
- Selection of several items by a frame.
- Every change is saved at once; the map as it was opened is kept in `bak`.
- Move to map takes a node, a group or an area to another map of the set, as does dragging them onto a pill.
- Larger and smaller drawings and texts for each map.
- A wrong or already used address is refused.
- Shortcuts: a node drawn in a second place, marked with an arrow, on the same map or another, with its state.
- A click on the counts lists the nodes that are down or poor, to go to one.
- Find (F3) a node by name or address on all maps.
- Open in browser in the menu of a node opens its web page, with HTTPS and a port of its own if set.
- To original in the menu of a shortcut shows its node on its map.

## Branches

- A main map with a map of its own for each office or floor.
- Marks: a link between two maps, or a long one, shown as a tag with the other node's name at each end; Make a map and Move to map leave them in place of the links they break.
- Make a map turns an area into a branch: its contents move to the new map, a pill stays in its place.
- A branch is a pill in the colour of the worst node in it; a click opens it.
- New branch, or Make a branch from a node.
- All maps are pinged at once, and the one where something has just gone down is shown.

## Work hours

- Work days and hours, or work round the clock.
- A screensaver out of work hours, and by the moon button at any time.
- A summary at the start of work of what went down.
- In full screen and in work hours the screen does not blank.

## History

- Every change of state, and the start and stop of the program.
- The reason of each change: losses or answer time, missed answers, no route, or the node down on the way.
- The button [ H ] over the map opens the history.
- The window of the history keeps its place, size and columns.
- Downtime and number of failures of each node in a chosen period, and the events of one node.
- CSV files, one for each day, kept for 30 days.
- Lines sent to a syslog server over UDP, with a switch and a test button.

## Ping window

- Pings a node every second, with the routers on the way to it, like mtr.
- Loss and times of each step, and every answer with the number of the request.

## Program

- A web page with the map, what is down and Acknowledge, for another computer; with a password.
- English, Ukrainian and Russian.
- Help in the browser.
- Settings and files in `~/.Pingala`, or beside the program for a portable copy.
- One copy at a time, unless the settings allow more.
- `--fullscreen` for a start with the system, `--draw` to draw maps beside the watching copy.
- Daily check for a newer release, installed from About.
- Linux (also 64-bit ARM) and Windows; AppImage.
