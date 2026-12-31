#ifndef ML_CREW_ANIMATION_H
#define ML_CREW_ANIMATION_H

#include "../animation_lookup.h"

int exolab_scout_crew_gait(uint32_t unit,float *gait,float *walk,float *mix);
int exolab_assault_crew_gait(uint32_t unit,float *gait,float *walk);

void exolab_sc8_request(unsigned,uint32_t,float);
int exolab_sc8_running(uint32_t);
static const uint32_t ml_crew_rotor_flags[2]={ML_CREW_GLADIUS_LEFT,ML_CREW_GLADIUS_RIGHT};
static struct MlCrewAnimation {
 uint32_t entity,unit;
 float gait,walk;
 MlGladiusRotor rotor[2];
} ml_crew_animation[EXOLAB_SQUAD_SIZE-1];

static void ml_crew_animation_pose(uint32_t unit,MlCrewPose *pose){
 if(!unit)return;
 for(unsigned side=0;side<2;side++){
  const MlGuillotineArm *arm=&ml_guillotine_arms[side];
  if(__atomic_load_n(&arm->feed,__ATOMIC_ACQUIRE)==MLA_PULSE_HEAT_FEED &&
     arm->status==ML_ENERGY_FIRING &&
     !__atomic_load_n(&ml_guillotine_blocked,__ATOMIC_ACQUIRE))
   pose->flags|=ml_crew_rotor_flags[side];
 }
 float mix=0.f;
 if(exolab_scout_crew_gait(unit,&pose->gait,&pose->walk_gait,&mix))
  pose->flags|=ML_CREW_GAIT|((uint32_t)(mix*255.f+.5f)<<8);
 else if(exolab_assault_crew_gait(unit,&pose->gait,&pose->walk_gait))
  pose->flags|=ML_CREW_GAIT;
}

static void ml_crew_animation_gait(HfMod *mod,struct MlCrewAnimation *display,const MlCrewPose *pose){
 const int sprinting=(pose->flags&ML_CREW_GAIT)!=0;
 if(!sprinting && !display->gait)return;
 HfFn_UnitAnimationGetVariable get=NULL;
 HfFn_UnitAnimationSetVariable set=NULL;
 exolab_animation_functions(mod,&get,&set);
 HfFn_UnitAnimationFindVariable find=exolab_animation_find(mod);
 if(!get || !set || !find || find(display->unit,EXOLAB_GAIT_VARIABLE)!=EXOLAB_GAIT_INDEX)return;
 const float current=get(display->unit,EXOLAB_GAIT_INDEX);
 if(!(current>=.5f && current<=10.f))return;
 const float target=sprinting?exolab_sc8_divisor(pose->gait,exolab_sc8_running(display->unit)):display->walk;
 if(current!=target && (sprinting || current==display->gait))
  set(display->unit,EXOLAB_GAIT_INDEX,target);

 display->gait=sprinting?target:0.f;
 display->walk=sprinting?pose->walk_gait:0.f;
}

static void ml_crew_animation_tick(HfMod *mod,uint32_t local_unit,float dt){
 HfFn_EntityDescriptor lookup=hf_fn_EntityDescriptor(mod);
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE-1;i++){
  struct MlCrewAnimation *display=&ml_crew_animation[i];
  MlCrewPose pose={0};
  uint32_t unit=0;
  const int remote=exolab_coop_crew_remote(mod,i,&unit,&pose);
  const uint32_t entity=remote?ml_coop_crew[i].entity:0;
  if(display->unit && (display->entity!=entity || display->unit!=unit || unit==local_unit)){
   MlTurretEntity hull;
   if(display->unit!=local_unit && ml_turret_describe(mod,lookup,display->entity,&hull) &&
      hull.unit==display->unit && exolab_chassis_frame(hull.resource))
    ml_crew_animation_gait(mod,display,&(MlCrewPose){0});
   *display=(struct MlCrewAnimation){0};
  }
  unsigned weight=(pose.flags&ML_CREW_STRIDE_MASK)>>8;
  MlTurretEntity scout;
  int eligible=remote && unit!=local_unit && weight && (pose.flags&ML_CREW_GAIT) &&
     ml_turret_describe(mod,lookup,entity,&scout) && scout.unit==unit && exolab_chassis_frame(scout.resource)==1u;
  exolab_sc8_request(i+1,eligible?unit:0,weight/255.f);
  if(!remote || unit==local_unit)continue;
  if(!(pose.flags&(ML_CREW_GAIT|ML_CREW_GLADIUS_LEFT|ML_CREW_GLADIUS_RIGHT)) &&
     !display->unit)continue;
  display->unit=unit;
  display->entity=entity;
  ml_crew_animation_gait(mod,display,&pose);
  if(!(pose.flags&(ML_CREW_GLADIUS_LEFT|ML_CREW_GLADIUS_RIGHT)) &&
     display->rotor[0].speed<=0.f && display->rotor[1].speed<=0.f)continue;
  uint32_t children[5]={0};
  if(!ml_turret_mount_children(mod,entity,children))continue;
  for(unsigned side=0;side<2;side++){
   MlTurretEntity arm;
   uint32_t arm_unit=0;
   if(ml_turret_describe(mod,lookup,children[side],&arm) &&
      ml_energy_arm_type(arm.resource)==MLA_PULSE_HEAT_FEED)arm_unit=arm.unit;
   ml_gladius_rotor_step(mod,&display->rotor[side],side,arm_unit,
                        (pose.flags&ml_crew_rotor_flags[side])!=0,dt);
  }
 }
}

#endif
