#include "nes_ppu.h"
#include <string.h>

/* Standard 64-entry NTSC NES palette (0x00RRGGBB) */
static const uint32_t NES_PALETTE[64] = {
    0x666666,0x002A88,0x1412A7,0x3B00A4,0x5C007E,0x6E0040,0x6C0600,0x561D00,
    0x333500,0x0B4800,0x005200,0x004F08,0x00404D,0x000000,0x000000,0x000000,
    0xADADAD,0x155FD9,0x4240FF,0x7527FE,0xA01ACC,0xB71E7B,0xB53120,0x994E00,
    0x6B6D00,0x388700,0x0C9300,0x008F32,0x007C8D,0x000000,0x000000,0x000000,
    0xFFFEFF,0x64B0FF,0x9290FF,0xC676FF,0xF36AFF,0xFE6ECC,0xFE8170,0xEA9E22,
    0xBCBE00,0x88D800,0x5CE430,0x45E082,0x48CDDE,0x4F4F4F,0x000000,0x000000,
    0xFFFEFF,0xC0DFFF,0xD3D2FF,0xE8C8FF,0xFBC2FF,0xFEC4EA,0xFECCC5,0xF7D8A5,
    0xE4E594,0xCFEF96,0xBDF4AB,0xB3F3CC,0xB5EBF2,0xB8B8B8,0x000000,0x000000
};

uint32_t ww_ppu_nes_color(uint8_t idx) {
    return NES_PALETTE[idx & 0x3Fu];
}

void ww_ppu_reset(ww_ppu_t *p) {
    memset(p, 0, sizeof(*p));
}

static uint16_t map_palette_addr(uint16_t a) {
    a &= 0x001Fu;
    if (a == 0x10 || a == 0x14 || a == 0x18 || a == 0x1C) a -= 0x10;
    return a;
}

static uint8_t ppu_vram_read(const ww_ppu_t *p, const ww_axrom_t *m, uint16_t addr) {
    addr &= 0x3FFFu;
    if (addr < 0x2000u) return m->chr_ram[addr & 0x1FFFu];
    if (addr < 0x3F00u) {
        uint16_t off = (uint16_t)(addr & 0x03FFu) + ww_nametable_offset(m, (addr >> 10) & 3u);
        return m->ciram[off];
    }
    return p->palette[map_palette_addr(addr)];
}

static void ppu_vram_write(ww_ppu_t *p, ww_axrom_t *m, uint16_t addr, uint8_t val) {
    addr &= 0x3FFFu;
    if (addr < 0x2000u) {
        m->chr_ram[addr & 0x1FFFu] = val;
        return;
    }
    if (addr < 0x3F00u) {
        uint16_t off = (uint16_t)(addr & 0x03FFu) + ww_nametable_offset(m, (addr >> 10) & 3u);
        m->ciram[off] = val;
        return;
    }
    p->palette[map_palette_addr(addr)] = val & 0x3Fu;
}

uint8_t ww_ppu_read_reg(ww_ppu_t *p, ww_axrom_t *m, uint16_t addr) {
    switch (addr & 0x0007u) {
        case 2: {
            uint8_t v = p->status;
            p->status &= (uint8_t)~0x80u;
            p->write_latch = false;
            return v;
        }
        case 4:
            return m->oam[p->oam_addr];
        case 7: {
            uint16_t a = p->vram_addr & 0x3FFFu;
            uint8_t ret;
            if (a >= 0x3F00u) {
                ret = ppu_vram_read(p, m, a);
                p->data_buf = ppu_vram_read(p, m, a - 0x1000u);
            } else {
                ret = p->data_buf;
                p->data_buf = ppu_vram_read(p, m, a);
            }
            p->vram_addr = (uint16_t)((p->vram_addr + ((p->ctrl & 0x04u) ? 32u : 1u)) & 0x3FFFu);
            return ret;
        }
        default:
            return 0;
    }
}

