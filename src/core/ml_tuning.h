#pragma once
#include "ml_passive_rules.h"
#include "ml_tuning_rules.h"
#define ML_TUNING 1
/* Only tune_work can be saved. tune_personal is the startup snapshot. */
static MlTuneFile tune_live,tune_personal,tune_saved,tune_work;
static char tune_path[ML_PATH];
static int tune_fault;
static void tune_load(void){
 ml_copy(tune_path,ML_PATH,g_profile_dir);ml_cat(tune_path,ML_PATH,"\\exolab-tuning-v1.bin");
 static char data[sizeof(MlTuneFile)+2];
 int n=ml_read_file(tune_path,data,sizeof data);
 tune_live=(MlTuneFile){1,0};
 if(n>=0){
  if(n<=sizeof tune_live)__builtin_memcpy(&tune_live,data,n);
  if(!tune_valid(&tune_live,n)){tune_live=(MlTuneFile){1,0};tune_fault=1;}
 }
 tune_migrate(&tune_personal,&tune_live);
 tune_saved=tune_live=tune_personal;
}
static int tune_save(void){
 int n=8+tune_work.count*sizeof(MlTune);
 if(!tune_valid(&tune_work,n) || !tune_path[0] || ml_str_len(tune_path)+5>ML_PATH)return 0;
 char tmp[ML_PATH];ml_copy(tmp,ML_PATH,tune_path);ml_cat(tmp,ML_PATH,".tmp");
 if(!ml_write_file(tmp,(const char*)&tune_work,n) ||
    !MoveFileExA(tmp,tune_path,ML_MOVE_REPLACE|ML_MOVE_WRITE_THROUGH)){
  DeleteFileA(tmp);return 0;
 }
 tune_saved=tune_work;tune_fault=0;return 1;
}
static void tune_rule(MlPassiveRule *r,const MlTune*t,int weapon){
 if(!t)return;
 if(weapon){
  r->arm_mul*=tune_mul(t,T_HP);r->arm_armor_add+=t->value[T_ARMOR];
 }else{
  r->health_mul*=tune_mul(t,T_HP);r->zone_health_mul*=tune_mul(t,T_HP);
  r->armor_add+=t->value[T_ARMOR];r->distributed_armor_add+=t->value[T_ARMOR];
 }
 r->all_rate_mul*=tune_mul(t,T_RATE);r->ammo_mul*=tune_mul(t,T_AMMO);
 r->spread_mul*=tune_mul(t,T_SPREAD);r->weapon_damage_mul*=tune_mul(t,T_HIT);
 r->utility_ammo_mul*=tune_mul(t,T_UTILITY);r->utility_cooldown_mul*=tune_mul(t,T_DELAY);
 r->reload_mul*=tune_mul(t,T_RELOAD);r->auxiliary_mul*=tune_mul(t,T_REACH);
 r->turn_mul*=tune_mul(t,T_SPEED);
}
static void tune_profile(MlPassiveRule *r,const MlProfile *p,float *heat,float *cool,float *fuel){
 if(!p || !tune_live.count)return;
 for(int f=0;f<g_frame_count;f++)if(ml_equal(g_frames[f].id,p->frame_id)){
  for(int j=-1;j<g_frames[f].slots;j++){
   if(j>=0 && ml_equal(g_frames[f].slot[j].kind,"weapon"))continue;
   const char *id=j<0?p->frame_id:p->item_ids[j];
   int duplicate=0;
   for(int i=0;i<j;i++)if(ml_equal(id,p->item_ids[i]))duplicate=1;
   if(duplicate)continue;
   const MlTune*t=tune_find(&tune_live,id);
   if(!t)continue;
   tune_rule(r,t,0);
   if(heat)*heat*=tune_mul(t,T_HEAT);
   if(cool)*cool*=tune_mul(t,T_COOL);
   if(fuel)*fuel*=tune_mul(t,T_FUEL);
  }
  break;
 }
}
void exolab_tune_frame(HfMod*mod,uint32_t entity,MlPassiveRule*r,float*heat,float*cool,float*fuel){
 if(!tune_live.count)return;
 MlTurretEntity d;
 const MlProfile *p=ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),entity,&d)?ml_coop_chassis_profile(d.resource):NULL;
 tune_profile(r,p,heat,cool,fuel);
}
static float tune_hit(uint64_t resource){
 if(!resource || !tune_live.count)return 1.f;
 for(int i=0;i<MLA_COUNT;i++)if(ml_arsenal[i].entity==resource)
  return tune_mul(tune_find(&tune_live,ml_arsenal[i].id),T_HIT);
 for(int i=0;i<ml_external_count;i++)if(ml_external[i].ready && ml_external[i].entity==resource)
  return tune_mul(tune_find(&tune_live,ml_external[i].id),T_HIT);
 return 1.f;
}
