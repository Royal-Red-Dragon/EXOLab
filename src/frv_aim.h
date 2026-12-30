#ifndef EXOLAB_FRV_AIM_H
#define EXOLAB_FRV_AIM_H
#include <math.h>
#include <stdint.h>

#define FRV_YAW_LIMIT 1.57079633f
#define FRV_PITCH_MIN (-.95993109f)
#define FRV_PITCH_MAX .69813170f

typedef struct FrvAim {float yaw,pitch;} FrvAim;

static int frv_aim_valid(FrvAim aim){
 return aim.yaw>=-FRV_YAW_LIMIT && aim.yaw<=FRV_YAW_LIMIT &&
        aim.pitch>=FRV_PITCH_MIN && aim.pitch<=FRV_PITCH_MAX;
}

static int frv_input_valid(uint32_t active,uint32_t held,uint32_t aimed,FrvAim aim){
 return active<=1 && held<=1 && aimed<=1 && (active || (!held && !aimed)) &&
        (!aimed || frv_aim_valid(aim));
}

/* Call only after identifying the stock FRV unit resource. */
static int frv_bind_nodes(uint32_t count,uint32_t found,uint32_t nodes[4]){
 static const uint32_t authored[]={15,16,21,14};
 if(found!=15u && count!=39u)return 0;
 for(unsigned i=0;i<4;i++){
  if(!(found&(1u<<i)))nodes[i]=authored[i];
  if(!nodes[i] || nodes[i]>=count || (found!=15u && nodes[i]!=authored[i]))return 0;
  for(unsigned j=0;j<i;j++)if(nodes[j]==nodes[i])return 0;
 }
 return 1;
}

static float frv_limit(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}

/* The engine pose stores three spatial axes and the translation.
 * W components are unnecessary for aiming and vary on linked units. */
static int frv_pose_basis(float pose[16]){
 for(unsigned i=0;i<3;i++){
  float *axis=pose+4*i;
  const float length=axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2];
  if(!(length>.01f && length<16.f && pose[12+i]>-100000.f && pose[12+i]<100000.f))return 0;
  const float scale=1.f/sqrtf(length);
  for(unsigned k=0;k<3;k++)axis[k]*=scale;
  for(unsigned j=0;j<i;j++){
   const float *other=pose+4*j;
   const float dot=other[0]*axis[0]+other[1]*axis[1]+other[2]*axis[2];
   if(!(dot>-.15f && dot<.15f))return 0;
  }
  axis[3]=0.f;
 }
 pose[15]=1.f;
 return 1;
}

static int frv_socket_near(const float pose[16],const float socket[16]){
 float distance2=0.f;
 for(unsigned i=12;i<15;i++){
  const float delta=pose[i]-socket[i];
  distance2+=delta*delta;
 }
 return distance2<36.f;
}

static int frv_angles(const float basis[16],const float dir[3],FrvAim *out){
 float local[3];
 for(unsigned i=0;i<3;i++){
  const float *axis=basis+4*i;
  float len=axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2];
  if(!(len>.01f && len<16.f))return 0;
  local[i]=(axis[0]*dir[0]+axis[1]*dir[1]+axis[2]*dir[2])/sqrtf(len);
 }
 float h2=local[0]*local[0]+local[1]*local[1];
 float length=h2+local[2]*local[2];
 if(!(length>.8f && length<1.2f))return 0;
 float yaw=h2<.0001f?out->yaw:atan2f(local[0],local[1]);
 out->yaw=frv_limit(yaw,-FRV_YAW_LIMIT,FRV_YAW_LIMIT);
 out->pitch=frv_limit(atan2f(local[2],sqrtf(h2)),FRV_PITCH_MIN,FRV_PITCH_MAX);
 return frv_aim_valid(*out);
}

static void frv_pivot_rotations(FrvAim aim,float yaw[4],float pitch[4]){
 const float bind=.70710678f;
 yaw[0]=yaw[1]=0.f;
 yaw[2]=-sinf(.5f*aim.yaw);
 yaw[3]=cosf(.5f*aim.yaw);
 /* The vertical_axis bind is -90 degrees around local Y. Apply elevation
  * in its parent's frame, keeping the model's authored rest rotation. */
 float x=sinf(.5f*aim.pitch)*bind,w=cosf(.5f*aim.pitch)*bind;
 pitch[0]=x;
 pitch[1]=-w;
 pitch[2]=-x;
 pitch[3]=w;
}
#endif
