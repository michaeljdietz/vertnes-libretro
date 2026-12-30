#ifndef WW_NES_APU_H
#define WW_NES_APU_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint8_t  reg[0x18];
    double   phase_p1, phase_p2, phase_tri;
    uint16_t lfsr;
    double   noise_acc;
    int16_t  last_noise;
} ww_apu_t;

void ww_apu_reset(ww_apu_t *a);
void ww_apu_write_reg(ww_apu_t *a, uint16_t addr, uint8_t val);
uint8_t ww_apu_read_status(const ww_apu_t *a);
size_t ww_apu_mix_frame(ww_apu_t *a, int16_t *stereo_out, size_t frames);

#endif
