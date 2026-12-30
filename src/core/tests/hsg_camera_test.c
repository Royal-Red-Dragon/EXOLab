#include "ml_hsg_camera.h"
#include <assert.h>
#include <math.h>
int main(void){
 HsgKick k={0};
 float pose[16]={1,0,0,0,0,1,0,0,0,0,1,0,20,10,5,1},view[16];
 assert(!hsg_kick_step(&k,0,.016f,1,1));
 for(unsigned side=1;side<=3;side++){
  float a=hsg_kick_step(&k,side,.016f,1,1);
  assert(a==(side==3?1.25f:1.f));
  hsg_camera_pose(pose,view,a);
  assert(view[6]>0 && view[6]<=.0071f && view[13]<10 && view[13]>=9.949f);
  assert(fabsf(view[5]*view[9]+view[6]*view[10])<1.e-6f);
  assert(view[15]==1 && pose[13]==10 && pose[6]==0);
  assert(hsg_kick_step(&k,0,.08f,1,1)<0);
  assert(!hsg_kick_step(&k,0,.08f,1,1));
  assert(hsg_kick_step(&k,side,.016f,1,2)==.5f*a);
  assert(!hsg_kick_step(&k,side,.01f,0,1));
  assert(!hsg_kick_step(&k,0,.01f,1,1));
 }
}
