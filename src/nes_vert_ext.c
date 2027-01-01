#include "nes_vert_ext.h"
#include <string.h>

void nes_vert_ext_reset(nv_ext_state_t *v) {
    memset(v, 0, sizeof(*v));
    v->out_w     = NV_DEF_VERT_W;
    v->out_h     = NV_DEF_VERT_H;
    v->pad_top   = NV_DEF_PAD_TOP;
    v->pad_bot   = NV_DEF_PAD_BOT;
    v->hud_mode  = 0u;
    v->hud_split = 188u;
    v->hud_h     = 52u;
    v->bg_color  = 0x0Fu;
}

uint8_t nes_vert_ext_read(const nv_ext_state_t *v, uint16_t addr) {
    switch (addr) {
        case NV_REG_CTRL:      return v->ctrl;
        case NV_REG_PAD_TOP:   return v->pad_top;
        case NV_REG_PAD_BOT:   return v->pad_bot;
        case NV_REG_CAPS:      return NV_CAPS_VERSION;
        case NV_REG_TURBO:     return v->turbo;
        case NV_REG_SPR_COUNT: return (uint8_t)(v->spr_count > 255u ? 255u : v->spr_count);
        default:               return 0u;
    }
}

void nes_vert_ext_write(nv_ext_state_t *v, uint16_t addr, uint8_t val) {
    switch (addr) {
        case NV_REG_CTRL:     v->ctrl = val; break;
        case NV_REG_OUT_W_LO: v->out_w = (uint16_t)((v->out_w & 0xFF00u) | val); break;
        case NV_REG_OUT_W_HI: v->out_w = (uint16_t)((v->out_w & 0x00FFu) | ((uint16_t)val << 8)); break;
        case NV_REG_OUT_H_LO: v->out_h = (uint16_t)((v->out_h & 0xFF00u) | val); break;
        case NV_REG_OUT_H_HI: v->out_h = (uint16_t)((v->out_h & 0x00FFu) | ((uint16_t)val << 8)); break;
        case NV_REG_PAD_TOP:  v->pad_top = (val > NV_MAX_PAD) ? (uint8_t)NV_MAX_PAD : val; break;
        case NV_REG_PAD_BOT:  v->pad_bot = (val > NV_MAX_PAD) ? (uint8_t)NV_MAX_PAD : val; break;
        case NV_REG_HUD_MODE: v->hud_mode = val; break;
        case NV_REG_HUD_SPLIT:v->hud_split = (val >= NV_NATIVE_H) ? (uint8_t)(NV_NATIVE_H - 1u) : val; break;
        case NV_REG_HUD_H:    v->hud_h = (val > 128u) ? 128u : val; break;
        case NV_REG_BG_COLOR:
            v->bg_auto = (val == 0xFFu) ? 1u : (val == 0xFEu) ? 2u : 0u;
            if (!v->bg_auto) v->bg_color = (uint8_t)(val & 0x3Fu);
            break;
        case NV_REG_TURBO:    v->turbo = (val == 2u) ? 2u : (val != 0u) ? 1u : 0u; break;

        case NV_REG_BG_SEL:   v->bg_sel = (val == 2u || val == 3u) ? val : (uint8_t)(val & 1u); break;
        case NV_REG_BG_X:     v->bg_x = (uint8_t)(val & 31u); break;
        case NV_REG_BG_Y:     v->bg_y = (uint8_t)(val % (v->bg_sel >= 2u ? NV_EDGE_ROWS : NV_EXT_BG_ROWS)); break;
        case NV_REG_BG_ATTR:
            if (v->bg_sel >= 2u) { v->edge_attrs[v->bg_sel - 2u][v->bg_y] = (uint8_t)(val & 3u); break; }
            v->bg[v->bg_sel].attrs[v->bg_y][v->bg_x] = (uint8_t)(val & 3u);
            break;
        case NV_REG_BG_TILE:
            if (v->bg_sel >= 2u) {
                v->edge_tiles[v->bg_sel - 2u][v->bg_y] = val;
                if (v->bg_sel == 3u) v->edge_wide = 1u;
                break;
            }
            v->bg[v->bg_sel].tiles[v->bg_y][v->bg_x] = val;
            v->bg_x = (uint8_t)((v->bg_x + 1u) & 31u);
            if (v->bg_x == 0u) {
                v->bg_y = (uint8_t)((v->bg_y + 1u) % NV_EXT_BG_ROWS);
            }
            break;
        case NV_REG_BG_FINE_X:
            if (v->bg_sel >= 2u) { v->edge_fine_x = (uint8_t)(val & 7u); v->edge_on = 1u; break; }
            v->bg[v->bg_sel].fine_x = val;
            break;
        case NV_REG_BG_FINE_Y:
            if (v->bg_sel >= 2u) { v->edge_fine_y = (uint8_t)(val & 7u); break; }
            v->bg[v->bg_sel].fine_y = (uint8_t)(val & 7u);
            break;
        case NV_REG_BG_CLEAR:
            if (val & 1u) memset(&v->bg[0], 0, sizeof(v->bg[0]));
            if (val & 2u) memset(&v->bg[1], 0, sizeof(v->bg[1]));
            if (val & 4u) v->edge_on = v->edge_wide = 0u;
            break;

        case NV_REG_SPR_CLEAR: v->spr_count = 0u; break;
        case NV_REG_SPR_X:     v->spr_stage_x = val; break;
        case NV_REG_SPR_Y_LO:  v->spr_stage_y_lo = val; break;
        case NV_REG_SPR_Y_HI:  v->spr_stage_y_hi = val; break;
        case NV_REG_SPR_TILE:  v->spr_stage_tile = val; break;
        case NV_REG_SPR_ATTR:
            if (v->spr_count < NV_EXT_SPR_MAX) {
                nv_ext_spr_t *s = &v->spr_queue[v->spr_count++];
                s->x    = (int16_t)v->spr_stage_x;
                s->y    = (int16_t)(uint16_t)((uint16_t)v->spr_stage_y_lo | ((uint16_t)v->spr_stage_y_hi << 8));
                s->tile = v->spr_stage_tile;
                s->attr = val;
            }
            break;
        case NV_REG_SPR_CHR_LO: v->spr_chr_addr = (uint16_t)((v->spr_chr_addr & 0xFF00u) | val); break;
        case NV_REG_SPR_CHR_HI:
            v->spr_chr_addr = (uint16_t)((v->spr_chr_addr & 0x00FFu) | ((uint16_t)(val & 7u) << 8));
            v->spr_chr_bank = (uint8_t)(val >> 7);
            break;
        case NV_REG_SPR_CHR_DATA:
            if (v->spr_chr_addr < NV_SPR_CHR_SIZE)
                v->spr_chr[v->spr_chr_bank][v->spr_chr_addr] = val;
            v->spr_chr_addr = (uint16_t)((v->spr_chr_addr + 1u) & 0x7FFu);
            break;
        case NV_REG_SPR_PAL_ADDR: v->spr_pal_addr = val; break;
        case NV_REG_SPR_PAL_DATA: {
            unsigned bank = (v->spr_pal_addr >> 7) & 1u;
            unsigned idx = v->spr_pal_addr & 7u;
            if (idx < 6u) {
                v->spr_pal[bank][idx] = (uint8_t)(val & 0x3Fu);
                v->spr_pal_on[bank] = 1u;
            }
            v->spr_pal_addr = (uint8_t)((v->spr_pal_addr & 0x80u) |
                                        ((idx + 1u) & 7u));
            break;
        }
        default: break;
    }
}

