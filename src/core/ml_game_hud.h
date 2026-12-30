/* Read the live gameplay HUD container. Screen rendering only consumes the
 * atomic snapshot, so it never dereferences a game UI object. */
#ifndef EXOLAB_ML_GAME_HUD_H
#define EXOLAB_ML_GAME_HUD_H

static uint32_t g_game_hud_hidden;
static uintptr_t g_game_hud_module;
typedef void (*MlHudOpacityFn)(void *widget,float opacity);
static MlHudOpacityFn ml_stock_ammo_opacity;
static uintptr_t ml_stock_ammo_root;
static unsigned ml_stock_ammo_saved;
static float ml_stock_ammo_previous[2];
static const uintptr_t ml_stock_ammo_offsets[]={0x21c8u,0x2c68u};
#include "ml_map_input.h"
static void ml_game_hud_bind(HfMod *mod){
 const HfApi *api=HF_API(mod);
 static const uint8_t expected[]={
  0x48,0x83,0xec,0x28,0x44,0x8b,0x01,0x4c,0x8b,0xd1,0x41,0x8b,0xc0,0x45,0x8b,0xc8,
  0x83,0xe0,0xef,0x41,0x83,0xc9,0x10,0x84,0xd2,0x44,0x0f,0x44,0xc8,0x44,0x89,0x09
 };
 uint8_t bytes[sizeof expected];
 size_t image_size=0;
 uintptr_t image=api->module_base("game.dll",&image_size);
 if(!image || image_size<0x346d540u ||
    api->read(image+0x144cfb0u,bytes,sizeof bytes))return;
 for(unsigned i=0;i<sizeof expected;i++)if(bytes[i]!=expected[i])return;
 g_game_hud_module=image;
 if(api->size>=offsetof(HfApi,code_matches)+sizeof api->code_matches &&
    api->code_matches &&
    api->code_matches(image+0x1448ad0u,"40 57 48 83 EC 20 F3 0F 10 41 44 48 8B F9"))
  ml_stock_ammo_opacity=(MlHudOpacityFn)(image+0x1448ad0u);
}

static uintptr_t ml_game_hud_root(const HfApi *api){
 uintptr_t root=0;
 if(!g_game_hud_module ||
    api->read(g_game_hud_module+0x346d538u,&root,sizeof root) || root<0x10000u)return 0;
 return root;
}

static int ml_hud_near(float value,float expected){
 return value>=expected-.1f && value<=expected+.1f;
}

/* Goliath 1.2.1 identifies these as the two ammo containers on build 25480438.
 * Validate both widgets before invoking the native opacity setter. */
static uintptr_t ml_stock_ammo_bundle(const HfApi *api,uintptr_t root,float alpha[2]){
 uintptr_t bundle=root+0x24e340u+0x19aaf8u;
 for(unsigned i=0;i<2;i++){
  uintptr_t widget=bundle+ml_stock_ammo_offsets[i],parent=0,child=0;
  float geometry[4];
  if(api->read(widget+4,geometry,sizeof geometry) ||
     !ml_hud_near(geometry[0],i?130.f:-130.f) ||
     !ml_hud_near(geometry[2],10.f) || !ml_hud_near(geometry[3],1.f) ||
     api->read(widget+0xf0u,&parent,sizeof parent) || parent!=bundle+0x20b8u ||
     api->read(widget+0xe0u,&child,sizeof child) || child!=widget+0x110u ||
     api->read(widget+0x44u,&alpha[i],sizeof alpha[i]) ||
     !(alpha[i]>=0.f && alpha[i]<=1.f))return 0;
 }
 return bundle;
}

static void ml_stock_ammo_tick(HfMod *mod,int hide){
 if(!ml_stock_ammo_opacity || (!hide && !ml_stock_ammo_saved))return;
 const HfApi *api=HF_API(mod);
 uintptr_t root=ml_game_hud_root(api);
 if(!root)return;
 if(root!=ml_stock_ammo_root){
  ml_stock_ammo_root=root;
  ml_stock_ammo_saved=0;
 }
 if(!hide && !ml_stock_ammo_saved)return;
 float alpha[2];
 uintptr_t bundle=ml_stock_ammo_bundle(api,root,alpha);
 if(!bundle)return;
 for(unsigned i=0;i<2;i++){
  unsigned bit=1u<<i;
  void *widget=(void*)(bundle+ml_stock_ammo_offsets[i]);
  if(hide && alpha[i]>0.f){
   ml_stock_ammo_previous[i]=alpha[i];
   ml_stock_ammo_saved|=bit;
   ml_stock_ammo_opacity(widget,0.f);
  }else if(!hide && (ml_stock_ammo_saved&bit) && alpha[i]==0.f){
   ml_stock_ammo_opacity(widget,ml_stock_ammo_previous[i]);
  }
 }
 if(!hide)ml_stock_ammo_saved=0;
}

static void ml_game_hud_tick(HfMod *mod,uint32_t state,float dt){

 (void)dt;
 ml_map_input(state,dt);
 const HfApi *api=HF_API(mod);
 uint32_t hidden=0;
 uintptr_t root=state==HF_STATE_MISSION?ml_game_hud_root(api):0,parent=0;
 uint8_t initialized=0;
 uint32_t flags=0;
 if(root &&
    !api->read(root+0x24e334u,&initialized,1) && initialized==1 &&
    !api->read(root+0x910u,&parent,sizeof parent) && parent==root+0x258u &&
    !api->read(root+0x820u,&flags,sizeof flags))
  hidden=(flags&0x10u)==0;
 __atomic_store_n(&g_game_hud_hidden,hidden,__ATOMIC_RELEASE);
}

int exolab_game_hud_hidden(void){
 return __atomic_load_n(&g_game_hud_hidden,__ATOMIC_ACQUIRE)!=0;
}
#endif

