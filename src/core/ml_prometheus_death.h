#ifndef EXOLAB_ML_PROMETHEUS_DEATH_H
#define EXOLAB_ML_PROMETHEUS_DEATH_H

typedef struct MlPrometheusHull {
 uint64_t resource;
 uint32_t entity,unit;
 int configured,armed,located,dead,done,meltdown,blast_accepted,refusals;
 unsigned destruction_checks;
 float point[3];
} MlPrometheusHull;
static MlPrometheusHull ml_prometheus_hulls[64];
static float ml_prometheus_poll;
static uint32_t ml_meltdown_ack_entity,ml_meltdown_ack_unit;
static float ml_meltdown_request_at;

static void ml_prometheus_reset(void){
 __builtin_memset(ml_prometheus_hulls,0,sizeof ml_prometheus_hulls);
 ml_prometheus_poll=0.f;
 ml_meltdown_ack_entity=ml_meltdown_ack_unit=0;
 ml_meltdown_request_at=0.f;
}
static MlPrometheusHull *ml_prometheus_find(uint32_t entity){
 if(!entity)return NULL;
 for(unsigned i=0;i<64;i++)if(ml_prometheus_hulls[i].entity==entity)return &ml_prometheus_hulls[i];
 return NULL;
}
static MlPrometheusHull *ml_prometheus_track(uint32_t entity,uint64_t resource){
 MlPrometheusHull *known=ml_prometheus_find(entity);
 if(known)return known->resource==resource?known:NULL;
 for(unsigned i=0;i<64;i++){
  MlPrometheusHull *h=&ml_prometheus_hulls[i];
  if(h->entity && !(h->done && (!h->meltdown || h->dead || !h->blast_accepted)))continue;
  *h=(MlPrometheusHull){.resource=resource,.entity=entity};
  return h;
 }
 return NULL;
}
static void ml_prometheus_spawn(HfMod *mod,const HfSpawnEvent *event,void *user){
 (void)mod;(void)user;
 if(event && event->entity && ml_coop_chassis_frame(event->resource))
  ml_prometheus_track(event->entity,event->resource);
}
static void ml_prometheus_observe(HfMod *mod,MlPrometheusHull *h){
 if(!h->configured){
  const MlProfile *profile=ml_coop_chassis_profile(h->resource);
  int frame=profile?ui_frame_lookup(profile->frame_id):-1;
  if(frame<0 || (ml_coop_role!=HF_SESSION_SOLO && !ml_coop_locked))return;
  h->configured=1;
  for(int i=0;i<g_frames[frame].slots;i++)
   if(ml_equal(g_frames[frame].slot[i].id,"reactor.1"))
    h->armed=ml_equal(profile->item_ids[i],"somethinglurks.reactor.prometheus");
 }
 uint32_t unit=0;
 float point[3];
 if(h->armed && exolab_lookup_entity_unit(mod,h->entity,h->resource,&unit) &&
    (!h->unit || h->unit==unit) && ml_smoke_read_node(mod,unit,0,point)){
  h->unit=unit;
  __builtin_memcpy(h->point,point,sizeof point);
  h->located=1;
 }
}
static int ml_prometheus_explode(HfMod *mod,MlPrometheusHull *h,const float point[3]){
 const HfApi *api=HF_API(mod);
 if((h && h->done) || ml_coop_role==HF_SESSION_JOINER || !api->spawn_explosion)return 1;
 /* Destruction uses the portable Hellbomb's native blast row. The field
  * Hellbomb's row queued successfully at destruction without a visible blast. */
 uint32_t type=h && h->dead?HF_EXPLOSION_B100_PORTABLE_HELLBOMB_BEHAVIOR:
                            HF_EXPLOSION_NUX223_HELLBOMB_BEHAVIOR;
 int status=ml_coop_effect_explode(mod,type,point);
 if(status==HF_ACT_WAITING)return 0;
 if(!status && h && h->refusals++<3)return 0;
 if(h){
  h->done=1;
  h->blast_accepted=status==HF_ACT_DONE || status==HF_ACT_REQUESTED || status==HF_ACT_QUEUED;
 }
 api->log(mod,"EXOLAB PROMETHEUS: %s entity=%u Hellbomb type=%u action=%d at %.2f/%.2f/%.2f",
          h && h->dead?"destruction":"meltdown",h?h->entity:0,type,status,
          (double)point[0],(double)point[1],(double)point[2]);
 return 1;
}
static void ml_prometheus_kill(HfMod *mod,const HfKillEvent *event,void *user){
 (void)user;
 if(!event || HF_API(mod)->game_state(mod)!=HF_STATE_MISSION || ml_coop_role==HF_SESSION_JOINER)return;
 MlPrometheusHull *h=ml_prometheus_find(event->victim);
 if(!h || h->done || h->dead)return;
 ml_prometheus_observe(mod,h);
 h->dead=1;
}
static void ml_prometheus_explosion_event(HfMod *mod,const HfExplosionEvent *event,void *user){
 (void)user;
 if(!event || event->type!=HF_EXPLOSION_B100_PORTABLE_HELLBOMB_BEHAVIOR)return;
 for(unsigned i=0;i<64;i++){
  const MlPrometheusHull *h=&ml_prometheus_hulls[i];
  if(!h->entity || !h->dead || !h->located || !h->armed)continue;
  float x=h->point[0]-event->position[0],y=h->point[1]-event->position[1],z=h->point[2]-event->position[2];
  if(x*x+y*y+z*z>1.f)continue;
  HF_API(mod)->log(mod,"EXOLAB PROMETHEUS: matching native detonation request hull=%u source=%u",
                  h->entity,event->source);
  return;
 }
}
/* Only the host or solo simulation can end the reactor's own hull.
 * Resolve the live entity, unit and indexed descriptor again after the blast. */