static void render_ext_band(nv_ext_state_t *v,
                            const ww_ppu_t *p,
                            const ww_axrom_t *m,
                            const nv_ext_bg_t *band,
                            unsigned dst_y0,
                            unsigned band_h,
                            bool anchor_bottom,
                            uint32_t *out_fb) {
    uint16_t pt_base = (p->ctrl & 0x10u) ? 0x1000u : 0x0000u;
    uint32_t bg_rgb  = ww_ppu_nes_color(p->palette[0]) & 0xFFFFFFu;
    unsigned total_h = NV_EXT_BG_ROWS * 8u;
    for (unsigned dy = 0; dy < band_h; dy++) {
        unsigned src_y = anchor_bottom
            ? ((total_h - band_h + dy + band->fine_y) % total_h)
            : ((dy + band->fine_y) % total_h);
        unsigned ty = src_y >> 3;
        unsigned py = src_y & 7u;
        unsigned oy = dst_y0 + dy;
        if (oy >= NV_MAX_H) continue;
        for (unsigned x = 0; x < NV_NATIVE_W; x++) {
            unsigned sx = (x + band->fine_x) & 255u;
            unsigned tx = sx >> 3;
            unsigned px = 7u - (sx & 7u);
            uint8_t tile = band->tiles[ty][tx];
            uint8_t pal  = band->attrs[ty][tx] & 3u;
            uint16_t taddr = (uint16_t)(pt_base + (uint16_t)tile * 16u + py);
            uint8_t lo = m->chr_ram[taddr & 0x1FFFu];
            uint8_t hi = m->chr_ram[(taddr + 8u) & 0x1FFFu];
            uint8_t c  = (uint8_t)(((lo >> px) & 1u) | (((hi >> px) & 1u) << 1));
            uint32_t rgb = (c == 0u) ? bg_rgb : ww_ppu_nes_color(p->palette[pal * 4u + c]);
            out_fb[oy * NV_MAX_W + x] = rgb;
            v->bg_opaque[oy * NV_MAX_W + x] = (c != 0u) ? 1u : 0u;
        }
    }
}

