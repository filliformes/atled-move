/* guard: a NaN or an infinity in any word of the audio state: does the instrument come back?
 * bend and mod are left out: the adapter writes them again before every block. */
#include "../src/engine/delta.c"
#include <stdio.h>
#include <stddef.h>
static const struct{const char*n;size_t o,l;}F[]={
#define X(f) {#f,offsetof(struct delta_engine,f),sizeof(((delta_engine_t*)0)->f)}
X(sm),X(env),X(newkey),X(kbd_sm),X(kbd_c),X(kbd_on),X(trv),X(os),X(ot),X(x16),X(xo),X(ths),X(dths),X(tht),X(mg),X(noise_lf),X(noise_c8),X(nz),X(vibd),X(drift),X(eg),X(vb1),X(cv1),X(cv1d),X(seg),X(vb2),X(cv2),X(c1),X(c4),X(G),X(x),X(p1),X(p2),X(in1),X(in3),X(cm),X(cs),X(vsyn),X(vstr),X(vout),X(o1),X(o2),X(o3),X(hL)};
int main(void){int stuck=0,leak=0;for(int v=0;v<2;v++)for(unsigned i=0;i<sizeof F/sizeof*F;i++){
  delta_engine_t*e=delta_create(44100);delta_set(e,DP_WIDTH,5);delta_snap(e);delta_note_on(e,60);float l[128],r[128];
  for(int b=0;b<200;b++)delta_render(e,l,r,128);
  uint32_t bits=v?0x7f800000u:0x7fc00000u; for(size_t w=0;w<F[i].l;w+=4){memcpy((char*)e+F[i].o+w,&bits,4);if(F[i].l>64)break;}
  int nonfin=0;float pk=0;
  for(int b=0;b<300;b++){if(b==100){delta_all_off(e);delta_note_on(e,62);}delta_render(e,l,r,128);for(int k=0;k<128;k++){uint32_t u;memcpy(&u,&l[k],4);if((u&0x7f800000)==0x7f800000)nonfin++;}
    if(b>150){for(int k=0;k<128;k++){float a=l[k]<0?-l[k]:l[k];if(a>pk)pk=a;}}}
  int isnan_state=0;for(size_t w=0;w<F[i].l;w+=4){uint32_t u;memcpy(&u,(char*)e+F[i].o+w,4);if((u&0x7f800000)==0x7f800000)isnan_state=1;}
  if(nonfin||pk<.005f||pk>=.999f||isnan_state){printf("%s %s: nonfinite out %d, peak after new note %g, state still bad %d\n",F[i].n,v?"inf":"nan",nonfin,pk,isnan_state);stuck++;}
  leak+=nonfin; delta_destroy(e);} printf("guard: %d fields do not recover, %d nonfinite samples out\n",stuck,leak);return stuck != 0;}
