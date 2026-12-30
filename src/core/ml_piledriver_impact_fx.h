#ifndef EXOLAB_PILEDRIVER_IMPACT_FX_H
#define EXOLAB_PILEDRIVER_IMPACT_FX_H

static struct MlPileFlash {
 uint32_t weapon,network,excluded[4];
 float remaining,point[3];
 int pending;
} ml_pile_flashes[EXOLAB_SQUAD_SIZE*2];

static void ml_piledriver_flash_begin(HfMod *mod,uint32_t weapon,uint32_t hull,uint32_t other,
                                     uint32_t owner,const float center[3],const float *surface){
 HfFn_EntityToNetwork find=hf_fn_EntityToNetwork(mod);
 struct MlPileFlash *slot=NULL;
 for(unsigned i=0;i<sizeof ml_pile_flashes/sizeof *ml_pile_flashes;i++){
  struct MlPileFlash *entry=&ml_pile_flashes[i];
  if(entry->weapon==weapon || !slot || entry->remaining<slot->remaining)slot=entry;
  if(entry->weapon==weapon)break;
 }
 if(!slot)return;
 *slot=(struct MlPileFlash){.weapon=weapon,.network=find?find(weapon):0x7fffu,
                            .excluded={hull,weapon,other,owner},.remaining=.45f,.pending=surface!=NULL};
 __builtin_memcpy(slot->point,surface?surface:center,sizeof slot->point);
}

static void ml_piledriver_self_damage(HfMod *mod,HfDamagePreEvent *event,void *unused){
 (void)mod;(void)unused;
 const HfDamageEvent *hit=&event->damage;
 if(event->cancel || hit->kind!=4 || !hit->target || hit->amount==0)return;
 for(unsigned i=0;i<sizeof ml_pile_flashes/sizeof *ml_pile_flashes;i++){
  const struct MlPileFlash *strike=&ml_pile_flashes[i];
  if(strike->remaining<=0.f)continue;
  if(hit->target!=strike->excluded[0] && hit->target!=strike->excluded[1] &&
     hit->target!=strike->excluded[2])continue;
  if(hit->dealer>=0x7fffu || hit->dealer!=strike->network)continue;
  event->cancel=1;
  return;
 }
}

static void ml_piledriver_flash_damage(HfMod *mod,const HfDamageEvent *event,void *unused){
 (void)mod;(void)unused;
 if(ml_coop_role==HF_SESSION_JOINER || event->kind!=4 || !event->target || event->amount==0)return;
 struct MlPileFlash *best=NULL;
 float near=6.25f;
 for(unsigned i=0;i<sizeof ml_pile_flashes/sizeof *ml_pile_flashes;i++){
  struct MlPileFlash *entry=&ml_pile_flashes[i];
  if(entry->remaining<.22f || entry->pending)continue;
  int ignore=0;
  for(unsigned j=0;j<4;j++)ignore|=entry->excluded[j]==event->target;
  if(ignore)continue;
  if(event->dealer<0x7fffu){
   if(entry->network==event->dealer){best=entry;break;}
   continue;
  }
  float distance2=0.f;
  for(unsigned j=0;j<3;j++){
   const float delta=event->position[j]-entry->point[j];
   distance2+=delta*delta;
  }
  if(distance2<near){near=distance2;best=entry;}
 }
 if(best)best->pending=1;
}

static void ml_piledriver_flash_tick(HfMod *mod,uint32_t state,float dt){
 if(state!=HF_STATE_MISSION || ml_coop_role==HF_SESSION_JOINER){
  __builtin_memset(ml_pile_flashes,0,sizeof ml_pile_flashes);
  return;
 }
 if(!(dt>0.f && dt<=.3f))return;
 const HfApi *api=HF_API(mod);
 const HfFn_RequestExplosion request=hf_fn_RequestExplosion(mod);
 HfExplosionQueue *queue=hf_global_ExplosionQueue(mod);
 const struct MlCoopEffectDef *grenade=&ml_coop_effects[ML_EFFECT_PILEDRIVER];
 const HfLoadoutPackage *package=hf_record(mod,grenade->donor,HfLoadoutPackage);
 for(unsigned i=0;i<sizeof ml_pile_flashes/sizeof *ml_pile_flashes;i++){
  struct MlPileFlash *entry=&ml_pile_flashes[i];
  if(entry->remaining<=0.f)continue;
  entry->remaining-=dt;
  if(!entry->pending || !grenade->ready || !request || !queue || !package || !package->package ||
     !api->load_package || api->load_package(mod,package->package)!=HF_PACKAGE_RESIDENT)continue;
  uint32_t count=0;
  if(api->read((uintptr_t)&queue->count,&count,sizeof count) || count>=256u)continue;
  request(queue,entry->point,grenade->copy,0,0,0,0,0,1,0,0,0,0,0,0);
  ml_coop_effect_send(mod,ML_EFFECT_PILEDRIVER,entry->point);
  api->log(mod,"EXOLAB PILEDRIVER: queued grenade contact weapon=%u",entry->weapon);
  entry->pending=0;
  if(entry->remaining>.21f)entry->remaining=.21f;
 }
}
#endif

