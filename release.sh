#!/bin/bash
# release.sh: builds the core for every system into releases/. Needs python3 with "pip install ziglang", arm-linux-gnueabihf-gcc, and llvm-lipo for the Mac
set -e; cd "$(dirname "$0")"; V=$(sed -n 's/.*library_version *= "\([0-9.]*\)-.*/\1/p' src/libretro_core.c); Z="python3 -m ziglang cc"
SRC="src/libretro_core.c src/axrom.c src/nes_ppu.c src/nes_cpu.c src/nes_apu.c src/nes_vert_ext.c src/sha1.c"; F="-O2 -fno-sanitize=all -ffp-contract=off -Iinclude -Isrc -shared -s"
rm -rf releases build; mkdir -p build releases/{retropie,linux-64bit,linux-arm64,windows,mac}
make -s pi; mv nes_vert_libretro.so releases/retropie/; arm-linux-gnueabihf-strip releases/retropie/*.so
$Z -target x86_64-linux-gnu.2.17 $F -fPIC -o releases/linux-64bit/nes_vert_libretro.so $SRC
$Z -target aarch64-linux-gnu.2.17 $F -fPIC -o releases/linux-arm64/nes_vert_libretro.so $SRC
$Z -target x86_64-windows-gnu $F -o build/nes_vert_libretro.dll $SRC; mv build/nes_vert_libretro.dll releases/windows/
for a in x86_64 aarch64; do $Z -target $a-macos.11.0 $F -fPIC -Wl,-install_name,@rpath/nes_vert_libretro.dylib -o build/$a.dylib $SRC; done
$(ls /usr/bin/llvm-lipo* | head -1) -create -output releases/mac/nes_vert_libretro.dylib build/x86_64.dylib build/aarch64.dylib
for d in releases/*/; do cp retropie/nes_vert_libretro.info $d; done
rm -rf build; (cd releases; sha1sum */nes_vert_libretro.[sd]* > SHA1SUMS); echo "version $V"; ls -la releases/*/nes_vert_libretro.[sd]* | awk '{print $5,$9}'
