CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -ffp-contract=off -Iinclude -Isrc
CORE_SO  = nes_vert_libretro.so
SRC      = src/libretro_core.c src/axrom.c src/nes_ppu.c src/nes_cpu.c src/nes_apu.c src/nes_vert_ext.c src/sha1.c

# Raspberry Pi (32-bit, hard float). -ffp-contract=off must stay: without it the
# compiler merges multiply and add, and the sound differs slightly between builds.
PI_CC     ?= arm-linux-gnueabihf-gcc
PI_CFLAGS  = -O2 -mcpu=cortex-a72 -mfpu=neon-fp-armv8 -mfloat-abi=hard -ffp-contract=off -fno-stack-protector -Iinclude -Isrc

.PHONY: all clean test pi

all: $(CORE_SO)

$(CORE_SO): $(SRC)
	$(CC) $(CFLAGS) -fPIC -shared -o $@ $(SRC)

pi: $(SRC)
	$(PI_CC) $(PI_CFLAGS) -fPIC -shared -o $(CORE_SO) $(SRC)

test: $(CORE_SO)
	$(CC) $(CFLAGS) -o homebrew_vert_test tests/homebrew_vert_test.c $(filter-out src/libretro_core.c,$(SRC)) -I.
	./homebrew_vert_test
	rm -f homebrew_vert_test
	$(CC) $(CFLAGS) -o mmc1_512k_test tests/mmc1_512k_test.c src/axrom.c src/sha1.c -I.
	./mmc1_512k_test
	rm -f mmc1_512k_test

clean:
	rm -f $(CORE_SO) homebrew_vert_test mmc1_512k_test
