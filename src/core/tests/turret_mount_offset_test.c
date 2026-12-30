#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "../ml_turret_mount_calibration.h"
static int close_enough(float a,float b){return fabsf(a-b)<0.0001f;}
int main(void){
 float initial[3]={1.0f,2.0f,3.0f};
 ml_m103_mount_offset(initial);
 assert(close_enough(initial[0],1.55f));
 assert(close_enough(initial[1],1.78f));
 assert(close_enough(initial[2],3.30f));
 /* Preserves X and Z from 0.13.20, reverses only the Y offset. */
 assert(close_enough(ML_M103_MOUNT_SIDE_M,0.55f));
 assert(ML_M103_MOUNT_FORWARD_M<0.0f);
 assert(ML_M103_MOUNT_HEIGHT_M<0.45f);
 puts("turret mount offsets pass: +0.55,-0.22,+0.30");
 return 0;
}
