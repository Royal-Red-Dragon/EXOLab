#define main power_test
#include "wrench_test.c"
#undef main
static int registered;
static uint64_t entity_mock(HfMod*m,const HfEntity*e){
 if(e->parts && !strcmp(e->parts[0].component,"EquipmentComponentData"))return 0;
 if(e->base==HF_ENTITY_LAS98_LASER_CANNON){
  assert(!strcmp(e->designation,"B/LAS-4040R") && !strcmp(e->title,"Monkey Wrench"));
  assert(e->parts && !strcmp(e->parts[0].component,"#233"));
  assert(!strcmp(e->parts[1].component,"#251") && !e->parts[2].component);
  for(int i=0;i<2;i++)assert(e->parts[i].from==HF_ENTITY_BFLAM80_CREMATOR);
  assert(!strcmp(e->own_components[0],"BeamWeaponComponentData") && !e->own_components[1]);
  assert(!strcmp(e->unit,MW_ROOT "laser"));return 88;
 }
 if(e->base==HF_ENTITY_CREMATOR_BACKPACK){
  assert(!e->parts && !strcmp(e->unit,MW_ROOT "backpack"));return 99;
 }
 assert(e->base==MW_RACK);return 101;
}
static uint32_t pod_mock(HfMod*m,const HfStratagem*s){
 assert(s->base==HF_STRATAGEM_BFLAM80_CREMATOR && s->selection_category==1 && s->selection_order==5);
 assert(!strcmp(s->title,"Monkey Wrench") && !strcmp(s->icon,MW_ROOT "icon"));
 assert(s->payload_count==2 && s->payload[0]==101 && s->payload[1]==MW_POD);
 registered++;return 154;
}
static int sub_mock(HfMod*m,uint32_t k,HfListener fn,void*u,int32_t i){return 1;}
static int on_mock(HfMod*m,HfEvent e,HfEventCallback c,void*u){return 0;}
static void log_mock(HfMod*m,const char*f,...){}
static uint32_t damage_mock(HfMod*m,const HfDamage*d){static unsigned id=665;return ++id;}
static uint32_t beam_mock(HfMod*m,const HfBeam*d){static unsigned id=32;return ++id;}
int main(void){
 static const HfApi api={.size=sizeof api,.version=20,.on=on_mock,.subscribe=sub_mock,.log=log_mock,
 .add_entity=entity_mock,.add_stratagem=pod_mock,.add_damage=damage_mock,.add_beam=beam_mock};
 const HfApi *p=&api;
 assert(!mw_register((HfMod*)&p) && registered==1 && mw_gun==88 && mw_pack==99);
 puts("Wrench registration passed: Cremator grip and hose target, matching backpack, LAS-98 beam.");
}

