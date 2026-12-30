#pragma once
#include <stdint.h>
#define HSG_SECONDS 3.5f
#define HSG_SWITCH (28938.f/44100.f)
typedef struct {unsigned grape;float wait;} HsgMode;
static inline int hsg_begin(HsgMode *m,int reloading){
 if(reloading || m->wait>0)return 0;
 m->wait=HSG_SWITCH;return 1;
}
static inline void hsg_advance(HsgMode *m,float dt){
 if(m->wait>0 && dt>0 && (m->wait-=dt)<=0){m->grape^=1;m->wait=0;}
}
static inline unsigned hsg_count(unsigned mode){return mode?12:36;}
static inline int hsg_standard(unsigned mode){return mode?110:165;}
static inline int hsg_durable(unsigned mode){return mode?70:53;}
static inline unsigned hsg_node(unsigned shot){
 const unsigned nodes[]={747556395u,810899879u,527219247u};
 return nodes[shot%3];
}
static inline float hsg_radius(unsigned mode){return mode?.03929f:.14054f;}

/* Use each matching barrel and tip as a pair. Reject collapsed, reversed
   and off-axis attachments rather than spawning pellets inside the mount. */
static inline int hsg_bore(const float *base,const float *tip,float origin[3],float forward[3]){
 float d2=0.f,f2=0.f,dot=0.f;
 for(int j=0;j<3;j++){
  float d=tip[12+j]-base[12+j],f=base[4+j];
  d2+=d*d;f2+=f*f;dot+=d*f;
 }
 if(!(d2>.64f && d2<25.f && f2>.1f && f2<10.f && dot>0.f && dot*dot>.96f*d2*f2))return 0;
 float inv=1.f/__builtin_sqrtf(f2);
 for(int j=0;j<3;j++){
  forward[j]=base[4+j]*inv;
  origin[j]=tip[12+j]+.12f*forward[j];
 }
 return 1;
}
static inline int hsg_self_hit(uint32_t source,uint32_t target,uint32_t hull,const uint32_t arms[2],unsigned mask,unsigned kind){
 if(!hull || !source || !target || (kind!=0 && kind!=1 && kind!=4))return 0;
 return (((mask&1) && source==arms[0]) || ((mask&2) && source==arms[1])) &&
        (target==hull || target==arms[0] || target==arms[1]);
}
