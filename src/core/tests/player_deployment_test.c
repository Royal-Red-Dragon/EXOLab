#ifndef _WIN32
#define __declspec(x)
#define __stdcall
#endif
#include "../../exolab_deployment.c"
#include "../ml_deploy_pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

unsigned exolab_editor_arms(unsigned slot,HfEditorEntity *out){return 0;}
HfRef exolab_scout_variant(unsigned slot){return slot<EXOLAB_SCOUT_POOL?100u+slot:0;}
HfRef exolab_assault_variant(unsigned slot){return slot<EXOLAB_ASSAULT_POOL?300u+slot:0;}
unsigned exolab_local_deploy_slot(void){return 1;}
static uint8_t available(void *account,uint32_t type){(void)account;(void)type;return 1;}
const char *exolab_coop_chassis_name(uint64_t resource){(void)resource;return NULL;}
const char *exolab_slot_deployment_text(uint32_t slot,uint32_t kind){
 (void)slot;(void)kind;return NULL;
}

static MlCoopDeployment selection;
static uint64_t pending_profile;
static uint64_t refused_arm;
int exolab_chassis_arms_ready(uint64_t resource){return resource!=refused_arm;}
int exolab_chassis_profile_ready(uint64_t resource){return resource!=pending_profile;}
unsigned exolab_coop_slot_frame(unsigned slot){return slot && slot<=EXOLAB_SQUAD_SIZE?selection.frames[slot-1u]:0;}
unsigned exolab_coop_slot_variant(unsigned slot){return slot && slot<=EXOLAB_SQUAD_SIZE?selection.variants[slot-1u]:0;}
static unsigned cards;
static HfStratagemSettings settings[EXOLAB_SQUAD_SIZE];
static uint64_t engine_cargo[EXOLAB_SQUAD_SIZE][2];
static unsigned fail_clear_card;
static int fail_icon_write,missing_model;
static uintptr_t row_address(uint32_t type){return (uintptr_t)&settings[type-1];}
static unsigned memory_reads;
static int read_memory(uintptr_t ptr,void *out,size_t size){
 ++memory_reads;
 memcpy(out,(void*)ptr,size);
 return 0;
}
static int write_memory(uintptr_t ptr,const void *value,size_t size){
 if(fail_icon_write && ptr==(uintptr_t)&settings[1].icon)return 1;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++)if(ptr==(uintptr_t)&engine_cargo[i][0]){
  uint64_t resource;
  memcpy(&resource,value,sizeof resource);
  if(!resource && fail_clear_card==i+1u)return 1;
  if(resource)for(unsigned j=0;j<EXOLAB_SQUAD_SIZE;j++)if(j!=i)assert(engine_cargo[j][0]!=resource);
 }
 memcpy((void*)ptr,value,size);
 return 0;
}
static void *record(HfMod *mod,HfRef reference,const char *name,uint32_t build,uint32_t size){
 (void)mod;(void)reference;(void)name;(void)build;(void)size;
 return missing_model?NULL:&settings[0];
}
static uint64_t resource_hash(const char *resource){
 uint64_t hash=5381;
 for(;*resource;resource++)hash=hash*33+(uint8_t)*resource;
 return hash;
}
static const char *codes[EXOLAB_SQUAD_SIZE];
static const char *names[EXOLAB_SQUAD_SIZE];
static uint32_t category(HfMod *mod,const HfStratagemCategory *row){
 (void)mod;
 assert(!strcmp(row->title,"EXOLab"));
 return 12;
}
static uint32_t stratagem(HfMod *mod,const HfStratagem *row){
 (void)mod;
 assert(cards<EXOLAB_SQUAD_SIZE && row->selection_order==(int32_t)cards);
 assert(row->flags==HF_TRAIT_CARGO);
 assert(row->selection_category==12 && row->base==HF_STRATAGEM_EXO45_PATRIOT);
 assert(!strcmp(row->icon,EXOLAB_DEFAULT_ICON) && row->uses==-1);
 assert(row->editor_entities);
 assert(row->editor_like==(cards==2?HF_STRATAGEM_EXO55_BREAKTHROUGH_EXOSUIT:cards==3?HF_STRATAGEM_EXO49_EMANCIPATOR_EXOSUIT:HF_STRATAGEM_EXO45_PATRIOT));
 if(cards<2)assert(row->editor_entities[0].entity==(cards?300:100) && !row->editor_entities[1].entity);
 assert(row->payload_count==2 && row->payload[0]==0);
 assert(row->payload[1]==HF_ENTITY_PELICAN_TRANSPORT && row->package==EXOLAB_PATRIOT_PACKAGE);
 memcpy(engine_cargo[cards],row->payload,sizeof engine_cargo[cards]);
 settings[cards]=(HfStratagemSettings){.type=cards+1u,.delivery=3,.payload_count=2,
  .payload=(uintptr_t)engine_cargo[cards],.icon=resource_hash(row->icon),.cooldown=row->cooldown,
  .cased_name_text=1000u+cards*3u,.name_text=1001u+cards*3u,.description_text=1002u+cards*3u};
 for(unsigned prior=0;prior<cards;prior++){
  assert(strcmp(row->name,names[prior]));
  assert(strcmp(row->code,codes[prior]));
 }
 names[cards]=row->name;
 codes[cards]=row->code;
 return ++cards;
}
static HfUnit albatross_unit;
static HfMount albatross_mount;
static HfProjectileWeapon albatross_gun,stock_gun;
static HfLoadoutPackage maelstrom_package={.package=1234};
static unsigned requested_packages;
static int aliased_turret;
static uint64_t missing_resource_type;
static uint8_t albatross_resident(uint64_t type,uint64_t resource){
 assert(resource==albatross_unit.unit || resource==HF_ENTITY_PELICAN_TRANSPORT);
 return type!=missing_resource_type;
}