void ww_ppu_write_reg(ww_ppu_t *p, ww_axrom_t *m, uint16_t addr, uint8_t val) {
    switch (addr & 0x0007u) {
        case 0:
            p->ctrl = val;
            p->temp_addr = (uint16_t)((p->temp_addr & 0xF3FFu) | ((uint16_t)(val & 0x03u) << 10));
            break;
        case 1:
            p->mask = val;
            break;
        case 3:
            p->oam_addr = val;
            break;
        case 4:
            m->oam[p->oam_addr++] = val;
            break;
        case 5:
            if (!p->write_latch) {
                p->scroll_x = val;
                p->fine_x = val & 0x07u;
                p->temp_addr = (uint16_t)((p->temp_addr & 0xFFE0u) | (val >> 3));
                p->write_latch = true;
            } else {
                p->scroll_y = val;
                p->temp_addr = (uint16_t)((p->temp_addr & 0x8FFFu) | ((uint16_t)(val & 0x07u) << 12));
                p->temp_addr = (uint16_t)((p->temp_addr & 0xFC1Fu) | ((uint16_t)(val & 0xF8u) << 2));
                p->write_latch = false;
            }
            break;
        case 6:
            if (!p->write_latch) {
                p->temp_addr = (uint16_t)((p->temp_addr & 0x00FFu) | ((uint16_t)(val & 0x3Fu) << 8));
                p->write_latch = true;
            } else {
                p->temp_addr = (uint16_t)((p->temp_addr & 0xFF00u) | val);
                p->vram_addr = p->temp_addr;
                p->write_latch = false;
            }
            break;
        case 7:
            ppu_vram_write(p, m, p->vram_addr, val);
            p->vram_addr = (uint16_t)((p->vram_addr + ((p->ctrl & 0x04u) ? 32u : 1u)) & 0x3FFFu);
            break;
        default:
            break;
    }
}

void ww_ppu_set_vblank(ww_ppu_t *p, bool active) {
    if (active) p->status |= 0x80u;
    else        p->status &= (uint8_t)~0xC0u;
}

/* MMC1 games scroll across two name tables, so take the full scroll position as the console does. */
static void render_scanline_two_tables(const ww_ppu_t *p, const ww_axrom_t *m, int sl, uint32_t *row, uint8_t *op_row, uint32_t universal) {
    uint16_t t = p->frame_scroll;
    unsigned sx = ((t & 31u) << 3) | p->frame_fine_x, wy = (((t >> 5) & 31u) << 3 | (t >> 12)) + (unsigned)sl, nt = (t >> 10) & 3u;
    uint16_t pat = (p->ctrl & 0x10u) ? 0x1000u : 0x0000u;
    if (wy >= 240u) { wy -= 240u; nt ^= 2u; }
    for (unsigned x = 0; x < 256u; x++) {
        unsigned wx = sx + x, n = nt;
        if (wx >= 256u) { wx -= 256u; n ^= 1u; }
        const uint8_t *tab = m->ciram + ww_nametable_offset(m, n);
        const uint8_t *g = m->chr_ram + pat + tab[(wy >> 3) * 32u + (wx >> 3)] * 16u + (wy & 7u);
        unsigned b = 7u - (wx & 7u), c = ((g[0] >> b) & 1u) | (((g[8] >> b) & 1u) << 1);
        unsigned pal = tab[0x3C0u + (wy >> 5) * 8u + (wx >> 5)] >> (((wy >> 2) & 4u) | ((wx >> 3) & 2u)) & 3u;
        row[x] = c ? ww_ppu_nes_color(p->palette[pal * 4u + c]) : universal;
        op_row[x] = c != 0u;
    }
}

