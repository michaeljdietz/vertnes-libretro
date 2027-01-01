/* 100% original homebrew 6502 test ROM verifying the game-agnostic nes_vert v3
 * virtual hardware registers ($4100-$4126): VERT_CAPS, tall viewport, bottom HUD split,
 * EXT_BG top & bottom bands, and signed-16-bit-Y EXT_SPR (including negative top-band Y). */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "src/libretro_core.c"

static bool env_fn(unsigned cmd, void *data) { (void)cmd; (void)data; return false; }
static void video_fn(const void *d, unsigned w, unsigned h, size_t p) { (void)d;(void)w;(void)h;(void)p; }
static void audio_s(int16_t l, int16_t r) { (void)l;(void)r; }
static size_t audio_b(const int16_t *d, size_t f) { (void)d; return f; }
static void input_p(void) {}
static int16_t input_s(unsigned p, unsigned d, unsigned i, unsigned id) { (void)p;(void)d;(void)i;(void)id; return 0; }

static void emit(uint8_t *prg, size_t *pc, uint8_t b) { prg[(*pc)++] = b; }
static void emit_sta(uint8_t *prg, size_t *pc, uint16_t addr, uint8_t val) {
    emit(prg, pc, 0xA9); emit(prg, pc, val);
    emit(prg, pc, 0x8D); emit(prg, pc, (uint8_t)(addr & 0xFF)); emit(prg, pc, (uint8_t)(addr >> 8));
}