static int request_package(HfMod *mod,uint64_t package){
 (void)mod;
 assert(package==maelstrom_package.package);
 ++requested_packages;
 return HF_PACKAGE_LOADING;
}

static void *albatross_record(HfMod *mod,HfRef reference,const char *name,uint32_t build,uint32_t size){
 (void)name;
 (void)mod;
 (void)build;
 if(reference==400 && size==sizeof albatross_mount)return &albatross_mount;
 if(reference==400 && size==sizeof albatross_unit)return &albatross_unit;
 if(reference==401 && size==sizeof albatross_gun)return aliased_turret?&stock_gun:&albatross_gun;
 if(reference==HF_ENTITY_PELICAN_TURRET && size==sizeof stock_gun)return &stock_gun;
 if(reference==HF_ENTITY_TD110_MAELSTROM && size==sizeof maelstrom_package)return &maelstrom_package;
 return NULL;
}

static int tick(HfMod *mod,HfTickCallback callback,void *user){
 (void)mod;(void)callback;(void)user;return 1;
}
static int subscribe_event(HfMod *mod,uint32_t kind,HfListener fn,void *user,int32_t priority){
 (void)mod;(void)fn;(void)user;(void)priority;
 assert(kind==HF_ON_STRATAGEM);
 return 1;
}
static void log_event(HfMod *mod,const char *fmt,...){(void)mod;(void)fmt;}

