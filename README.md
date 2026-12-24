# Pingala

A network map that stays on the screen: routers, switches and the links between them. Linux first, Windows to follow; C++17 and Qt 6.

Every node is pinged and shows its state: up, poor, down, or unreachable behind one that is down. Help in the main menu (F1) is the full guide, in English, Russian and Ukrainian; the specification is `tz.ru.md` (in Russian).

## What it does

- **Alarms.** When a node goes down, the screen flashes and a sound is heard until it is acknowledged with the space key. A node turning orange or yellow flashes the screen yellow. A node under maintenance, or with No alarm, gives no alarm.
- **Maps** are made in the program: New in the main menu, then Unlock in the menu of the right button. Every change is saved at once; the map as it was opened stays in the `bak` folder beside it. Nodes and areas can be moved from one map of the set to another. They are plain JSON, see `examples/map.json`; Reload maps reads files changed outside.
- **Syslog.** The history can be sent to a syslog server, set in the settings.
- **Branches.** A main map can have a map of its own for each office or floor, in a file named `<number>.<name>.json` (`07.Office.json`, shown as Office). There a branch is a pill in the colour of the worst node in it; a click opens it. All of them are pinged at once, and the map where something has just gone down is shown.
- **Work hours.** Out of them a screensaver takes the place of the map, and only the nodes marked Always and those on the way to them are pinged; when work begins, a summary tells what went down. Work round the clock in the settings turns this off.
- **Messages.** Out of work hours, or at any time if the settings say so, a script of yours is run when a node goes down or works again, with the message as its only argument (`/etc/SendTelega.sh` unless the settings name another).
- **Ping** in the menu of a node opens a window that pings it and the routers on the way to it every second, like mtr.
- **History** shows what went down and for how long, over the last 30 days; the files are CSV, one for each day.
- **Full screen** with F11; there, in work hours, the screen does not blank.
- **Updates.** A newer release is told in the corner of the map; Check for updates in About installs it.

## Build

Ubuntu 24.04 / Mint 22:

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-multimedia-dev libx11-dev qt6-tools-dev qt6-l10n-tools
./00-Make.sh
```

For 64-bit ARM (Armbian and the like) `./16-MakeArm.sh` builds it in a container into `OUT/arm64`; what it needs is said at its top.

## Permission to ping

Once on every Linux computer Pingala runs on; the program says so itself when it is missing:

```
echo 'net.ipv4.ping_group_range = 0 2147483647' | sudo tee /etc/sysctl.d/60-pingala-ping.conf && sudo sysctl --system
```

## Run

```
OUT/pingala                      # shows the map chosen last, from ~/.Pingala/maps
OUT/pingala examples/map.json    # shows another map
OUT/pingala --fullscreen         # in full screen, for a start with the system
OUT/pingala --draw             # draws maps beside the watching copy, pings nothing
```

## Files

Settings, maps and history are in `~/.Pingala`. When there is a `settings.ini` or a `maps` folder beside the program (beside the AppImage file), that folder is used instead, for all of them; the program can then be carried along with its maps. Nothing is copied from one place to the other.

## License

GPL-3.0, see `LICENSE`.
