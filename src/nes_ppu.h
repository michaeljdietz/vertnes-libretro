#ifndef WW_NES_PPU_H
#define WW_NES_PPU_H

#include <stdint.h>
#include <stdbool.h>
#include "axrom.h"

typedef struct {
    uint8_t  ctrl;         /* $2000 */
    uint8_t  mask;         /* $2001 */
    uint8_t  status;       /* $2002 */
    uint8_t  oam_addr;     /* $2003 */
    uint8_t  scroll_x;     /* $2005 first write */
    uint8_t  scroll_y;     /* $2005 second write */
    uint16_t vram_addr;    /* $2006 internal v */
    uint16_t temp_addr;    /* internal t */
    uint8_t  fine_x;       /* internal x (0..7) */
    bool     write_latch;  /* internal w */
    uint8_t  data_buf;     /* $2007 read buffer */
    uint8_t  palette[32];  /* $3F00-$3F1F */
    uint8_t  bg_opaque[256 * 240];
    uint16_t frame_scroll; /* MMC1: scroll position latched at the first line */
    uint8_t  frame_fine_x;
    uint8_t  hide_line;    /* sprites from this line on are off screen; 0 = 248 */
} ww_ppu_t;

void     ww_ppu_reset(ww_ppu_t *p);
uint8_t  ww_ppu_read_reg(ww_ppu_t *p, ww_axrom_t *m, uint16_t addr);
void     ww_ppu_write_reg(ww_ppu_t *p, ww_axrom_t *m, uint16_t addr, uint8_t val);
void     ww_ppu_set_vblank(ww_ppu_t *p, bool active);
void     ww_ppu_render_scanline(ww_ppu_t *p, const ww_axrom_t *m, int sl, uint32_t *row_dst);
void     ww_ppu_render_sprites(const ww_ppu_t *p, const ww_axrom_t *m, uint32_t *dst, unsigned stride, unsigned max_y);
void     ww_ppu_render_sprites_offset(const ww_ppu_t *p, const ww_axrom_t *m,
                                      uint32_t *dst, unsigned stride,
                                      int y_offset, unsigned min_y, unsigned max_y,
                                      bool use_bg_priority);
void     ww_ppu_render_ext_sprite(const ww_ppu_t *p, const ww_axrom_t *m,
                                  uint32_t *dst, unsigned stride,
                                  int sx, int sy_screen, uint8_t tile, uint8_t attr,
                                  unsigned min_y, unsigned max_y,
                                  const uint8_t *bg_opaque_mask, unsigned mask_h,
                                  const uint8_t *chr_overlay,
                                  const uint8_t *pal_overlay);
void     ww_ppu_render_native(ww_ppu_t *p, const ww_axrom_t *m, uint32_t *dst_xrgb, unsigned stride_px);
uint32_t ww_ppu_nes_color(uint8_t idx);

#endif