int main(void) {
    /* Build a minimal 16KB NROM (Mapper 0, CHR-RAM) + NESV v3 trailer */
    size_t rom_len = 16u + 16384u + NESV3_FOOTER_SIZE;
    uint8_t *rom = (uint8_t *)calloc(1, rom_len);
    rom[0] = 'N'; rom[1] = 'E'; rom[2] = 'S'; rom[3] = 0x1A;
    rom[4] = 1; /* 1 x 16KB PRG */
    rom[5] = 0; /* CHR-RAM */
    rom[6] = 0; /* Mapper 0 */

    uint8_t *prg = rom + 16;
    size_t pc = 0; /* Mapped at $8000 */

    /* Read VERT_CAPS ($410B) and store at WRAM $00 */
    emit(prg, &pc, 0xAD); emit(prg, &pc, 0x0B); emit(prg, &pc, 0x41); /* LDA $410B */
    emit(prg, &pc, 0x85); emit(prg, &pc, 0x00);                        /* STA $00 */

    /* Set PPU palette: BG=$0F (black), pal0=$12,$22,$30, pal1=$16,$26,$30, spr0=$16,$28,$30 */
    emit_sta(prg, &pc, 0x2006, 0x3F);
    emit_sta(prg, &pc, 0x2006, 0x00);
    uint8_t pals[20] = {
        0x0F, 0x12, 0x22, 0x30,
        0x0F, 0x16, 0x26, 0x30,
        0x0F, 0x19, 0x29, 0x30,
        0x0F, 0x1C, 0x2C, 0x30,
        0x0F, 0x16, 0x28, 0x30
    };
    for (int i = 0; i < 20; i++) emit_sta(prg, &pc, 0x2007, pals[i]);

    /* Write solid tile #1 in CHR-RAM ($0010..$001F = color 1) and tile #2 ($0020..$002F = color 2) */
    emit_sta(prg, &pc, 0x2006, 0x00);
    emit_sta(prg, &pc, 0x2006, 0x10);
    for (int i = 0; i < 8; i++) emit_sta(prg, &pc, 0x2007, 0xFF);
    for (int i = 0; i < 8; i++) emit_sta(prg, &pc, 0x2007, 0x00);
    for (int i = 0; i < 8; i++) emit_sta(prg, &pc, 0x2007, 0x00);
    for (int i = 0; i < 8; i++) emit_sta(prg, &pc, 0x2007, 0xFF);

    /* Fill nametable rows 24..29 (HUD area) with tile 2 */
    emit_sta(prg, &pc, 0x2006, 0x23);
    emit_sta(prg, &pc, 0x2006, 0x00);
    for (int i = 0; i < 192; i++) emit_sta(prg, &pc, 0x2007, 0x02);

    /* Enable rendering (BG + Sprites) */
    emit_sta(prg, &pc, 0x2000, 0x80);
    emit_sta(prg, &pc, 0x2001, 0x1E);

    /* Configure nes_vert v3 registers */
    emit_sta(prg, &pc, NV_REG_PAD_TOP,   52);
    emit_sta(prg, &pc, NV_REG_PAD_BOT,   52);
    emit_sta(prg, &pc, NV_REG_HUD_MODE,   1);
    emit_sta(prg, &pc, NV_REG_HUD_SPLIT, 188);
    emit_sta(prg, &pc, NV_REG_HUD_H,     52);
    emit_sta(prg, &pc, NV_REG_CTRL, NV_CTRL_ENABLE | NV_CTRL_EXT_SPR | NV_CTRL_NO_FLICKER | NV_CTRL_EXT_BG);

    /* Fill EXT_BG top band (sel=0, row 12 -> right above native y=0) with tile 1, pal 0 (blue) */
    emit_sta(prg, &pc, NV_REG_BG_SEL, 0);
    emit_sta(prg, &pc, NV_REG_BG_X, 0);
    emit_sta(prg, &pc, NV_REG_BG_Y, 6);
    for (int x = 0; x < 32; x++) {
        emit_sta(prg, &pc, NV_REG_BG_ATTR, 0);
        emit_sta(prg, &pc, NV_REG_BG_TILE, 1);
    }

    /* Fill EXT_BG bottom band (sel=1, row 0 -> right below native y=188) with tile 1, pal 1 (red) */
    emit_sta(prg, &pc, NV_REG_BG_SEL, 1);
    emit_sta(prg, &pc, NV_REG_BG_X, 0);
    emit_sta(prg, &pc, NV_REG_BG_Y, 0);
    for (int x = 0; x < 32; x++) {
        emit_sta(prg, &pc, NV_REG_BG_ATTR, 1);
        emit_sta(prg, &pc, NV_REG_BG_TILE, 1);
    }

    /* Emit an EXT_SPR at x=100, y=-20 (0xFFEC — inside top expanded band!) using tile 2, pal 0 */
    emit_sta(prg, &pc, NV_REG_SPR_CLEAR, 0);
    emit_sta(prg, &pc, NV_REG_SPR_X, 100);
    emit_sta(prg, &pc, NV_REG_SPR_Y_LO, 0xEC);
    emit_sta(prg, &pc, NV_REG_SPR_Y_HI, 0xFF);
    emit_sta(prg, &pc, NV_REG_SPR_TILE, 2);
    emit_sta(prg, &pc, NV_REG_SPR_ATTR, 0x00);

    /* Infinite loop */
    uint16_t loop_pc = (uint16_t)(0x8000u + pc);
    emit(prg, &pc, 0x4C); emit(prg, &pc, (uint8_t)(loop_pc & 0xFF)); emit(prg, &pc, (uint8_t)(loop_pc >> 8));

    /* Reset / NMI vectors */
    prg[0x3FFA] = (uint8_t)(loop_pc & 0xFF); prg[0x3FFB] = (uint8_t)(loop_pc >> 8);
    prg[0x3FFC] = 0x00; prg[0x3FFD] = 0x80;
    prg[0x3FFE] = 0x00; prg[0x3FFF] = 0x80;

    /* Append NESV v3 trailer */
    nes_vert_encode_footer("homebrew_vert_test", 0x03u, 256, 344, 52, 52, NULL, rom + 16u + 16384u);

    retro_set_environment(env_fn); retro_set_video_refresh(video_fn);
    retro_set_audio_sample(audio_s); retro_set_audio_sample_batch(audio_b);
    retro_set_input_poll(input_p); retro_set_input_state(input_s);
    retro_init();
    struct retro_game_info gi = { .data = rom, .size = rom_len };
    if (!retro_load_game(&gi)) { fprintf(stderr, "FAIL: retro_load_game\n"); return 1; }
    for (int f = 0; f < 5; f++) retro_run();

    int fail = 0;
    uint8_t caps = g_mapper.wram[0x00];
    uint32_t top_px = g_fb[48u * 256u + 10u] & 0xFFFFFFu;   /* EXT_BG top band (pal 0, c=1 -> $12 blue) */
    uint32_t bot_px = g_fb[244u * 256u + 10u] & 0xFFFFFFu;  /* EXT_BG bot band (pal 1, c=1 -> $16 red) */
    uint32_t spr_px = g_fb[34u * 256u + 102u] & 0xFFFFFFu;  /* EXT_SPR at y=-20 -> fb y=32..39 (spr pal 0, c=2 -> $28 yellow) */
    uint32_t exp_blue   = ww_ppu_nes_color(0x12) & 0xFFFFFFu;
    uint32_t exp_red    = ww_ppu_nes_color(0x16) & 0xFFFFFFu;
    uint32_t exp_yellow = ww_ppu_nes_color(0x28) & 0xFFFFFFu;

    if (caps != 0x03u)       { printf("FAIL: VERT_CAPS=%02X (expected 03)\n", caps); fail++; }
    if (top_px != exp_blue)  { printf("FAIL: top_px=%06X (expected %06X)\n", top_px, exp_blue); fail++; }
    if (bot_px != exp_red)   { printf("FAIL: bot_px=%06X (expected %06X)\n", bot_px, exp_red); fail++; }
    if (spr_px != exp_yellow){ printf("FAIL: spr_px=%06X (expected %06X)\n", spr_px, exp_yellow); fail++; }
    if (g_vert_ext.spr_count != 1u) { printf("FAIL: spr_count=%u\n", g_vert_ext.spr_count); fail++; }

    nv_nesv3_footer_t ftr;
    if (!nes_vert_parse_footer(rom, rom_len, &ftr) || strcmp(ftr.game_id, "homebrew_vert_test") != 0) {
        printf("FAIL: NESV v3 footer parse\n"); fail++;
    }

    /* Letterbox bands: $410A = $FF extends each edge's commonest
     * colour (static screens whose background is a tile colour);
     * a plain colour write turns that off again. */
    {
        static uint32_t native[256 * 240], out[256 * 344];
        for (int i = 0; i < 256 * 240; i++) native[i] = exp_blue;
        for (int y = 232; y < 240; y++)
            for (int x = 0; x < 256; x++) native[y * 256 + x] = exp_red;
        native[0] = exp_yellow; /* minority colour must not win */
        nv_ext_state_t v; nes_vert_ext_reset(&v);
        nes_vert_ext_write(&v, NV_REG_BG_COLOR, 0xFF);
        nes_vert_ext_compose(&v, &g_ppu, &g_mapper, native, out);
        if ((out[0] & 0xFFFFFFu) != exp_blue)  { printf("FAIL: auto top band=%06X\n", out[0] & 0xFFFFFFu); fail++; }
        if ((out[343u * 256u] & 0xFFFFFFu) != exp_red) { printf("FAIL: auto bottom band=%06X\n", out[343u * 256u] & 0xFFFFFFu); fail++; }
        if ((out[52u * 256u + 1u] & 0xFFFFFFu) != exp_blue) { printf("FAIL: native picture moved\n"); fail++; }
        nes_vert_ext_write(&v, NV_REG_BG_COLOR, 0x0F);
        nes_vert_ext_compose(&v, &g_ppu, &g_mapper, native, out);
        if ((out[0] & 0xFFFFFFu) != (ww_ppu_nes_color(0x0F) & 0xFFFFFFu)) {
            printf("FAIL: plain letterbox=%06X\n", out[0] & 0xFFFFFFu); fail++;
        }
    }

    /* $410A = $FE extends the edge itself: a tile pattern
     * continues in phase, sparse stars continue as a flipped
     * strip from the opposite edge, UI at an edge is not
     * repeated (flat edge colour instead). */
    {
        static uint32_t native[256 * 240], out[256 * 344];
        nv_ext_state_t v; nes_vert_ext_reset(&v);
        nes_vert_ext_write(&v, NV_REG_BG_COLOR, 0xFE);
        /* 8-row pattern at both edges, plain middle */
        for (int i = 0; i < 256 * 240; i++) native[i] = exp_blue;
        for (int y = 0; y < 240; y++)
            if (y < 32 || y >= 208)
                for (int x = 0; x < 256; x++)
                    native[y * 256 + x] = ((y % 8) == 0 || (x % 8) == 0)
                        ? exp_yellow : exp_blue;
        nes_vert_ext_compose(&v, &g_ppu, &g_mapper, native, out);
        /* top band last row (native coord -1) = pattern row 7 */
        if ((out[51u * 256u + 1u] & 0xFFFFFFu) != exp_blue ||
            (out[51u * 256u + 0u] & 0xFFFFFFu) != exp_yellow) {
            printf("FAIL: pattern top phase\n"); fail++;
        }
        /* bottom band first row (coord 240) = pattern row 0 */
        if ((out[292u * 256u + 1u] & 0xFFFFFFu) != exp_yellow) {
            printf("FAIL: pattern bottom phase\n"); fail++;
        }
        /* sparse stars on black, both edges */
        for (int i = 0; i < 256 * 240; i++) native[i] = 0;
        native[239u * 256u + 10u] = exp_yellow;  /* bottom-edge star */
        native[0u * 256u + 20u] = exp_yellow;    /* top-edge star */
        nes_vert_ext_compose(&v, &g_ppu, &g_mapper, native, out);
        /* top band adjacent row = bottom edge flipped: x 245 */
        if ((out[51u * 256u + 245u] & 0xFFFFFFu) != exp_yellow) {
            printf("FAIL: star top strip\n"); fail++;
        }
        /* bottom band adjacent row = top edge flipped: x 235 */
        if ((out[292u * 256u + 235u] & 0xFFFFFFu) != exp_yellow) {
            printf("FAIL: star bottom strip\n"); fail++;
        }
        /* UI/text at the edge: no repeat, flat edge colour */
        for (int i = 0; i < 256 * 240; i++) native[i] = exp_blue;
        for (int y = 16; y < 24; y++)
            for (int x = 64; x < 192; x++) native[y * 256 + x] = exp_yellow;
        nes_vert_ext_compose(&v, &g_ppu, &g_mapper, native, out);
        if ((out[0] & 0xFFFFFFu) != exp_blue ||
            (out[51u * 256u + 100u] & 0xFFFFFFu) != exp_blue) {
            printf("FAIL: UI edge repeated\n"); fail++;
        }
    }

    /* Neighbour sprite CHR ($4127-$4129, attr bits 2/3): tiles
     * $A0-$FF from an uploaded overlay bank, not CHR RAM. */
    {
        static uint32_t native[256 * 240], out[256 * 344];
        for (int i = 0; i < 256 * 240; i++) native[i] = 0;
        nv_ext_state_t v; nes_vert_ext_reset(&v);
        nes_vert_ext_write(&v, NV_REG_CTRL, NV_CTRL_ENABLE | NV_CTRL_EXT_SPR);
        /* bank 0 tile $A0 = colour 1, bank 1 tile $A0 = colour 2 */
        nes_vert_ext_write(&v, NV_REG_SPR_CHR_LO, 0);
        nes_vert_ext_write(&v, NV_REG_SPR_CHR_HI, 0);
        for (int i = 0; i < 8; i++) nes_vert_ext_write(&v, NV_REG_SPR_CHR_DATA, 0xFF);
        for (int i = 0; i < 8; i++) nes_vert_ext_write(&v, NV_REG_SPR_CHR_DATA, 0x00);
        nes_vert_ext_write(&v, NV_REG_SPR_CHR_LO, 0);
        nes_vert_ext_write(&v, NV_REG_SPR_CHR_HI, 0x80);
        for (int i = 0; i < 8; i++) nes_vert_ext_write(&v, NV_REG_SPR_CHR_DATA, 0x00);
        for (int i = 0; i < 8; i++) nes_vert_ext_write(&v, NV_REG_SPR_CHR_DATA, 0xFF);
        nes_vert_ext_write(&v, NV_REG_SPR_CLEAR, 0);
        nes_vert_ext_write(&v, NV_REG_SPR_X, 100);
        nes_vert_ext_write(&v, NV_REG_SPR_Y_LO, 0xEC);
        nes_vert_ext_write(&v, NV_REG_SPR_Y_HI, 0xFF);
        nes_vert_ext_write(&v, NV_REG_SPR_TILE, 0xA0);
        nes_vert_ext_write(&v, NV_REG_SPR_ATTR, 0x04);
        nes_vert_ext_write(&v, NV_REG_SPR_X, 120);
        nes_vert_ext_write(&v, NV_REG_SPR_ATTR, 0x08);
        nes_vert_ext_compose(&v, &g_ppu, &g_mapper, native, out);
        /* spr pal 0: colour 1 = $16 red, colour 2 = $28 yellow */
        if ((out[34u * 256u + 102u] & 0xFFFFFFu) != exp_red) {
            printf("FAIL: neighbour CHR bank 0=%06X\n", out[34u * 256u + 102u] & 0xFFFFFFu); fail++;
        }
        if ((out[34u * 256u + 122u] & 0xFFFFFFu) != exp_yellow) {
            printf("FAIL: neighbour CHR bank 1=%06X\n", out[34u * 256u + 122u] & 0xFFFFFFu); fail++;
        }
        /* Neighbour palettes ($412A-$412B): palette 2/3 colours from
         * the bank's 6-byte set, not the current room's. Bank 0 set
         * pal2 = $12 blue..., bank 1 set pal2 colour 2 = $16 red.
         * Sprites use palette 2 (attr bits 0-1 = 2). */
        nes_vert_ext_write(&v, NV_REG_SPR_PAL_ADDR, 0x00);
        nes_vert_ext_write(&v, NV_REG_SPR_PAL_DATA, 0x12);
        for (int i = 0; i < 5; i++) nes_vert_ext_write(&v, NV_REG_SPR_PAL_DATA, 0x0F);
        nes_vert_ext_write(&v, NV_REG_SPR_PAL_ADDR, 0x80);
        nes_vert_ext_write(&v, NV_REG_SPR_PAL_DATA, 0x0F);
        nes_vert_ext_write(&v, NV_REG_SPR_PAL_DATA, 0x16);
        for (int i = 0; i < 4; i++) nes_vert_ext_write(&v, NV_REG_SPR_PAL_DATA, 0x0F);
        nes_vert_ext_write(&v, NV_REG_SPR_CLEAR, 0);
        nes_vert_ext_write(&v, NV_REG_SPR_X, 100);
        nes_vert_ext_write(&v, NV_REG_SPR_ATTR, 0x06); /* bank 0, pal 2 */
        nes_vert_ext_write(&v, NV_REG_SPR_X, 120);
        nes_vert_ext_write(&v, NV_REG_SPR_ATTR, 0x0A); /* bank 1, pal 2 */
        nes_vert_ext_compose(&v, &g_ppu, &g_mapper, native, out);
        if ((out[34u * 256u + 102u] & 0xFFFFFFu) != exp_blue) {
            printf("FAIL: neighbour pal bank 0=%06X\n", out[34u * 256u + 102u] & 0xFFFFFFu); fail++;
        }
        if ((out[34u * 256u + 122u] & 0xFFFFFFu) != exp_red) {
            printf("FAIL: neighbour pal bank 1=%06X\n", out[34u * 256u + 122u] & 0xFFFFFFu); fail++;
        }
    }

    if (fail == 0) {
        printf("HOMEBREW VERT V3 TEST PASS: caps=0x%02X top=%06X bot=%06X neg_y_spr=%06X spr_count=%u footer=%s\n",
               caps, top_px, bot_px, spr_px, g_vert_ext.spr_count, ftr.game_id);
    }
    free(rom);
    return fail;
}
