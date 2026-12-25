# Super Mario Sunshine

A native port of Super Mario Sunshine, built from the
[sms-english](https://github.com/chasem-dev/sms-english) decompilation (CC0) with platform code from
[sms-pc-port](https://github.com/chasem-dev/sms-pc-port) (MIT). It runs on
[Starlet](https://github.com/Producdevity/starlet) (GPL-3.0). Not affiliated with Nintendo.

No game data is included. You need your own copy of Super Mario Sunshine.

## Installation

1. Dump your own Super Mario Sunshine disc (USA, game ID `GMSE01`) as `.iso`, `.gcm`, `.rvz` or `.wia`.
   Convert other formats (NKit, GCZ, CISO, WBFS) first, for example with Dolphin.
2. Install the port, then copy the disc image into `sunshine/gamefiles/`. Any filename works. The
   `sunshine` folder is in your ports folder, next to `Super Mario Sunshine.sh`. On muOS it is
   `ports/sunshine` at the top of the card. With two cards, PortMaster uses the second one.
3. Start Super Mario Sunshine from the Ports list. The first launch prepares the game files. This takes a
   few minutes and needs about 1.1 GB of free space. You can delete the disc image afterwards.

## Controls

Buttons follow the Nintendo layout: A is the right face button, B the bottom, X the top and Y the left.

| Button | GameCube control |
|--|--|
| A, B, X, Y | A, B, X, Y (Nintendo layout) |
| L1 / R1 | L / R. R1 stops Mario to aim and spray |
| L2 | Z: the map |
| R2 | R pressed halfway: sprays while Mario moves |
| Left stick | Control stick |
| Right stick | C stick |
| D-pad | D-pad |
| Start | Start |
| Select + Start | Exit |
| Guide (Menu) | Overlay menu |

The overlay menu's Game tab has:

- **Invert camera X** and **Invert camera Y**: turn that direction of the right stick around.
- **Invert aiming Y**: the left stick aims the other way up and down in first person and when
  spraying in place.
- **R2**: spray while moving, or open the map like L2.
- **Skip blue coin saves**: no save question after a blue coin. Your next save keeps the coin. Quitting
  without saving loses the coins since your last save.

## Saves

Saves are `.gci` files in `sunshine/saves/USA/Card A`. Copy the folder to back them up. To move a save to
or from Dolphin, copy its `.gci` file between this folder and Dolphin's `GC/USA/Card A`.

## Troubleshooting

Include `sunshine/log.txt` (the last launch) and `sunshine/setup.log` (the first-launch setup) when you
report a problem.

## Requirements

OpenGL ES 3.1 and glibc 2.30 or newer.

## Thanks

- [sms-english](https://github.com/chasem-dev/sms-english), the Super Mario Sunshine decompilation (CC0).
- [sms-pc-port](https://github.com/chasem-dev/sms-pc-port), platform code (MIT).
- [Starlet](https://github.com/Producdevity/starlet) (GPL-3.0) and
  [Zstandard](https://github.com/facebook/zstd) (BSD).
