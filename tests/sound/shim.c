/* stands in for the core's own sound part: keeps the new, bigger state outside the core's memory. Counts what the games write */
#include <stdio.h>
#include <stdlib.h>
#define ww_apu_reset n_reset
#define ww_apu_write_reg n_write
#define ww_apu_read_status n_status
#define ww_apu_mix_frame n_mix
#include "../../src/nes_apu.c"
#undef ww_apu_reset
#undef ww_apu_write_reg
#undef ww_apu_read_status
#undef ww_apu_mix_frame
static ww_apu_t S; static unsigned long dmc, w10[4], w15, rd, frames; static unsigned char seen[256];
static FILE*lf; static unsigned char lb[4096]; static int ln;
static void bye(void){ int i; fprintf(stderr,"APU: %lu frames, $4015 written %lu times, bit 4 set %lu times, values:",frames,w15,dmc); for(i=0;i<256;i++) if(seen[i]) fprintf(stderr," %02X",i); fprintf(stderr,"; $4010-13 written %lu %lu %lu %lu; $4015 read %lu\n",w10[0],w10[1],w10[2],w10[3],rd); }
void ww_apu_reset(void*a){ static int o; if(!o){o=1;atexit(bye);} n_reset(&S); }
void ww_apu_write_reg(void*a,uint16_t r,uint8_t v){ if(r==0x4015){w15++; seen[v]=1; if(v&16)dmc++;} if(r>=0x4010&&r<=0x4013)w10[r-0x4010]++; if(ln<2040&&r<=0x4017&&r!=0x4014&&r!=0x4016){lb[ln*2]=r&31;lb[ln*2+1]=v;ln++;} n_write(&S,r,v); }
uint8_t ww_apu_read_status(const void*a){ rd++; return n_status(&S); }
size_t ww_apu_mix_frame(void*a,int16_t*o,size_t n){ frames++; if(!lf&&getenv("APULOG"))lf=fopen(getenv("APULOG"),"wb"); if(lf){unsigned short q=ln;fwrite(&q,2,1,lf);fwrite(lb,2,ln,lf);fflush(lf);} ln=0; return n_mix(&S,o,n); }
