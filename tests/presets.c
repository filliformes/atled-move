/* presets: renders a chord on every preset through the real adapter.
 * Prints peak, loudest 400 ms rms, tail after release, brightness. */
#include "../src/dsp/atled-move.c"
#include <math.h>
int main(int argc,char**argv){
  plugin_api_v2_t*a=move_plugin_init_v2(0); int only=argc>1?atoi(argv[1]):-1;
  for(int p=0;p<PRESET_COUNT;p++){ if(only>=0&&p!=only)continue;
    void*h=a->create_instance("",""); char b[8]; snprintf(b,8,"%d",p); a->set_param(h,"preset",b);
    uint8_t n[6]={36,48,55,60,64,67}; int cnt=(strstr(PRESETS[p].name,"Bass")||strstr(PRESETS[p].name,"Sub"))?1:6;
    int16_t o[256]; double pk=0,best=0,acc=0,tail=0,hf=0,tot=0,z=0; int nb=2067,rel=1378; /* 6 s, release at 4 s */
    for(int i=0;i<nb;i++){ if(i==4)for(int k=0;k<cnt;k++){uint8_t m[3]={0x90,n[k],100};a->on_midi(h,m,3,0);}
      if(i==rel)for(int k=0;k<cnt;k++){uint8_t m[3]={0x80,n[k],0};a->on_midi(h,m,3,0);}
      a->render_block(h,o,128); double e=0; for(int k=0;k<256;k+=2){double x=o[k]/32768.;if(fabs(x)>pk)pk=fabs(x);e+=x*x;double d=x-z;z=x;hf+=d*d;} tot+=e;
      acc+=(e/128-acc)*(1./138); if(acc>best)best=acc; if(i>nb-100)tail+=e/128/100; }
    printf("%2d %-16s peak %5.1f  loud %5.1f dBFS  tail %6.1f  bright %5.0f Hz\n",p,PRESETS[p].name,20*log10(pk+1e-9),10*log10(best+1e-12),10*log10(tail+1e-12),44100/6.2832*sqrt(hf/(tot+1e-12)));
    a->destroy_instance(h);} return 0;}
