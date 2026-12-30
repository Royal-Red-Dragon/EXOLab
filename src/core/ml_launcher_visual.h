#ifndef EXOLAB_ML_LAUNCHER_VISUAL_H
#define EXOLAB_ML_LAUNCHER_VISUAL_H

extern uint32_t exolab_rig_attach(HfMod*,uint32_t,uint32_t,uint64_t);
extern int exolab_rig_live(HfMod*,uint32_t,uint64_t);
extern void exolab_rig_detach(HfMod*,uint32_t,uint64_t);

static struct MlLauncherVisual {
 uint64_t chassis;
 uint32_t entity,unit,model;
} ml_launcher_visuals[24];
static uint64_t ml_launcher_model;
static float ml_launcher_visual_poll;

static void ml_launcher_visual_drop(HfMod *mod,struct MlLauncherVisual *visual){
 if(visual->model)exolab_rig_detach(mod,visual->model,ml_launcher_model);
 *visual=(struct MlLauncherVisual){0};
}
static void ml_launcher_visual_reset(HfMod *mod){
 for(unsigned i=0;i<24;i++)ml_launcher_visual_drop(mod,&ml_launcher_visuals[i]);
 ml_launcher_visual_poll=0.f;
}
static void ml_launcher_visual_spawn(HfMod *mod,const HfSpawnEvent *e,void *unused){
 (void)mod;(void)unused;
 if(!e || !e->entity || !ml_coop_chassis_frame(e->resource))return;
 struct MlLauncherVisual *free_slot=NULL;
 for(unsigned i=0;i<24;i++){
  if(ml_launcher_visuals[i].entity==e->entity)return;
  if(!ml_launcher_visuals[i].entity && !free_slot)free_slot=&ml_launcher_visuals[i];
 }
 if(free_slot)*free_slot=(struct MlLauncherVisual){.chassis=e->resource,.entity=e->entity};
}
static void ml_launcher_visual_destroyed(HfMod *mod,const HfKillEvent *e,void *unused){
 (void)unused;
 if(!e || !e->victim)return;
 for(unsigned i=0;i<24;i++)
  if(ml_launcher_visuals[i].entity==e->victim)ml_launcher_visual_drop(mod,&ml_launcher_visuals[i]);
}
static void ml_launcher_visual_tick(HfMod *mod,uint64_t equipped,float dt){
 const HfApi *api=HF_API(mod);
 ml_launcher_visual_poll+=dt;
 if(ml_launcher_visual_poll<.25f)return;
 ml_launcher_visual_poll=0.f;
 if(!equipped)return;
 if(!ml_launcher_model)ml_launcher_model=api->resource_hash("somethinglurks/exolab/stratagem_launcher");
 for(unsigned i=0;i<24;i++){
  struct MlLauncherVisual *v=&ml_launcher_visuals[i];
  if(v->chassis!=equipped)continue;
  uint32_t unit=0;
  if(!exolab_lookup_entity_unit(mod,v->entity,v->chassis,&unit)){
   if(v->unit)ml_launcher_visual_drop(mod,v);
   continue;
  }
  if(v->model && v->unit!=unit){
   exolab_rig_detach(mod,v->model,ml_launcher_model);
   v->model=0;
  }
  v->unit=unit;
  if(exolab_rig_live(mod,v->model,ml_launcher_model))continue;
  v->model=exolab_rig_attach(mod,unit,ML_SOCKET_RIGHT,ml_launcher_model);
  if(!v->model)v->model=exolab_rig_attach(mod,unit,ML_SOCKET_TOP,ml_launcher_model);
  if(v->model)api->log(mod,"EXOLAB LAUNCHER: shoulder model attached mech=%u",v->entity);
 }
}

#endif
