# VertNES
A NES emulator core for [RetroArch](https://www.retroarch.com) and [RetroPie](https://retropie.org.uk) that shows a **taller picture than the NES could**: 256 x 344 instead of 256 x 240. On an upright arcade monitor a NES game then fills the screen, and you really see more of the level above and below.

It plays games prepared for it. An ordinary NES game keeps its normal height.

## What it does
- 104 extra lines, and extra figures in them, which a prepared game fills through added registers.
- NES cartridge types AxROM and MMC1.
- Option `nesvert_view_flip`: Select + Up switches between the tall and the normal view. Turn it off for games that need Select.
- One core for all prepared games.

It has no save states, and doesn't play sampled sounds (no game prepared so far uses them).

## How to use it
You don't have to build anything.

**RetroPie on a Raspberry Pi 4 (32 bit)**
1. Copy [`releases/retropie/nes_vert_libretro.so`](releases/retropie/nes_vert_libretro.so) to `/opt/retropie/libretrocores/lr-nes-vert/`.
2. Add this line to `emulators.cfg` of the system the game is in, for example `/opt/retropie/configs/nes/emulators.cfg`:
   ```
   lr-nes-vert = "/opt/retropie/emulators/retroarch/bin/retroarch -L /opt/retropie/libretrocores/lr-nes-vert/nes_vert_libretro.so --config /opt/retropie/configs/nes/retroarch.cfg %ROM%"
   ```
3. Start the game, press a button while it loads, and choose `lr-nes-vert` for it.

No games are included.

## State of this repo
| | |
|---|---|
| `releases/retropie/` | version 3.0.4, for the Raspberry Pi 4 |
| `src/nes_apu.*` | the new sound part for 3.0.5: notes end when they should |
| Rest of the source, Windows, Mac and Linux versions | still to come |
