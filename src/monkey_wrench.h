/* LAS-98 support rig with a private Wrench gun and Cremator backpack. */
#define MW_ROOT "somethinglurks/exolab/blas4040r/"
#define MW_RACK UINT64_C(0x0dc7a18342b62bec)
#define MW_POD UINT64_C(0x73f8498bffdcf415)
#define MW_HEAL .03f
#define MW_STEP .25f
static uint64_t mw_gun,mw_pack,mw_payload[2];
static uint32_t mw_beam,mw_off,mw_cold,mw_damage,mw_ready,mw_entities,mw_rows;
static uint32_t mw_pending[MENDER_TARGETS],mw_guns[64],mw_next;
static unsigned mw_logged,mw_aim,mw_target;
static float mw_elapsed;
extern uint32_t exolab_deployment_selection_category(void);

static int mw_identity(uint32_t id,MenderEntity *out){
 if(!get_entity || !id || id==UINT32_MAX)return 0;
 const uint8_t *p=get_entity(id);
 return p && !HF_API(mender_mod)->read((uintptr_t)p,out,sizeof *out) && out->entity==id;
}

static uint32_t mw_owner(uint32_t id){
 const HfApi *api=HF_API(mender_mod);
 const HfEquipmentManager *eq=hf_global_EquipmentManager(mender_mod);
 uint32_t i,owner;
 uintptr_t rows;
 if(!eq || !exolab_component_index(api,(uintptr_t)eq+0x20,id,&i) ||
    api->read((uintptr_t)&eq->records,&rows,8) || !rows ||
    api->read(rows+48ull*i+4,&owner,4) || owner==UINT32_MAX)return 0;
 return owner;
}

static uint32_t mw_holder(uint32_t weapon){
 const HfApi *api=HF_API(mender_mod);
 const HfWieldableManager *wm=hf_global_WieldableManager(mender_mod);
 uint32_t i,avatar=0;
 uintptr_t rows;
 if(wm && exolab_component_index(api,(uintptr_t)wm+0x18,weapon,&i) &&
    !api->read((uintptr_t)&wm->wielders,&rows,8) && rows)
    if(api->read(rows+4ull*i,&avatar,4))avatar=0;
 if(!avatar || avatar==UINT32_MAX)avatar=mw_owner(weapon);
 /* Equipment ownership includes holstered items and rack transitions.
    The hand slot must point back to this exact gun before changing input. */
 const HfWielderManager *hands=hf_global_WielderManager(mender_mod);
 uint32_t hand=0;
 if(!avatar || !hands || !exolab_component_index(api,(uintptr_t)hands+0x30,avatar,&i) ||
    api->read((uintptr_t)&hands->slots,&rows,8) || !rows ||
    api->read(rows+0x1d0ull*i,&hand,4) || hand!=weapon)return 0;
 return avatar;
}
static int mw_pack_worn(uint32_t avatar){
 const HfApi *api=HF_API(mender_mod);
 const HfInventoryManager *inv=hf_global_InventoryManager(mender_mod);
 uint32_t i,items[7];
 uintptr_t rows;
 if(!avatar || !inv || !exolab_component_index(api,(uintptr_t)inv+0x28,avatar,&i) ||
    api->read((uintptr_t)&inv->records,&rows,8) || !rows ||
    api->read(rows+48ull*i,items,sizeof items))return 0;
 for(unsigned j=0;j<7;j++){
  MenderEntity item;
  if(mw_identity(items[j],&item) && item.resource==mw_pack && mw_owner(item.entity)==avatar)return 1;
 }
 return 0;
}

static int mw_power(uint32_t weapon){return mw_pack_worn(mw_holder(weapon));}

static void mw_spawn(HfMod *mod,const HfSpawnEvent *s,void *unused){
 if(s->resource==mw_gun && mw_gun){
  unsigned i=__atomic_fetch_add(&mw_next,1,__ATOMIC_RELAXED)%64;
  __atomic_store_n(&mw_guns[i],s->entity,__ATOMIC_RELEASE);
 }
}
void exolab_wrench_interlock(void *weapons){
 if(!mw_gun || !get_entity || !weapons || !__atomic_load_n(&mw_next,__ATOMIC_RELAXED))return;
 HfFn_WeaponApplyReplicatedTrigger trigger=hf_fn_WeaponApplyReplicatedTrigger(mender_mod);
 if(!trigger)return;
 for(unsigned i=0;i<64;i++){
  uint32_t id=__atomic_load_n(&mw_guns[i],__ATOMIC_ACQUIRE);
  if(!id)continue;
  MenderEntity gun;
  if(!mw_identity(id,&gun) || gun.resource!=mw_gun){
   __atomic_compare_exchange_n(&mw_guns[i],&id,0,0,__ATOMIC_RELAXED,__ATOMIC_RELAXED);
   continue;
  }
  const uint32_t holder=mw_holder(id);
  if(!holder)continue;
  if(!__atomic_load_n(&mw_ready,__ATOMIC_ACQUIRE) || !mw_pack_worn(holder)){
   uint32_t cursor=0,release=0;
   trigger(weapons,id,(const uint8_t*)&release,&cursor);
  }
 }
}
/* Recheck at shot resolution, including late joins and mid-charge pack drops. */
uint32_t exolab_wrench_type(uint32_t type,uint32_t weapon){
 if(!mw_beam || type!=mw_beam || !mw_off)return type;
 return __atomic_load_n(&mw_ready,__ATOMIC_ACQUIRE) && mw_power(weapon)?type:mw_off;
}

