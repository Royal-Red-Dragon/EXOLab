#pragma once
#include "ml_hsg_rules.h"
static uint32_t hsg_damage[2],hsg_round[2];
static int hsg_ready;
static uint64_t hsg_resources[2];
/* Keep the proven magazine/network layout, but do not trigger a handheld
   weapon ability alongside the mounted firing effect. Never edit the donor. */
static int hsg_mount_handling(HfWeaponData *own,const HfWeaponData *base){
 if(!own || !base || own==base)return 0;
 own->fire_ability=0;
 own->fire_ability_2=0;
 own->recoil_drift_horizontal=own->recoil_drift_vertical=0.f;
 own->recoil_climb_horizontal=own->recoil_climb_vertical=0.f;
 own->recoil_multiplier_horizontal=own->recoil_multiplier_vertical=0.f;
 return 1;
}
/* Build 25480438: the EXO-55 flak arm uses WeaponRounds primary 68. */
enum { HSG_FLAK_VISUAL=68 };
static void hsg_types(HfMod *mod){
 const HfApi *api=HF_API(mod);
 for(unsigned i=0;i<2;i++){
  HfDamage d={sizeof d,HF_DAMAGE_SG225_BREAKER,i?ML_EXPANSION_PATH "hsg_grape_hit":ML_EXPANSION_PATH "hsg_canister_hit",1.f};
  hsg_damage[i]=api->add_damage(mod,&d);
  HfProjectile p={.size=sizeof p,.base=HF_PROJECTILE_SG225_BREAKER,.visual_from=HSG_FLAK_VISUAL,
   .name=i?ML_EXPANSION_PATH "hsg_grape":ML_EXPANSION_PATH "hsg_canister",.damage=hsg_damage[i]};
  if(hsg_damage[i])hsg_round[i]=api->add_projectile(mod,&p);
 }
}
static int hsg_failure(HfMod *mod,unsigned i,const char *stage){
 HF_API(mod)->log(mod,"EXOLAB HSG: validation failed stage=%s mode=%u projectile=%u damage_id=%u",stage,i,hsg_round[i],hsg_damage[i]);
 return 0;
}
static int hsg_rows(HfMod *mod,const HfProjectileSettings *visual){
 const HfApi *api=HF_API(mod);
 /* projectile_row only exposes mod-added types. add_projectile already
    copied pellet mass, drag, gravity and lifetime from the Breaker. */
 if(hsg_damage[0]==hsg_damage[1] || hsg_round[0]==hsg_round[1])return hsg_failure(mod,0,"duplicate IDs");
 for(unsigned i=0;i<2;i++){
  if(!hsg_damage[i] || !hsg_round[i] || hsg_damage[i]==HF_DAMAGE_SG225_BREAKER ||
     hsg_round[i]==HF_PROJECTILE_SG225_BREAKER)return hsg_failure(mod,i,"private IDs");
  uintptr_t dr=api->damage_row(hsg_damage[i]),pr=api->projectile_row(hsg_round[i]);
  HfDamageInfo d;HfProjectileSettings p;
  if(!dr || !pr)return hsg_failure(mod,i,!dr?"damage lookup":"projectile lookup");
  if(api->read(dr,&d,sizeof d) || api->read(pr,&p,sizeof p))return hsg_failure(mod,i,"read");
  if(d.id!=hsg_damage[i] || p.type!=hsg_round[i] || p.damage!=d.id)return hsg_failure(mod,i,"damage link");
  d.standard_damage=hsg_standard(i);d.durable_damage=hsg_durable(i);
  for(int j=0;j<4;j++)d.armor_penetration[j]=i?4:3;
  p.pellet_count=1;p.velocity=500.f;
  /* visual_from supplies the spawn block. Copy only presentation from
     the verified native round, including light/trail if present. */
  if(visual){
   if(visual->spawn_effect){
    p.spawn_effect=visual->spawn_effect;
    __builtin_memcpy(p._unknown_50,visual->_unknown_50,sizeof p._unknown_50);
   }
   p.flight_effect=visual->flight_effect;
  }
  api->log(mod,"EXOLAB HSG FX: type=%u visual=%u spawn=%llu flight=%llu",p.type,
   visual?visual->type:HSG_FLAK_VISUAL,(unsigned long long)p.spawn_effect,(unsigned long long)p.flight_effect);
  p.impact_explosion=p.expiry_explosion=0;
  if(api->write(dr,&d,sizeof d) || api->write(pr,&p,sizeof p))return hsg_failure(mod,i,"write");
  if(api->read(dr,&d,sizeof d) || api->read(pr,&p,sizeof p))return hsg_failure(mod,i,"readback");
  if(d.id!=hsg_damage[i] || p.type!=hsg_round[i] || p.damage!=d.id ||
     p.pellet_count!=1 || p.velocity!=500.f || p.impact_explosion || p.expiry_explosion ||
     d.standard_damage!=hsg_standard(i) || d.durable_damage!=hsg_durable(i))return hsg_failure(mod,i,"settings");
  for(int j=0;j<4;j++)if(d.armor_penetration[j]!=(i?4:3))return hsg_failure(mod,i,"penetration");
  api->log(mod,"EXOLAB HSG: mode=%u projectile=%u native=%u pellets=%u damage=%d durable=%d AP=%u",i,p.type,p.pellet_count,hsg_count(i),d.standard_damage,d.durable_damage,d.armor_penetration[0]);
 }
 return 1;
}
