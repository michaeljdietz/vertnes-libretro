#ifndef WW_NES_APU_H
#define WW_NES_APU_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

typedef struct { uint8_t start, div, decay; } ww_env_t;

typedef struct {
    uint8_t  reg[0x18];
    uint8_t  len[4];              /* length counters: pulse 1, pulse 2, triangle, noise */
    ww_env_t env[3];              /* envelopes: pulse 1, pulse 2, noise */
    uint16_t period[2];           /* pulse periods; the sweep units change these */
    uint8_t  sweep_div[2], sweep_reload[2];
    uint8_t  duty_pos[2], tri_pos;
    uint8_t  tri_linear, tri_reload;
    uint8_t  dmc_level;           /* $4011; sample playback is not emulated */
    uint16_t lfsr;
    int32_t  timer[4];            /* CPU cycles until each channel's next step */
    uint32_t seq_cycle;           /* CPU cycles since the frame sequencer restarted */
    uint8_t  seq_step, odd_frame;
    float    hp_in, hp_out;       /* removes the constant offset, as the console does */
} ww_apu_t;

void ww_apu_reset(ww_apu_t *a);
void ww_apu_write_reg(ww_apu_t *a, uint16_t addr, uint8_t val);
uint8_t ww_apu_read_status(const ww_apu_t *a);
/* Call once per video frame: always covers one NTSC frame (29780.5 CPU cycles). */
size_t ww_apu_mix_frame(ww_apu_t *a, int16_t *stereo_out, size_t frames);

#endif
