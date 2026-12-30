#ifndef BALLISTA_EXOLAB_LOADOUT_H
#define BALLISTA_EXOLAB_LOADOUT_H
#include <stdint.h>
/* Exact read-only EXOLab ML_LOADOUT_ABI=1 prefix, verified against
 * EXOLab v0.13.13/src/core/ml_api.h. Game-thread-only; no writes. */
#define ML_LOADOUT_ABI 1u
typedef struct MlLoadoutApi {
 uint32_t size,abi;
 int (*get_item)(const char *frame_id,const char *slot_id,char *out_item,uint32_t out_capacity);
} MlLoadoutApi;
typedef const MlLoadoutApi* (*SlGetLoadoutApi)(uint32_t);
#endif
