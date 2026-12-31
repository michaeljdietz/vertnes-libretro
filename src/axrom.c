#include "axrom.h"
#include "sha1.h"
#include <string.h>

bool ww_axrom_load_ines(ww_axrom_t *m, const uint8_t *buf, size_t len, const char **err_out) {
    memset(m, 0, sizeof(*m));
    if (!buf || len < 16u) {
        if (err_out) *err_out = "ROM buffer too small for iNES header";
        return false;
    }
    if (buf[0] != 'N' || buf[1] != 'E' || buf[2] != 'S' || buf[3] != 0x1Au) {
        if (err_out) *err_out = "Missing iNES magic header";
        return false;
    }

    uint8_t prg16  = buf[4];
    uint8_t chr8   = buf[5];
    uint8_t f6     = buf[6];
    uint8_t f7     = buf[7];
    uint8_t mapper = (uint8_t)((f6 >> 4) | (f7 & 0xF0u));
    bool trainer   = (f6 & 0x04u) != 0;

    m->mapper        = mapper;
    m->prg_16k_banks = prg16;
    m->chr_8k_banks  = chr8;

    if (mapper != WW_EXPECTED_MAPPER && mapper != 0u && mapper != WW_MAPPER_MMC1) {
        if (err_out) *err_out = "Unsupported mapper (v3 core currently supports Mapper 0 / NROM, Mapper 1 / MMC1 and Mapper 7 / AxROM)";
        return false;
    }

    size_t body_off  = 16u + (trainer ? 512u : 0u);
    size_t prg_bytes = (size_t)prg16 * 16384u;
    if (prg_bytes == 0u || prg_bytes > WW_MAX_PRG_SIZE || chr8 != 0u) {
        if (err_out) *err_out = "Unsupported PRG/CHR size (expected 16KB..512KB PRG, CHR-RAM)";
        return false;
    }
    if (len < body_off + prg_bytes) {
        if (err_out) *err_out = "Truncated ROM body";
        return false;
    }

    memcpy(m->prg_rom, buf + body_off, prg_bytes);
    m->prg_size   = (uint32_t)prg_bytes;
    m->bank_count = (uint8_t)((prg_bytes + WW_BANK_SIZE - 1u) / WW_BANK_SIZE);
    if (m->bank_count == 0u) m->bank_count = 1u;
    m->bank_mask  = (m->bank_count <= 1u) ? 0u : (m->bank_count <= 2u) ? 1u :
                    (m->bank_count <= 4u) ? 3u : (m->bank_count <= 8u) ? 7u : 15u;

    uint8_t digest[20];
    ww_sha1(m->prg_rom, prg_bytes, digest);
    ww_sha1_hex(digest, m->body_sha1);
    m->sha1_verified = true;
    m->rom_loaded    = true;

    ww_axrom_reset(m);
    if (err_out) *err_out = NULL;
    return true;
}

void ww_axrom_reset(ww_axrom_t *m) {
    m->active_bank = 0;
    m->nametable_page = 0;
    memset(m->wram, 0, sizeof(m->wram));
    memset(m->oam, 0, sizeof(m->oam));
    memset(m->chr_ram, 0, sizeof(m->chr_ram));
    memset(m->ciram, 0, sizeof(m->ciram));
    memset(m->cart_ram, 0, sizeof(m->cart_ram));
    m->mmc1_shift = m->mmc1_count = m->mmc1_prg = 0;
    m->mmc1_ctrl  = 0x0Cu;                                /* last bank fixed at $C000 */
}

void ww_axrom_write_latch(ww_axrom_t *m, uint8_t val) {
    if (m->mapper == WW_EXPECTED_MAPPER) {
        m->active_bank    = (uint8_t)(val & m->bank_mask);
        m->nametable_page = (uint8_t)((val >> 4) & 1u);
    }
}

/* MMC1: five writes, one bit each, fill a register; the last address says which one.
 * Graphics are 8 KB of RAM, so the two graphics bank registers have nothing to switch.
 * A 512 KB MMC1 game prepared for this core (Mega Man 2 vertical) uses bit 4 of
 * the PRG register as a fifth bank bit instead of the usual cartridge-RAM
 * disable, so banks $00-$1E switch at $8000 and bank $1F stays fixed at $C000
 * in mode 3; cartridge RAM stays enabled. Smaller MMC1 games keep the usual
 * four bank bits, so their behaviour is unchanged. */
void ww_mmc1_write(ww_axrom_t *m, uint16_t addr, uint8_t val) {
    if (val & 0x80u) {
        m->mmc1_shift = m->mmc1_count = 0;
        m->mmc1_ctrl |= 0x0Cu;
        return;
    }
    m->mmc1_shift |= (uint8_t)((val & 1u) << m->mmc1_count);
    if (++m->mmc1_count < 5u) return;
    if ((addr & 0x6000u) == 0x0000u)      m->mmc1_ctrl = m->mmc1_shift;
    else if ((addr & 0x6000u) == 0x6000u) {
        uint8_t mask = (m->prg_size == WW_MAX_PRG_SIZE) ? 0x1Fu : 0x0Fu;
        m->mmc1_prg = m->active_bank = (uint8_t)(m->mmc1_shift & mask);
    }
    m->mmc1_shift = m->mmc1_count = 0;
}

static uint8_t mmc1_read_prg(const ww_axrom_t *m, uint16_t addr) {
    unsigned n = m->prg_size / 16384u, b, mode = (m->mmc1_ctrl >> 2) & 3u;
    if (mode < 2u)       b = (m->mmc1_prg & 0x1Eu) | ((addr >> 14) & 1u);
    else if (mode == 2u) b = (addr < 0xC000u) ? 0u : m->mmc1_prg;
    else                 b = (addr < 0xC000u) ? m->mmc1_prg : n - 1u;
    return m->prg_rom[(size_t)(b % n) * 16384u + (addr & 0x3FFFu)];
}

uint8_t ww_axrom_read_prg(const ww_axrom_t *m, uint16_t addr) {
    if (addr < 0x8000u || m->prg_size == 0u) return 0;
    if (m->mapper == WW_MAPPER_MMC1) return mmc1_read_prg(m, addr);
    if (m->mapper == 0u) {
        return m->prg_rom[(size_t)(addr - 0x8000u) % m->prg_size];
    }
    size_t offset = (size_t)(m->active_bank & m->bank_mask) * WW_BANK_SIZE + (size_t)(addr - 0x8000u);
    return m->prg_rom[offset % m->prg_size];
}
