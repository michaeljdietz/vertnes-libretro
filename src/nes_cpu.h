#ifndef WW_NES_CPU_H
#define WW_NES_CPU_H

#include <stdint.h>
#include <stdbool.h>
#include "axrom.h"
#include "nes_ppu.h"
#include "nes_apu.h"
#include "nes_vert_ext.h"

#define WW_FLAG_C 0x01u
#define WW_FLAG_Z 0x02u
#define WW_FLAG_I 0x04u
#define WW_FLAG_D 0x08u
#define WW_FLAG_B 0x10u
#define WW_FLAG_U 0x20u
#define WW_FLAG_V 0x40u
#define WW_FLAG_N 0x80u

#define WW_MAX_FREE_CYCLES 500000u   /* per frame */

typedef struct {
    uint8_t  a, x, y, sp, p;
    uint16_t pc;
    uint64_t cycles;
    uint8_t  pad1_state;   /* NES order: A,B,Select,Start,Up,Down,Left,Right */
    uint8_t  pad1_shift;
    bool     pad_strobe;
    ww_axrom_t *mapper;
    ww_ppu_t   *ppu;
    ww_apu_t    apu;
    nv_ext_state_t *vert_ext;
    void (*pc_hook)(void *cpu, void *ctx);
    void  *pc_hook_ctx;
    uint32_t free_cycles;
} ww_cpu_t;

void    ww_cpu_init(ww_cpu_t *c, ww_axrom_t *m, ww_ppu_t *p);
void    ww_cpu_reset(ww_cpu_t *c);
void    ww_cpu_nmi(ww_cpu_t *c);
void    ww_cpu_irq(ww_cpu_t *c);
unsigned ww_cpu_step(ww_cpu_t *c);
void    ww_cpu_run_cycles(ww_cpu_t *c, unsigned target_cycles);
uint8_t ww_cpu_mem_read(ww_cpu_t *c, uint16_t addr);
void    ww_cpu_mem_write(ww_cpu_t *c, uint16_t addr, uint8_t val);

#endif
