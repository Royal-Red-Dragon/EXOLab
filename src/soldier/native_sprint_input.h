#ifndef EXOLAB_NATIVE_SPRINT_INPUT_H
#define EXOLAB_NATIVE_SPRINT_INPUT_H
#include "../core/ml_bindings_api.h"

__declspec(dllimport) void* __stdcall LoadLibraryA(const char*);
typedef short (__stdcall *NativeSprintKey)(int);
static NativeSprintKey native_sprint_key;

static void native_sprint_keys_tick(HfMod *mod,float dt,void *user){
 (void)mod;(void)dt;(void)user;
 if(!native_sprint_key){
  void *library=LoadLibraryA("user32.dll");
  if(library)native_sprint_key=(NativeSprintKey)GetProcAddress(library,"GetAsyncKeyState");
 }
 if(!native_sprint_key)return;
 uint32_t keys=4u;
 if(!__atomic_load_n(&nm_menu_visible,__ATOMIC_ACQUIRE) && ss_unit){
  if(exolab_binding_down(ML_BIND_SPRINT))keys|=1u;
  if(native_sprint_key('W')&0x8000)keys|=32u;
  if(native_sprint_key('S')&0x8000)keys|=64u;
  if(native_sprint_key('A')&0x8000)keys|=128u;
  if(native_sprint_key('D')&0x8000)keys|=256u;
  if((keys&32u)&&!(keys&(64u|128u|256u)))keys|=2u;
 }
 scout_native_input(keys);
}
#endif
