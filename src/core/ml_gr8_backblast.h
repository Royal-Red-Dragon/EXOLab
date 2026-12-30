#pragma once
/* Register one private effect. Preserve the donor's visual, camera, stagger and push settings. */
static uint32_t gr8_damage,gr8_fx,gr8_live;
typedef struct {uint64_t resource;uint32_t weapon;} Gr8Fire;
static _Thread_local Gr8Fire gr8_fire;
static void gr8_register(HfMod *mod){
 const HfApi *api=HF_API(mod);
 const HfDamage seed={sizeof seed,HF_DAMAGE_EAT17_EXPENDABLE_ANTITANK_BACKBLAST,
  "somethinglurks/exolab/gr8/backblast_damage",1.f};
 gr8_damage=api->add_damage(mod,&seed);
 if(!gr8_damage)return;
 const HfExplosion fx={.size=sizeof fx,.base=HF_EXPLOSION_GR8_RECOILLESS_RIFLE_BACKBLAST,
  .name="somethinglurks/exolab/gr8/backblast_fx",.damage=gr8_damage};
 gr8_fx=api->add_explosion(mod,&fx);
}
static int gr8_prepare(const HfApi *api){
 if(!gr8_damage || !gr8_fx)return 0;
 uintptr_t base=api->explosion_row(HF_EXPLOSION_GR8_RECOILLESS_RIFLE_BACKBLAST);
 uintptr_t dest=api->explosion_row(gr8_fx);
 HfExplosionSettings stock,copy;
 if(!base || !dest || base==dest || api->read(base,&stock,sizeof stock) ||
    api->read(dest,&copy,sizeof copy) || !stock.damage || copy.damage!=gr8_damage ||
    stock.damage==gr8_damage || stock.inner_radius!=copy.inner_radius ||
    stock.outer_radius!=copy.outer_radius || stock.shockwave_radius!=copy.shockwave_radius)return 0;
 uintptr_t src=api->damage_row(stock.damage),out=api->damage_row(gr8_damage);
 HfDamageInfo original,private_row;
 if(!src || !out || src==out || api->read(src,&original,sizeof original) ||
    api->read(out,&private_row,sizeof private_row) || private_row.id!=gr8_damage ||
    original.id!=stock.damage)return 0;
 original.id=gr8_damage;
 original.standard_damage=original.durable_damage=original.demolition=0;
 return !api->write(out,&original,sizeof original) && !api->read(out,&private_row,sizeof private_row) &&
   private_row.id==gr8_damage && !private_row.standard_damage && !private_row.durable_damage && !private_row.demolition;
}
static void gr8_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;
 const HfApi *api=HF_API(mod);
 unsigned live=gr8_prepare(api)?gr8_fx:0;
 __atomic_store_n(&gr8_live,live,__ATOMIC_RELEASE);
 api->log(mod,"EXOLAB GR8: private backblast=%u damage=%u ready=%u",gr8_fx,gr8_damage,live!=0);
}
/* Exact active entity only. Zero skips a failed private effect instead of inflicting stock damage. */
uint32_t exolab_gr8_effect(uint32_t source){
 const uint32_t stock=HF_EXPLOSION_GR8_RECOILLESS_RIFLE_BACKBLAST;
 if(!source || source==UINT32_MAX || source!=gr8_fire.weapon || !gr8_fire.resource ||
    gr8_fire.resource==HF_ENTITY_GR8_RECOILLESS_RIFLE)return stock;
 for(int i=0;i<MLA_COUNT;i++)
  if(ml_arsenal[i].entity==gr8_fire.resource && ml_arsenal[i].base==HF_ENTITY_GR8_RECOILLESS_RIFLE)
   return __atomic_load_n(&gr8_live,__ATOMIC_ACQUIRE);
 return stock;
}
