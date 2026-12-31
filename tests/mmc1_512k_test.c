/* Synthetic-ROM test for 512 KB MMC1 banking (Mega Man 2 vertical).
 * Each 16 KB bank is filled with its own bank number, so a read from
 * $8000/$C000 says which bank is mapped there. No game data involved.
 *
 * 512 KB MMC1: bit 4 of the PRG register is a fifth bank bit, so the
 * switchable window reaches banks above $0F and mode 3 keeps the last
 * bank ($1F) fixed at $C000. Smaller MMC1, AxROM and NROM games must
 * behave exactly as before. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src/axrom.h"

static int fail;

static void expect(const char *what, unsigned got, unsigned want) {
    if (got != want) {
        printf("FAIL: %s: got $%02X, want $%02X\n", what, got, want);
        fail++;
    }
}

/* iNES ROM, CHR-RAM, each 16 KB bank filled with its bank number. */
static ww_axrom_t *load(unsigned mapper, unsigned prg16) {
    size_t len = 16u + (size_t)prg16 * 16384u;
    uint8_t *rom = (uint8_t *)calloc(1, len);
    rom[0] = 'N'; rom[1] = 'E'; rom[2] = 'S'; rom[3] = 0x1A;
    rom[4] = (uint8_t)prg16;
    rom[5] = 0;                                   /* CHR-RAM */
    rom[6] = (uint8_t)((mapper & 0x0Fu) << 4);
    rom[7] = (uint8_t)(mapper & 0xF0u);
    for (unsigned b = 0; b < prg16; b++)
        memset(rom + 16u + (size_t)b * 16384u, (int)b, 16384u);
    ww_axrom_t *m = (ww_axrom_t *)calloc(1, sizeof(*m));
    const char *err = NULL;
    if (!ww_axrom_load_ines(m, rom, len, &err)) {
        printf("FAIL: load mapper %u, %u banks: %s\n", mapper, prg16, err ? err : "?");
        fail++;
    }
    free(rom);
    return m;
}

/* MMC1 serial register write: five one-bit writes, lowest bit first. */
static void mmc1_reg(ww_axrom_t *m, uint16_t addr, uint8_t val) {
    for (int i = 0; i < 5; i++)
        ww_mmc1_write(m, addr, (uint8_t)((val >> i) & 1u));
}

int main(void) {
    /* 512 KB MMC1, mode 3 (switchable at $8000, last bank fixed at $C000). */
    ww_axrom_t *m = load(1, 32);
    mmc1_reg(m, 0x8000, 0x0Eu);                   /* control: mode 3 */
    const uint8_t banks[] = { 0x00, 0x0E, 0x0F, 0x10, 0x15, 0x1E };
    for (size_t i = 0; i < sizeof(banks); i++) {
        char what[64];
        mmc1_reg(m, 0xE000, banks[i]);            /* PRG bank register */
        snprintf(what, sizeof(what), "512K mode 3 bank $%02X at $8000", banks[i]);
        expect(what, ww_axrom_read_prg(m, 0x8000), banks[i]);
        snprintf(what, sizeof(what), "512K mode 3 bank $%02X at $BFFF", banks[i]);
        expect(what, ww_axrom_read_prg(m, 0xBFFF), banks[i]);
        snprintf(what, sizeof(what), "512K mode 3 fixed bank with switchable $%02X", banks[i]);
        expect(what, ww_axrom_read_prg(m, 0xC000), 0x1F);
        expect(what, ww_axrom_read_prg(m, 0xFFFF), 0x1F);
    }
    /* 32 KB pair modes use the fifth bit too: pair $1E/$1F. */
    mmc1_reg(m, 0x8000, 0x02u);                   /* control: mode 0 */
    mmc1_reg(m, 0xE000, 0x1Eu);
    expect("512K mode 0 pair low at $8000", ww_axrom_read_prg(m, 0x8000), 0x1E);
    expect("512K mode 0 pair high at $C000", ww_axrom_read_prg(m, 0xC000), 0x1F);
    free(m);

    /* 256 KB MMC1 behaves as before: bit 4 is not a bank bit. */
    m = load(1, 16);
    mmc1_reg(m, 0x8000, 0x0Eu);
    mmc1_reg(m, 0xE000, 0x1Eu);
    expect("256K write $1E maps bank $0E", ww_axrom_read_prg(m, 0x8000), 0x0E);
    expect("256K fixed bank", ww_axrom_read_prg(m, 0xC000), 0x0F);
    mmc1_reg(m, 0xE000, 0x10u);
    expect("256K write $10 maps bank $00", ww_axrom_read_prg(m, 0x8000), 0x00);
    free(m);

    /* 128 KB MMC1 (Metroid's size) behaves as before. */
    m = load(1, 8);
    mmc1_reg(m, 0x8000, 0x0Eu);
    mmc1_reg(m, 0xE000, 0x05u);
    expect("128K bank $05 at $8000", ww_axrom_read_prg(m, 0x8000), 0x05);
    expect("128K fixed bank", ww_axrom_read_prg(m, 0xC000), 0x07);
    free(m);

    /* AxROM and NROM unchanged. */
    m = load(7, 16);                              /* 256 KB, 32 KB banks */
    ww_axrom_write_latch(m, 0x05u);
    expect("AxROM bank 5 low half", ww_axrom_read_prg(m, 0x8000), 0x0A);
    expect("AxROM bank 5 high half", ww_axrom_read_prg(m, 0xC000), 0x0B);
    free(m);
    m = load(0, 2);                               /* 32 KB NROM */
    expect("NROM low half", ww_axrom_read_prg(m, 0x8000), 0x00);
    expect("NROM high half", ww_axrom_read_prg(m, 0xC000), 0x01);
    free(m);

    if (fail == 0)
        printf("MMC1 512K TEST PASS: banks $00-$1E switchable, $1F fixed, "
               "256K/128K MMC1, AxROM and NROM unchanged\n");
    return fail;
}
