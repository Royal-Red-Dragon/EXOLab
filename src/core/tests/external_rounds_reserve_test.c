/* GL/P-77 rounds-feed passive tests: starting and spare are independently
 * scaled; donor remains unmodified; switching profile restores originals. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include "../ml_api.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int g_active_profile=-1;
#include "../ml_catalog.h"
static HfMod*g_mod;
static int g_loaded=1;
static uint32_t g_scan_requested;
static void ml_external_stats_dirty(void){}
#include "../ml_arsenal.h"
#include "../ml_provenance.h"
#define ML_AUTO_TURRET_UTILITY_ID "somethinglurks.utility.auto-defense-turret"
static uint64_t g_turret_private_entity,g_aux_turret_private_entity;
static uint32_t g_turret_ready,g_aux_turret_ready;
#include "../ml_native_passives.h"
#include "../ml_stats.h"
#define EXT "somethinglurks.weapon.exp-glp77-chemical-right"
#define EXT_ENTITY UINT64_C(0x16060c5e3ac82070)
#define DONOR MLA_BREAKTHROUGH_FLAK_R
static HfWeaponRounds own_rounds,donor_rounds;
static HfProjectileWeapon own_pw,donor_pw;
static HfWeaponData own_data,donor_data;
static struct {const HfApi*api;} core,provider;
static int edits,reverts;
void*GetModuleHandleA(const char*x){(void)x;return 0;}
void*GetProcAddress(void*x,const char*y){(void)x;(void)y;return 0;}
static void*records(HfMod*m,HfRef id,const char*name,uint32_t layout,uint32_t length){
 (void)layout;(void)length;
 if(id!=EXT_ENTITY&&id!=DONOR)return NULL;
 if(id==EXT_ENTITY&&m!=(HfMod*)&provider)return NULL;
 if(!strcmp(name,"WeaponRoundsComponentData"))return id==DONOR?&donor_rounds:&own_rounds;
 if(!strcmp(name,"ProjectileWeaponComponentData"))return id==DONOR?&donor_pw:&own_pw;
 if(!strcmp(name,"WeaponDataComponentData"))return id==DONOR?&donor_data:&own_data;
 return NULL;
}
static int no_read(HfMod*m,HfRef id,const HfField*f,HfLiveValue*out){(void)m;(void)id;(void)f;(void)out;return 0;}
static int set_live(HfMod*m,HfRef id,const HfField*f,const HfValue*v,uint32_t flags){
 assert(m==(HfMod*)&core&&id==EXT_ENTITY&&!flags);
 void*record=records((HfMod*)&provider,id,f->component,0,0);
 assert(record);
 if(f->type!=HF_TYPE_U32)return 0;
 uint32_t num=v?(uint32_t)v->number:0u;
 if(!v){
  if(f->offset==offsetof(HfWeaponRounds,starting_rounds))num=64;
  else if(f->offset==offsetof(HfWeaponRounds,spare_rounds))num=48;
  else return 0;
 }
 memcpy((unsigned char*)record+f->offset,&num,4);
 if(v)edits++;else reverts++;
 return HF_APPLIES_RESPAWN;
}
static void log_nop(HfMod*m,const char*fmt,...){(void)m;(void)fmt;}
int main(void){
 HfApi api={0};api.record=records;api.get_live=no_read;api.set_live=set_live;api.log=log_nop;
 core.api=provider.api=&api;g_mod=(HfMod*)&core;
 g_active_profile=0;g_profile_count=1;
 ml_copy(g_profiles[0].frame_id,96,"somethinglurks.frame.scout");
 ml_copy(g_frames[0].id,96,"somethinglurks.frame.scout");g_frame_count=1;
 g_frames[0].slots=4;
 ml_copy(g_frames[0].slot[2].kind,20,"passive");
 ml_copy(g_frames[0].slot[3].kind,20,"passive");
 ml_copy(g_profiles[0].item_ids[1],96,EXT);
 ml_copy(g_profiles[0].item_ids[2],96,"somethinglurks.passive.internal-magazine");
 own_rounds.starting_rounds=64;own_rounds.spare_rounds=48;
 donor_rounds.starting_rounds=64;donor_rounds.spare_rounds=48;
 own_pw.fire_rate[1]=38;donor_pw.fire_rate[1]=38;
 ml_external_count=1;ml_external_generation=1;
 struct MlExternalWeapon*e=&ml_external[0];ml_external_copy(e->id,EXT);
 e->entity=EXT_ENTITY;e->donor=DONOR;e->owner=(HfMod*)&provider;
 e->kind=ML_W_FEED_ROUNDS;e->mask=ML_W_POSITION_RIGHT;e->ready=1;
 ml_native_apply(g_mod);
 assert(own_rounds.starting_rounds==80 && own_rounds.spare_rounds==60);
 assert(donor_rounds.starting_rounds==64 && donor_rounds.spare_rounds==48);
 assert(edits==2);
 assert(ml_native_ledger(EXT_ENTITY,(HfField)HF_FIELD(WeaponRounds,spare_rounds),0,0));
 assert(ml_stats_capture(g_mod));
 const MlArmStat*stat=ml_stats_arm(EXT);
 assert(stat && stat->known && stat->ammo==80 && stat->spare==60);
 assert((int)stat->base_ammo==64 && (int)stat->base_spare==48);
 ml_copy(g_profiles[0].item_ids[2],96,"");
 ml_native_apply(g_mod);
 assert(own_rounds.starting_rounds==64 && own_rounds.spare_rounds==48);
 assert(reverts==2);
 /* One registered private entity with BOTH positions cannot receive the
  * ammunition multiplier twice, even if the same ID is selected in both arms. */
 e->mask=ML_W_POSITION_LEFT|ML_W_POSITION_RIGHT;
 ml_copy(g_profiles[0].item_ids[0],96,EXT);
 ml_copy(g_profiles[0].item_ids[1],96,EXT);
 ml_copy(g_profiles[0].item_ids[2],96,"somethinglurks.passive.internal-magazine");
 ml_native_apply(g_mod);
 assert(own_rounds.starting_rounds==80 && own_rounds.spare_rounds==60);
 assert(donor_rounds.starting_rounds==64 && donor_rounds.spare_rounds==48);
 ml_copy(g_profiles[0].item_ids[2],96,"");
 ml_native_apply(g_mod);
 assert(own_rounds.starting_rounds==64 && own_rounds.spare_rounds==48);
 puts("GL/P-77 external rounds reserve: starting+spare, donor isolation, rollback, dual-mount no-double-apply passed.");
 return 0;
}
