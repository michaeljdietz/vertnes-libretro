/* NES sound chip (2A03): two pulses, triangle, noise, with the parts that end notes by
 * themselves: length counters, volume envelopes, pulse sweeps and the triangle's linear counter.
 * Register writes take effect in order; their sound starts with the next mixed frame. */
#include "nes_apu.h"
#include <string.h>

static const uint8_t DUTY_TABLE[4][8] = {
    {0,1,0,0,0,0,0,0}, {0,1,1,0,0,0,0,0}, {0,1,1,1,1,0,0,0}, {1,0,0,1,1,1,1,1}
};
static const uint8_t TRI_SEQ[32] = {
    15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
};
static const uint16_t NOISE_PERIOD[16] = {
    4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068
};
static const uint8_t LENGTH_TABLE[32] = {
    10,254,20,2,40,4,80,6,160,8,60,10,14,12,26,14,
    12,16,24,18,48,20,96,22,192,24,72,26,16,28,32,30
};
/* Frame sequencer: CPU cycle of each step; odd steps also clock the half-frame units. */
static const uint16_t SEQ4[4] = { 7457, 14913, 22371, 29829 };
static const uint16_t SEQ5[4] = { 7457, 14913, 22371, 37281 };

void ww_apu_reset(ww_apu_t *a) {
    memset(a, 0, sizeof(*a));
    a->lfsr = 1u;
}

static uint16_t sweep_target(const ww_apu_t *a, int ch) {
    uint8_t s = a->reg[ch * 4 + 1];
    int p = a->period[ch], d = p >> (s & 7u);
    if (s & 0x08u) { p -= d + (ch == 0 ? 1 : 0); return (uint16_t)(p < 0 ? 0 : p); }
    return (uint16_t)(p + d);
}

static bool pulse_muted(const ww_apu_t *a, int ch) {
    if (a->len[ch] == 0 || a->period[ch] < 8u) return true;
    return !(a->reg[ch * 4 + 1] & 0x08u) && sweep_target(a, ch) > 0x7FFu;
}

static void clock_env(ww_env_t *e, uint8_t ctl) {
    if (e->start) { e->start = 0; e->decay = 15; e->div = ctl & 0x0Fu; }
    else if (e->div) e->div--;
    else { e->div = ctl & 0x0Fu; if (e->decay) e->decay--; else if (ctl & 0x20u) e->decay = 15; }
}

static uint8_t volume(const ww_env_t *e, uint8_t ctl) {
    return (ctl & 0x10u) ? (uint8_t)(ctl & 0x0Fu) : e->decay;
}

static void quarter_frame(ww_apu_t *a) {
    clock_env(&a->env[0], a->reg[0x00]);
    clock_env(&a->env[1], a->reg[0x04]);
    clock_env(&a->env[2], a->reg[0x0C]);
    if (a->tri_reload) a->tri_linear = a->reg[0x08] & 0x7Fu;
    else if (a->tri_linear) a->tri_linear--;
    if (!(a->reg[0x08] & 0x80u)) a->tri_reload = 0;
}

static void half_frame(ww_apu_t *a) {
    static const uint8_t HALT[4] = { 0x20u, 0x20u, 0x80u, 0x20u };
    for (int i = 0; i < 4; i++)
        if (a->len[i] && !(a->reg[i * 4] & HALT[i])) a->len[i]--;
    for (int ch = 0; ch < 2; ch++) {
        uint8_t s = a->reg[ch * 4 + 1];
        if (a->sweep_div[ch] == 0 && (s & 0x80u) && (s & 7u) && !pulse_muted(a, ch))
            a->period[ch] = sweep_target(a, ch);
        if (a->sweep_div[ch] == 0 || a->sweep_reload[ch]) {
            a->sweep_div[ch] = (s >> 4) & 7u; a->sweep_reload[ch] = 0;
        } else a->sweep_div[ch]--;
    }
}

void ww_apu_write_reg(ww_apu_t *a, uint16_t addr, uint8_t val) {
    if (addr < 0x4000u || addr > 0x4017u) return;
    unsigned r = addr - 0x4000u;
    a->reg[r] = val;
    switch (r) {
        case 0x01: case 0x05: a->sweep_reload[r >> 2] = 1; break;
        case 0x02: case 0x06: a->period[r >> 2] = (uint16_t)((a->period[r >> 2] & 0x700u) | val); break;
        case 0x03: case 0x07:
            a->period[r >> 2] = (uint16_t)((a->period[r >> 2] & 0xFFu) | ((val & 7u) << 8));
            a->duty_pos[r >> 2] = 0; a->env[r >> 2].start = 1;
            break;
        case 0x0B: a->tri_reload = 1; break;
        case 0x0F: a->env[2].start = 1; break;
        case 0x11: a->dmc_level = val & 0x7Fu; break;
        case 0x15: for (int i = 0; i < 4; i++) if (!(val & (1u << i))) a->len[i] = 0; break;
        case 0x17:
            a->seq_cycle = 0; a->seq_step = 0;
            if (val & 0x80u) { quarter_frame(a); half_frame(a); }
            break;
        default: break;
    }
    if (r < 0x10u && (r & 3u) == 3u && (a->reg[0x15] & (1u << (r >> 2)))) a->len[r >> 2] = LENGTH_TABLE[val >> 3];
}

