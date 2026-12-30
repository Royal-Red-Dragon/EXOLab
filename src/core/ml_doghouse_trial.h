#ifndef EXOLAB_ML_DOGHOUSE_TRIAL_H
#define EXOLAB_ML_DOGHOUSE_TRIAL_H

enum { ML_DOGHOUSE_INVENTORY_WORDS=7, ML_DOGHOUSE_HIT_SOURCES=8 };

static struct {
 uint64_t armory,model,stock_model;
 uint64_t hit_sources[ML_DOGHOUSE_HIT_SOURCES];
 uint32_t avatar,pilot,pack,owner;
 uint32_t inventory[ML_DOGHOUSE_INVENTORY_WORDS];
 float elapsed;
 int called,started,have_inventory;
} ml_doghouse;

static void ml_doghouse_reset(void){
 __builtin_memset(&ml_doghouse,0,sizeof ml_doghouse);
}

static void ml_doghouse_call(HfMod *mod,const HfStratagemEvent *e,void *unused){
 (void)unused;
 if(!e || e->type!=HF_STRATAGEM_AXLAS5_ROVER)return;
 ml_doghouse.called=1;
 HF_API(mod)->log(mod,"EXOLAB DOGHOUSE: stock Rover beacon activated by player=%u",e->thrower);
}

static uint64_t ml_doghouse_armory_entity(HfMod *mod){
 HfFn_ArmoryEntryOf entry=hf_fn_ArmoryEntryOf(mod);
 const uint8_t *item=entry?entry(HF_ITEM_AXLAS5_ROVER):NULL;
 uint64_t resource=0;
 if(item && HF_API(mod)->read((uintptr_t)item+8,&resource,sizeof resource))return 0;
 return resource;
}

static int ml_doghouse_inventory(HfMod *mod,uint32_t avatar,uint32_t *slots){
 const HfApi *api=HF_API(mod);
 const HfInventoryManager *manager=hf_global_InventoryManager(mod);
 uintptr_t rows=0;
 uint32_t index;
 /* Candidate item handles precede the selection word in the 0x30-byte row.
    Validate each handle through its descriptor and Equipment owner. */
 return avatar && manager && exolab_component_index(api,(uintptr_t)manager+0x28,avatar,&index) &&
        !api->read((uintptr_t)&manager->records,&rows,sizeof rows) && rows &&
        !api->read(rows+0x30ull*index,slots,ML_DOGHOUSE_INVENTORY_WORDS*sizeof *slots);
}

static uint32_t ml_doghouse_equipment_owner(HfMod *mod,uint32_t pack){
 const HfApi *api=HF_API(mod);
 const HfEquipmentManager *manager=hf_global_EquipmentManager(mod);
 uintptr_t rows=0;
 uint32_t index,owner;
 if(!manager || !exolab_component_index(api,(uintptr_t)manager+0x20,pack,&index) ||
    api->read((uintptr_t)&manager->records,&rows,sizeof rows) || !rows ||
    api->read(rows+48ull*index+4,&owner,sizeof owner) || owner==UINT32_MAX)return 0;
 return owner;
}

uint32_t exolab_local_helldiver_avatar(void);

