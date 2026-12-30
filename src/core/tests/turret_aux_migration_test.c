/* In-memory migration keeps saved Support passive/utility choices isolated. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include <assert.h>
#include <stdio.h>
static int g_active_profile=-1;
#include "../ml_catalog.h"
#include "../ml_auto_turret_rules.h"
int main(void){
 MlProfile p={0};
 ml_copy(p.frame_id,sizeof p.frame_id,"somethinglurks.frame.soldier");
 ml_copy(p.item_ids[4],sizeof p.item_ids[4],"somethinglurks.utility.smoke-launchers");
 assert(ml_move_smoke_to_aux(&p));
 assert(!p.item_ids[4][0]);
 assert(ml_equal(p.item_ids[5],"somethinglurks.utility.smoke-launchers"));
 assert(!ml_move_smoke_to_aux(&p));
 MlProfile collision={0};
 ml_copy(collision.frame_id,sizeof collision.frame_id,"somethinglurks.frame.scout");
 ml_copy(collision.item_ids[4],sizeof collision.item_ids[4],"somethinglurks.utility.smoke-launchers");
 ml_copy(collision.item_ids[5],sizeof collision.item_ids[5],"another.provider.auxiliary");
 assert(!ml_move_smoke_to_aux(&collision));
 assert(ml_equal(collision.item_ids[4],"somethinglurks.utility.smoke-launchers"));
 assert(ml_equal(collision.item_ids[5],"another.provider.auxiliary"));
 MlProfile empty={0};
 ml_copy(empty.frame_id,sizeof empty.frame_id,"somethinglurks.frame.soldier");
 assert(!ml_move_smoke_to_aux(&empty));
 MlSlot a={0},b={0}; MlEquipment smoke={0},turret={0};
 ml_copy(a.id,sizeof a.id,"utility.1");ml_copy(b.id,sizeof b.id,"utility.2");
 ml_copy(smoke.kind,sizeof smoke.kind,"utility");ml_copy(smoke.category,sizeof smoke.category,"auxiliary");
 ml_copy(turret.kind,sizeof turret.kind,"utility");ml_copy(turret.category,sizeof turret.category,"support");
 assert(ml_utility_in_slot(&smoke,&b) && !ml_utility_in_slot(&smoke,&a));
 assert(ml_utility_in_slot(&turret,&a) && !ml_utility_in_slot(&turret,&b));
 assert(ML_M103_GUN_UNIT==UINT64_C(0x4DF41F84668D07FB));
 puts("MKS-9 Auxiliary migration, conflict preservation, and M-103 donor identity passed.");
 return 0;
}
