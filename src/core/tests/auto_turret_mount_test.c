#include <assert.h>
#include <stdio.h>
#include "../ml_auto_turret_rules.h"
int main(void){
 assert(ml_auto_turret_candidate(213u,120u,0u));
 assert(ml_auto_turret_candidate(213u,0u,120u));
 assert(!ml_auto_turret_candidate(0u,120u,0u));
 assert(!ml_auto_turret_candidate(0u,0u,0u));
 assert(!ml_auto_turret_candidate(213u,0u,0u));
 assert(ml_auto_turret_slot_ok(0,0,0,1));
 assert(!ml_auto_turret_slot_ok(1,0,0,1));
 assert(!ml_auto_turret_slot_ok(0,33,0,1));
 assert(!ml_auto_turret_slot_ok(0,0,2,1));
 assert(!ml_auto_turret_slot_ok(0,0,0,2));
 assert(ML_M103_GUN_UNIT==UINT64_C(0x4DF41F84668D07FB));
 assert(ML_M103_BACK_TOP_HINGE==UINT32_C(0x7CA6EEE6));
 puts("Auto-turret donor resource, attachment name hash, and free slot guards passed.");
 return 0;
}
