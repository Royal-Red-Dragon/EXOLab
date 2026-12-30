#pragma once
#include "ml_hsg_rules.h"
/* grape changes only at expiry. Interpolate from the current mode toward its opposite. */
static inline unsigned rt_grape_weight(const HsgMode *mode){
 if(!(mode->wait>0))return mode->grape?1000u:0u;
 float remaining=mode->wait/HSG_SWITCH;
 if(remaining>1.f)remaining=1.f;
 return (unsigned)(1000.f*(mode->grape?remaining:1.f-remaining)+.5f);
}
enum {RT_DIM=256,RT_OUT=512,RT_FIRE=1024};
static inline unsigned rt_availability(unsigned loaded,unsigned capacity,unsigned spare,
 unsigned reserve_only,unsigned reload,unsigned reserve_unknown,unsigned renewable){
 if(reload || (capacity && !loaded && spare))return RT_DIM;
 if(renewable || reserve_unknown || spare || loaded)return 0;
 return capacity || reserve_only?RT_OUT:0;
}
