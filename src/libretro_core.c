#include "libretro.h"
#include "axrom.h"
#include "nes_ppu.h"
#include "nes_cpu.h"
#include "nes_vert_ext.h"
#include <string.h>

#define NTSC_CYCLES_PER_SCANLINE  113u
#define NTSC_VBLANK_CYCLES       2273u

static retro_environment_t        g_env   = NULL;
static retro_video_refresh_t      g_video = NULL;
static retro_audio_sample_t       g_audio = NULL;
static retro_audio_sample_batch_t g_audio_batch = NULL;
static retro_input_poll_t         g_input_poll  = NULL;
static retro_input_state_t        g_input_state = NULL;

static ww_axrom_t     g_mapper;
static ww_ppu_t       g_ppu;
static ww_cpu_t       g_cpu;
static nv_ext_state_t g_vert_ext;
static uint32_t       g_native_fb[NV_NATIVE_W * NV_NATIVE_H];
static uint32_t       g_fb[NV_MAX_W * NV_MAX_H];
static int16_t        g_audio_buf[735 * 2];
static bool           g_toggle_latch = false;
static bool           g_view_flip = true;   /* option nesvert_view_flip */
static uint16_t       g_geom_w = NV_DEF_VERT_W;
static uint16_t       g_geom_h = NV_DEF_VERT_H;

void retro_set_environment(retro_environment_t cb) {
    /* First value listed is the default. */
    static const struct retro_variable vars[] = {
        { "nesvert_view_flip", "Select + Up flips tall/original view; enabled|disabled" },
        { NULL, NULL }
    };
    g_env = cb;
    if (g_env) g_env(RETRO_ENVIRONMENT_SET_VARIABLES, (void *)vars);
}

static void read_options(void) {
    struct retro_variable var = { "nesvert_view_flip", NULL };
    g_view_flip = true;
    if (g_env && g_env(RETRO_ENVIRONMENT_GET_VARIABLE, &var) && var.value)
        g_view_flip = strcmp(var.value, "disabled") != 0;
    /* Without the shortcut there would be no way back from the original view. */
    if (!g_view_flip) g_vert_ext.user_force_native = false;
}
void retro_set_video_refresh(retro_video_refresh_t cb)           { g_video = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb)             { g_audio = cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { g_audio_batch = cb; }
void retro_set_input_poll(retro_input_poll_t cb)                 { g_input_poll = cb; }
void retro_set_input_state(retro_input_state_t cb)               { g_input_state = cb; }

unsigned retro_api_version(void) { return RETRO_API_VERSION; }

void retro_get_system_info(struct retro_system_info *info) {
    memset(info, 0, sizeof(*info));
    info->library_name     = "NES Vertical v3 (Game-Agnostic)";
    info->library_version  = "3.0.10-nesvert";
    info->valid_extensions = "nes|nesv";
    info->need_fullpath    = false;
    info->block_extract    = false;
}

void retro_get_system_av_info(struct retro_system_av_info *info) {
    memset(info, 0, sizeof(*info));
    info->geometry.base_width   = g_geom_w;
    info->geometry.base_height  = g_geom_h;
    info->geometry.max_width    = NV_MAX_W;
    info->geometry.max_height   = NV_MAX_H;
    info->geometry.aspect_ratio = (float)g_geom_w / (float)g_geom_h;
    info->timing.fps            = 60.0988;
    info->timing.sample_rate    = 44100.0;
}

void retro_init(void) {
    nes_vert_ext_reset(&g_vert_ext);
    memset(g_native_fb, 0, sizeof(g_native_fb));
    memset(g_fb, 0, sizeof(g_fb));
}

void retro_deinit(void) { }

void retro_set_controller_port_device(unsigned port, unsigned device) {
    (void)port; (void)device;
}

void retro_reset(void) {
    nes_vert_ext_reset(&g_vert_ext);
    if (g_mapper.rom_loaded) {
        ww_axrom_reset(&g_mapper);
        ww_ppu_reset(&g_ppu);
        ww_cpu_init(&g_cpu, &g_mapper, &g_ppu);
        g_cpu.vert_ext = &g_vert_ext;
    }
}

static uint8_t poll_nes_pad1(void) {
    if (!g_input_state) return 0;
    uint8_t s = 0;
    if (g_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A))      s |= 1u << 0;
    if (g_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B))      s |= 1u << 1;
    if (g_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_SELECT)) s |= 1u << 2;
    if (g_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_START))  s |= 1u << 3;
    if (g_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP))     s |= 1u << 4;
    if (g_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_DOWN))   s |= 1u << 5;
    if (g_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT))   s |= 1u << 6;
    if (g_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_RIGHT))  s |= 1u << 7;
    return s;
}

