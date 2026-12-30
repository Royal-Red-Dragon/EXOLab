/* Verify old Scout loadouts retain utility/reactor when passive.2 is inserted. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include <assert.h>
#include <stdio.h>
static int g_active_profile=-1;
#include "../ml_catalog.h"
int main(void){
 MlProfile p={0};ml_copy(p.frame_id,sizeof p.frame_id,"somethinglurks.frame.scout");
 ml_copy(p.item_ids[0],96,"a.weapon.left");
 ml_copy(p.item_ids[1],96,"a.weapon.right");
 ml_copy(p.item_ids[2],96,"somethinglurks.passive.expanded-fuel-tanks");
 ml_copy(p.item_ids[3],96,"a.utility");
 ml_copy(p.item_ids[4],96,"somethinglurks.reactor.standard");
 ml_upgrade_profile_layout(&p,1);
 assert(!p.item_ids[3][0]);
 assert(ml_equal(p.item_ids[4],"a.utility"));
 assert(!p.item_ids[5][0]);
 assert(ml_equal(p.item_ids[6],"somethinglurks.reactor.standard"));
 assert(ml_equal(p.item_ids[2],"somethinglurks.passive.expanded-fuel-tanks"));
 ml_copy(p.item_ids[3],96,"somethinglurks.passive.internal-cooling-matrix");
 ml_upgrade_profile_layout(&p,3);
 assert(ml_equal(p.item_ids[3],"somethinglurks.passive.internal-cooling-matrix"));
 assert(ml_equal(p.item_ids[4],"a.utility"));
 ml_copy(p.frame_id,sizeof p.frame_id,"somethinglurks.frame.soldier");
 ml_upgrade_profile_layout(&p,1);
 assert(ml_equal(p.item_ids[3],"somethinglurks.passive.internal-cooling-matrix"));
 /* v2 Scout: reactor index 5 becomes 6; support stays index 4. */
 MlProfile v2={0};ml_copy(v2.frame_id,sizeof v2.frame_id,"somethinglurks.frame.scout");
 ml_copy(v2.item_ids[3],96,"p.two");ml_copy(v2.item_ids[4],96,"u.support");
 ml_copy(v2.item_ids[5],96,"r.stock");
 ml_upgrade_profile_layout(&v2,2);
 assert(ml_equal(v2.item_ids[3],"p.two"));
 assert(ml_equal(v2.item_ids[4],"u.support"));
 assert(!v2.item_ids[5][0]);
 assert(ml_equal(v2.item_ids[6],"r.stock"));
 ml_upgrade_profile_layout(&v2,3);
 assert(ml_equal(v2.item_ids[6],"r.stock"));
 /* v2 Soldier uses identical index migration. */
 MlProfile soldier={0};ml_copy(soldier.frame_id,sizeof soldier.frame_id,"somethinglurks.frame.soldier");
 ml_copy(soldier.item_ids[5],96,"r.soldier");ml_upgrade_profile_layout(&soldier,2);
 assert(ml_equal(soldier.item_ids[6],"r.soldier"));assert(!soldier.item_ids[5][0]);
 /* Third-party frame slot orders are not subject to built-in migrations. */
 MlProfile third={0};ml_copy(third.frame_id,sizeof third.frame_id,"other.frame");
 ml_copy(third.item_ids[5],96,"external.item");ml_upgrade_profile_layout(&third,2);
 assert(ml_equal(third.item_ids[5],"external.item"));
 puts("Scout v1/v2, Soldier v2, and v3 idempotent migration passed.");
 return 0;
}