static int ml_prometheus_destroy_hull(HfMod *mod,MlPrometheusHull *h){
 const HfApi *api=HF_API(mod);
 HfHealthManager *health=hf_global_HealthManager(mod);
 const HfFn_SetLifeState set_life=hf_fn_SetLifeState(mod);
 const HfFn_IsDead is_dead=hf_fn_IsDead(mod);
 MlTurretEntity identity;
 if(!ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),h->entity,&identity) ||
    identity.unit!=h->unit || identity.resource!=h->resource)return 1;
 if(!health || !set_life || !is_dead)return 0;
 if(is_dead(health,h->entity))return 1;
 uint32_t index,count;
 uintptr_t descriptors,entry;
 MlCombatOwner owner;
 if(!exolab_component_index(api,(uintptr_t)health+0x1030,h->entity,&index) ||
    api->read((uintptr_t)&health->count,&count,sizeof count) || index>=count ||
    api->read((uintptr_t)&health->descriptors,&descriptors,sizeof descriptors) || !descriptors ||
    api->read(descriptors+8ull*index,&entry,sizeof entry) || !entry ||
    api->read(entry,&owner,sizeof owner) || owner.entity!=h->entity ||
    owner.resource!=h->resource || owner.unit!=h->unit)return 0;
 set_life(health,index,2,4,0); /* Dead, explosion damage kind. */
 if(!is_dead(health,h->entity))return 0;
 api->log(mod,"EXOLAB PROMETHEUS: meltdown destroyed chassis entity=%u",h->entity);
 return 1;
}

static void ml_prometheus_tick(HfMod *mod,float dt){
 if(ml_coop_role==HF_SESSION_JOINER || !(dt>0.f && dt<=1.f))return;
 ml_prometheus_poll+=dt;
 if(ml_prometheus_poll<.15f)return;
 ml_prometheus_poll=0.f;
 for(unsigned i=0;i<64;i++){
  MlPrometheusHull *h=&ml_prometheus_hulls[i];
  if(!h->entity)continue;
  if(h->done){
   if(h->meltdown && h->blast_accepted && !h->dead){
    if(ml_prometheus_destroy_hull(mod,h))h->dead=1;
    else if(++h->destruction_checks>=8u){
     h->meltdown=0;
     HF_API(mod)->log(mod,"EXOLAB PROMETHEUS: meltdown could not verify chassis destruction entity=%u",h->entity);
    }
   }
   continue;
  }
  if(!h->dead)ml_prometheus_observe(mod,h);
  if((h->dead || h->meltdown) && h->armed && h->located)ml_prometheus_explode(mod,h,h->point);
  else if(h->dead)h->done=1;
 }
}
#endif
