#ifndef NES_VERT_EXT_H
#define NES_VERT_EXT_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "axrom.h"
#include "nes_ppu.h"

#define NV_NATIVE_W       256u
#define NV_NATIVE_H       240u
#define NV_MAX_W          256u
#define NV_MAX_H          344u
#define NV_DEF_VERT_W     256u
#define NV_DEF_VERT_H     344u
#define NV_DEF_PAD_TOP     52u
#define NV_DEF_PAD_BOT     52u
#define NV_MAX_PAD        112u

#define NV_EXT_BG_COLS     32u
#define NV_EXT_BG_ROWS     14u   /* 14 * 8 = 112 px max per band */
#define NV_EXT_SPR_MAX    128u
#define NV_EDGE_ROWS       44u   /* (344 + 7) / 8 rounded up: one tile column over the whole tall view */

#define NV_CAPS_VERSION   0x03u

/* $4100-$410B Control */
#define NV_REG_CTRL        0x4100u
#define NV_REG_OUT_W_LO    0x4101u
#define NV_REG_OUT_W_HI    0x4102u
#define NV_REG_OUT_H_LO    0x4103u
#define NV_REG_OUT_H_HI    0x4104u
#define NV_REG_PAD_TOP     0x4105u
#define NV_REG_PAD_BOT     0x4106u
#define NV_REG_HUD_MODE    0x4107u
#define NV_REG_HUD_SPLIT   0x4108u
#define NV_REG_HUD_H       0x4109u
#define NV_REG_BG_COLOR    0x410Au  /* NES colour for the letterbox bands; $FF (v3.0.8)
                                     * extends the picture's own edge colour instead:
                                     * each band takes the commonest colour of the
                                     * native picture's nearest 8 rows. $FE (v3.0.9)
                                     * extends the edge itself: a repeating tile
                                     * pattern continues in phase, sparse detail on
                                     * a field (stars) continues as a flipped strip
                                     * from the opposite edge, anything else takes
                                     * the edge colour. Any other write turns the
                                     * extension off again. */
#define NV_REG_CAPS        0x410Bu
#define NV_REG_TURBO       0x410Eu  /* 1=pause PPU/VBlank cycle timer for coprocessor routine
                                     * 2=every instruction is free, anywhere in the frame (v3.0.4) */

#define NV_CTRL_ENABLE     0x01u
#define NV_CTRL_EXT_SPR    0x02u
#define NV_CTRL_NO_FLICKER 0x04u
#define NV_CTRL_EXT_BG     0x08u
#define NV_CTRL_LOCK       0x10u
#define NV_CTRL_HW_SPR     0x20u    /* v3.0.4: sprites as on the console: the first in the queue is in front,
                                     * "behind" means behind real background dots, and line 240 on is hidden */

/* $4110-$4117 Extended BG Surface
 * $4110 selects: 0 = top band, 1 = bottom band, 2 = left edge column (v3.0.2).
 * The NES shows 256 + fine_x pixels of a 256-pixel-wide tile map, so the first
 * partial column always holds the wrong tiles. Surface 2 is one tile column
 * covering the whole tall view; it is drawn over x = 0 .. 7 - (fine_x & 7).
 * Writing $4115 with surface 2 selected turns it on, $4117 bit 2 turns it off.
 * Older cores treat 2 as 0, so write surface 2 before surface 0.
 * v3.0.6: 3 = the column to the right of it. Once written, both together cover x = 0 .. 7
 * always. For games that hide the left 8 pixels ($2001 bit 1) and already load the next
 * column there. Write 3, then 2, then the bands: older cores take 3 for 1 or 0. */
#define NV_REG_BG_SEL      0x4110u
#define NV_REG_BG_X        0x4111u
#define NV_REG_BG_Y        0x4112u
#define NV_REG_BG_TILE     0x4113u
#define NV_REG_BG_ATTR     0x4114u
#define NV_REG_BG_FINE_X   0x4115u
#define NV_REG_BG_FINE_Y   0x4116u
#define NV_REG_BG_CLEAR    0x4117u

/* $4120-$4126 Extended Sprite Queue */
#define NV_REG_SPR_CLEAR   0x4120u
#define NV_REG_SPR_X       0x4121u
#define NV_REG_SPR_Y_LO    0x4122u
#define NV_REG_SPR_Y_HI    0x4123u
#define NV_REG_SPR_TILE    0x4124u
#define NV_REG_SPR_ATTR    0x4125u
#define NV_REG_SPR_COUNT   0x4126u
/* $4127-$4129 Neighbour sprite CHR (v3.0.10): two 1.5 KB banks holding
 * sprite tiles $A0-$FF from a neighbouring room's enemy CHR overlay, so
 * live enemies in the bands draw with their own tiles. $4127/$4128 set
 * the write address (low, then high bits 0-2 plus bank in bit 7);
 * writing $4129 stores a byte and advances. Extended sprites with attr
 * bit 2 use bank 0, bit 3 bank 1, for tiles $A0-$FF only. */