static void ml_doghouse_tick(HfMod *mod,float dt,uint32_t pilot,int selected){
 if(!selected && !ml_doghouse.called && !ml_doghouse.started)return;
 ml_doghouse.elapsed+=dt;
 if(ml_doghouse.elapsed<.25f)return;
 ml_doghouse.elapsed=0.f;
 const HfApi *api=HF_API(mod);
 if(!ml_doghouse.started){
  ml_doghouse.armory=ml_doghouse_armory_entity(mod);
  const uint64_t donor=ml_doghouse.armory?ml_doghouse.armory:HF_ENTITY_AXLAS5_ROVER;
  const HfUnit *stock=hf_record(mod,donor,HfUnit);
  if(stock)ml_doghouse.stock_model=stock->unit;
  ml_doghouse.started=1;
  api->log(mod,"EXOLAB DOGHOUSE: inventory trial active armory=%016llx catalog=%016llx stock model=%016llx",
           (unsigned long long)ml_doghouse.armory,(unsigned long long)HF_ENTITY_AXLAS5_ROVER,
           (unsigned long long)ml_doghouse.stock_model);
 }
 const uint32_t avatar=exolab_local_helldiver_avatar();
 uint32_t slots[ML_DOGHOUSE_INVENTORY_WORDS]={0};
 const int have_row=ml_doghouse_inventory(mod,avatar,slots);
 const int changed=avatar!=ml_doghouse.avatar || pilot!=ml_doghouse.pilot ||
                   have_row!=ml_doghouse.have_inventory ||
                   __builtin_memcmp(slots,ml_doghouse.inventory,sizeof slots)!=0;
 HfFn_EntityDescriptor describe=hf_fn_EntityDescriptor(mod);
 HfFn_UnitAlive alive=hf_fn_UnitAlive(mod);
 HfFn_UnitResourceName resource=hf_fn_UnitResourceName(mod);
 uint32_t pack=0,owner=0;
 for(unsigned i=0;have_row && i<ML_DOGHOUSE_INVENTORY_WORDS;i++){
  MlTurretEntity item;
  if(!ml_turret_describe(mod,describe,slots[i],&item) || item.entity==avatar)continue;
  const uint32_t wearer=ml_doghouse_equipment_owner(mod,item.entity);
  const uint64_t model=item.unit && alive && resource && alive(item.unit)?resource(item.unit):0;
  if(changed)
   api->log(mod,"EXOLAB DOGHOUSE: inventory slot+%02x entity=%u net=%u owner=%u resource=%016llx unit=%016llx",
            4u*i,item.entity,item.network,wearer,(unsigned long long)item.resource,(unsigned long long)model);
  const int is_rover=item.resource==HF_ENTITY_AXLAS5_ROVER || item.resource==ml_doghouse.armory ||
                     (model && model==ml_doghouse.stock_model);
  if(!is_rover || wearer!=avatar)continue;
  pack=item.entity;
  owner=wearer;
  const uint64_t preview_model=model?model:ml_doghouse.stock_model;
  if(preview_model && ml_doghouse.model!=preview_model){
   ml_doghouse.model=preview_model;
   api->log(mod,"EXOLAB DOGHOUSE: verified worn Rover entity=%u model=%016llx source=%s",
            pack,(unsigned long long)preview_model,model?"live unit":"stock record");
  }
  break;
 }
 if(changed || pack!=ml_doghouse.pack || owner!=ml_doghouse.owner)
  api->log(mod,"EXOLAB DOGHOUSE: player=%u avatar=%u inventory=%d worn Rover=%u owner=%u piloted Exo=%u previous Exo=%u",
           ml_horn_avatar,avatar,have_row,pack,owner,pilot,ml_doghouse.pilot);
 if(avatar!=ml_doghouse.avatar || pack!=ml_doghouse.pack || pilot!=ml_doghouse.pilot)
  __builtin_memset(ml_doghouse.hit_sources,0,sizeof ml_doghouse.hit_sources);
 __builtin_memcpy(ml_doghouse.inventory,slots,sizeof slots);
 ml_doghouse.avatar=avatar;
 ml_doghouse.pilot=pilot;
 ml_doghouse.pack=pack;
 ml_doghouse.owner=owner;
 ml_doghouse.have_inventory=have_row;
}

static void ml_doghouse_stat(HfMod *mod,const HfStatEvent *e,void *unused){
 (void)unused;
 if(!e || e->stat!=HF_STAT_HITS || (!ml_doghouse.called && !ml_doghouse.pack))return;
 for(unsigned i=0;i<e->count && i<HF_STAT_SOURCES;i++){
  const uint64_t resource=e->sources[i].resource;
  if(!resource)continue;
  unsigned slot=0;
  while(slot<ML_DOGHOUSE_HIT_SOURCES && ml_doghouse.hit_sources[slot] &&
        ml_doghouse.hit_sources[slot]!=resource)slot++;
  if(slot==ML_DOGHOUSE_HIT_SOURCES || ml_doghouse.hit_sources[slot])continue;
  ml_doghouse.hit_sources[slot]=resource;
  HF_API(mod)->log(mod,"EXOLAB DOGHOUSE: credited hit source=%016llx current Rover=%u piloted Exo=%u",
                   (unsigned long long)resource,ml_doghouse.pack,ml_doghouse.pilot);
 }
}
#endif
