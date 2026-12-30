#ifndef BALLISTA_UPLINK_POLICY_H
#define BALLISTA_UPLINK_POLICY_H
#include "../core/ml_utility_ids.h"
#define SL_UPLINK_EQUIPMENT_ID "somethinglurks.utility.super-destroyer-guidance-uplink"
#define SL_UPLINK_RANGE_MULT 1.15f
#define SL_HUNTSMAN_LOCK_BONUS_S 1.0f
static float sl_uplink_range(float base,int enabled){
 float r=base*(enabled==2?1.75f:enabled==1?SL_UPLINK_RANGE_MULT:1.f);
 return r>800.0f?800.0f:r;
}
static float sl_uplink_acquire(float base,int enabled){
 float t=base-(enabled==2?SL_HUNTSMAN_LOCK_BONUS_S:0.f);
 return t>10.f?10.f:t<.25f?.25f:t;
}
static int sl_uplink_string_eq(const char *a,const char *b){
 if(!a||!b)return 0;
 while(*a&&*b){if(*a++!=*b++)return 0;}
 return !*a&&!*b;
}
#endif
