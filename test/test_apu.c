#include "nes_apu.h"
#include <stdio.h>
#include <stdlib.h>
static const int L[32]={10,254,20,2,40,4,80,6,160,8,60,10,14,12,26,14,12,16,24,18,48,20,96,22,192,24,72,26,16,28,32,30};
static int16_t o[1470];static int loud(ww_apu_t*a){ww_apu_mix_frame(a,o,735);int m=0;for(int i=2;i<1470;i++){int d=abs(o[i]-o[i-2]);if(d>m)m=d;}return m>200;}
int main(void){int bad=0,n=0;for(int ch=0;ch<4;ch++)for(int i=0;i<32;i++){ww_apu_t a;ww_apu_reset(&a);ww_apu_write_reg(&a,0x4015,15);int b=0x4000+ch*4;ww_apu_write_reg(&a,b,ch==2?0x7F:0x1F);if(ch<2)ww_apu_write_reg(&a,b+1,8);ww_apu_write_reg(&a,b+2,ch==3?4:0xFD);ww_apu_write_reg(&a,b+3,i<<3);int f=0;while(f<400&&loud(&a))f++;int want=L[i]/2; if(ch==2&&want>32)want=32; if(abs(f-want)>1){bad++;printf("ch%d len%d got %d want %d\n",ch,i,f,want);}n++;
 /* held note must not stop; switching the channel off must stop it */
 }
 for(int ch=0;ch<4;ch++){ww_apu_t a;ww_apu_reset(&a);int b=0x4000+ch*4;ww_apu_write_reg(&a,0x4015,15);ww_apu_write_reg(&a,b,ch==2?0xFF:0x3F);if(ch<2)ww_apu_write_reg(&a,b+1,8);ww_apu_write_reg(&a,b+2,ch==3?4:0xFD);ww_apu_write_reg(&a,b+3,0x18);int f=0;while(f<600&&loud(&a))f++;ww_apu_write_reg(&a,0x4015,0);loud(&a);int s=loud(&a);n+=2;if(f<600){bad++;printf("ch%d hold %d\n",ch,f);}if(s){bad++;printf("ch%d off\n",ch);}}
 printf("%d checks, %d wrong\n",n,bad);return bad!=0;}
