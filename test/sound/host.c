/* host CORE ROM FRAMES MODE OUT : runs a core. MODE 0 = no input (title loop), else a seed for buttons. OUT.pcm = sound, OUT.pic = one hash per picture */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <stdarg.h>
#include <stdint.h>
#include "libretro.h"
static FILE*fa,*fp; static unsigned f; static unsigned bt; static uint32_t r; static enum retro_pixel_format pf; static uint64_t last; static double rate;
static void lg(enum retro_log_level l,const char*s,...){}
static struct retro_log_callback L={lg};
static bool env(unsigned c,void*d){ switch(c){ case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: pf=*(enum retro_pixel_format*)d; return true; case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: *(struct retro_log_callback*)d=L; return true; case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char**)d="/tmp/snd"; return true;
 case RETRO_ENVIRONMENT_GET_VARIABLE: { struct retro_variable*v=d; v->value=NULL; if(!strcmp(v->key,"nesvert_view_flip")) v->value="disabled"; return v->value!=NULL; } case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool*)d=false; return true; } return false; }
static void vid(const void*d,unsigned w,unsigned h,size_t p){ uint64_t x=1469598103934665603ull; unsigned y,i,b=pf==RETRO_PIXEL_FORMAT_XRGB8888?4:2; if(d){ for(y=0;y<h;y++){const uint8_t*q=(const uint8_t*)d+y*p; for(i=0;i<w*b;i++) if(b!=4||(i&3)!=3) x=(x^q[i])*1099511628211ull;} last=x; } fwrite(&last,8,1,fp); 
 if(d&&getenv("SHOT")&&f==(unsigned)atoi(getenv("SHOT"))){FILE*o=fopen(getenv("PPM"),"wb");fprintf(o,"P6 %u %u 255\n",w,h);for(y=0;y<h;y++)for(i=0;i<w;i++){uint8_t c[3];const uint8_t*q=(const uint8_t*)d+y*p; if(b==4){uint32_t v=((uint32_t*)q)[i];c[0]=v>>16;c[1]=v>>8;c[2]=v;}else{uint16_t v=((uint16_t*)q)[i];c[0]=v>>11<<3;c[1]=(v>>5&63)<<2;c[2]=(v&31)<<3;}fwrite(c,3,1,o);}fclose(o);} }
static void as(int16_t l,int16_t q){ int16_t b[2]={l,q}; fwrite(b,2,2,fa);} static size_t ab(const int16_t*d,size_t n){ fwrite(d,4,n,fa); return n; }
static void poll(void){} static int16_t in(unsigned p,unsigned d,unsigned i,unsigned id){ if(p||d!=RETRO_DEVICE_JOYPAD) return 0; if(id==RETRO_DEVICE_ID_JOYPAD_MASK) return bt; return id<16?(bt>>id)&1:0; }
#define S(n) __typeof__(n)*p_##n=(void*)dlsym(h,#n)
int main(int c,char**v){ void*h=dlopen(v[1],RTLD_LAZY); if(!h){puts(dlerror());return 1;} S(retro_set_environment);S(retro_set_video_refresh);S(retro_set_audio_sample);S(retro_set_audio_sample_batch);S(retro_set_input_poll);S(retro_set_input_state);S(retro_init);S(retro_load_game);S(retro_run);S(retro_get_system_av_info);S(retro_get_system_info);S(retro_set_controller_port_device);
 char n[300]; unsigned N=atoi(v[3]),seed=atoi(v[4]); sprintf(n,"%s.pcm",v[5]); fa=fopen(n,"wb"); sprintf(n,"%s.pic",v[5]); fp=fopen(n,"wb"); r=seed*7919+1;
 p_retro_set_environment(env);p_retro_set_video_refresh(vid);p_retro_set_audio_sample(as);p_retro_set_audio_sample_batch(ab);p_retro_set_input_poll(poll);p_retro_set_input_state(in);p_retro_init();
 FILE*g=fopen(v[2],"rb"); static uint8_t b[1<<20]; size_t z=fread(b,1,sizeof b,g); struct retro_game_info G={v[2],b,z,NULL}; if(!p_retro_load_game(&G)){puts("load failed");return 2;} p_retro_set_controller_port_device(0,1);
 struct retro_system_av_info A; p_retro_get_system_av_info(&A); struct retro_system_info I; p_retro_get_system_info(&I); fprintf(stderr,"%s %s %ux%u %.4f Hz sound %.0f\n",I.library_name,I.library_version,A.geometry.base_width,A.geometry.base_height,A.timing.fps,A.timing.sample_rate);
 for(f=0;f<N;f++){ bt=0; if(seed){ { int st=getenv("STARTS")?atoi(getenv("STARTS")):2; if(f>=200&&f<200+120*st&&(f-200)%120<6) bt=1<<3; } if(f>900){ if(f%16==0){ r=r*1103515245u+12345u; last=last; } unsigned q=r>>16; bt=(q&1)|((q>>1&1)<<8); bt|=(q>>2&3)?1<<7:1<<6; if((q>>4&7)==0) bt|=1<<4; } } p_retro_run(); }
 return 0; }
