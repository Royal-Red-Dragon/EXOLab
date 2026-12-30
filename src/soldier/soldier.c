/* EXO-45M Soldier, medium frame. Pure Patriot clone; only innate sprint is added.
 * All health, armor, turning, and walking values are inherited from the game's
 * original Patriot. We do not create jump-jet controllers or alter vanilla. */
#include "hellforge_mod.h"
#include <stdint.h>
__declspec(dllimport) void* __stdcall LoadLibraryA(const char*);
/* This separate HD2SDK copy carries the original Patriot model, physics,
 * bones and state machine, with private owner references. Never substitute
 * the Scout Unit (which includes Scout geometry) or mutate the donor Unit. */
#define SOLDIER_UNIT_ID UINT64_C(0x6441AA457BC27F7C)
#define BASE_GATLING UINT64_C(0x08F6089289C83D22)
static HfRef g_chassis;
#include "../frames/player_chassis.h"
HfRef exolab_soldier_variant(unsigned slot){return frame_chassis[slot];}
static uint64_t g_payload[2];
#include "motion_probe.h"
#include "../frames/sprint_bridge.h"
#include "mechlab_scout_adapter.h"
#include "../frames/nightly_registry.h"
#include "native_mobility.h"
#include "native_sprint_input.h"
#include "../frames/scout_weapon_adapter.h"

HF_MOD_EXPORT uint64_t soldier_mechlab_chassis(void){return g_chassis;}

static void soldier_donor(HfMod*mod,uint64_t donor){
 const HfLoadoutPackage*p=hf_record(mod,donor,HfLoadoutPackage);
 if(p&&p->package)HF_API(mod)->load_package(mod,p->package);
}
static void soldier_ready(HfMod*mod,HfEvent event,void*unused){
 (void)event;(void)unused;
 soldier_donor(mod,HF_ENTITY_EXO45_PATRIOT_EXOSUIT);
 soldier_donor(mod,BASE_GATLING);
 /* Connect ONLY the Soldier's own HfUnit component to its exported private
  * unit. Four internal owner references in that export were corrected from
  * the vanilla Patriot ID to SOLDIER_UNIT_ID; the donor asset remains stock. */
 if(frame_ready_slots(mod,SOLDIER_UNIT_ID))sc_w_entities_ready(mod);
 const HfHealth*health=hf_record(mod,g_chassis,HfHealth);
 const HfHealth*vanilla=hf_record(mod,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,HfHealth);
 const HfRotation*r=hf_record(mod,g_chassis,HfRotation);
 HF_API(mod)->log(mod,"PATRIOT FRAME: ready entity=%016llx hull=%d armor=%u turn=%.2f; donor_hull=%d; sprint only; no jump-jets",
  (unsigned long long)g_chassis,health?health->health:-1,health?health->armor_118:0u,
  (double)(r?r->rotation_turn_speed:0.f),vanilla?vanilla->health:-1);
}
HF_MOD_EXPORT uint32_t exolab_soldier_stratagem_spawned_unit(void){
 return __atomic_load_n(&nr_launcher_unit,__ATOMIC_ACQUIRE);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi*api,HfMod*mod){
 if(!api||api->version<17)return 1;
 static HfEntityDef chassis;chassis.size=sizeof chassis;
 chassis.name="somethinglurks/soldier/custom/chassis";
 chassis.base=HF_ENTITY_EXO45_PATRIOT_EXOSUIT;
 chassis.own_all=1;
 chassis.unit="somethinglurks/soldier/custom/staging_unit"; /* private record, distinct name */
 chassis.designation="EXO-45M";chassis.title="Patriot Frame";
 chassis.description="Stock Patriot chassis and armor, with sprint enabled; Mech Lab compatible.";
 /* No HP/armor/turn modifications; only the proven Patriot movement Unit. */
 if(!frame_register_chassis(mod,&chassis,(1u<<EXOLAB_SQUAD_SIZE)-1u))return 1;
 /* Mirror the vanilla turning record unchanged, giving the frame inspector
  * a private, readable Rotation baseline without modifying the Patriot. */
 for(unsigned slot=0;slot<EXOLAB_SQUAD_SIZE;slot++){
  if(hf_copy(mod,frame_chassis[slot],HF_ENTITY_EXO45_PATRIOT_EXOSUIT,Health,health))
   api->log(mod,"SOLDIER P%u: private health copy failed; armor upgrades disabled",slot+1u);
  if(hf_copy(mod,frame_chassis[slot],HF_ENTITY_EXO45_PATRIOT_EXOSUIT,Rotation,rotation_turn_speed))
   api->log(mod,"SOLDIER P%u: private rotation record unavailable",slot+1u);
 }
 g_payload[0]=g_chassis;g_payload[1]=HF_ENTITY_PELICAN_TRANSPORT;
#ifndef EXOLAB_UNIFIED_DEPLOY
 HfStratagem s={0};s.size=sizeof s;s.base=HF_STRATAGEM_EXO45_PATRIOT;
 s.name="somethinglurks/soldier/custom/stratagem";s.title="Patriot Frame";
 s.description="EXO-45M medium frame: stock Patriot chassis, sprint, two passives.";
 s.code="DRRUDDL";s.payload=g_payload;s.payload_count=2;
 s.uses=-1;s.cooldown=420.f;
 if(!api->add_stratagem(mod,&s))return 1;
#endif /* Standalone compatibility: a unified EXOLab build shows only the deployment beacon. */
 if(api->on(mod,HF_EVENT_ENTITIES_READY,soldier_ready,NULL))return 1;
 if(hf_on_spawn(mod,ss_spawn,NULL,0))return 1;
 if(hf_on_spawn(mod,nr_spawn,NULL,0))return 1;
 if(hf_on_game_loaded(mod,nr_game_loaded,NULL))return 1;
 if(hf_on_game_loaded(mod,nm_game_loaded,NULL))return 1;
 if(hf_on_game_thread(mod,sc_w_tick,NULL))return 1;
 if(hf_on_player_spawn(mod,ss_player,NULL,0))return 1;
 if(hf_on_player_down(mod,ss_down,NULL,0))return 1;
 if(hf_on_weapon(mod,ss_weapon,NULL,0))return 1;
 if(hf_on_game_loaded(mod,ss_game_loaded,NULL))return 1;
 if(hf_on_game_thread(mod,ss_tick,NULL))return 1;
 if(hf_on_game_thread(mod,nr_tick,NULL))return 1;
 if (hf_on_game_thread(mod,nr_launcher_tick,NULL))return 1;
 if(hf_on_game_thread(mod,native_sprint_keys_tick,NULL))return 1;
 if(hf_on_game_thread(mod,nm_tick,NULL))return 1;
 if(hf_on_mission_end(mod,nm_mission_end,NULL,0))return 1;
 nm_init_screen(mod);
 api->log(mod,"SOLDIER v0.1.5: private HD2SDK Patriot unit + linked SM/bones/physics; guarded native sprint; HUD");
 return 0;
}
