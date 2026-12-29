/* fuzz: random parameters, notes, bends and long idles; the output must stay finite,
 * bounded, and return to silence; internal state must not grow while asleep. */
#include "../src/engine/delta.c"
#include <stdio.h>
int main(int c,char**v){ uint32_t r=c>1?(uint32_t)atoi(v[1])*7919u+1u:1u; float l[128],o[128]; float worst=0;
  for(int run=0;run<12;run++){ delta_engine_t*e=delta_create(44100);
    for(int b=0;b<2500;b++){ if(xs32(&r)%4==0){int p=xs32(&r)%DP_COUNT;float a,z;delta_range(p,&a,&z,0);float q=xs32(&r)%3==0?(xs32(&r)&1?a:z):a+(z-a)*(rnd(&r)*.5f+.5f);if(p==DP_VOLUME&&q<5)q=8;delta_set(e,p,q);}
      if(xs32(&r)%6==0)delta_note_on(e,xs32(&r)%128); if(xs32(&r)%5==0)delta_note_off(e,xs32(&r)%128); if(xs32(&r)%40==0)delta_bend(e,rnd(&r)); if(xs32(&r)%40==0)delta_mod(e,rnd(&r)); if(xs32(&r)%200==0)delta_snap(e); if(xs32(&r)%500==0)delta_all_off(e);
      delta_render(e,l,o,1+xs32(&r)%128); for(int i=0;i<1;i++){float m=fabsf(l[i])+fabsf(o[i]);if(!(m<=2.01f)){printf("BAD %g run %d block %d\n",m,run,b);return 1;}}
      float m=fabsf(e->c1)+fabsf(e->c2)+fabsf(e->c3)+fabsf(e->c4);if(!(m<200)){printf("VCF state %g\n",m);return 1;}if(m>worst)worst=m;}
    delta_all_off(e);delta_set(e,DP_RELEASE,0);delta_set(e,DP_S_RELEASE,0);int slept=0;for(int b=0;b<6000;b++){delta_render(e,l,o,128);if(e->quiet>(int)e->fs2/4)slept=1;}
    if(!slept){printf("never sleeps: run %d quiet %d eg %g seg %g cv %g %g out %g\n",run,e->quiet,e->eg,e->seg,e->cv1,e->cv2,l[5]);return 1;}
    float m=fabsf(e->ths)+fabsf(e->tht)+fabsf(e->vsyn)+fabsf(e->vstr)+fabsf(e->G);if(!(m<50)){printf("idle state grew %g\n",m);return 1;}
    delta_set(e,DP_SYNTH_VOL,8);delta_set(e,DP_SG8,8);delta_set(e,DP_CUTOFF,8);delta_set(e,DP_SUSTAIN,10);delta_set(e,DP_ATTACK,0);delta_note_on(e,60);float pk=0;for(int b=0;b<300;b++){delta_render(e,l,o,128);for(int i=0;i<128;i++)pk=maxf(pk,fabsf(l[i]));}
    if(pk<.005f){printf("silent after wake, run %d pk %g\n",run,pk);return 1;} delta_destroy(e);}
  printf("ok, largest filter state %.1f V\n",worst);return 0;}
