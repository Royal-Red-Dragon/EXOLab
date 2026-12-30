#ifndef BALLISTA_LOS_BODY_SAMPLES_H
#define BALLISTA_LOS_BODY_SAMPLES_H
/* v0.6.6: supplemental directions for tall / broad enemy collisions. NOT
 * bounding-box evidence; all upper-body rays need a real target-unit hit. */
#define BALLISTA_BODY_SAMPLES 12
static inline void ballista_body_make_samples(const float root2[3],const float muzzle[3],
 float out[BALLISTA_BODY_SAMPLES][3]){
 static const float dz[12]={6.f,9.f,3.f,12.f,16.f,9.f,9.f,12.f,12.f,5.f,19.f,15.f};
 static const float side[12]={0.f,0.f,0.f,0.f,0.f,4.f,-4.f,4.f,-4.f,0.f,0.f,0.f};
 static const float depth[12]={0.f,0.f,0.f,0.f,0.f,0.f,0.f,0.f,0.f,5.f,0.f,-3.f};
 float dx=root2[0]-muzzle[0],dy=root2[1]-muzzle[1];
 float r2=dx*dx+dy*dy;
 float inv=0.f;
 if(r2>0.0001f){
  float x=r2,guess=r2>1.f?r2:1.f;
  for(int j=0;j<16;j++)guess=.5f*(guess+x/guess);
  if(guess>0.0001f)inv=1.f/guess;
 }
 float fx=dx*inv,fy=dy*inv,rx=fy,ry=-fx;
 for(int i=0;i<BALLISTA_BODY_SAMPLES;i++){
  out[i][0]=root2[0]+rx*side[i]+fx*depth[i];
  out[i][1]=root2[1]+ry*side[i]+fy*depth[i];
  out[i][2]=root2[2]+dz[i];
 }
}
#endif
