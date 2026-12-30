/* Offline ABI registration tests with a mock HellForge record provider.
 * Verifies correct manifest/side matching and private-record fail-closed. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../ml_api.h"
static int g_active_profile=-1;
#include "../ml_catalog.h"
static HfMod *g_mod;
static int dirty_requests;
static void ml_external_stats_dirty(void){dirty_requests++;}
#include "../ml_arsenal.h"
#define EXT_ID "somethinglurks.weapon.extended-gatling-right"
#define DONOR UINT64_C(0x08F6089289C83D22)
#define PRIVATE UINT64_C(0x1010101010101010)
static HfWeaponMagazine donor_record,own_record;
static int alias_record;
static void* record(HfMod*mod,HfRef id,const char*component,uint32_t layout,uint32_t size){
 (void)mod;(void)layout;(void)size;
 if(strcmp(component,"WeaponMagazineComponentData"))return NULL;
 if(id==DONOR)return &donor_record;
 if(id==PRIVATE)return alias_record?&donor_record:&own_record;
 return NULL;
}
static void manifest_load(const char*path,const char*source){
 FILE*f=fopen(path,"rb");assert(f);
 size_t n=fread(g_read_buffer,1,sizeof(g_read_buffer)-1,f);fclose(f);
 assert(n>0);g_read_buffer[n]=0;
 assert(ml_catalog_read(g_read_buffer,(int)n,source));
}
int main(int argc,char**argv){
 assert(argc==3);
 HfApi api={0};api.record=record;
 struct {const HfApi *api;} fake={&api};
 g_mod=(HfMod*)&fake;
 manifest_load(argv[1],"somethinglurks.mech-lab");
 int builtin_count=g_equip_count;
 manifest_load(argv[2],"somethinglurks.exolab-arsenal-demo");
 assert(g_equip_count==builtin_count+1);
 ml_external_catalog_ready=1;
 for(int i=0;i<MLA_COUNT;i++){
  const MlArsenalDef *def=&ml_arsenal[i];
  const MlEquipment *item=ml_external_manifest(def->id);
  assert(item && item->mount_mask==def->position);
  if(!ML_ENABLE_TESLA && def->ammo_type==MLA_TESLA_FEED){
   assert(!g_arsenal_api.supports_position(def->id,item->mount_mask));
   assert(!g_arsenal_api.resolve(def->id));
  }else assert(g_arsenal_api.supports_position(def->id,item->mount_mask));
  assert(!g_arsenal_api.supports_position(def->id,item->mount_mask^3u));
  for(int j=0;j<i;j++)assert(strcmp(ml_arsenal[j].resource_name,def->resource_name));
 }
 assert(g_arsenal_api.abi==1);
 assert(g_arsenal_api.resolve==ml_arsenal_resolve);
 assert(g_arsenal_api.magazine_capacity==ml_arsenal_capacity);
 assert(g_arsenal_api.size==sizeof(MlArsenalApi));
 assert(g_arsenal_api.supports_position(ML_W_PATRIOT_ROCKET_L,ML_W_POSITION_LEFT));
 assert(!g_arsenal_api.supports_position(ML_W_PATRIOT_ROCKET_L,ML_W_POSITION_RIGHT));
 assert(g_arsenal_api.supports_position(ML_W_COMPATRIOT_GAT_R,ML_W_POSITION_RIGHT));
 assert(!g_arsenal_api.supports_position(ML_W_COMPATRIOT_GAT_R,ML_W_POSITION_LEFT));
 assert(!g_arsenal_api.supports_position(EXT_ID,ML_W_POSITION_RIGHT));
 assert(g_arsenal_api.resolve(EXT_ID)==0);
 own_record.capacity=1500;
 MlExternalWeaponRegistration reg={sizeof reg,EXT_ID,PRIVATE,DONOR,ML_W_POSITION_RIGHT,ML_W_FEED_MAGAZINE};
 /* A manifest description is not a functional arm until verified. */
 assert(!g_arsenal_api.register_external(g_mod,&(MlExternalWeaponRegistration){sizeof reg,"example.weapon.not-listed",PRIVATE,DONOR,ML_W_POSITION_RIGHT,ML_W_FEED_MAGAZINE}));
 assert(!g_arsenal_api.register_external(g_mod,&(MlExternalWeaponRegistration){sizeof reg,ML_W_PATRIOT_GATLING_R,PRIVATE,DONOR,ML_W_POSITION_RIGHT,ML_W_FEED_MAGAZINE}));
 assert(!g_arsenal_api.register_external(g_mod,&(MlExternalWeaponRegistration){sizeof reg,EXT_ID,PRIVATE,DONOR,ML_W_POSITION_LEFT,ML_W_FEED_MAGAZINE}));
 assert(!g_arsenal_api.register_external(g_mod,&(MlExternalWeaponRegistration){sizeof reg,EXT_ID,DONOR,DONOR,ML_W_POSITION_RIGHT,ML_W_FEED_MAGAZINE}));
 assert(!g_arsenal_api.register_external(g_mod,&(MlExternalWeaponRegistration){sizeof reg,EXT_ID,PRIVATE,DONOR,ML_W_POSITION_RIGHT,ML_W_FEED_ROUNDS}));
 alias_record=1;assert(!g_arsenal_api.register_external(g_mod,&reg));
 alias_record=0;ml_external_catalog_ready=0;assert(!g_arsenal_api.register_external(g_mod,&reg));
 ml_external_catalog_ready=1;
 assert(g_arsenal_api.register_external(g_mod,&reg));
 assert(g_arsenal_api.register_external(g_mod,&reg)); /* idempotent */
 assert(dirty_requests==1 && ml_external_generation==1); /* idempotent calls do not reset live passives */
 assert(ml_external[0].owner==g_mod);
 assert(ml_external_count==1);
 assert(g_arsenal_api.resolve(EXT_ID)==PRIVATE);
 assert(g_arsenal_api.magazine_capacity(EXT_ID)==1500);
 assert(g_arsenal_api.supports_position(EXT_ID,ML_W_POSITION_RIGHT));
 assert(!g_arsenal_api.supports_position(EXT_ID,ML_W_POSITION_LEFT));
 assert(!g_arsenal_api.supports_position(EXT_ID,ML_W_POSITION_LEFT|ML_W_POSITION_RIGHT));
 assert(!g_arsenal_api.register_external(g_mod,&(MlExternalWeaponRegistration){sizeof reg,EXT_ID,PRIVATE+1,DONOR,ML_W_POSITION_RIGHT,ML_W_FEED_MAGAZINE}));
 /* An entity-data reload invalidates the external result until revalidated. */
 ml_external[0].ready=0;
 assert(!g_arsenal_api.resolve(EXT_ID));
 assert(!g_arsenal_api.supports_position(EXT_ID,ML_W_POSITION_RIGHT));
 assert(g_arsenal_api.register_external(g_mod,&reg));
 assert(g_arsenal_api.resolve(EXT_ID)==PRIVATE);
 assert(ml_external_generation==2 && dirty_requests==2);
 /* A previously saved profile remains intact when a provider fails later. */
 MlProfile profile={0};unsigned side=0;
 strcpy(profile.frame_id,"somethinglurks.frame.scout");
 strcpy(profile.item_ids[1],EXT_ID);
 assert(ml_profile_arm_problem(&profile,&side));
 ml_arsenal_unavailable=UINT64_C(1)<<63;
 assert(!ml_profile_arm_problem(&profile,&side));
 alias_record=1;
 assert(!g_arsenal_api.register_external(g_mod,&reg));
 assert(!g_arsenal_api.resolve(EXT_ID));
 assert(ml_profile_arm_problem(&profile,&side) && side==ML_W_POSITION_RIGHT);
 assert(!strcmp(profile.item_ids[1],EXT_ID));
 alias_record=0;
 assert(g_arsenal_api.register_external(g_mod,&reg));
 assert(!ml_profile_arm_problem(&profile,&side));
 ml_arsenal_unavailable|=1;
 assert(ml_profile_arm_problem(&profile,&side) && side==ML_W_POSITION_LEFT);
 ml_arsenal_unavailable&=~UINT64_C(1);
 strcpy(profile.item_ids[1],ML_W_PATRIOT_ROCKET_L);
 assert(ml_profile_arm_problem(&profile,&side) && side==ML_W_POSITION_RIGHT);
 strcpy(profile.item_ids[1],"nonexistent.weapon");
 assert(ml_profile_arm_problem(&profile,&side));
 strcpy(profile.item_ids[1],"none");
 assert(!ml_profile_arm_problem(&profile,&side));
 for(unsigned i=0;i<ML_BUNDLED_COUNT;i++)assert(ml_external_manifest(ml_bundled_arm_ids[i]));
 puts("External registration: ABI v1 preservation, manifest match, side/clone checks, revalidation, and fallback passed.");
 return 0;
}