static void record_enabled(void *list,uint32_t key,uint8_t enabled){
 assert(key<6);
 ((uint8_t*)list)[key]=enabled;
}
int main(void){
 uint8_t enabled[6]={0,1,1,1,1,1};
 exolab_set_card_next=record_enabled;
 for(unsigned i=0;i<4;i++)exolab_picker_keys[i]=i+1;
 exolab_apply_picker_limit(enabled,1,0,1);
 assert(!enabled[1] && !enabled[2] && !enabled[3] && !enabled[4] && enabled[5]);
 exolab_apply_picker_limit(enabled,1,1,0);
 exolab_apply_picker_limit(enabled,2,1,0);
 exolab_apply_picker_limit(enabled,5,0,1);
 assert(enabled[1] && !enabled[2] && !enabled[5]);

 MlCoopDeployment frozen={.roster={.peers={ML_DEPLOY_SOLO_PEER}},.locked=1,
  .frames={EXOLAB_ASSAULT_FRAME},.variants={2},.profile_tags={123}};
 MlCoopDeployment joined=frozen;
 assert(ml_deploy_join(&joined,22,EXOLAB_SCOUT_FRAME,77)==2);
 assert(joined.variants[0]==2 && joined.variants[1]==1 && joined.profile_tags[0]==123);
 assert(!ml_deploy_join(&joined,22,EXOLAB_ASSAULT_FRAME,99));
 assert(ml_deploy_join(&joined,33,EXOLAB_ASSAULT_FRAME,88)==3 && joined.variants[2]==1);
 assert(ml_deploy_join(&joined,44,EXOLAB_ASSAULT_FRAME,99)==4 && !joined.variants[3]);
 assert(ml_deploy_selection_valid(&joined));
 MlDeployRoster solo=frozen.roster;
 assert(!ml_deploy_rebind_solo_host(&frozen,&solo,0));
 assert(ml_deploy_rebind_solo_host(&frozen,&solo,56789));
 assert(ml_deploy_slot(&solo,56789)==1 && ml_deploy_slot(&frozen.roster,56789)==1);
 assert(frozen.locked && frozen.frames[0]==EXOLAB_ASSAULT_FRAME &&
        frozen.variants[0]==2 && frozen.profile_tags[0]==123 && ml_deploy_selection_valid(&frozen));
 assert(!ml_deploy_rebind_solo_host(&frozen,&solo,98765));

 const HfApi api={.size=sizeof api,.add_stratagem_category=category,.add_stratagem=stratagem,
                  .on_game_thread=tick,.subscribe=subscribe_event,.log=log_event,.resource_hash=resource_hash,
                  .stratagem_row=row_address,.read=read_memory,.write=write_memory,.record=record};
 HfMod *mod=(HfMod *)&(const HfApi *){&api};
 assert(exolab_deploy_init(&api,mod)==0 && cards==4);
 exolab_next_available=available;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++)settings[i].traits=HF_TRAIT_EXOSUIT|HF_TRAIT_VEHICLE;
 assert(exolab_picker_available(NULL,exolab_types[0]) && !exolab_picker_available(NULL,exolab_types[1]));
 assert(exolab_picker_available(NULL,HF_STRATAGEM_EXO45_PATRIOT));
 assert(exolab_deploy_frame_index("somethinglurks.frame.assault")==3 && !exolab_deploy_frame_index("unknown"));
 assert(!exolab_deploy_frame_index("somethinglurks.frame.soldier"));
 selection=(MlCoopDeployment){.roster={{11,22,33,44}},.frames={1,1,3,3},.profile_tags={1,2,3,4}};
 ml_deploy_reserve(&selection,&(MlCoopDeployment){0});
 assert(ml_deploy_selection_valid(&selection));
 exolab_route_cards(mod);
 unsigned before=memory_reads;
 for(unsigned i=0;i<600;i++)exolab_route_cards(mod);
 unsigned forced=memory_reads-before;
 before=memory_reads;
 for(unsigned i=0;i<600;i++)exolab_route_cards_elapsed(mod,1.f/60.f,NULL);
 unsigned audited=memory_reads-before;
 assert(audited>0 && audited<forced/10u);
 printf("Stable cards over 600 ticks: forced %u reads, audited %u reads.\n",forced,audited);
 assert(settings[0].traits==HF_TRAIT_CARGO);
 assert(engine_cargo[0][0]==100 && engine_cargo[1][0]==101);
 assert(engine_cargo[2][0]==300 && engine_cargo[3][0]==301);
 exolab_albatross=400;
 exolab_albatross_turret=401;
 albatross_unit=(HfUnit){.unit=resource_hash(EXOLAB_ALBATROSS_UNIT),.scale_min=1.5f};
 albatross_mount=(HfMount){
  .slot0_entity=401,.slot0_attach_node=EXOLAB_ALBATROSS_FRONT,
  .slot1_entity=401,.slot1_attach_node=EXOLAB_ALBATROSS_LEFT,
  .slot2_entity=401,.slot2_attach_node=EXOLAB_ALBATROSS_REAR
 };
 HfApi transport_api=api;
 transport_api.record=albatross_record;
 transport_api.load_package=request_package;
 HfMod *transport_mod=(HfMod *)&(const HfApi *){&transport_api};
 stock_gun.ejection_effect=11;
 stock_gun.casing_effect=12;
 stock_gun.link_effect=13;
 stock_gun.casing_audio_event=14;
 stock_gun.muzzle_flash=15;
 albatross_gun=stock_gun;
 aliased_turret=1;
 exolab_albatross_entities_ready(transport_mod,HF_EVENT_ENTITIES_READY,NULL);
 assert(!exolab_albatross_ready && !stock_gun.projectile && !requested_packages);
 aliased_turret=0;
 exolab_albatross_entities_ready(transport_mod,HF_EVENT_ENTITIES_READY,NULL);
 assert(exolab_albatross_ready && albatross_gun.projectile==HF_PROJECTILE_TD110_MAELSTROM_ATTACH_TANK_GUN);
 assert(!albatross_gun.ejection_effect && !albatross_gun.casing_effect &&
        !albatross_gun.link_effect && !albatross_gun.casing_audio_event);
 assert(stock_gun.ejection_effect==11 && stock_gun.casing_effect==12 &&
        stock_gun.link_effect==13 && stock_gun.casing_audio_event==14);
 assert(albatross_gun.muzzle_flash==15);
 for(unsigned i=0;i<3;i++){
  assert(exolab_albatross_mounts[i].entity==&exolab_albatross_gun);
  assert(albatross_gun.fire_rate[i]==1000.f);
 }
 assert(!stock_gun.projectile && requested_packages==1);
 missing_resource_type=UINT64_C(0x5f7203c8f280dab8);
 exolab_card_audit=0;
 exolab_route_cards_elapsed(mod,0.f,albatross_resident);
 assert(engine_cargo[0][1]==HF_ENTITY_PELICAN_TRANSPORT);
 missing_resource_type=0;
 exolab_card_audit=0;
 exolab_route_cards_elapsed(mod,0.f,albatross_resident);
 const uint64_t expected_cargo[]={100,101,300,301};
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  assert(engine_cargo[i][0]==expected_cargo[i]);
  assert(engine_cargo[i][1]==exolab_albatross);
 }
 exolab_albatross_ready=0;
 exolab_route_cards(mod);
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  assert(engine_cargo[i][0]==expected_cargo[i]);
  assert(engine_cargo[i][1]==HF_ENTITY_PELICAN_TRANSPORT);
 }

 assert(settings[1].icon==exolab_icon_ids[1] && settings[1].cooldown==120.f);
 MlCoopDeployment next={.roster=selection.roster,.frames={1,3,3,3},.profile_tags={1,2,3,4}};
 ml_deploy_reserve(&next,&selection);
 assert(next.variants[1]==0 && next.variants[2]==1 && next.variants[3]==2);
 selection=next;
 exolab_route_cards_elapsed(mod,0.f,NULL);
 assert(!engine_cargo[1][0] && !exolab_bound_slot_frame(2));
 assert(strstr((const char*)exolab_engine_text(settings[1].description_text),"Both Assault chassis"));

 next=(MlCoopDeployment){.roster=selection.roster,.frames={1,3,3,1},.profile_tags={1,2,3,4}};
 ml_deploy_reserve(&next,&selection);
 selection=next;
 assert(exolab_chassis_slot(301)==2);
 fail_clear_card=4;
 exolab_route_cards(mod);
 assert(!engine_cargo[1][0] && engine_cargo[3][0]==301);
 fail_clear_card=0;
 fail_icon_write=1;
 exolab_route_cards(mod);
 assert(!engine_cargo[1][0] && engine_cargo[3][0]==101);
 fail_icon_write=0;
 missing_model=1;
 exolab_route_cards(mod);
 assert(!engine_cargo[1][0] && exolab_missing_chassis[1]==3);
 missing_model=0;
 pending_profile=301;
 exolab_route_cards(mod);
 assert(!engine_cargo[1][0] && exolab_missing_chassis[1]==EXOLAB_PROFILE_PENDING);
 pending_profile=0;
 exolab_route_cards(mod);
 assert(engine_cargo[1][0]==301 && settings[1].icon==exolab_icon_ids[3] && settings[1].cooldown==600.f);
 assert(!exolab_missing_chassis[1] && exolab_bound_slot_frame(2)==3);
 refused_arm=301;
 exolab_route_cards_elapsed(mod,0.f,NULL);
 assert(!engine_cargo[1][0] && exolab_missing_chassis[1]==EXOLAB_ARM_MISSING);
 refused_arm=0;
 exolab_route_cards_elapsed(mod,0.f,NULL);
 assert(engine_cargo[1][0]==301 && !exolab_missing_chassis[1]);

 next=(MlCoopDeployment){.roster=selection.roster,.frames={1,1,1,1},.profile_tags={1,2,3,4}};
 ml_deploy_reserve(&next,&selection);
 selection=next;
 exolab_route_cards(mod);
 for(unsigned slot=1;slot<=EXOLAB_SQUAD_SIZE;slot++)assert(engine_cargo[slot-1u][0]==exolab_player_chassis(1,slot));
 assert(ml_deploy_selection_valid(&selection));
 next.variants[0]=next.variants[1];
 assert(!ml_deploy_selection_valid(&next));
 unsigned available=0;
 for(unsigned frame=1;frame<=EXOLAB_FRAME_COUNT;frame++)
  for(unsigned slot=1;slot<=EXOLAB_SQUAD_SIZE;slot++){
   const uint64_t resource=exolab_pool_chassis(frame,slot);
   if(!resource)continue;
   ++available;
   assert(exolab_chassis_frame(resource)==frame);
  }
 assert(available==6);
 assert(!exolab_player_chassis(4,1) && !exolab_player_chassis(1,5));
 assert(!exolab_chassis_frame(42) && !exolab_chassis_slot(0));

 MlDeployRoster present={.peers={11,22,33,44}};
 MlDeployRoster roster=ml_deploy_roster_refresh((MlDeployRoster){0},&present,11);
 assert(ml_deploy_slot(&roster,11)==1 && ml_deploy_slot(&roster,44)==4);
 present=(MlDeployRoster){.peers={44,11,33,55}};
 roster=ml_deploy_roster_refresh(roster,&present,11);
 assert(ml_deploy_slot(&roster,33)==3 && ml_deploy_slot(&roster,44)==4);
 assert(ml_deploy_slot(&roster,55)==2 && !ml_deploy_slot(&roster,22));
 return 0;
}
