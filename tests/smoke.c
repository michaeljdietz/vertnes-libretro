/* smoke CORE : loads a finished build the way RetroArch does and runs a tiny program made here (no game needed): colors, sound with fading and ending notes.
 * Every build has to give the same number */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "libretro.h"
#ifdef _WIN32
#include <windows.h>
#define OPEN(p) (void*)LoadLibraryA(p)
#define SYM(h,n) (void*)GetProcAddress((HMODULE)(h),n)
#else
#include <dlfcn.h>
#define OPEN(p) dlopen(p, RTLD_NOW)
#define SYM(h,n) dlsym(h,n)
#endif
static uint64_t hp = 1469598103934665603ull, hs = 1469598103934665603ull; static unsigned pics, loud; static unsigned long samples;
static uint64_t add(uint64_t h, const void *d, size_t n) { const uint8_t *p = d; while (n--) h = (h ^ *p++) * 1099511628211ull; return h; }
static bool env(unsigned c, void *d) { (void)d; return c == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT; }
static void vid(const void *d, unsigned w, unsigned h, size_t pitch) { unsigned y, x; if (!d) return; pics++; for (y = 0; y < h; y++) for (x = 0; x < w; x++) hp = add(hp, (const uint8_t *)d + y * pitch + x * 4, 3); }
static void one(int16_t l, int16_t r) { int16_t b[2] = {l, r}; hs = add(hs, b, 4); samples++; if (l > 500 || l < -500) loud++; }
static size_t many(const int16_t *d, size_t n) { size_t i; for (i = 0; i < n; i++) one(d[i * 2], d[i * 2 + 1]); return n; }
static void poll(void) {} static int16_t in(unsigned a, unsigned b, unsigned c, unsigned d) { (void)a; (void)b; (void)c; (void)d; return 0; }
static const uint8_t code[] = {
    0x78,0xD8,0xA2,0xFF,0x9A,0xA9,0x40,0x8D,0x17,0x40,0xA9,0x0F,0x8D,0x15,0x40,0xA2,0x00,       /* sound on */
    /* 8011 loop: wait for the next picture */ 0x2C,0x02,0x20,0x10,0xFB, 0xE8, 0xAD,0x02,0x20,
    0xA9,0x3F,0x8D,0x06,0x20,0xA9,0x00,0x8D,0x06,0x20,0x8A,0x4A,0x4A,0x29,0x3F,0x8D,0x07,0x20,       /* background color = counter / 4 */
    0xA9,0x3F,0x8D,0x06,0x20,0xA9,0x00,0x8D,0x06,0x20,
    0x8A,0x29,0x1F,0xD0,0xD8,                                                                          /* every 32 pictures a note */
    0xA9,0x84,0x8D,0x00,0x40,0xA9,0x8A,0x8D,0x01,0x40,0x8A,0x8D,0x02,0x40,0xA9,0x19,0x8D,0x03,0x40,
    0xA9,0x18,0x8D,0x08,0x40,0x8A,0x8D,0x0A,0x40,0xA9,0x21,0x8D,0x0B,0x40,0xA9,0x03,0x8D,0x0C,0x40,0xA9,0x05,0x8D,0x0E,0x40,0xA9,0x18,0x8D,0x0F,0x40,
    0x4C,0x11,0x80 };
#define GET(n) __typeof__(n) *p_##n = (__typeof__(n) *)SYM(h, #n); if (!p_##n) { printf("%s is missing\n", #n); return 1; }
int main(int c, char **v) {
    static uint8_t rom[16 + 32768 + 0]; struct retro_game_info g; struct retro_system_info si; int i; void *h = c > 1 ? OPEN(v[1]) : NULL;
    if (!h) { printf("could not load %s\n", c > 1 ? v[1] : "?"); return 1; }
    GET(retro_set_environment) GET(retro_set_video_refresh) GET(retro_set_audio_sample) GET(retro_set_audio_sample_batch) GET(retro_set_input_poll) GET(retro_set_input_state) GET(retro_init) GET(retro_load_game) GET(retro_run) GET(retro_get_system_info) GET(retro_unload_game) GET(retro_deinit)
    memcpy(rom, "NES\x1a", 4); rom[4] = 2; rom[6] = 0x70; memcpy(rom + 16, code, sizeof code); rom[16 + 0x7FFC] = 0x00; rom[16 + 0x7FFD] = 0x80; rom[16 + 0x7FFA] = 0x00; rom[16 + 0x7FFB] = 0x80;
    p_retro_get_system_info(&si); p_retro_set_environment(env); p_retro_set_video_refresh(vid); p_retro_set_audio_sample(one); p_retro_set_audio_sample_batch(many); p_retro_set_input_poll(poll); p_retro_set_input_state(in); p_retro_init();
    memset(&g, 0, sizeof g); g.path = "smoke.nes"; g.data = rom; g.size = sizeof rom; if (!p_retro_load_game(&g)) { printf("the test program did not load\n"); return 1; }
    for (i = 0; i < 600; i++) p_retro_run();
    p_retro_unload_game(); p_retro_deinit(); printf("%s: %u pictures %016llx, %lu sound samples (%u loud) %016llx\n", si.library_version, pics, (unsigned long long)hp, samples, loud, (unsigned long long)hs); return 0;
}
