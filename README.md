# Pingala

A network map that stays on the screen: routers, switches and the links between them. Linux first, Windows to follow; C++17 and Qt 6.

Every node is pinged and shows its state: up, poor, down, or unreachable behind one that is down. Help in the main menu (F1) is the full guide, in English, Russian and Ukrainian; the specification is `tz.ru.md` (in Russian).

## What it does

- **Alarms.** A node going down is told by a flashing background, a sound and, if set, a script of yours; it is repeated until acknowledged with the space key.
- **Maps** are drawn in the program and kept as plain JSON (`examples/map.json`); a big network has a branch map for each office or floor.
- **Work hours.** Out of them a screensaver takes the place of the map, and a summary waits for the morning.
- **History** of the last 30 days, also sent to a syslog server if set.
- **Ping** window of a node shows the whole way to it, like mtr.
- **Getting around:** find a node on any map (F3), list what is down by a click on the counts, open the web page of a device.
- **Web page** of the map with Acknowledge, for another computer.
- **Full screen**, portable mode, updates from the releases.

The full list is in [FEATURES.md](FEATURES.md).

## Screenshots

![A switch is down, what is behind it is unreachable](docs/screenshots/alarm.png)

![History with the reason of each change](docs/screenshots/history.png)

![Drawing a map, with no pinging](docs/screenshots/drawing.png)

![Editing a node](docs/screenshots/node.png)

![Work hours and the screensaver](docs/screenshots/schedule.png)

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

## Author

[3edc4rfv5rdx.pages.dev](https://3edc4rfv5rdx.pages.dev) · <3edc4rfv5rdx@gmail.com>
