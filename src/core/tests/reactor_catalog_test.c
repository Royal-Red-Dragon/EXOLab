/* Declarative reactor values can be added by third-party packs. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
static int g_active_profile=-1;
#include "../ml_catalog.h"
#include <assert.h>
#include <stdio.h>
static int closef(float a,float b){return a-b<.0001f && a-b>-.0001f;}
int main(void){
 const char*sample="{\"schema_version\":1,\"frames\":[],\"reactors\":["
 "{\"id\":\"test.reactor.high-thermal\",\"name\":\"Thermal Reactor\",\"stats\":{"
 "\"heat_capacity\":150,\"heat_dissipation\":9.75,\"cooling_delay\":2.5,"
 "\"fuel_capacity\":80,\"fuel_recharge\":15.25,\"fuel_recharge_delay\":1,\"overheat_recovery_fraction\":0.45}}]}";
 assert(ml_catalog_read(sample,ml_str_len(sample),"test"));
 assert(g_equip_count==1 && g_frame_count==0);
 MlReactorValues v=g_equip[0].reactor;
 assert(v.size==sizeof v&&closef(v.heat_capacity,150.f)&&closef(v.heat_dissipation,9.75f));
 assert(closef(v.fuel_capacity,80.f)&&closef(v.fuel_recharge,15.25f)&&closef(v.restart_fraction,.45f));
 MlReactorValues d=ml_reactor_standard();assert(closef(d.heat_capacity,100.f)&&closef(d.fuel_recharge,12.5f));
 puts("Reactor manifest numeric parser, default and future custom values passed.");return 0;
}
