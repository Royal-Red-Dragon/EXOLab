#ifndef EXOLAB_GLADIUS_ROTOR_H
#define EXOLAB_GLADIUS_ROTOR_H
#include <math.h>

#define ML_GLADIUS_ROTOR UINT32_C(0x2c44c592)
#define ML_GLADIUS_TURN 6.28318530718f

typedef struct MlGladiusRotor {
 uint32_t unit,node;
 float angle,speed;
} MlGladiusRotor;
static MlGladiusRotor ml_gladius_rotors[2];
static HfFn_UnitAlive ml_gladius_rotor_alive;
static HfFn_UnitResourceName ml_gladius_rotor_resource;
static HfFn_UnitHasNode ml_gladius_rotor_has;
static HfFn_UnitNode ml_gladius_rotor_node;
static HfFn_UnitNumSceneGraphItems ml_gladius_rotor_items;
static HfFn_UnitSetLocalRotation ml_gladius_rotor_rotate;
static uint64_t ml_gladius_models[2];
static int ml_gladius_rotor_reported;
uintptr_t exolab_unit_entry(const HfApi*,uintptr_t,size_t,uintptr_t,unsigned,unsigned);

static void ml_gladius_rotor_init(HfMod *mod){
 const HfApi *api=HF_API(mod);
 ml_gladius_rotor_alive=hf_fn_UnitAlive(mod);
 ml_gladius_rotor_resource=hf_fn_UnitResourceName(mod);
 ml_gladius_rotor_has=hf_fn_UnitHasNode(mod);
 ml_gladius_rotor_node=hf_fn_UnitNode(mod);
 ml_gladius_rotor_items=hf_fn_UnitNumSceneGraphItems(mod);
 ml_gladius_rotor_rotate=hf_fn_UnitSetLocalRotation(mod);
 size_t size=0;
 const uintptr_t exe=api->module_base("helldivers2.exe",&size);
 if(exe && size==60719104u){
  const uintptr_t table=exe+0x27c8f10u;
  if(!ml_gladius_rotor_alive)
   ml_gladius_rotor_alive=(HfFn_UnitAlive)exolab_unit_entry(api,exe,size,table,0x720,0x1feeb0);
  if(!ml_gladius_rotor_resource)
   ml_gladius_rotor_resource=(HfFn_UnitResourceName)exolab_unit_entry(api,exe,size,table,0x750,0x1fc120);
  if(!ml_gladius_rotor_has)
   ml_gladius_rotor_has=(HfFn_UnitHasNode)exolab_unit_entry(api,exe,size,table,0x6d0,0x1fe590);
  if(!ml_gladius_rotor_node)
   ml_gladius_rotor_node=(HfFn_UnitNode)exolab_unit_entry(api,exe,size,table,0x6d8,0x1fe5e0);
  if(!ml_gladius_rotor_items)
   ml_gladius_rotor_items=(HfFn_UnitNumSceneGraphItems)exolab_unit_entry(api,exe,size,table,0x4f8,0x2047b0);
 }
 ml_gladius_models[0]=api->resource_hash(ML_NEW_ARM_ASSET "gladius_left");
 ml_gladius_models[1]=api->resource_hash(ML_NEW_ARM_ASSET "gladius_right");
 if(!ml_gladius_rotor_alive || !ml_gladius_rotor_resource || !ml_gladius_rotor_has ||
    !ml_gladius_rotor_node || !ml_gladius_rotor_items || !ml_gladius_models[0] || !ml_gladius_models[1])
  ml_gladius_rotor_rotate=NULL;
 if(!ml_gladius_rotor_reported || ml_gladius_rotor_rotate){
  api->log(mod,"EXOLAB GLADIUS: rotor API %s",ml_gladius_rotor_rotate?"ready":"unavailable");
  ml_gladius_rotor_reported=1;
 }
}

static void ml_gladius_rotor_step(HfMod *mod,MlGladiusRotor *rotor,unsigned side,uint32_t unit,int firing,float dt){
 if(rotor->unit!=unit)*rotor=(MlGladiusRotor){0};
 if(!unit || (!firing && rotor->speed<=0.f) || !(dt>0.f && dt<=.3f))return;
 if(!ml_gladius_rotor_rotate){
  if(ml_gladius_rotor_reported)return;
  ml_gladius_rotor_init(mod);
 }
 if(!ml_gladius_rotor_rotate || !ml_gladius_rotor_alive(unit))return;
 if(!rotor->node){
  if(ml_gladius_rotor_resource(unit)!=ml_gladius_models[side] ||
     !ml_gladius_rotor_has(unit,ML_GLADIUS_ROTOR))return;
  const uint32_t node=ml_gladius_rotor_node(unit,ML_GLADIUS_ROTOR);
  if(!node || node>=ml_gladius_rotor_items(unit))return;
  rotor->unit=unit;
  rotor->node=node;
  HF_API(mod)->log(mod,"EXOLAB GLADIUS: rotor bound side=%u unit=%u node=%u",side,unit,node);
 }
 if(dt>.10f)dt=.10f;
 const float max_speed=4.f*ML_GLADIUS_TURN;
 rotor->speed+=firing?100.f*dt:-120.f*dt;
 if(rotor->speed>max_speed)rotor->speed=max_speed;
 if(rotor->speed<0.f)rotor->speed=0.f;
 rotor->angle+=rotor->speed*dt;
 if(rotor->angle>=ML_GLADIUS_TURN)rotor->angle-=ML_GLADIUS_TURN;
 /* Both authored rotors have an identity local bind rotation and point along +Y.
  * The muzzle is a sibling, so this pose changes only the moving geometry. */
 const float half=rotor->angle*.5f;
 _Alignas(16) const float rotation[4]={0.f,sinf(half),0.f,cosf(half)};
 ml_gladius_rotor_rotate(unit,(int32_t)rotor->node,rotation);
}

#endif
