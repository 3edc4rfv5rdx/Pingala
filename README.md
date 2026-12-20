# NetMon

A network map that stays on the screen: routers, switches and the links between them. Linux first, Windows to follow; C++17 and Qt 6.

Early work: the map is shown, but nothing is pinged yet. The specification is `tz.ru.md` (in Russian).

## Build

Ubuntu 24.04 / Mint 22:

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-tools-dev qt6-l10n-tools
./00-Make.sh
```

## Run

```
OUT/netmon                      # shows the map chosen last, from ~/.NetMon/maps
OUT/netmon examples/map.json    # shows another map
```

## License

GPL-3.0, see `LICENSE`.
