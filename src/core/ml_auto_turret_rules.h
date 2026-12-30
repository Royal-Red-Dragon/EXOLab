/* Pure guardrails for the experimental M-103 donor mount. */
#ifndef ML_AUTO_TURRET_RULES_H
#define ML_AUTO_TURRET_RULES_H
#include <stdint.h>
#include "ml_utility_ids.h"
#define ML_AUTO_TURRET_UTILITY_ID "somethinglurks.utility.auto-defense-turret"
static inline int ml_auto_turret_candidate(uint32_t behavior,uint32_t magazine,uint32_t rounds){
 return behavior>0 && (magazine>0 || rounds>0);
}

/* Unit identity validated against the HD2SDK exported .unit resource table. */
#define ML_M103_GUN_UNIT UINT64_C(0x4DF41F84668D07FB)
/* MurmurHash64A("back_top_hinge_01", 17, 0) high 32 bits. */
#define ML_M103_BACK_TOP_HINGE UINT32_C(0x7CA6EEE6)
/* IdString32 of exolab_utility_attach_shoulder_right. */
#define ML_M103_RIGHT_SHOULDER UINT32_C(0x98B3B9BE)
static inline int ml_auto_turret_slot_ok(uint64_t slot2_entity,uint32_t slot2_node,int arm_l,int arm_r){
 return !slot2_entity && !slot2_node && arm_l!=2 && arm_r!=2;
}
#endif