void ww_ppu_render_scanline(ww_ppu_t *p, const ww_axrom_t *m, int sl, uint32_t *row) {
    if (sl < 0 || sl >= 240) return;
    uint32_t universal = ww_ppu_nes_color(p->palette[0]);
    bool show_bg = (p->mask & 0x08u) != 0;
    uint8_t *op_row = p->bg_opaque + (unsigned)sl * 256u;
    if (!show_bg) {
        for (unsigned x = 0; x < 256; x++) {
            row[x] = universal;
            op_row[x] = 0;
        }
        return;
    }

    if (m->mapper == WW_MAPPER_MMC1) {
        if (sl == 0) { p->frame_scroll = p->temp_addr; p->frame_fine_x = p->fine_x; }
        render_scanline_two_tables(p, m, sl, row, op_row, universal);
        return;
    }

    uint16_t bg_pat_base = (p->ctrl & 0x10u) ? 0x1000u : 0x0000u;
    uint16_t nt_base = (uint16_t)(m->nametable_page ? 0x0400u : 0x0000u);
    unsigned wy;
    if (sl >= 188 && (p->mask & 0x10u) == 0u && (p->vram_addr & 0x0FE0u) == 0x0060u) {
        /* Mid-frame Sprite 0 split reset VRAM address to fixed HUD band ($2060 = tile row 3) */
        unsigned hud_y0 = ((p->vram_addr >> 5) & 0x1Fu) * 8u + ((p->vram_addr >> 12) & 7u);
        wy = (hud_y0 + (unsigned)(sl - 188)) % 240u;
    } else {
        wy = ((unsigned)sl + p->scroll_y) % 240u;
    }
    unsigned ty = wy >> 3;
    unsigned py = wy & 7u;

    for (unsigned x = 0; x < 256; x++) {
        unsigned wx = (x + p->scroll_x) & 0xFFu;
        unsigned tx = wx >> 3;
        unsigned px = 7u - (wx & 7u);
        uint8_t tile = m->ciram[nt_base + ty * 32u + tx];
        uint16_t pat_addr = bg_pat_base + (uint16_t)tile * 16u + py;
        uint8_t lo = (uint8_t)((m->chr_ram[pat_addr] >> px) & 1u);
        uint8_t hi = (uint8_t)((m->chr_ram[pat_addr + 8u] >> px) & 1u);
        uint8_t color_idx = (uint8_t)((hi << 1) | lo);
        if (color_idx == 0) {
            row[x] = universal;
            op_row[x] = 0;
        } else {
            uint8_t attr = m->ciram[nt_base + 0x03C0u + (ty >> 2) * 8u + (tx >> 2)];
            unsigned shift = ((ty & 2u) ? 4u : 0u) + ((tx & 2u) ? 2u : 0u);
            uint8_t pal_sel = (uint8_t)((attr >> shift) & 0x03u);
            row[x] = ww_ppu_nes_color(p->palette[(pal_sel << 2) | color_idx]);
            op_row[x] = 1u;
        }
    }
}

void ww_ppu_render_sprites(const ww_ppu_t *p, const ww_axrom_t *m, uint32_t *dst, unsigned stride, unsigned max_y) {
    if ((p->mask & 0x10u) == 0) return;
    uint16_t spr_pat_base = (p->ctrl & 0x08u) ? 0x1000u : 0x0000u;
    bool spr_8x16 = (p->ctrl & 0x20u) != 0;
    unsigned spr_h = spr_8x16 ? 16u : 8u;

    for (int i = 63; i >= 0; i--) {
        int sy = (int)m->oam[i * 4 + 0] + 1;
        uint8_t tile = m->oam[i * 4 + 1];
        uint8_t attr = m->oam[i * 4 + 2];
        int sx = (int)m->oam[i * 4 + 3];
        if (sy >= (int)max_y) continue;

        uint8_t pal_sel = (uint8_t)(attr & 0x03u);
        bool behind_bg  = (attr & 0x20u) != 0;
        bool flip_h     = (attr & 0x40u) != 0;
        bool flip_v     = (attr & 0x80u) != 0;

        for (unsigned r = 0; r < spr_h; r++) {
            int dy = sy + (int)r;
            if (dy < 0 || dy >= (int)max_y) continue;
            unsigned sr = flip_v ? (spr_h - 1u - r) : r;
            uint16_t pat_addr;
            if (spr_8x16) {
                uint16_t bank = (tile & 1u) ? 0x1000u : 0x0000u;
                uint8_t tnum = (uint8_t)((tile & 0xFEu) + (sr >= 8u ? 1u : 0u));
                pat_addr = bank + (uint16_t)tnum * 16u + (sr & 7u);
            } else {
                pat_addr = spr_pat_base + (uint16_t)tile * 16u + sr;
            }
            uint8_t p0 = m->chr_ram[pat_addr];
            uint8_t p1 = m->chr_ram[pat_addr + 8u];
            for (unsigned c = 0; c < 8u; c++) {
                int dx = sx + (int)c;
                if (dx < 0 || dx >= 256) continue;
                unsigned bit = flip_h ? c : (7u - c);
                uint8_t col = (uint8_t)((((p1 >> bit) & 1u) << 1) | ((p0 >> bit) & 1u));
                if (col == 0) continue;
                if (behind_bg && p->bg_opaque[dy * 256u + dx]) continue;
                dst[(unsigned)dy * stride + (unsigned)dx] = ww_ppu_nes_color(p->palette[16u + (pal_sel << 2) + col]);
            }
        }
    }
}


