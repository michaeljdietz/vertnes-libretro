# VertNES
A NES emulator core for [RetroArch](https://www.retroarch.com) and [RetroPie](https://retropie.org.uk) that shows a **taller picture than the NES could**: 256 x 344 instead of 256 x 240. On an upright arcade monitor a NES game then fills the screen, and you really see more of the level above and below.

![Wizards & Warriors, Ironsword and Metroid: the original picture next to the taller upright one](docs/original-and-upright.png)

*Wizards & Warriors, Ironsword and Metroid. Nothing is stretched or zoomed: you see more of the level above and below, with whatever belongs there.*

It is meant for games prepared for it. These programs prepare your own copy of a game:
[Wizards & Warriors](https://github.com/michaeljdietz/vertnes-wizards-and-warriors), [Ironsword](https://github.com/michaeljdietz/vertnes-ironsword-wizards-and-warriors-2), [Metroid](https://github.com/michaeljdietz/vertnes-metroid), [Mega Man 2](https://github.com/michaeljdietz/vertnes-mega-man-2) (needs core 3.0.11 or newer).

## What it does
- 104 extra lines, and extra figures in them, which a prepared game fills through added registers.
- NES cartridge types AxROM and MMC1.
- The sound chip with its note lengths, fades and slides. Not sampled sounds, which none of the prepared games uses.
- Option `nesvert_view_flip`: Select + Up switches between the tall and the normal view. Turn it off for games that need Select.
- One core for all prepared games. No save states.

## How to use it
You don't have to build anything. Take the file for your system from [`releases`](releases), version 3.0.11:

| System | Folder |
|---|---|
| RetroPie on a Raspberry Pi 4 (32 bit) | [`retropie`](releases/retropie) |
| Windows (64 bit) | [`windows`](releases/windows) |
| Mac (Apple and Intel) | [`mac`](releases/mac) |
| Linux on a PC | [`linux-64bit`](releases/linux-64bit) |
| Linux on 64-bit ARM | [`linux-arm64`](releases/linux-arm64) |

**Windows, Mac, Linux:** in RetroArch choose *Load Core > Install or Restore a Core* and pick the file. Then *Load Content* and your prepared game. If a Mac refuses the file because it was downloaded, run `xattr -d com.apple.quarantine nes_vert_libretro.dylib` once in the Terminal.

**RetroPie**
1. Copy `nes_vert_libretro.so` to `/opt/retropie/libretrocores/lr-nes-vert/`.
2. Add this line to `emulators.cfg` of the system the game is in, for example `/opt/retropie/configs/nes/emulators.cfg`:
   ```
   lr-nes-vert = "/opt/retropie/emulators/retroarch/bin/retroarch -L /opt/retropie/libretrocores/lr-nes-vert/nes_vert_libretro.so --config /opt/retropie/configs/nes/retroarch.cfg %ROM%"
   ```
3. Start the game, press a button while it loads, and choose `lr-nes-vert` for it.

No games are included.

## Building it
Only for changing the core. `make` for this computer, `make pi` for the Raspberry Pi, `./release.sh` for everything in `releases`. `-ffp-contract=off` has to stay, otherwise the sound differs between systems. Raise the version in `src/libretro_core.c` and `retropie/nes_vert_libretro.info` with every change.

Tests: `make test` (tall-picture registers and 512 KB MMC1 banking), `tests/test_apu.c` (note lengths), `tests/smoke.c` (loads a finished build, needs no game, every system has to give the same result), `tests/sound` (comparison with Nestopia).

## Versions
- **3.0.11**: neighbour sprite palettes: a prepared game can upload the 6-byte sprite palette 2-3 sets of the neighbouring rooms through $412A-$412B, matching the neighbour CHR banks, so live enemies in the bands wear their own room's colours as well as its tiles. Mega Man 2 uses it; games that don't ask are unchanged.
- **3.0.10**: neighbour sprite tiles: a prepared game can upload two 1.5 KB banks of sprite tiles $A0-$FF through $4127-$4129 and draw extended sprites from them (attr bits 2/3), so live enemies in the bands use their own room's tiles. Mega Man 2 uses it; games that don't ask are unchanged.
- **3.0.9**: writing `$FE` to `$410A` extends a static screen's edge itself into the letterbox bands: a repeating tile pattern continues in phase, sparse detail on a plain field (stars) continues as a flipped strip from the opposite edge, and anything else takes the edge colour as in 3.0.8. Mega Man 2 uses it; games that don't ask are unchanged.
- **3.0.8**: a prepared game can ask for its static screens' letterbox bands to extend the screen's own background colour instead of black (writing `$FF` to `$410A`): each band takes the commonest colour of the picture's nearest edge. Mega Man 2 uses it; games that don't ask are unchanged.
- **3.0.7**: 512 KB MMC1 games prepared for this core (Mega Man 2 vertical): the PRG bank register's spare bit is a fifth bank bit. Smaller MMC1, AxROM and NROM games are unchanged.
- **3.0.6**: a second tile column at the left edge (`$4110` = 3), for games that hide the left 8 dots. Nothing changes for games that don't ask for it.
- **3.0.5**: notes end when they should. Pictures are the same as in 3.0.4.
- **3.0.4**: Metroid's cartridge type.
