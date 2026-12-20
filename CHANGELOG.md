# CHANGELOG
> Newest entries on top.
> N=new feature, E=error fix, F=fine-tune, R=refactor, I=infrastructure

## Unreleased
- N: One button left of the name of the map in place of the menu bar
- N: A window of settings: the language, the times and the thresholds of the ping; they hold at once
- N: A Lock button in the corner of the map while it is not locked
- E: A drag of the end of a link whose release was lost is given up by the next press
- E: A handle no longer takes a press meant for a node or a label beside it, and the label of a link stays clear of its ends
- E: A press on the map that closes the menu no longer loses what it has taken
- N: An end of a selected link can be dragged to another node
- N: The label of a link can be dragged along it, that of an area inside and around its frame
- F: No handles for dragging while the menu is open, and what it was opened on does not stay selected when nothing is chosen
- F: A locked map cannot be changed at all; a new map starts unlocked
- F: A slightly brighter grid
- E: A node or a link over the frame of a selected area no longer keeps it from being resized
- F: Links and frames of areas are easier to take with the mouse
- N: No editing mode: every change is saved at once, and Lock map keeps the mouse from moving the nodes
- F: The grid is drawn with lines
- F: Units in the properties stand after a comma
- F: Deleting asks first
- F: The place of this computer is set only in the properties of a node
- N: A map can have its own interval between requests, in its properties
- F: No tool bar: the actions are in the Edit menu and in the one of the right button, each only where it makes sense
- E: The menu of the right button offers the whole of the editing at once, with no need to choose Edit first
- F: The left button no longer drags the map, the right one does, and its click opens a menu with Edit
- F: What adds a copy at once is called Duplicate
- N: The right button opens a menu in the editor: change, copy, delete, new node
- F: The properties open in a dialog, by the right button or a double click, with no panel beside the map
- N: An area is resized by any side or corner of its frame, and moved by its inside when selected
- F: The interval of a node is typed in seconds
- F: The name of the map is written on the map itself, with no line of its own
- N: A node can have its own interval, number of misses, loss and slowness limits
- N: Drawings and texts are made larger or smaller for each map, in the editor
- F: The panel of properties is narrower, the text of the editor larger
- E: The time of answer no longer cuts the links beside it
- N: With settings.ini or a maps folder beside the program, everything is kept there instead of ~/.NetMon
- N: Once a minute the picture glides a little aside, so that it does not burn into the screen
- N: The map is edited in the program, with undo, and saved with the former file kept as .bak
- F: The address of a node is hidden, a click on the node shows and hides it
- F: The language is chosen under Settings
- N: The name of the map is shown over it, at the left
- F: Routers and switches are drawn with the usual arrows, servers as towers; a TV and a Wi-Fi router are new kinds
- N: The nodes are pinged and show their state, one failure making one node red
- N: There can be several maps in ~/.NetMon/maps, the shown one is chosen in the menu
- I: The license is GPL-3.0
- N: The language is chosen in the menu: English, Ukrainian or Russian
- N: The map of the network is read from a file and shown: nodes, links and areas
- I: Project skeleton, build and release scripts
