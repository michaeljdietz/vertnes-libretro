#include "nes_apu.h"
#include <string.h>

#define NES_CPU_HZ 1789773.0
#define OUT_HZ       44100.0

static const uint8_t DUTY_TABLE[4][8] = {
    {0,1,0,0,0,0,0,0},
    {0,1,1,0,0,0,0,0},
    {0,1,1,1,1,0,0,0},
    {1,0,0,1,1,1,1,1}
};

static const uint8_t TRI_SEQ[32] = {
    15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0,
     0, 1, 2, 3, 4, 5,6,7,8,9,10,11,12,13,14,15
};

static const uint16_t NOISE_PERIOD[16] = {
    4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068
};

void ww_apu_reset(ww_apu_t *a) {
    memset(a, 0, sizeof(*a));
    a->lfsr = 1u;
}

void ww_apu_write_reg(ww_apu_t *a, uint16_t addr, uint8_t val) {
    if (addr >= 0x4000u && addr <= 0x4017u) {
        a->reg[addr - 0x4000u] = val;
    }
}

uint8_t ww_apu_read_status(const ww_apu_t *a) {
    return (uint8_t)(a->reg[0x15] & 0x0Fu);
}

static float sample_pulse(ww_apu_t *a, int base, double *phase) {
    uint8_t en_bit = (base == 0) ? 0x01u : 0x02u;
    if ((a->reg[0x15] & en_bit) == 0) return 0.0f;
    uint16_t timer = (uint16_t)(a->reg[base + 2] | ((a->reg[base + 3] & 0x07u) << 8));
    if (timer < 8u || timer > 0x07FFu) return 0.0f;
    uint8_t vol = (uint8_t)(a->reg[base] & 0x0Fu);
    if (vol == 0) return 0.0f;
    uint8_t duty = (uint8_t)((a->reg[base] >> 6) & 0x03u);
    double freq = NES_CPU_HZ / (16.0 * (double)(timer + 1u));
    *phase += (freq * 8.0) / OUT_HZ;
    if (*phase >= 8.0) *phase -= 8.0;
    uint8_t step = (uint8_t)((int)(*phase) & 7);
    return DUTY_TABLE[duty][step] ? (float)vol / 15.0f : 0.0f;
}

static float sample_tri(ww_apu_t *a) {
    if ((a->reg[0x15] & 0x04u) == 0) return 0.0f;
    if ((a->reg[0x08] & 0x7Fu) == 0) return 0.0f;
    uint16_t timer = (uint16_t)(a->reg[0x0A] | ((a->reg[0x0B] & 0x07u) << 8));
    if (timer < 2u || timer > 0x07FFu) return 0.0f;
    double freq = NES_CPU_HZ / (32.0 * (double)(timer + 1u));
    a->phase_tri += (freq * 32.0) / OUT_HZ;
    while (a->phase_tri >= 32.0) a->phase_tri -= 32.0;
    return (float)TRI_SEQ[(int)a->phase_tri & 31] / 15.0f;
}

static float sample_noise(ww_apu_t *a) {
    if ((a->reg[0x15] & 0x08u) == 0) return 0.0f;
    uint8_t vol = (uint8_t)(a->reg[0x0C] & 0x0Fu);
    if (vol == 0) return 0.0f;
    uint16_t per = NOISE_PERIOD[a->reg[0x0E] & 0x0Fu];
    double rate = NES_CPU_HZ / (double)per;
    a->noise_acc += rate / OUT_HZ;
    while (a->noise_acc >= 1.0) {
        a->noise_acc -= 1.0;
        uint16_t fb = (uint16_t)((a->lfsr ^ (a->lfsr >> ((a->reg[0x0E] & 0x80u) ? 6 : 1))) & 1u);
        a->lfsr = (uint16_t)((a->lfsr >> 1) | (fb << 14));
        a->last_noise = (a->lfsr & 1u) ? 0 : 1;
    }
    return a->last_noise ? (float)vol / 15.0f : 0.0f;
}

size_t ww_apu_mix_frame(ww_apu_t *a, int16_t *stereo_out, size_t frames) {
    for (size_t i = 0; i < frames; i++) {
        float p1 = sample_pulse(a, 0, &a->phase_p1);
        float p2 = sample_pulse(a, 4, &a->phase_p2);
        float tr = sample_tri(a);
        float ns = sample_noise(a);
        float mix = (p1 * 0.24f + p2 * 0.24f + tr * 0.30f + ns * 0.14f) * 16000.0f;
        if (mix >  32767.0f) mix =  32767.0f;
        if (mix < -32768.0f) mix = -32768.0f;
        int16_t s = (int16_t)mix;
        stereo_out[i * 2 + 0] = s;
        stereo_out[i * 2 + 1] = s;
    }
    return frames;
}