/* Commonest colour in 8 native rows: the background colour a
 * static screen's letterbox band should extend. The screen's own
 * background is often a tile colour, not the palette backdrop
 * (Mega Man 2 stage select: blue tiles, black backdrop), so this
 * reads the finished picture. */
static uint32_t edge_color(const uint32_t *native_256x240, unsigned y0) {
    uint32_t colors[64];
    unsigned counts[64];
    unsigned n = 0;
    for (unsigned y = y0; y < y0 + 8u; y++) {
        for (unsigned x = 0; x < NV_NATIVE_W; x++) {
            uint32_t c = native_256x240[y * NV_NATIVE_W + x] & 0xFFFFFFu;
            unsigned i = 0;
            while (i < n && colors[i] != c) i++;
            if (i == n && n < 64u) { colors[n] = c; counts[n] = 0; n++; }
            if (i < n) counts[i]++;
        }
    }
    unsigned best = 0;
    for (unsigned i = 1; i < n; i++) {
        if (counts[i] > counts[best]) best = i;
    }
    return n ? colors[best] : 0u;
}

/* $410A = $FE: extend the static picture's edge into the band.
 * A repeating tile pattern at the edge (weapon-get's blue tiles)
 * continues in phase. Sparse detail on a plain field (the boss
 * intro's stars) continues as the opposite edge's strip flipped
 * both ways, so the stars carry on without reading as a repeat.
 * Anything else (text, portraits, a building) is never repeated:
 * the band takes the edge colour, as with $FF. */

static bool rows_equal(const uint32_t *native, unsigned a, unsigned b) {
    for (unsigned x = 0; x < NV_NATIVE_W; x++) {
        if ((native[a * NV_NATIVE_W + x] & 0xFFFFFFu) !=
            (native[b * NV_NATIVE_W + x] & 0xFFFFFFu)) return false;
    }
    return true;
}

/* Vertical period of the h rows at y0, or 0. Exact repetition
 * is a tile pattern; text/UI at an edge breaks it. 32 rows are
 * tried first, then 16: weapon-get's bottom pattern is only
 * 16 rows deep before its lower box. */
static unsigned edge_period(const uint32_t *native, unsigned y0,
                            unsigned h) {
    static const unsigned periods[] = {8u, 16u};
    for (unsigned i = 0; i < 2u; i++) {
        unsigned p = periods[i];
        if (p >= h) continue;
        bool ok = true;
        for (unsigned y = y0; y + p < y0 + h && ok; y++) {
            ok = rows_equal(native, y, y + p);
        }
        if (ok) return p;
    }
    return 0u;
}

/* Dominant colour of rows [y0, y0+h) and its share in permille. */
static uint32_t dominant_color(const uint32_t *native, unsigned y0,
                               unsigned h, unsigned *share) {
    uint32_t colors[64];
    unsigned counts[64];
    unsigned n = 0;
    for (unsigned y = y0; y < y0 + h; y++) {
        for (unsigned x = 0; x < NV_NATIVE_W; x++) {
            uint32_t col = native[y * NV_NATIVE_W + x] & 0xFFFFFFu;
            unsigned i = 0;
            while (i < n && colors[i] != col) i++;
            if (i == n && n < 64u) { colors[n] = col; counts[n] = 0; n++; }
            if (i < n) counts[i]++;
        }
    }
    unsigned best = 0;
    for (unsigned i = 1; i < n; i++) {
        if (counts[i] > counts[best]) best = i;
    }
    *share = n ? (counts[best] * 1000u) / (h * NV_NATIVE_W) : 1000u;
    return n ? colors[best] : 0u;
}

