#ifndef ML_COOP_EFFECTS_H
#define ML_COOP_EFFECTS_H

/* Each observer queues its own presentation copy. The stock rows and the
 * host's authoritative actions are never used to replay effects on clients. */
#define ML_COOP_EFFECT_MESSAGE UINT32_C(0x45587405)
typedef struct MlCoopEffect {
 uint32_t kind,effect;
 float point[3];
} MlCoopEffect;

static struct MlCoopEffectDef {
 uint32_t base;
 uint64_t donor;
 const char *name;
 uint32_t copy;
 int ready;
} ml_coop_effects[]={
 {HF_EXPLOSION_G4_GAS_DETONATION,HF_ENTITY_G4_GAS,"somethinglurks/exolab/fx/gas"},
 {HF_EXPLOSION_G3_SMOKE_DETONATION,HF_ENTITY_G3_SMOKE,"somethinglurks/exolab/fx/smoke"},
 {HF_EXPLOSION_B100_PORTABLE_HELLBOMB_BEHAVIOR,HF_ENTITY_B100_PORTABLE_HELLBOMB,"somethinglurks/exolab/fx/hellbomb"},
 {HF_EXPLOSION_AM23_EMS_MORTAR_SENTRY_EXPIRY,HF_ENTITY_AM23_EMS_MORTAR_SENTRY,"somethinglurks/exolab/fx/ems"},
 {HF_EXPLOSION_G8_IMMOLATION_DETONATION,HF_ENTITY_G8_IMMOLATION,"somethinglurks/exolab/fx/perimeter_burn"},
 {HF_EXPLOSION_G12_HIGH_EXPLOSIVE_DETONATION,HF_ENTITY_G12_HIGH_EXPLOSIVE,"somethinglurks/exolab/fx/piledriver_grenade"}
};
enum {ML_EFFECT_GAS,ML_EFFECT_SMOKE,ML_EFFECT_HELLBOMB,ML_EFFECT_EMS,ML_EFFECT_INCENDIARY,ML_EFFECT_PILEDRIVER,ML_EFFECT_COUNT};
static uint32_t ml_coop_effect_damage;
static struct MlCoopPendingFx { MlCoopEffect message; float expires; } ml_coop_pending_fx[32];
static unsigned ml_coop_effect_reports;
static float ml_fire_package_retry;
static int ml_fire_package_ready;

static void ml_coop_effect_register(HfMod *mod){
 const HfApi *api=HF_API(mod);
 const HfDamage zero={sizeof zero,HF_DAMAGE_B100_PORTABLE_HELLBOMB_AND_3_OTHERS,
                      "somethinglurks/exolab/fx/no_damage",1.f};
 ml_coop_effect_damage=api->add_damage(mod,&zero);
 if(!ml_coop_effect_damage)return;
 for(unsigned i=0;i<ML_EFFECT_COUNT;i++){
  struct MlCoopEffectDef *fx=&ml_coop_effects[i];
  const HfExplosion row={.size=sizeof row,.base=fx->base,.name=fx->name,.damage=ml_coop_effect_damage};
  fx->copy=api->add_explosion(mod,&row);
 }
}

static void ml_coop_effect_rows_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;
 const HfApi *api=HF_API(mod);
 uintptr_t address=ml_coop_effect_damage?api->damage_row(ml_coop_effect_damage):0;
 HfDamageInfo existing;
 if(!address || api->read(address,&existing,sizeof existing) || existing.id!=ml_coop_effect_damage)return;
 const HfDamageInfo inert={.id=ml_coop_effect_damage};
 if(api->write(address,&inert,sizeof inert))return;
 for(unsigned i=0;i<ML_EFFECT_COUNT;i++){
  struct MlCoopEffectDef *fx=&ml_coop_effects[i];
  const uintptr_t copy=fx->copy?api->explosion_row(fx->copy):0;
  HfExplosionSettings row;
  if(!copy || copy==api->explosion_row(fx->base) || api->read(copy,&row,sizeof row) ||
     row.damage!=ml_coop_effect_damage)continue;
  row.inner_radius=row.outer_radius=row.shockwave_radius=0.f;
  row.shrapnel_count=0;
  fx->ready=!api->write(copy,&row,sizeof row);
 }
}

static void ml_coop_effect_reset(void){
 __builtin_memset(ml_coop_pending_fx,0,sizeof ml_coop_pending_fx);
 ml_coop_effect_reports=0;
 ml_fire_package_retry=0.f;
 ml_fire_package_ready=0;
}

static void ml_coop_effect_send(HfMod *mod,unsigned effect,const float point[3]){
 const HfApi *api=HF_API(mod);
 if(ml_coop_role!=HF_SESSION_HOST || !api->send || effect>=ML_EFFECT_COUNT)return;
 const MlCoopEffect msg={ML_COOP_EFFECT_MESSAGE,effect,{point[0],point[1],point[2]}};
 if(api->send(mod,HF_TO_ALL,&msg,sizeof msg) && ml_coop_effect_reports++<16u)
  api->log(mod,"EXOLAB FX: failed to relay effect=%u",effect);
}