void retro_run(void) {
    bool options_changed = false;
    if (g_env && g_env(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &options_changed) && options_changed) read_options();
    if (g_input_poll) g_input_poll();
    uint8_t pad = poll_nes_pad1();
    g_cpu.pad1_state = pad;

    /* Cabinet shortcut: SELECT + UP toggles vertical extension vs native centered.
     * The game gets both buttons either way. Option nesvert_view_flip turns it off. */
    bool chord = ((pad & 0x14u) == 0x14u);
    if (g_view_flip && chord && !g_toggle_latch) {
        g_vert_ext.user_force_native = !g_vert_ext.user_force_native;
    }
    g_toggle_latch = chord;

    if (g_mapper.rom_loaded) {
        ww_ppu_set_vblank(&g_ppu, false);
        g_cpu.free_cycles = 0;
        int spr0_y = (int)g_mapper.oam[0] + 1;
        bool hit_done = false;
        ww_ppu_t play_snap = g_ppu;
        uint8_t line_ctrl[240];

        for (int sl = 0; sl < 240; sl++) {
            if (!hit_done && (g_ppu.mask & 0x18u) == 0x18u && sl >= spr0_y && spr0_y < 240) {
                g_ppu.status |= 0x40u;
                hit_done = true;
            }
            if (sl == 100) {
                play_snap = g_ppu;
            }
            line_ctrl[sl] = g_ppu.ctrl;
            ww_ppu_render_scanline(&g_ppu, &g_mapper, sl, g_native_fb + (unsigned)sl * NV_NATIVE_W);
            ww_cpu_run_cycles(&g_cpu, NTSC_CYCLES_PER_SCANLINE);
        }

        if (!(g_vert_ext.ctrl & NV_CTRL_ENABLE) || g_vert_ext.user_force_native) {
            /* The game can switch sprite pattern tables mid-frame (title and high-score pages),
             * so draw each run of scanlines with the PPUCTRL value it was displayed with. */
            ww_ppu_t spr_snap = play_snap;
            for (unsigned y0 = 0; y0 < NV_NATIVE_H; ) {
                unsigned y1 = y0 + 1u;
                while (y1 < NV_NATIVE_H && line_ctrl[y1] == line_ctrl[y0]) y1++;
                spr_snap.ctrl = line_ctrl[y0];
                ww_ppu_render_sprites_offset(&spr_snap, &g_mapper, g_native_fb, NV_NATIVE_W, 0, y0, y1, true);
                y0 = y1;
            }
        }
        if (g_vert_ext.ctrl & NV_CTRL_HW_SPR) {
            /* play_snap is from line 100: below it the background map is still last frame's */
            memcpy(play_snap.bg_opaque, g_ppu.bg_opaque, sizeof(play_snap.bg_opaque));
            play_snap.hide_line = 240u;
        }
        nes_vert_ext_compose(&g_vert_ext, &play_snap, &g_mapper, g_native_fb, g_fb);

        ww_ppu_set_vblank(&g_ppu, true);
        if (g_ppu.ctrl & 0x80u) {
            ww_cpu_nmi(&g_cpu);
        }
        int vb_left = (int)NTSC_VBLANK_CYCLES;
        uint32_t turbo_budget = 500000u;
        while (vb_left > 0) {
            int step = (vb_left > 16) ? 16 : vb_left;
            ww_cpu_run_cycles(&g_cpu, (uint32_t)step);
            if (g_vert_ext.turbo == 1u && turbo_budget > 0u) {
                turbo_budget = (turbo_budget > (uint32_t)step) ? (turbo_budget - (uint32_t)step) : 0u;
            } else {
                vb_left -= step;
            }
        }
        g_vert_ext.turbo = 0u;
    }

    if (g_audio_batch && g_mapper.rom_loaded) {
        size_t frames = ww_apu_mix_frame(&g_cpu.apu, g_audio_buf, 735);
        g_audio_batch(g_audio_buf, frames);
    }
    if (g_video) {
        g_video(g_fb, NV_MAX_W, NV_MAX_H, NV_MAX_W * sizeof(uint32_t));
    }
}

bool retro_load_game(const struct retro_game_info *game) {
    if (g_env) {
        enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_XRGB8888;
        g_env(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt);
    }
    if (!game || !game->data || game->size == 0) return false;
    const uint8_t *buf = (const uint8_t *)game->data;
    const char *err = NULL;
    if (!ww_axrom_load_ines(&g_mapper, buf, game->size, &err)) {
        return false;
    }

    nes_vert_ext_reset(&g_vert_ext);
    nv_nesv3_footer_t ftr;
    if (nes_vert_parse_footer(buf, game->size, &ftr)) {
        g_geom_w = (ftr.vert_w > 0u && ftr.vert_w <= NV_MAX_W) ? ftr.vert_w : NV_DEF_VERT_W;
        g_geom_h = (ftr.vert_h > 0u && ftr.vert_h <= NV_MAX_H) ? ftr.vert_h : NV_DEF_VERT_H;
        g_vert_ext.pad_top = (ftr.pad_top <= NV_MAX_PAD) ? (uint8_t)ftr.pad_top : NV_DEF_PAD_TOP;
        g_vert_ext.pad_bot = (ftr.pad_bot <= NV_MAX_PAD) ? (uint8_t)ftr.pad_bot : NV_DEF_PAD_BOT;
    } else {
        g_geom_w = NV_DEF_VERT_W;
        g_geom_h = NV_DEF_VERT_H;
    }

    ww_ppu_reset(&g_ppu);
    ww_cpu_init(&g_cpu, &g_mapper, &g_ppu);
    g_cpu.vert_ext = &g_vert_ext;
    read_options();
    return true;
}

bool retro_load_game_special(unsigned game_type, const struct retro_game_info *info, size_t num_info) {
    (void)game_type; (void)info; (void)num_info;
    return false;
}

void retro_unload_game(void) {
    memset(&g_mapper, 0, sizeof(g_mapper));
    nes_vert_ext_reset(&g_vert_ext);
}

unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
void *retro_get_memory_data(unsigned id) { return (id == RETRO_MEMORY_SYSTEM_RAM) ? g_mapper.wram : NULL; }
size_t retro_get_memory_size(unsigned id) { return (id == RETRO_MEMORY_SYSTEM_RAM) ? sizeof(g_mapper.wram) : 0; }
size_t retro_serialize_size(void) { return 0; }
bool   retro_serialize(void *d, size_t s) { (void)d; (void)s; return false; }
bool   retro_unserialize(const void *d, size_t s) { (void)d; (void)s; return false; }
void   retro_cheat_reset(void) {}
void   retro_cheat_set(unsigned i, bool e, const char *c) { (void)i; (void)e; (void)c; }