static void extend_band(const uint32_t *native, uint32_t *out,
                        unsigned band_y0, unsigned band_h, bool top) {
    unsigned edge_y0 = top ? 0u : NV_NATIVE_H - 32u;
    unsigned period = edge_period(native, edge_y0, 32u);
    if (!period) {
        edge_y0 = top ? 0u : NV_NATIVE_H - 16u;
        period = edge_period(native, edge_y0, 16u);
    }
    if (period) {
        for (unsigned dy = 0; dy < band_h; dy++) {
            int coord = top ? (int)dy - (int)band_h
                            : (int)NV_NATIVE_H + (int)dy;
            unsigned src = edge_y0 +
                (unsigned)(((coord - (int)edge_y0) % (int)period +
                            (int)period) % (int)period);
            memcpy(out + (band_y0 + dy) * NV_MAX_W,
                   native + src * NV_NATIVE_W,
                   NV_NATIVE_W * sizeof(uint32_t));
        }
        return;
    }
    unsigned share, opp_share;
    uint32_t field = dominant_color(native, top ? 0u : NV_NATIVE_H - band_h,
                                    band_h, &share);
    uint32_t opp = dominant_color(native, top ? NV_NATIVE_H - band_h : 0u,
                                  band_h, &opp_share);
    if (share >= 970u && share < 1000u && opp == field && opp_share >= 970u) {
        /* Sparse detail: flipped strip from the opposite edge. */
        for (unsigned dy = 0; dy < band_h; dy++) {
            unsigned src = top ? (NV_NATIVE_H - band_h + dy)
                               : dy;
            for (unsigned x = 0; x < NV_NATIVE_W; x++) {
                out[(band_y0 + dy) * NV_MAX_W + x] =
                    native[src * NV_NATIVE_W + (NV_NATIVE_W - 1u - x)];
            }
        }
        return;
    }
    uint32_t flat = edge_color(native, top ? 0u : NV_NATIVE_H - 8u);
    for (unsigned dy = 0; dy < band_h; dy++) {
        for (unsigned x = 0; x < NV_MAX_W; x++) {
            out[(band_y0 + dy) * NV_MAX_W + x] = flat;
        }
    }
}

