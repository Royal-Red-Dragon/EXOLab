#ifndef BALLISTA_LOS_PHYSICS_H
#define BALLISTA_LOS_PHYSICS_H
#include <stdint.h>
/* Havok closest-hit record layout observed in the XS1 Goliath native LOS
 * implementation for HellForge-supported build 25480438. All native calls
 * are guarded by two executable byte-signature checks at runtime.
 * The test policy is pure C: 0 blocked, 1 clear, 2 own geometry (advance),
 * -1 unverified/invalid query (fail open in Ballista, never fake occlusion). */
typedef struct BallistaPhysicsHit {
    float point[3], normal[3], distance;
    uint32_t unit, actor, material, flags;
} BallistaPhysicsHit;
_Static_assert(sizeof(BallistaPhysicsHit)==44, "Havok closest-hit size changed");
typedef uint32_t (*BallistaRayFn)(uint32_t world_id,
    const float* start, const float* direction, float length,
    uint32_t closest, uint32_t actor_mode, uint32_t collision_filter,
    uint32_t flags, uint32_t excluded_unit, BallistaPhysicsHit* out,
    uint32_t capacity);
static inline int ballista_los_hit_policy(uint32_t count,
    const BallistaPhysicsHit* hit,float remaining,
    uint32_t target_unit,int own_geometry){
    if(count==0)return 1;
    if(count>1||!hit||!(remaining>0.f))return -1;
    if(!(hit->distance>=0.f&&hit->distance<=remaining+0.10f))return -1;
    if(hit->unit==target_unit)return 1;
    if(own_geometry)return 2;
    return 0;
}
/* Upper-body candidate rays require a confirmed collision with the target
 * itself; a ray through unobstructed empty air cannot establish lock. */
static inline int ballista_los_body_hit_policy(uint32_t count,
    const BallistaPhysicsHit* hit,float remaining,
    uint32_t target_unit,int own_geometry){
    int result=ballista_los_hit_policy(count,hit,remaining,target_unit,own_geometry);
    if(result==1 && count==0)return 0;
    return result;
}
#endif
