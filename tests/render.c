/* render: offline driver. usage: render out.f32 seconds [key=val ...] [@t:+note] [@t:-note] ...
 * key is the enum index name below. Writes interleaved stereo float32 at 44.1 kHz.
 * With "bench" as out: prints ns per 128-frame block. */
#include "../src/engine/delta.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
static const char *K[DP_COUNT]={"sg16","sg8","sg4","sg2","noise","cutoff","reso","eg_depth","filter_mode","kbd_follow","attack","decay","sustain","release","vca_mode","trig","oct_bal","s_attack","s_release","s_trig","eq_low","eq_high","tune","octave","vib_depth","mg_speed","fm_depth","fcm_depth","joy_sg","joy_vcf","joy_x","joy_y","synth_vol","strings_vol","volume","width","drift","vib_delay","key_delay"};
typedef struct{int blk,note,on,par;float v;}ev;
int main(int c,char**v){
  if(c<3)return 1; delta_engine_t*e=delta_create(44100); static ev E[4096]; int ne=0; float dur=atof(v[2]);
  for(int i=3;i<c;i++){ if(v[i][0]=='@'){float t=atof(v[i]+1);char*p=strchr(v[i],':')+1; ev x={(int)(t*44100/128),0,0,-1,0};
      if(*p=='+'||*p=='-'){x.on=*p=='+';x.note=atoi(p+1);} else {char*q=strchr(p,'=');*q=0;for(int k=0;k<DP_COUNT;k++)if(!strcmp(K[k],p))x.par=k;x.v=atof(q+1);} E[ne++]=x;}
    else{char*q=strchr(v[i],'=');*q=0;int ok=0;for(int k=0;k<DP_COUNT;k++)if(!strcmp(K[k],v[i])){delta_set(e,k,atof(q+1));ok=1;}if(!ok){fprintf(stderr,"? %s\n",v[i]);return 2;}}}
  delta_snap(e); int bench=!strcmp(v[1],"bench"); FILE*f=bench?0:fopen(v[1],"wb"); int nb=dur*44100/128; float l[128],r[128],o[256]; double pk=0,ss=0; struct timespec a,b; double tt=0;
  for(int i=0;i<nb;i++){for(int j=0;j<ne;j++)if(E[j].blk==i){if(E[j].par>=0)delta_set(e,E[j].par,E[j].v);else if(E[j].on)delta_note_on(e,E[j].note);else delta_note_off(e,E[j].note);}
    clock_gettime(CLOCK_MONOTONIC,&a);delta_render(e,l,r,128);clock_gettime(CLOCK_MONOTONIC,&b);tt+=(b.tv_sec-a.tv_sec)*1e9+(b.tv_nsec-a.tv_nsec);
    for(int k=0;k<128;k++){o[2*k]=l[k];o[2*k+1]=r[k];if(!(fabs(l[k])<10)){printf("BAD at block %d\n",i);return 3;}if(fabs(l[k])>pk)pk=fabs(l[k]);ss+=l[k]*l[k];} if(f)fwrite(o,4,256,f);}
  if(f)fclose(f); printf("%s peak %.4f rms %.5f  %.0f ns/block\n",v[1],pk,sqrt(ss/nb/128),tt/nb); delta_destroy(e);return 0;}
