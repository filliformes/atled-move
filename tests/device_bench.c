/* device_bench: loads the built dsp.so as the host does and times every preset with a
 * 6-note chord. usage: device_bench path/dsp.so   Budget: 2902 us per 128-frame block. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef struct { uint32_t v; void*(*create)(const char*,const char*); void(*destroy)(void*); void(*midi)(void*,const uint8_t*,int,int);
  void(*set)(void*,const char*,const char*); int(*get)(void*,const char*,char*,int); int(*err)(void*,char*,int); void(*render)(void*,int16_t*,int);} api_t;
static int cmp(const void*a,const void*b){double x=*(double*)a,y=*(double*)b;return (x>y)-(x<y);}
int main(int c,char**v){ void*h=dlopen(v[c>1],RTLD_NOW); if(!h){printf("dlopen: %s\n",dlerror());return 1;}
  api_t*(*init)(const void*)=(api_t*(*)(const void*))dlsym(h,"move_plugin_init_v2"); if(!init)return 2; api_t*a=init(0); static double t[700]; double worst=0; 
  for(int p=-1;p<44;p++){ void*s=a->create("",""); char b[64]; snprintf(b,64,"%d",p<0?0:p); a->set(s,"preset",b); a->get(s,"preset",b,64);
    int16_t o[256]; uint8_t k[6]={48,52,55,60,64,67}; if(p>=0)for(int i=0;i<6;i++){uint8_t m[3]={0x90,k[i],100};a->midi(s,m,3,0);} int pk=0;
    for(int i=0;i<700;i++){struct timespec x,y;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&x);a->render(s,o,128);clock_gettime(CLOCK_THREAD_CPUTIME_ID,&y);t[i]=(y.tv_sec-x.tv_sec)*1e6+(y.tv_nsec-x.tv_nsec)/1e3;for(int j=0;j<256;j++)if(abs(o[j])>pk)pk=abs(o[j]);}
    if(p<0)qsort(t+200,500,sizeof*t,cmp),printf("%-18s median %6.1f us\n","(idle)",t[450]); else {qsort(t,700,sizeof*t,cmp);printf("%-18s median %6.1f us (%4.1f%%)  p99 %6.1f us  peak %d\n",b,t[350],t[350]/29.02,t[693],pk);if(t[350]>worst)worst=t[350];}
    a->destroy(s);} printf("worst median %.1f us = %.1f%% of a block\n",worst,worst/29.02);return 0;}