void ww_ppu_render_sprites_offset(const ww_ppu_t *p, const ww_axrom_t *m,
                                  uint32_t *dst, unsigned stride,
                                  int y_offset, unsigned min_y, unsigned max_y,
                                  bool use_bg_priority) {
    if ((p->mask & 0x10u) == 0) return;
    uint16_t spr_pat_base = (p->ctrl & 0x08u) ? 0x1000u : 0x0000u;
    bool spr_8x16 = (p->ctrl & 0x20u) != 0;
    unsigned spr_h = spr_8x16 ? 16u : 8u;

    for (int i = 63; i >= 0; i--) {
        int raw_y = (int)m->oam[i * 4 + 0] + 1;
        if (raw_y >= (p->hide_line ? p->hide_line : 248)) continue;
        int sy = raw_y + y_offset;
        uint8_t tile = m->oam[i * 4 + 1];
        uint8_t attr = m->oam[i * 4 + 2];
        int sx = (int)m->oam[i * 4 + 3];
        if (sy >= (int)max_y || sy + (int)spr_h <= (int)min_y) continue;

        uint8_t pal_sel = (uint8_t)(attr & 0x03u);
        bool behind_bg  = use_bg_priority && ((attr & 0x20u) != 0);
        bool flip_h     = (attr & 0x40u) != 0;
        bool flip_v     = (attr & 0x80u) != 0;

        for (unsigned r = 0; r < spr_h; r++) {
            int dy = sy + (int)r;
            if (dy < (int)min_y || dy >= (int)max_y) continue;
            int bg_y = raw_y + (int)r;
            unsigned sr = flip_v ? (spr_h - 1u - r) : r;
            uint16_t pat_addr;
            if (spr_8x16) {
                uint16_t bank = (tile & 1u) ? 0x1000u : 0x0000u;
                uint8_t tnum = (uint8_t)((tile & 0xFEu) + (sr >= 8u ? 1u : 0u));
                pat_addr = bank + (uint16_t)tnum * 16u + (sr & 7u);
            } else {
                pat_addr = spr_pat_base + (uint16_t)tile * 16u + sr;
            }
            uint8_t p0 = m->chr_ram[pat_addr & 0x1FFFu];
            uint8_t p1 = m->chr_ram[(pat_addr + 8u) & 0x1FFFu];
            for (unsigned c = 0; c < 8u; c++) {
                int dx = sx + (int)c;
                if (dx < 0 || dx >= 256) continue;
                unsigned bit = flip_h ? c : (7u - c);
                uint8_t col = (uint8_t)((((p1 >> bit) & 1u) << 1) | ((p0 >> bit) & 1u));
                if (col == 0) continue;
                if (behind_bg && bg_y >= 0 && bg_y < 240 && p->bg_opaque[bg_y * 256 + dx]) continue;
                dst[(unsigned)dy * stride + (unsigned)dx] = ww_ppu_nes_color(p->palette[16u + (pal_sel << 2) + col]);
            }
        }
    }
}


