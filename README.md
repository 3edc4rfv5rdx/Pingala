# Pingala

A network map that stays on the screen: routers, switches and the links between them. Linux first, Windows to follow; C++17 and Qt 6.

The nodes of a map are pinged and show their state: up, poor, down, or unreachable behind one that is down. Maps are made in the program (New in the main menu, behind the button left of the name of the map): choose Unlock in the menu of the right button, then drag the nodes, drag the links to bend them, and click with the right button for what else can be done; a drag with it moves the map itself. Rename in the main menu renames the map shown, and the nodes leading to it. Every change is saved at once; the map as it was opened stays in a `.bak` file in the `bak` folder beside it. They are plain JSON, see `examples/map.json`. The specification is `tz.ru.md` (in Russian).

A map can have branches: a main map of the whole network, and a map of its own for each office or floor. A branch file is named `<number>.<name>.json` (`07.Office.json`, shown as Office); the main map is marked by Main in Edit, or at once by New branch in the menu of the right button, or Make a branch in that of a node. The new branch opens at once, to be drawn. On the main map a branch is a pill with its name and ping time that takes the colour of the worst in it; a click opens it, and the circle with "<<" there leads back. All of them are pinged at once, and the program shows the map where something has just gone down, and the main map again when all is up.

When a node goes down, the screen flashes and a sound is heard, through the output chosen with the right button on the speaker in the corner, until it is acknowledged with the space key. Out of work hours a screensaver takes the place of the map, and only the nodes marked Always are pinged; a script of yours is then run with the message as its only argument when one of them goes down or works again (`/etc/SendTelega.sh` unless the settings name another; they can have it run in work hours too). A newer release is told in the corner of the map; Check for updates in About installs it. Ping in the menu of a node opens a window that pings it and the routers on the way to it every second, like mtr. Help in the main menu (F1) opens the guide in the browser. History in the main menu shows what went down, and for how long; the files of the last 30 days are in `history`, a CSV for each day. F11 is full screen; there, in work hours, the screen does not blank.

## Build

Ubuntu 24.04 / Mint 22:

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-multimedia-dev libx11-dev qt6-tools-dev qt6-l10n-tools
./00-Make.sh
```

## Permission to ping

Once on every Linux computer Pingala runs on; the program says so itself when it is missing:

```
echo 'net.ipv4.ping_group_range = 0 2147483647' | sudo tee /etc/sysctl.d/60-pingala-ping.conf && sudo sysctl --system
```

How often nodes are asked, and when they count as down, is set in the window of settings (Settings in the main menu).

## Run

```
OUT/pingala                      # shows the map chosen last, from ~/.Pingala/maps
OUT/pingala examples/map.json    # shows another map
OUT/pingala --fullscreen         # in full screen, for a start with the system
```

## Files

Settings and maps are in `~/.Pingala`. When there is a `settings.ini` or a `maps` folder beside the program (beside the AppImage file), that folder is used instead, for both; the program can then be carried along with its maps. Nothing is copied from one place to the other.

## License

GPL-3.0, see `LICENSE`.
