# Sound comparison with Nestopia
Written for one test bench, the paths in `run.sh` have to be adapted.
- `shim.c`: `src/nes_apu.c` as a library that takes the place of a built core's own sound part (`LD_PRELOAD`), and logs every write to the sound chip.
- `host.c`: runs a core without a screen, writes its sound and a fingerprint of every picture.
- `mkrom.py`: turns such a log into a small NES program, so that Nestopia plays exactly the same sound commands.
- `an.py`, `spec.py`: compare pictures, loudness over time and tones.
