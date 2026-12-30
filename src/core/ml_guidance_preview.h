#ifndef ML_GUIDANCE_PREVIEW_H
#define ML_GUIDANCE_PREVIEW_H
/* Draft display of provider-reported base guidance tuning; read-only. */
#include "../guidance/ballista_uplink_policy.h"
typedef struct MlGuidanceProjection {
 float range_m,acquire_s;
 int bypass_los;
} MlGuidanceProjection;
static MlGuidanceProjection ml_guidance_project(float base_range,float base_acquire,
 int weapon_bypass,int global_bypass,int uplink){
 MlGuidanceProjection p={0};
 p.range_m=sl_uplink_range(base_range,uplink);
 p.acquire_s=sl_uplink_acquire(base_acquire,uplink);
 p.bypass_los=!!(weapon_bypass||global_bypass||uplink==1);
 return p;
}
#endif