static void mw_setup(HfMod *mod,HfEvent event,void *unused){
 const HfApi *api=HF_API(mod);
 if(event==HF_EVENT_ENTITIES_READY)mw_entities=1;
 if(event==HF_EVENT_PROJECTILES_READY)mw_rows=1;
 if(!mw_entities || !mw_rows || mw_ready)return;
 HfHellpodRack *rack=hf_record(mod,mw_payload[0],HfHellpodRack);
 HfBeamWeapon *gun=hf_record(mod,mw_gun,HfBeamWeapon);
 const HfBeamWeapon *laser=hf_record(mod,HF_ENTITY_LAS98_LASER_CANNON,HfBeamWeapon);
 const HfUnit *unit=hf_record(mod,mw_gun,HfUnit),*pack=hf_record(mod,mw_pack,HfUnit);
 if(!rack || rack==hf_record(mod,MW_RACK,HfHellpodRack))return;
 rack->spawn_count=0;
 extern int exolab_wrench_hooks(void);
 if(!get_beam || !get_entity || !original_hit || !add_health || !exolab_wrench_hooks() ||
    !hf_fn_WeaponApplyReplicatedTrigger(mod)){
  api->log(mod,"EXOLAB WRENCH: required repair or interlock hook unavailable, rack disabled");return;
 }
 if(!gun || !laser || gun==laser || !unit || !pack ||
    unit->unit!=UINT64_C(11519339775399994311) || pack->unit!=UINT64_C(7207455376365459311)){
  api->log(mod,"EXOLAB WRENCH: private unit or beam component unavailable");return;
 }
 const uintptr_t d=api->damage_row(mw_damage),b=api->beam_row(mw_beam),off=api->beam_row(mw_off);
 HfDamageInfo damage;
 HfBeamSettings beam,inactive;
 uint32_t native=0;
 if(!d || !b || !off || off==b || api->read(d,&damage,sizeof damage) || damage.id!=mw_damage ||
    api->read((uintptr_t)laser,&native,4) || native!=1 ||
    api->read(b,&beam,sizeof beam) || beam.damage!=mw_damage ||
    api->read(off,&inactive,sizeof inactive) || inactive.damage!=mw_cold){
  api->log(mod,"EXOLAB WRENCH: beam rows unavailable");return;
 }
 HfDamageInfo inert={.id=mw_damage,.armor_penetration={damage.armor_penetration[0],damage.armor_penetration[1],
  damage.armor_penetration[2],damage.armor_penetration[3]}};
 beam.length=MENDER_RANGE;
 inactive.length=.001f;
 inactive.radius=0.f;
 HfDamageInfo cold={.id=mw_cold},test;
 const uintptr_t cold_row=api->damage_row(mw_cold);
 if(!cold_row || cold_row==d || api->read(cold_row,&test,sizeof test) || test.id!=mw_cold ||
    api->write(cold_row,&cold,sizeof cold))return;
 if(api->write(d,&inert,sizeof inert) || api->write(b,&beam,sizeof beam) ||
    api->write(off,&inactive,sizeof inactive) || api->write((uintptr_t)gun,&mw_beam,4))return;
 const uint64_t donors[]={HF_ENTITY_BFLAM80_CREMATOR,HF_ENTITY_CREMATOR_BACKPACK,HF_ENTITY_LAS98_LASER_CANNON};
 for(unsigned i=0;i<3;i++){
  const HfLoadoutPackage *p=hf_record(mod,donors[i],HfLoadoutPackage);
  if(p && p->package)api->load_package(mod,p->package);
 }
 /* Use the stock heavy weapon + pack layout when present. Only the private rack changes. */
 HfStratagemSettings strat;
 uintptr_t addr=api->stratagem_row(HF_STRATAGEM_BFLAM80_CREMATOR);
 unsigned native_rack=0;
 if(addr && !api->read(addr,&strat,sizeof strat) && strat.payload && strat.payload_count<=8){
  for(unsigned i=0;i<strat.payload_count;i++){
   uint64_t id;
   if(api->read((uintptr_t)strat.payload+8ull*i,&id,8) || !id)continue;
   const HfHellpodRack *r=hf_record(mod,id,HfHellpodRack);
   if(r && r->spawn_count==2 &&
      ((r->slot0_item==donors[0] && r->slot1_item==donors[1]) ||
       (r->slot1_item==donors[0] && r->slot0_item==donors[1]))){
    *rack=*r;native_rack=1;break;
   }
  }
 }
 int reverse=rack->slot0_item==donors[1];
 rack->slot0_item=reverse?mw_pack:mw_gun;
 rack->slot1_item=reverse?mw_gun:mw_pack;
 rack->spawn_count=2;
 __atomic_store_n(&mw_ready,1u,__ATOMIC_RELEASE);
 api->log(mod,"EXOLAB WRENCH: Cremator carry (#233) and hose target (#251), ready beam=%u damage=%u native rack=%u range=10m repair=12%%/s",mw_beam,mw_damage,native_rack);
}