uint8_t ww_apu_read_status(const ww_apu_t *a) {
    uint8_t s = 0;
    for (int i = 0; i < 4; i++) if (a->len[i]) s |= (uint8_t)(1u << i);
    return s;
}

static void run_sequencer(ww_apu_t *a, uint32_t cycles) {
    bool five = (a->reg[0x17] & 0x80u) != 0;
    const uint16_t *seq = five ? SEQ5 : SEQ4;
    a->seq_cycle += cycles;
    while (a->seq_cycle >= seq[a->seq_step]) {
        quarter_frame(a);
        if (a->seq_step & 1u) half_frame(a);
        if (++a->seq_step == 4u) { a->seq_step = 0; a->seq_cycle -= seq[3] + 1u; if (a->seq_cycle > 0x7FFFFFFFu) a->seq_cycle = 0; }
    }
}

/* Average level of each channel over n CPU cycles (averaging also tames aliasing). */
static float run_pulse(ww_apu_t *a, int ch, int n) {
    int vol = pulse_muted(a, ch) ? 0 : volume(&a->env[ch], a->reg[ch * 4]), left = n, sum = 0;
    const uint8_t *duty = DUTY_TABLE[a->reg[ch * 4] >> 6];
    while (left > 0) {
        if (a->timer[ch] <= 0) { a->timer[ch] += 2 * (a->period[ch] + 1); a->duty_pos[ch] = (a->duty_pos[ch] + 1u) & 7u; }
        int k = a->timer[ch] < left ? a->timer[ch] : left;
        if (duty[a->duty_pos[ch]]) sum += k * vol;
        a->timer[ch] -= k; left -= k;
    }
    return (float)sum / (float)n;
}

static float run_tri(ww_apu_t *a, int n) {
    int per = (a->reg[0x0A] | ((a->reg[0x0B] & 7u) << 8)) + 1, left = n, sum = 0;
    if (!a->len[2] || !a->tri_linear || per < 3) return (float)TRI_SEQ[a->tri_pos];   /* holds its level */
    while (left > 0) {
        if (a->timer[2] <= 0) { a->timer[2] += per; a->tri_pos = (a->tri_pos + 1u) & 31u; }
        int k = a->timer[2] < left ? a->timer[2] : left;
        sum += k * TRI_SEQ[a->tri_pos];
        a->timer[2] -= k; left -= k;
    }
    return (float)sum / (float)n;
}

static float run_noise(ww_apu_t *a, int n) {
    int per = NOISE_PERIOD[a->reg[0x0E] & 0x0Fu], shift = (a->reg[0x0E] & 0x80u) ? 6 : 1;
    int vol = a->len[3] ? volume(&a->env[2], a->reg[0x0C]) : 0, left = n, sum = 0;
    while (left > 0) {
        if (a->timer[3] <= 0) {
            a->timer[3] += per;
            uint16_t fb = (uint16_t)((a->lfsr ^ (a->lfsr >> shift)) & 1u);
            a->lfsr = (uint16_t)((a->lfsr >> 1) | (fb << 14));
        }
        int k = a->timer[3] < left ? a->timer[3] : left;
        if (!(a->lfsr & 1u)) sum += k * vol;
        a->timer[3] -= k; left -= k;
    }
    return (float)sum / (float)n;
}

size_t ww_apu_mix_frame(ww_apu_t *a, int16_t *stereo_out, size_t frames) {
    uint32_t total = 29780u + a->odd_frame, done = 0;
    a->odd_frame ^= 1u;
    for (size_t i = 0; i < frames; i++) {
        uint32_t upto = (uint32_t)(((uint64_t)total * (i + 1u)) / frames);
        int n = (int)(upto - done); done = upto;
        if (n < 1) n = 1;
        run_sequencer(a, (uint32_t)n);
        float p = run_pulse(a, 0, n) + run_pulse(a, 1, n);
        float t = run_tri(a, n) / 8227.0f + run_noise(a, n) / 12241.0f + (float)a->dmc_level / 22638.0f;
        float x = 0.0f;                                   /* the console's own mixing curve */
        if (p > 0.0f) x += 95.88f / (8128.0f / p + 100.0f);
        if (t > 0.0f) x += 159.79f / (1.0f / t + 100.0f);
        x *= 25000.0f;
        a->hp_out = 0.9949f * (a->hp_out + x - a->hp_in);  /* high-pass near 37 Hz */
        a->hp_in = x;
        float o = a->hp_out;
        if (o >  32767.0f) o =  32767.0f;
        if (o < -32768.0f) o = -32768.0f;
        stereo_out[i * 2 + 0] = stereo_out[i * 2 + 1] = (int16_t)o;
    }
    return frames;
}
