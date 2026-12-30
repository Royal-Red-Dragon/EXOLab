#pragma once
#include "ml_editor_rows.h"
#define ML_EDITOR_KEY UINT64_C(0x45584f4544495400)
static MlEditorRow editor_rows[7];
static unsigned editor_role;
static uint64_t editor_peer;
static void ml_editor_session(HfMod *mod,unsigned role,uint64_t peer,float dt){
 static float poll;
 const HfApi *api=HF_API(mod);
 if(role!=editor_role || peer!=editor_peer){
  editor_role=role;editor_peer=peer;poll=0;
  __builtin_memset(editor_rows,0,sizeof editor_rows);
  __atomic_store_n(&g_native_refresh,1u,__ATOMIC_RELEASE);
 }
 if(role==HF_SESSION_SOLO || !peer || !api->share_get || (poll-=dt)>0)return;
 poll=.5f;
 for(unsigned i=0;i<7;i++){
  MlEditorRow r={0};
  if(api->share_get(mod,ML_EDITOR_KEY+i,&r,sizeof r)!=sizeof r || !ml_editor_valid(&r,peer))r=(MlEditorRow){0};
  if(!__builtin_memcmp(&r,&editor_rows[i],sizeof r))continue;
  if(role==HF_SESSION_HOST){
   if(editor_rows[i].owner==peer && api->share_set)api->share_set(mod,ML_EDITOR_KEY+i,&editor_rows[i],sizeof r);
  }else{
   editor_rows[i]=r;
   __atomic_store_n(&g_native_refresh,1u,__ATOMIC_RELEASE);
  }
 }
}
/* Called only after restoring the previous ledger, before applying any
   loadout multipliers. Left wins only when both sides have explicit edits. */
static void ml_editor_apply(HfMod *mod){
 const HfApi *a=HF_API(mod);
 if(!a->get_live)return;
 const char*arms[][2]={
  {ML_W_PATRIOT_ROCKET_L,ML_W_PATRIOT_ROCKET_R},
  {ML_W_PATRIOT_GATLING_L,ML_W_PATRIOT_GATLING_R},
  {ML_W_BREAKTHROUGH_SHIELD_L,ML_W_BREAKTHROUGH_SHIELD_R},
  {ML_W_BREAKTHROUGH_FLAK_L,ML_W_BREAKTHROUGH_FLAK_R},
  {ML_W_EMANCIPATOR_AC_L,ML_W_EMANCIPATOR_AC_R}};
 const HfField fields[]={
  HF_FIELD(Health,health),HF_FIELD(Health,constitution),HF_FIELD(Health,armor_118),
  HF_FIELD(WeaponMagazine,capacity),HF_FIELD(WeaponMagazine,starting_magazines),
  HF_FIELD(WeaponMagazine,max_magazines),HF_FIELD(WeaponRounds,starting_rounds),
  HF_FIELD(WeaponRounds,spare_rounds),HF_FIELD_AT(ProjectileWeapon,fire_rate,0),
  HF_FIELD_AT(ProjectileWeapon,fire_rate,1),HF_FIELD_AT(ProjectileWeapon,fire_rate,2),
  HF_FIELD(WeaponData,horizontal_spread),HF_FIELD(WeaponData,vertical_spread),
  HF_FIELD(Rotation,rotation_turn_speed)};
 for(unsigned i=0;i<7;i++){
  HfRef id[2]={0};
  if(i<5){
   for(int s=0;s<2;s++){
    const MlArsenalDef*d=ml_arsenal_find(arms[i][s]);
    if(d && d->ready && d->entity!=d->base)id[s]=d->entity;
   }
  }else id[0]=i==5?ML_SCOUT_ENTITY:ml_assault_chassis();
  MlEditorRow row={.owner=editor_peer?editor_peer:1};
  int guest=editor_role==HF_SESSION_JOINER;
  if(guest)row=editor_rows[i];
  for(unsigned k=0;k<13;k++){
   if((i==2 && k>=3) || (i>=5 && k>=4) || (i<5 && k>=3 && k<=7 && ((i==3)!=(k>=6))))continue;
   HfField field=fields[i>=5 && k==3?13:k];
   HfLiveValue x[2]={0};int valid[2]={0};
   for(int s=0;s<2;s++){
    if(!id[s] || !a->get_live(mod,id[s],&field,&x[s]) ||
       x[s].now.type!=field.type || x[s].base.type!=field.type)continue;
    valid[s]=1;
    if(!guest)ml_editor_offer(&row,k,x[s].now.number,x[s].base.number);
   }
   for(int s=0;s<2;s++)if(valid[s]){
    double target=row.mask&(1u<<k)?row.value[k]:x[s].base.number;
    if((guest || (row.mask&(1u<<k))) && target!=x[s].now.number)
     ml_native_write(mod,id[s],field,target);
   }
  }
  if(editor_role==HF_SESSION_HOST && editor_peer && a->share_set){
   editor_rows[i]=row;
   a->share_set(mod,ML_EDITOR_KEY+i,&row,sizeof row);
  }
 }
}
