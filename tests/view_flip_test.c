/* view_flip_test - the option nesvert_view_flip, with the vertical Ironsword.
 *   cc -O2 -Iinclude -o view_flip_test tests/view_flip_test.c -ldl
 *   ./view_flip_test ./nes_vert_libretro.so "Ironsword (Vert).nes" */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dlfcn.h>
#include "libretro.h"
static uint8_t btn[16], rom[1 << 20]; static uint32_t fb[256 * 344];
static const char *opt; static bool changed; static int announced, bad;
static bool env(unsigned c, void *d) {
    if (c == RETRO_ENVIRONMENT_SET_VARIABLES) {
        const struct retro_variable *v = d;
        announced = v[0].key && !strcmp(v[0].key, "nesvert_view_flip") && strstr(v[0].value, "; enabled|disabled") && !v[1].key;
        return true;
    }
    if (c == RETRO_ENVIRONMENT_GET_VARIABLE) { struct retro_variable *v = d; v->value = (opt && !strcmp(v->key, "nesvert_view_flip")) ? opt : NULL; return v->value != NULL; }
    if (c == RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE) { *(bool *)d = changed; changed = false; return true; }
    return c == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT;
}
static void vid(const void *d, unsigned w, unsigned h, size_t p) { for (unsigned y = 0; y < h; y++) memcpy(fb + y * 256u, (const uint8_t *)d + y * p, w * 4u); }
static size_t audb(const int16_t *d, size_t f) { (void)d; return f; }
static void poll_(void) { }
static int16_t inp(unsigned p, unsigned d, unsigned i, unsigned id) { (void)d; (void)i; return p == 0 && id < 16 ? btn[id] : 0; }
static void (*run)(void); static bool (*load)(const struct retro_game_info *); static void (*unload)(void); static uint8_t *ram; static struct retro_game_info g;
enum { B = 0, SEL = 2, START = 3, UP = 4, DOWN = 5, A = 8 };
static void frames(int n, int b1, int b2) { while (n--) { memset(btn, 0, 16); if (b1 >= 0) btn[b1] = 1; if (b2 >= 0) btn[b2] = 1; run(); } }
static void check(const char *what, int ok) { printf("%-66s %s\n", what, ok ? "ok" : "WRONG"); bad += !ok; }
static int original_view(void) { /* the original view leaves 52 plain lines above and below */
    for (int y = 0; y < 52; y++) for (int x = 0; x < 256; x++) if (((fb[y * 256 + x] ^ fb[0]) | (fb[(343 - y) * 256 + x] ^ fb[0])) & 0xFFFFFFu) return 0;
    return 1;
}
static int in_play(void) { return ram[0x452] == 0x66 && ram[0x453] == 0xBA; }
static int spell_screen(void) { return (ram[0x452] == 0xE8 || ram[0x452] == 0xDE) && ram[0x453] == 0xB4; } /* without, with spells */
static uint32_t sum(void) { uint32_t s = 0; for (int i = 0; i < 256 * 344; i++) s = s * 31u + fb[i]; return s; }
static void begin(const char *o) {
    opt = o; changed = false; load(&g);
    for (int i = 0; i < 1500 && !(in_play() && i > 700); i++) frames(1, (i >= 450 && i < 600 && i % 60 < 4) ? START : -1, -1);
    frames(60, -1, -1); ram[0x454] = ram[0x456] = ram[0x457] = 3; /* own a few spells */
}
/* open the spell screen, push up while Select is still held, take the spell */
static void spell_visit(int *opened, int *moved, int *back) {
    uint32_t s; frames(20, SEL, -1); frames(100, SEL, -1); *opened = spell_screen(); s = sum();
    frames(6, SEL, UP); frames(30, SEL, -1); *moved = sum() != s;
    frames(6, SEL, DOWN); frames(30, -1, -1);
    frames(4, A, -1); for (int i = 0; i < 400 && !in_play(); i++) frames(1, -1, -1); frames(60, -1, -1); *back = in_play();
}
int main(int c, char **v) {
    if (c < 3) return 2;
    void *h = dlopen(v[1], RTLD_NOW); if (!h) { fprintf(stderr, "%s\n", dlerror()); return 2; }
    FILE *f = fopen(v[2], "rb"); if (!f) { perror(v[2]); return 2; } g.size = fread(rom, 1, sizeof rom, f); g.data = rom; fclose(f);
#define SYM(t, n) ((t)dlsym(h, n))
    SYM(void (*)(retro_environment_t), "retro_set_environment")(env); SYM(void (*)(retro_video_refresh_t), "retro_set_video_refresh")(vid);
    SYM(void (*)(retro_audio_sample_batch_t), "retro_set_audio_sample_batch")(audb); SYM(void (*)(retro_input_poll_t), "retro_set_input_poll")(poll_);
    SYM(void (*)(retro_input_state_t), "retro_set_input_state")(inp); SYM(void (*)(void), "retro_init")();
    run = SYM(void (*)(void), "retro_run"); load = SYM(bool (*)(const struct retro_game_info *), "retro_load_game"); unload = SYM(void (*)(void), "retro_unload_game");
    ram = SYM(uint8_t *(*)(unsigned), "retro_get_memory_data")(RETRO_MEMORY_SYSTEM_RAM);
    struct retro_system_info si; SYM(void (*)(struct retro_system_info *), "retro_get_system_info")(&si); printf("%s, %s\n", si.library_name, si.library_version);
    int o, m, b;
    check("option announced: nesvert_view_flip, enabled|disabled", announced);
    check("library name unchanged", !strcmp(si.library_name, "NES Vertical v3 (Game-Agnostic)"));

    begin(NULL); check("no answer from the frontend: tall view", in_play() && !original_view());
    frames(1, SEL, UP); frames(1, -1, -1); check("no answer: Select + Up flips", original_view());
    unload();

    begin("enabled"); check("enabled: tall view", in_play() && !original_view());
    spell_visit(&o, &m, &b); check("enabled: spell screen opens, stick moves, back in play", o && m && b);
    check("enabled: Up with Select held there leaves the original view", original_view());
    unload();

    begin("disabled"); check("disabled: tall view", in_play() && !original_view());
    spell_visit(&o, &m, &b); check("disabled: spell screen opens", o); check("disabled: stick moves in it", m); check("disabled: yellow goes back to play", b);
    check("disabled: still the tall view", !original_view());
    { int ok = 1; for (int i = 0; i < 6; i++) { frames(3, UP, SEL); frames(3, -1, -1); for (int k = 0; k < 500 && !in_play(); k++) frames(1, k % 120 < 4 ? A : -1, -1); frames(30, -1, -1); ok &= in_play() && !original_view(); }
      check("disabled: Select + Up together, six times, never flips", ok); }

    opt = "enabled"; changed = true; frames(2, -1, -1); check("changed to enabled while playing: nothing flips by itself", !original_view());
    frames(1, SEL, UP); frames(1, -1, -1); check("changed to enabled while playing: Select + Up flips", original_view());
    for (int k = 0; k < 500 && !in_play(); k++) frames(1, k % 120 < 4 ? A : -1, -1);
    opt = "disabled"; changed = true; frames(3, -1, -1); check("changed to disabled in the original view: back to tall", in_play() && !original_view());
    printf("%s\n", bad ? "FAIL" : "PASS"); return bad != 0;
}