void nes_vert_ext_compose(nv_ext_state_t *v,
                          const ww_ppu_t *p,
                          const ww_axrom_t *m,
                          const uint32_t *native_256x240,
                          uint32_t *out_256x344) {
    uint32_t fill = ww_ppu_nes_color(v->bg_color);
    for (unsigned i = 0; i < NV_MAX_W * NV_MAX_H; i++) {
        out_256x344[i] = fill;
    }
    memset(v->bg_opaque, 0, sizeof(v->bg_opaque));

    bool active = ((v->ctrl & NV_CTRL_ENABLE) != 0) && !v->user_force_native;
    if (!active) {
        unsigned yoff = (NV_MAX_H - NV_NATIVE_H) / 2u;
        if (v->bg_auto == 2u) {
            extend_band(native_256x240, out_256x344, 0u, yoff, true);
            extend_band(native_256x240, out_256x344,
                        yoff + NV_NATIVE_H, NV_MAX_H - yoff - NV_NATIVE_H,
                        false);
        } else if (v->bg_auto) {
            uint32_t top = edge_color(native_256x240, 0u);
            uint32_t bot = edge_color(native_256x240, NV_NATIVE_H - 8u);
            for (unsigned y = 0; y < yoff; y++) {
                for (unsigned x = 0; x < NV_MAX_W; x++) out_256x344[y * NV_MAX_W + x] = top;
            }
            for (unsigned y = yoff + NV_NATIVE_H; y < NV_MAX_H; y++) {
                for (unsigned x = 0; x < NV_MAX_W; x++) out_256x344[y * NV_MAX_W + x] = bot;
            }
        }
        for (unsigned y = 0; y < NV_NATIVE_H; y++) {
            memcpy(out_256x344 + (yoff + y) * NV_MAX_W,
                   native_256x240 + y * NV_NATIVE_W,
                   NV_NATIVE_W * sizeof(uint32_t));
        }
        return;
    }

    unsigned hud_h     = (v->hud_mode == 1u || v->hud_mode == 2u) ? v->hud_h : 0u;
    unsigned pf_h      = (v->hud_mode == 1u && v->hud_split <= NV_NATIVE_H) ? v->hud_split : NV_NATIVE_H;
    unsigned pad_top   = v->pad_top;
    unsigned pad_bot   = v->pad_bot;
    if (pad_top + pf_h + pad_bot + hud_h > NV_MAX_H) {
        unsigned avail = (NV_MAX_H > pf_h + hud_h) ? (NV_MAX_H - pf_h - hud_h) : 0u;
        if (pad_top > avail) pad_top = avail;
        pad_bot = avail - pad_top;
    }

    unsigned pf_y0 = (v->hud_mode == 2u) ? (hud_h + pad_top) : pad_top;
    unsigned bot_y0 = pf_y0 + pf_h;
    unsigned hud_y0 = (v->hud_mode == 2u) ? 0u : (bot_y0 + pad_bot);
    uint32_t bg_rgb = ww_ppu_nes_color(p->palette[0]) & 0xFFFFFFu;

    /* 1. Render extended top/bottom BG bands if enabled */
    if (v->ctrl & NV_CTRL_EXT_BG) {
        if (pad_top > 0u) {
            render_ext_band(v, p, m, &v->bg[0], (v->hud_mode == 2u) ? hud_h : 0u, pad_top, false, out_256x344);
        }
        if (pad_bot > 0u) {
            render_ext_band(v, p, m, &v->bg[1], bot_y0, pad_bot, false, out_256x344);
        }
    }

    /* 2. Copy native scrolling playfield */
    for (unsigned y = 0; y < pf_h; y++) {
        if (pf_y0 + y >= NV_MAX_H) break;
        const uint32_t *src = native_256x240 + y * NV_NATIVE_W;
        uint32_t *dst = out_256x344 + (pf_y0 + y) * NV_MAX_W;
        memcpy(dst, src, NV_NATIVE_W * sizeof(uint32_t));
        for (unsigned x = 0; x < NV_NATIVE_W; x++) {
            v->bg_opaque[(pf_y0 + y) * NV_MAX_W + x] = (v->ctrl & NV_CTRL_HW_SPR) ? p->bg_opaque[y * NV_NATIVE_W + x]
                                                     : ((src[x] & 0xFFFFFFu) != bg_rgb) ? 1u : 0u;
        }
    }

    /* 2b. Left edge column over the partial tile the 32-column tile map cannot hold */
    if ((v->ctrl & NV_CTRL_EXT_BG) && v->edge_on) {
        uint16_t pt_base = (p->ctrl & 0x10u) ? 0x1000u : 0x0000u;
        unsigned w  = v->edge_wide ? 8u : 8u - v->edge_fine_x;
        unsigned y0 = (v->hud_mode == 2u) ? hud_h : 0u;
        for (unsigned y = 0; y < pad_top + pf_h + pad_bot && y0 + y < NV_MAX_H; y++) {
            unsigned sy = y + v->edge_fine_y;
            if ((sy >> 3) >= NV_EDGE_ROWS) break;
            for (unsigned x = 0; x < w; x++) {
                unsigned column = (x + v->edge_fine_x) >> 3, px = 7u - ((x + v->edge_fine_x) & 7u);
                uint16_t ta = (uint16_t)(pt_base + v->edge_tiles[column][sy >> 3] * 16u + (sy & 7u));
                uint8_t lo = m->chr_ram[ta & 0x1FFFu], hi = m->chr_ram[(ta + 8u) & 0x1FFFu];
                uint8_t pal = v->edge_attrs[column][sy >> 3];
                uint8_t c = (uint8_t)(((lo >> px) & 1u) | (((hi >> px) & 1u) << 1));
                out_256x344[(y0 + y) * NV_MAX_W + x] = (c == 0u) ? bg_rgb : ww_ppu_nes_color(p->palette[pal * 4u + c]);
                v->bg_opaque[(y0 + y) * NV_MAX_W + x] = (c != 0u) ? 1u : 0u;
            }
        }
    }

    /* 3. Render native OAM sprites across full scrolling playfield + bands */
    bool no_flicker = (v->ctrl & NV_CTRL_NO_FLICKER) != 0;
    unsigned clip_top = (v->hud_mode == 2u) ? hud_h : 0u;
    unsigned clip_bot = bot_y0 + pad_bot;
    ww_ppu_render_sprites_offset(p, m, out_256x344, NV_MAX_W,
                                 (int)pf_y0, clip_top, clip_bot, no_flicker);

    /* 4. Render extended signed-Y sprite queue if enabled */
    if (v->ctrl & NV_CTRL_EXT_SPR) {
        for (uint32_t i = 0; i < v->spr_count; i++) {
            const nv_ext_spr_t *s = &v->spr_queue[(v->ctrl & NV_CTRL_HW_SPR) ? v->spr_count - 1u - i : i];
            const uint8_t *chr = (s->attr & 0x04u) ? v->spr_chr[0]
                               : (s->attr & 0x08u) ? v->spr_chr[1] : NULL;
            const uint8_t *pal = (s->attr & 0x04u) && v->spr_pal_on[0]
                               ? v->spr_pal[0]
                               : (s->attr & 0x08u) && v->spr_pal_on[1]
                               ? v->spr_pal[1] : NULL;
            ww_ppu_render_ext_sprite(p, m, out_256x344, NV_MAX_W,
                                     (int)s->x, (int)s->y + (int)pf_y0,
                                     s->tile, s->attr,
                                     clip_top, clip_bot,
                                     v->bg_opaque, NV_MAX_H, chr, pal);
        }
    }

    /* 5. Copy fixed HUD on top so sprites never bleed over status bar */
    if (v->hud_mode == 1u) {
        for (unsigned y = 0; y < hud_h && (pf_h + y) < NV_NATIVE_H && (hud_y0 + y) < NV_MAX_H; y++) {
            memcpy(out_256x344 + (hud_y0 + y) * NV_MAX_W,
                   native_256x240 + (pf_h + y) * NV_NATIVE_W,
                   NV_NATIVE_W * sizeof(uint32_t));
        }
    } else if (v->hud_mode == 2u) {
        for (unsigned y = 0; y < hud_h && y < NV_NATIVE_H && y < NV_MAX_H; y++) {
            memcpy(out_256x344 + y * NV_MAX_W,
                   native_256x240 + y * NV_NATIVE_W,
                   NV_NATIVE_W * sizeof(uint32_t));
        }
    }
}