#define NV_REG_SPR_CHR_LO  0x4127u
#define NV_REG_SPR_CHR_HI  0x4128u
#define NV_REG_SPR_CHR_DATA 0x4129u
#define NV_SPR_CHR_SIZE    1536u
/* $412A-$412B Neighbour sprite palettes (v3.0.11): the 6-byte sprite
 * palette 2-3 sets of the neighbouring rooms, matching the CHR banks
 * above (bank 0 = room above, bank 1 = room below). $412A selects
 * bank in bit 7 and byte index 0-5 in bits 0-2 (palette 2 colours
 * 1-3, then palette 3 colours 1-3); writing $412B stores a NES
 * colour and advances the index. Extended sprites with attr bit 2/3
 * and palette 2/3 then draw with that bank's colours instead of the
 * current room's; palettes 0/1 are shared. A bank that was never
 * written keeps the current room's colours, so older games and
 * games that don't ask are unchanged. */
#define NV_REG_SPR_PAL_ADDR 0x412Au
#define NV_REG_SPR_PAL_DATA 0x412Bu

typedef struct {
    int16_t x;
    int16_t y;      /* Signed Y relative to native playfield y=0 */
    uint8_t tile;
    uint8_t attr;
} nv_ext_spr_t;

typedef struct {
    uint8_t tiles[NV_EXT_BG_ROWS][NV_EXT_BG_COLS];
    uint8_t attrs[NV_EXT_BG_ROWS][NV_EXT_BG_COLS];
    uint8_t fine_x;
    uint8_t fine_y;
} nv_ext_bg_t;

typedef struct {
    /* Control registers */
    uint8_t  ctrl;
    uint16_t out_w;
    uint16_t out_h;
    uint8_t  pad_top;
    uint8_t  pad_bot;
    uint8_t  hud_mode;    /* 0=none, 1=bottom fixed, 2=top fixed */
    uint8_t  hud_split;   /* Scanline separating playfield & HUD */
    uint8_t  hud_h;
    uint8_t  bg_color;
    uint8_t  bg_auto;    /* 0 = plain colour, 1 = extend edge colour ($410A = $FF),
                          * 2 = extend the edge pattern/detail ($410A = $FE) */
    uint8_t  turbo;

    /* Extended BG write cursor & buffers (0=top, 1=bottom) */
    uint8_t     bg_sel;
    uint8_t     bg_x;
    uint8_t     bg_y;
    nv_ext_bg_t bg[2];
    uint8_t     edge_on;
    uint8_t     edge_fine_x;
    uint8_t     edge_fine_y;
    uint8_t     edge_wide;      /* the second column is in use too */
    uint8_t     edge_tiles[2][NV_EDGE_ROWS];
    uint8_t     edge_attrs[2][NV_EDGE_ROWS];

    /* Extended sprite staging & queue */
    uint8_t      spr_stage_x;
    uint8_t      spr_stage_y_lo;
    uint8_t      spr_stage_y_hi;
    uint8_t      spr_stage_tile;
    nv_ext_spr_t spr_queue[NV_EXT_SPR_MAX];
    uint32_t     spr_count;
    uint8_t spr_chr[2][NV_SPR_CHR_SIZE];
    uint16_t spr_chr_addr;
    uint8_t spr_chr_bank;
    uint8_t spr_pal[2][6];
    uint8_t spr_pal_on[2];
    uint8_t spr_pal_addr;   /* bank in bit 7, index 0-5 in bits 0-2 */

    /* Per-pixel BG opacity mask for extended sprite priority */
    uint8_t      bg_opaque[NV_MAX_W * NV_MAX_H];
    bool         user_force_native;
} nv_ext_state_t;

void    nes_vert_ext_reset(nv_ext_state_t *v);
uint8_t nes_vert_ext_read(const nv_ext_state_t *v, uint16_t addr);
void    nes_vert_ext_write(nv_ext_state_t *v, uint16_t addr, uint8_t val);
void    nes_vert_ext_compose(nv_ext_state_t *v,
                             const ww_ppu_t *p,
                             const ww_axrom_t *m,
                             const uint32_t *native_256x240,
                             uint32_t *out_256x344);

/* NESV v3 64-byte trailer helper (metadata only — geometry/aspect ratio) */
#define NESV3_FOOTER_SIZE 64u
typedef struct {
    char     magic[4];
    uint8_t  version;
    uint8_t  flags;
    uint16_t vert_w;
    uint16_t vert_h;
    uint16_t pad_top;
    uint16_t pad_bot;
    uint16_t reserved;
    char     game_id[32];
    uint8_t  src_sha1_prefix[16];
} nv_nesv3_footer_t;

bool nes_vert_parse_footer(const uint8_t *buf, size_t len, nv_nesv3_footer_t *out);
void nes_vert_encode_footer(const char *game_id, uint8_t flags,
                            uint16_t vert_w, uint16_t vert_h,
                            uint16_t pad_top, uint16_t pad_bot,
                            const uint8_t sha1_prefix[16],
                            uint8_t out_bytes[NESV3_FOOTER_SIZE]);

#endif
