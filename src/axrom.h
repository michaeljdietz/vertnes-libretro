#ifndef WW_AXROM_H
#define WW_AXROM_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define WW_MAX_PRG_SIZE        (512u * 1024u) /* Oversize AxROM max: 16 x 32KB */
#define WW_EXPECTED_PRG_SIZE   (128u * 1024u)
#define WW_BANK_SIZE           (32u * 1024u)
#define WW_EXPECTED_MAPPER     7u
#define WW_MAPPER_MMC1         1u     /* v3.0.4: Metroid. 16 KB banks, 8 KB cartridge RAM, two name tables */

typedef struct {
    uint8_t  prg_rom[WW_MAX_PRG_SIZE];
    uint32_t prg_size;
    uint8_t  bank_count;
    uint8_t  bank_mask;
    uint8_t  chr_ram[8192];
    uint8_t  ciram[2048];
    uint8_t  wram[2048];
    uint8_t  oam[256];
    uint8_t  active_bank;
    uint8_t  nametable_page;
    char     body_sha1[41];
    bool     rom_loaded;
    bool     sha1_verified;
    uint8_t  mapper;
    uint8_t  prg_16k_banks;
    uint8_t  chr_8k_banks;
    /* MMC1 only */
    uint8_t  cart_ram[8192];      /* $6000-$7FFF */
    uint8_t  mmc1_shift, mmc1_count, mmc1_ctrl, mmc1_prg;
} ww_axrom_t;

bool    ww_axrom_load_ines(ww_axrom_t *m, const uint8_t *buf, size_t len, const char **err_out);
void    ww_axrom_reset(ww_axrom_t *m);
void    ww_axrom_write_latch(ww_axrom_t *m, uint8_t val);
uint8_t ww_axrom_read_prg(const ww_axrom_t *m, uint16_t addr);
void    ww_mmc1_write(ww_axrom_t *m, uint16_t addr, uint8_t val);

/* 1 KB page of ciram behind one of the four name tables */
static inline uint16_t ww_nametable_offset(const ww_axrom_t *m, unsigned nt) {
    if (m->mapper == WW_MAPPER_MMC1) {
        switch (m->mmc1_ctrl & 3u) {
            case 0:  return 0x0000u;
            case 1:  return 0x0400u;
            case 2:  return (uint16_t)((nt & 1u) << 10);          /* side by side */
            default: return (uint16_t)((nt & 2u) << 9);           /* one above the other */
        }
    }
    return (uint16_t)(m->nametable_page ? 0x0400u : 0x0000u);
}

#endif