static int ml_coop_effect_explode(HfMod *mod,uint32_t type,const float point[3]){
 const HfApi *api=HF_API(mod);
 int status=api->spawn_explosion(mod,type,point);
 if(status==HF_ACT_DONE || status==HF_ACT_REQUESTED){
  if(type==HF_EXPLOSION_G4_GAS_DETONATION)ml_coop_effect_send(mod,ML_EFFECT_GAS,point);
  else if(type==HF_EXPLOSION_G3_SMOKE_DETONATION)ml_coop_effect_send(mod,ML_EFFECT_SMOKE,point);
  else if(type==HF_EXPLOSION_G8_IMMOLATION_DETONATION)ml_coop_effect_send(mod,ML_EFFECT_INCENDIARY,point);
  else if(type==HF_EXPLOSION_B100_PORTABLE_HELLBOMB_BEHAVIOR ||
          type==HF_EXPLOSION_NUX223_HELLBOMB_BEHAVIOR)ml_coop_effect_send(mod,ML_EFFECT_HELLBOMB,point);
 }
 return status;
}

static void ml_coop_effect_receive(HfMod *mod,const HfMessageEvent *event){
 if(ml_coop_role!=HF_SESSION_JOINER || event->bytes!=sizeof(MlCoopEffect) ||
    !ml_coop_from_host(mod,event->from))return;
 MlCoopEffect msg;
 __builtin_memcpy(&msg,event->data,sizeof msg);
 if(msg.kind!=ML_COOP_EFFECT_MESSAGE || msg.effect>=ML_EFFECT_COUNT)return;
 for(unsigned i=0;i<3;i++)if(!(msg.point[i]>=-10000.f && msg.point[i]<=10000.f))return;
 for(unsigned i=0;i<sizeof ml_coop_pending_fx/sizeof *ml_coop_pending_fx;i++){
  struct MlCoopPendingFx *pending=&ml_coop_pending_fx[i];
  if(pending->expires>ml_coop_clock)continue;
  *pending=(struct MlCoopPendingFx){msg,ml_coop_clock+4.f};
  return;
 }
}

static void ml_coop_effect_tick(HfMod *mod){
 if(ml_coop_role!=HF_SESSION_JOINER)return;
 const HfApi *api=HF_API(mod);
 if(!ml_fire_package_ready && ml_coop_clock>=ml_fire_package_retry){
  const HfLoadoutPackage *fire=hf_record(mod,HF_ENTITY_G8_IMMOLATION,HfLoadoutPackage);
  ml_fire_package_retry=ml_coop_clock+.5f;
  if(fire && fire->package && api->load_package)
   ml_fire_package_ready=api->load_package(mod,fire->package)==HF_PACKAGE_RESIDENT;
 }
 const HfFn_RequestExplosion request=hf_fn_RequestExplosion(mod);
 HfExplosionQueue *queue=hf_global_ExplosionQueue(mod);
 if(!request || !queue || !api->load_package)return;
 for(unsigned i=0;i<sizeof ml_coop_pending_fx/sizeof *ml_coop_pending_fx;i++){
  struct MlCoopPendingFx *pending=&ml_coop_pending_fx[i];
  if(!pending->expires)continue;
  const unsigned effect=pending->message.effect;
  const struct MlCoopEffectDef *fx=&ml_coop_effects[effect];
  const HfLoadoutPackage *package=hf_record(mod,fx->donor,HfLoadoutPackage);
  HfDamageInfo damage;
  HfExplosionSettings blast;
  const HfDamageInfo inert={.id=ml_coop_effect_damage};
  const uintptr_t dmg=api->damage_row(ml_coop_effect_damage);
  const uintptr_t row=fx->copy?api->explosion_row(fx->copy):0;
  if(!fx->ready || pending->expires<=ml_coop_clock ||
     !row || api->read(row,&blast,sizeof blast) || blast.damage!=ml_coop_effect_damage ||
     blast.inner_radius!=0.f || blast.outer_radius!=0.f || blast.shockwave_radius!=0.f ||
     blast.shrapnel_count || !dmg || api->read(dmg,&damage,sizeof damage) ||
     __builtin_memcmp(&damage,&inert,sizeof damage)){
   if(ml_coop_effect_reports++<16u)api->log(mod,"EXOLAB FX: unavailable or expired effect=%u",effect);
   pending->expires=0.f;
   continue;
  }
  if(!package || !package->package || api->load_package(mod,package->package)!=HF_PACKAGE_RESIDENT)continue;
  uint32_t count=0;
  if(api->read((uintptr_t)&queue->count,&count,4) || count>=256u)return;
  request(queue,pending->message.point,fx->copy,0,0,0,0,0,1,0,0,0,0,0,0);
  pending->expires=0.f;
  if(ml_coop_effect_reports++<16u)api->log(mod,"EXOLAB FX: observer queued effect=%u type=%u",effect,fx->copy);
 }
}
#endif