static int mw_register(HfMod *mod){
 const HfApi *api=HF_API(mod);
 const HfDamage damage={sizeof damage,HF_DAMAGE_ALAS98_LASER_SENTRY_AND_1_OTHER,MW_ROOT "repair",.001f};
 mw_damage=api->add_damage(mod,&damage);
 if(!mw_damage)return 1;
 HfBeam beam={.size=sizeof beam,.base=1,.name=MW_ROOT "beam",.damage=mw_damage,.length=MENDER_RANGE};
 mw_beam=api->add_beam(mod,&beam);
 const HfDamage cold={sizeof cold,HF_DAMAGE_ALAS98_LASER_SENTRY_AND_1_OTHER,MW_ROOT "offline",.001f};
 mw_cold=api->add_damage(mod,&cold);
 if(!mw_cold)return 1;
 beam.damage=mw_cold;
 beam.name=MW_ROOT "unpowered";beam.length=.001f;
 mw_off=api->add_beam(mod,&beam);
 if(!mw_beam || !mw_off)return 1;
 /* Build 25480438. This loader supports numeric parts even when the
    component name is unavailable. Share the heavy grip and chain endpoint
    only. The backpack already owns the matching #252 chain. Do not inherit
    the Cremator spray (#315) or linked ammunition (#246) on the LAS-98. */
 static const HfEntityPart carry[]={
  {"#233",HF_ENTITY_BFLAM80_CREMATOR}, /* Equipment: grip, draw, holster */
  {"#251",HF_ENTITY_BFLAM80_CREMATOR}, /* TwoPointChainAttachTarget */
  {0}
 };
 static const char *const own[]={"BeamWeaponComponentData",NULL};
 static const char *const rack_parts[]={"HellpodRackComponentData",NULL};
 const HfEntity gun={.size=sizeof gun,.base=HF_ENTITY_LAS98_LASER_CANNON,.name=MW_ROOT "gun_entity",
  .unit=MW_ROOT "laser",.parts=carry,.own_components=own,.title="Monkey Wrench",.designation="B/LAS-4040R",
  .description="Heavy vehicle repair laser. Requires the Monkey Wrench backpack."};
 const HfEntity pack={.size=sizeof pack,.base=HF_ENTITY_CREMATOR_BACKPACK,.name=MW_ROOT "pack_entity",
  .unit=MW_ROOT "backpack",.title="Monkey Wrench Backpack",.designation="B/LAS-4040R"};
 const HfEntity rack={.size=sizeof rack,.base=MW_RACK,.name=MW_ROOT "rack",.own_components=rack_parts};
 mw_gun=api->add_entity(mod,&gun);mw_pack=api->add_entity(mod,&pack);
 mw_payload[0]=api->add_entity(mod,&rack);mw_payload[1]=MW_POD;
 uint32_t category=exolab_deployment_selection_category();
 if(!mw_gun || !mw_pack || !mw_payload[0] || !category){
  api->log(mod,"EXOLAB WRENCH: missing gun=%016llx pack=%016llx rack=%016llx category=%u",
   (unsigned long long)mw_gun,(unsigned long long)mw_pack,(unsigned long long)mw_payload[0],category);
  return 1;
 }
 if(hf_on_spawn(mod,mw_spawn,NULL,0) ||
    hf_on_game_loaded(mod,mw_setup,NULL) || hf_on_entities_ready(mod,mw_setup,NULL) ||
    hf_on_projectiles_ready(mod,mw_setup,NULL))return 1;
 const HfStratagem pod={.size=sizeof pod,.base=HF_STRATAGEM_BFLAM80_CREMATOR,.name=MW_ROOT "stratagem",
  .title="Monkey Wrench",.icon=MW_ROOT "icon",.description="A heavy repair laser and its required power pack. Restores up to 12% hull health per second within 10 m.",
  .selection_category=category,.selection_order=5,.code="DLURDL",.loads_item=HF_ITEM_BFLAM80_CREMATOR,
  .payload=mw_payload,.payload_count=2};
 uint32_t type=api->add_stratagem(mod,&pod);
 api->log(mod,"EXOLAB WRENCH: stratagem=%u gun=%016llx pack=%016llx",type,(unsigned long long)mw_gun,(unsigned long long)mw_pack);
 return !type;
}
