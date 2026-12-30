/* Separate support / auxiliary catalogs without changing ABI or ID format. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include <assert.h>
#include <stdio.h>
static int g_active_profile=-1;
#include "../ml_catalog.h"
int main(void){
 MlSlot support={0},aux={0};
 ml_copy(support.id,sizeof support.id,"utility.1");
 ml_copy(aux.id,sizeof aux.id,"utility.2");
 MlEquipment smoke={0},shield={0},old={0};
 ml_copy(smoke.kind,sizeof smoke.kind,"utility");
 ml_copy(smoke.category,sizeof smoke.category,"support");
 ml_copy(shield.kind,sizeof shield.kind,"utility");
 ml_copy(shield.category,sizeof shield.category,"auxiliary");
 ml_copy(old.kind,sizeof old.kind,"utility"); /* older add-on without category */
 assert(ml_utility_in_slot(&smoke,&support));
 assert(!ml_utility_in_slot(&smoke,&aux));
 ml_copy(smoke.id,sizeof smoke.id,"somethinglurks.utility.smoke-launchers");
 assert(ml_utility_in_slot(&smoke,&support));
 assert(ml_utility_in_slot(&smoke,&aux));
 assert(!ml_utility_in_slot(&shield,&support));
 assert(ml_utility_in_slot(&shield,&aux));
 assert(ml_utility_in_slot(&old,&support));
 assert(!ml_utility_in_slot(&old,&aux));
 puts("Smoke dual-slot compatibility and other utility slot restrictions passed.");
 return 0;
}