void ww_ppu_render_ext_sprite(const ww_ppu_t *p, const ww_axrom_t *m,
                              uint32_t *dst, unsigned stride,
                              int sx, int sy_screen, uint8_t tile, uint8_t attr,
                              unsigned min_y, unsigned max_y,
                              const uint8_t *bg_opaque_mask, unsigned mask_h,
                              const uint8_t *chr_overlay,
                              const uint8_t *pal_overlay) {
    if ((p->mask & 0x10u) == 0) return;
    uint16_t spr_pat_base = (p->ctrl & 0x08u) ? 0x1000u : 0x0000u;
    bool spr_8x16 = (p->ctrl & 0x20u) != 0;
    unsigned spr_h = spr_8x16 ? 16u : 8u;
    if (sy_screen >= (int)max_y || sy_screen + (int)spr_h <= (int)min_y) return;

    uint8_t pal_sel = (uint8_t)(attr & 0x03u);
    bool behind_bg  = (attr & 0x20u) != 0;
    bool flip_h     = (attr & 0x40u) != 0;
    bool flip_v     = (attr & 0x80u) != 0;

    for (unsigned r = 0; r < spr_h; r++) {
        int dy = sy_screen + (int)r;
        if (dy < (int)min_y || dy >= (int)max_y) continue;
        unsigned sr = flip_v ? (spr_h - 1u - r) : r;
        uint16_t pat_addr;
        if (spr_8x16) {
            uint16_t bank = (tile & 1u) ? 0x1000u : 0x0000u;
            uint8_t tnum = (uint8_t)((tile & 0xFEu) + (sr >= 8u ? 1u : 0u));
            pat_addr = bank + (uint16_t)tnum * 16u + (sr & 7u);
        } else {
            pat_addr = spr_pat_base + (uint16_t)tile * 16u + sr;
        }
        uint8_t p0, p1;
        if (chr_overlay && tile >= 0xA0u && !spr_8x16) {
            /* Neighbour room's enemy overlay: tiles $A0-$FF live in the
             * 1.5 KB bank the game uploaded, not in CHR RAM. */
            unsigned off = (unsigned)(tile - 0xA0u) * 16u + sr;
            p0 = chr_overlay[off];
            p1 = chr_overlay[off + 8u];
        } else {
            p0 = m->chr_ram[pat_addr & 0x1FFFu];
            p1 = m->chr_ram[(pat_addr + 8u) & 0x1FFFu];
        }
        for (unsigned c = 0; c < 8u; c++) {
            int dx = sx + (int)c;
            if (dx < 0 || dx >= 256) continue;
            unsigned bit = flip_h ? c : (7u - c);
            uint8_t col = (uint8_t)((((p1 >> bit) & 1u) << 1) | ((p0 >> bit) & 1u));
            if (col == 0) continue;
            if (behind_bg && bg_opaque_mask && (unsigned)dy < mask_h &&
                bg_opaque_mask[(unsigned)dy * 256u + (unsigned)dx]) continue;
            /* Neighbour palette set: palettes 2-3 colours 1-3 from
             * the neighbouring room; palettes 0-1 stay shared. */
            uint8_t nes_col = (pal_overlay && pal_sel >= 2u)
                ? pal_overlay[(pal_sel - 2u) * 3u + col - 1u]
                : p->palette[16u + (pal_sel << 2) + col];
            dst[(unsigned)dy * stride + (unsigned)dx] = ww_ppu_nes_color(nes_col);
        }
    }
}

void ww_ppu_render_native(ww_ppu_t *p, const ww_axrom_t *m, uint32_t *dst, unsigned stride) {
    for (int sl = 0; sl < 240; sl++) {
        ww_ppu_render_scanline(p, m, sl, dst + (unsigned)sl * stride);
    }
    ww_ppu_render_sprites(p, m, dst, stride, 240u);
}