static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

bool nes_vert_parse_footer(const uint8_t *buf, size_t len, nv_nesv3_footer_t *out) {
    if (!buf || len < NESV3_FOOTER_SIZE) return false;
    const uint8_t *p = buf + (len - NESV3_FOOTER_SIZE);
    if (memcmp(p, "NESV", 4u) != 0 || p[4] != 3u) return false;
    if (out) {
        memset(out, 0, sizeof(*out));
        memcpy(out->magic, p, 4u);
        out->version = p[4];
        out->flags   = p[5];
        out->vert_w  = rd_le16(p + 6);
        out->vert_h  = rd_le16(p + 8);
        out->pad_top = rd_le16(p + 10);
        out->pad_bot = rd_le16(p + 12);
        out->reserved = rd_le16(p + 14);
        memcpy(out->game_id, p + 16, 32u);
        out->game_id[31] = '\0';
        memcpy(out->src_sha1_prefix, p + 48, 16u);
    }
    return true;
}

void nes_vert_encode_footer(const char *game_id, uint8_t flags,
                            uint16_t vert_w, uint16_t vert_h,
                            uint16_t pad_top, uint16_t pad_bot,
                            const uint8_t sha1_prefix[16],
                            uint8_t out_bytes[NESV3_FOOTER_SIZE]) {
    memset(out_bytes, 0, NESV3_FOOTER_SIZE);
    memcpy(out_bytes, "NESV", 4u);
    out_bytes[4] = 3u;
    out_bytes[5] = flags;
    wr_le16(out_bytes + 6,  vert_w);
    wr_le16(out_bytes + 8,  vert_h);
    wr_le16(out_bytes + 10, pad_top);
    wr_le16(out_bytes + 12, pad_bot);
    if (game_id) {
        size_t n = strlen(game_id);
        if (n > 31u) n = 31u;
        memcpy(out_bytes + 16, game_id, n);
    }
    if (sha1_prefix) {
        memcpy(out_bytes + 48, sha1_prefix, 16u);
    }
}
