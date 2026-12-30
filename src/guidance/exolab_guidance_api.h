#ifndef EXOLAB_GUIDANCE_API_H
#define EXOLAB_GUIDANCE_API_H
/* EXOLab Guidance Track public ABI 1.
 * SDK 18 / game build 25480438. Game-thread only; do not call from render,
 * network, worker, or DllMain. The caller owns ExoGuidanceTrack state.
 * This is the SENSOR/LOCK service; a weapon implements its own firing,
 * ammunition, missile binding and flight-control policy.
 */
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define EXOLAB_GUIDANCE_ABI 1u
#define EXOLAB_GUIDANCE_IGNORE_TERRAIN 1u
#define EXOLAB_GUIDANCE_SEARCHING 1u
#define EXOLAB_GUIDANCE_ACQUIRING 2u
#define EXOLAB_GUIDANCE_LOCKED 3u
/* Profile constants mirror the Ballista's pre-existing categorization. */
#define EXOLAB_GUIDANCE_PROFILE_HEAVY 1u
#define EXOLAB_GUIDANCE_PROFILE_ELITE 2u
#define EXOLAB_GUIDANCE_PROFILE_CHAFF 3u

typedef struct ExoGuidanceParams {
 uint32_t size;
 float range_m;          /* 20..800 */
 float acquire_s;        /* 0.05..10 */
 float dead_zone_m;      /* advisory; does not silently block firing */
 uint32_t profile;       /* 1 Heavy, 2 Elite, 3 Chaff */
 uint32_t flags;         /* EXOLAB_GUIDANCE_IGNORE_TERRAIN or zero */
} ExoGuidanceParams;

typedef struct ExoGuidanceTrack {
 uint32_t size;
 uint32_t target_entity; /* live game entity instance, valid until despawn */
 uint32_t state;         /* searching / acquiring / locked */
 uint32_t reserved;
 float progress;         /* 0..1 */
 float distance_m;
 float rescan_s;         /* private cache; caller initializes to zero */
 float target_point[3];  /* sampled visible collider point (world XYZ) */
} ExoGuidanceTrack;

typedef struct ExoGuidanceEffective {
 uint32_t size;
 float range_m;
 float acquire_s;
 float dead_zone_m;
 uint32_t profile;
 uint32_t terrain_los_required;
 uint32_t uplink_active;
 uint32_t reserved;
} ExoGuidanceEffective;

typedef struct ExoGuidanceApi {
 uint32_t size;
 uint32_t abi;
 /* Query/update on HfApi's game thread. arm_entity = mounted weapon instance. */
 int (*update)(uint32_t arm_entity,float dt,const ExoGuidanceParams *params,ExoGuidanceTrack *state);
 /* Reset when deselected, dismounted, reloaded, or when the weapon fires. */
 int (*reset)(ExoGuidanceTrack *state);
 /* Existing Ballista values, including a currently equipped Uplink. */
 int (*ballista_effective)(const char *equipment_id,ExoGuidanceEffective *out);
} ExoGuidanceApi;

typedef const ExoGuidanceApi *(*ExoGetGuidanceApi)(uint32_t version);
/* Lookup: GetModuleHandleA("mechlab.dll") + GetProcAddress(...,
 * "exolab_guidance_get_api"). Never load modules inside DllMain. */
#ifdef __cplusplus
}
#endif
#endif
