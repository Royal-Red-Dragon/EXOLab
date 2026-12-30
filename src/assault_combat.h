/* Keep the Assault's contact and stomp tuning private to its chassis. */
#ifndef EXOLAB_ASSAULT_COMBAT_H
#define EXOLAB_ASSAULT_COMBAT_H

#define ASSAULT_CONTACT_DEMOLITION 40u
#define ASSAULT_STOMP_REACH_SCALE 1.35f

typedef struct {
 uint32_t donor, damage, blast;
} AssaultBlast;
static AssaultBlast assault_contact[]={
 {HF_EXPLOSION_EXO45_PATRIOT_EXOSUIT_VEHICLE_CRASH,0,0},
 {HF_EXPLOSION_EXO45_PATRIOT_EXOSUIT_VEHICLE_CRASH_2,0,0}
};
static HfFn_RequestExplosion assault_explosion_next;
static HfFn_MeleeHitVolumeStart assault_volume_next;
static uint32_t assault_blasts_ready,assault_contact_reported,assault_volume_reported;

static int assault_own_chassis(HfMod *mod,uint32_t entity){
 const HfApi *api=HF_API(mod);
 if(!entity || entity==UINT32_MAX || !g_chassis || !assault_fire_descriptor)return 0;
 const void *p=assault_fire_descriptor(entity);
 struct {uint64_t resource;uint32_t entity,unit,network,authority;} d;
 if(!p || api->read((uintptr_t)p,&d,sizeof d) ||
    !frame_matches_chassis(d.resource) || d.entity!=entity || !(d.authority&1u) || !d.unit)return 0;
 return 1;
}

static void assault_register_blast(HfMod *mod,AssaultBlast *b,const char *damage_name,const char *name,
                                   uint32_t damage_base,float inner,float outer){
 const HfApi *api=HF_API(mod);
 HfDamage damage={.size=sizeof damage,.base=damage_base,.name=damage_name};
 b->damage=api->add_damage(mod,&damage);
 if(!b->damage)return;
 HfExplosion blast={.size=sizeof blast,.base=b->donor,.name=name,.damage=b->damage,
                    .inner_radius=inner,.outer_radius=outer};
 b->blast=api->add_explosion(mod,&blast);
}

static void assault_combat_register(HfMod *mod){
 const HfApi *api=HF_API(mod);
 if(api->size<offsetof(HfApi,explosion_row)+sizeof api->explosion_row ||
    !api->add_damage || !api->add_explosion || !api->damage_row || !api->explosion_row)return;
 assault_register_blast(mod,&assault_contact[0],"somethinglurks/exolab/assault/contact_small_damage",
  "somethinglurks/exolab/assault/contact_small",HF_DAMAGE_EXO45_PATRIOT_EXOSUIT_VEHICLE_CRASH,0,0);
 assault_register_blast(mod,&assault_contact[1],"somethinglurks/exolab/assault/contact_medium_damage",
  "somethinglurks/exolab/assault/contact_medium",HF_DAMAGE_EXO45_PATRIOT_EXOSUIT_VEHICLE_CRASH,0,0);

}

static int assault_tune_blast(HfMod *mod,const AssaultBlast *b){
 const HfApi *api=HF_API(mod);
 if(!b->blast || !b->damage)return 0;
 HfDamageInfo *damage=(void*)api->damage_row(b->damage);
 HfExplosionSettings *blast=(void*)api->explosion_row(b->blast);
 if(!damage || !blast || damage->id!=b->damage || blast->damage!=b->damage)return 0;
 if(damage->demolition<ASSAULT_CONTACT_DEMOLITION)damage->demolition=ASSAULT_CONTACT_DEMOLITION;
 return 1;
}

static void assault_combat_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;
 uint32_t ready=0;
 for(unsigned i=0;i<2;i++)if(assault_tune_blast(mod,&assault_contact[i]))ready|=1u<<i;
 __atomic_store_n(&assault_blasts_ready,ready,__ATOMIC_RELEASE);
 HF_API(mod)->log(mod,"EXOLAB ASSAULT COMBAT: private collision small=%u medium=%u ready mask=%u",
  assault_contact[0].blast,assault_contact[1].blast,ready);
}

#include "assault_explosion.h"

static void assault_melee_volume(uint64_t unused,uint32_t entity,const void *volume){
 _Alignas(16) HfMeleeHitVolume extended;
 HfMod *mod=assault_fire_mod;
 const HfApi *api=HF_API(mod);
 if(!volume || entity!=ss_active_entity || !assault_own_chassis(mod,entity) ||
    api->read((uintptr_t)volume,&extended,sizeof extended) ||
    !(extended.volume_x>.01f && extended.volume_x<8.f && extended.volume_y>.01f && extended.volume_y<8.f)){
  assault_volume_next(unused,entity,volume);
  return;
 }
 extended.volume_x*=ASSAULT_STOMP_REACH_SCALE;
 extended.volume_y*=ASSAULT_STOMP_REACH_SCALE;
 if(!__atomic_exchange_n(&assault_volume_reported,1u,__ATOMIC_RELAXED))
  api->log(mod,"EXOLAB ASSAULT STOMP: melee volume enlarged entity=%u x=%.2f y=%.2f",
           entity,(double)extended.volume_x,(double)extended.volume_y);
 /* The engine copies the template into the live attack record on this call. */
 assault_volume_next(unused,entity,&extended);
}

static void assault_combat_hooks(HfMod *mod){
 const HfApi *api=HF_API(mod);
 int impact=hf_hook_RequestExplosion(mod,assault_explosion,&assault_explosion_next,0);
 int volume=hf_hook_function_(mod,"MeleeHitVolumeStart",(void*)assault_melee_volume,(void**)&assault_volume_next,0);
 api->log(mod,"EXOLAB ASSAULT COMBAT: collision hook=%d melee volume hook=%d",impact,volume);
}

#endif
