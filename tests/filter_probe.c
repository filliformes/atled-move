/* filter_probe: drives the VCF alone with small impulses / large sines. */
#include "../src/engine/delta.c"
#include <stdio.h>
int main(void){
  FILE*f=fopen("filt.txt","w");
  float cuts[4]={2.5f,5,7,10}, res[3]={0,5,10};
  for(int bp=0;bp<2;bp++)for(int c=0;c<4;c++)for(int r=0;r<3;r++){
    delta_engine_t*e=delta_create(44100);delta_set(e,DP_KBD_FOLLOW,0);delta_set(e,DP_CUTOFF,cuts[c]);delta_set(e,DP_RESO,res[r]);delta_set(e,DP_FILTER_MODE,bp);delta_snap(e);
    float oct=(cuts[c]-5)*.2f*15*(1939.f/272.5e3f/OCT_V),fc=FC_CENTRE*exp2f(oct),q=fc/FC_LIMIT;fc/=sqrtf(sqrtf(1+q*q*q*q));
    fprintf(f,"%d %g %g %g %g %g",bp,cuts[c],res[r],fc,e->K,e->kbp);
    for(int i=0;i<16384;i++)fprintf(f," %.8g",vcf(e,i==0?1e-2f:0)*100); fprintf(f,"\n");delta_destroy(e);}
  /* level dependence: peak gain at resonance for growing input */
  for(int k=0;k<6;k++){float A=.05f*powf(4,k);delta_engine_t*e=delta_create(44100);delta_set(e,DP_KBD_FOLLOW,0);delta_set(e,DP_CUTOFF,5);delta_set(e,DP_RESO,10);delta_snap(e);
    float pk=0;for(int i=0;i<40000;i++){float y=vcf(e,A*sinf(TWO_PI*1000*i/88200.f));if(i>30000&&fabsf(y)>pk)pk=fabsf(y);}printf("in %.2f V -> out %.3f V gain %.2f\n",A,pk,pk/A);delta_destroy(e);}
  return 0;}
