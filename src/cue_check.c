#include "core/ml_pilot_audio.c"
#include <stdio.h>
int main(int argc,char **argv){
 if(argc!=6)return 1;
 for(int i=1;i<6;i++){
  if(!ml_pilot_audio_load((MlPilotCue)(ML_CUE_LOCKING+i-1),argv[i])){puts(argv[i]);return 2;}
  printf("cue %d %lu bytes\n",i,ml_pilot_voices[ML_CUE_LOCKING+i-1].bytes);
 }
 return 0;
}
