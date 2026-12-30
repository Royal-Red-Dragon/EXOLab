#include <stdio.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>
#include "exolab_mender.c"
static HfInventoryManager inv;
static HfEquipmentManager eq;
static HfWieldableManager wm;
static HfWielderManager hands;
static uint32_t hand;
static uint32_t slots[12],owner[12],holder=7;
static MenderEntity pack={.entity=12,.resource=99},gun={.entity=11,.resource=88};
static uint8_t *describe(uint32_t id){return (uint8_t*)(id==11?&gun:id==12?&pack:NULL);}
static uintptr_t globals(HfMod*m,const char*n){
 static void *a=&inv,*b=&eq,*c=&wm;
 static void *d=&hands;
 if(!strcmp(n,"WielderManager"))return (uintptr_t)&d;
 if(!strcmp(n,"InventoryManager"))return (uintptr_t)&a;
 if(!strcmp(n,"EquipmentManager"))return (uintptr_t)&b;
 if(!strcmp(n,"WieldableManager"))return (uintptr_t)&c;
 return 0;
}
int exolab_component_index(const HfApi*a,uintptr_t p,uint32_t e,uint32_t*i){*i=0;return e==7||e==11||e==12;}
static int rd(uintptr_t a,void*b,size_t n){memcpy(b,(void*)a,n);return 0;}
static unsigned releases;
static void stop(void*w,uint32_t id,const uint8_t*b,uint32_t*c){assert(id==11 && !*b);releases++;}
static uintptr_t fn(HfMod*m,const char*n){return (uintptr_t)stop;}
unsigned exolab_wrench_zones(HfMod*m,uint32_t id,unsigned slot,MwLine*out){
 for(unsigned i=0;i<39;i++)out[i]=(MwLine){i,100,0,slot,i};
 return 39;
}
const char *exolab_wrench_name(uint32_t name){return 0;}
int main(void){
 static const HfApi api={.size=sizeof api,.global=globals,.read=rd,.function=fn};
 const HfApi *p=&api;
 mender_mod=(HfMod*)&p;get_entity=describe;
 inv.records=slots;eq.records=owner;wm.wielders=&holder;
 mw_pack=99;mw_gun=88;mw_ready=1;mw_beam=37;mw_off=38;
 HfSpawnEvent spawn={.resource=88,.entity=11};
 mw_spawn(mender_mod,&spawn,NULL);
 hands.slots=&hand;
 exolab_wrench_interlock(&holder);assert(!releases);
 hand=42;exolab_wrench_interlock(&holder);assert(!releases);
 hand=11;
 exolab_wrench_interlock(&holder);assert(releases==1 && exolab_wrench_type(37,11)==38);
 slots[4]=12;owner[1]=9;assert(!mw_power(11));
 owner[1]=7;pack.resource=100;assert(!mw_power(11));
 pack.resource=99;assert(mw_power(11) && exolab_wrench_type(37,11)==37);
 exolab_wrench_interlock(&holder);assert(releases==1);
 slots[4]=0;assert(exolab_wrench_type(37,11)==38 && exolab_wrench_type(36,11)==36);
 exolab_wrench_interlock(&holder);assert(releases==2);
 hand=0;exolab_wrench_interlock(&holder);assert(releases==2);
 mw_publish(mender_mod,1);assert(mw_panel.count==39 && mw_panel.lines[38].hp==38);
 mw_publish(mender_mod,0);assert(!mw_panel.count);
 queue_contact(42,mw_pending);queue_contact(42,mw_pending);
 unsigned n=0;for(unsigned i=0;i<32;i++){n+=mw_pending[i]==42;assert(!pending[i]);}
 assert(n==1 && MW_HEAL/MW_STEP==4*MENDER_HEAL/MENDER_STEP);
 puts("Passed: pack identity, owner, drop, trigger, beam isolation, HUD snapshot, pulse isolation/rate.");return 0;
}
uint32_t exolab_local_helldiver_avatar(void){return 0;}
uintptr_t exolab_unit_entry(const HfApi*a,uintptr_t b,size_t c,uintptr_t d,unsigned e,unsigned f){return 0;}
int exolab_game_hud_hidden(void){return 0;}
int exolab_utility_camera(HfMod*m,float a[16],float*b){return 0;}
int exolab_reticle_hit_unit(HfMod*m,const float a[3],const float b[3],float c,const uint32_t d[5],float e[3],float*f,uint32_t*g){return 0;}
unsigned exolab_chassis_frame(uint64_t r){return 0;}
uint32_t exolab_deployment_selection_category(void){return 1;}
int exolab_wrench_hooks(void){return 1;}


// Stub for the core module in isolated repair tests.
void exolab_precision_sample(HfMod *mod,void *hit,void *source,uint32_t damage){
 (void)mod;(void)hit;(void)source;(void)damage;
}
