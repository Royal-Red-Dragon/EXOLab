#pragma once
#include <stddef.h>
#include <stdint.h>
static uint32_t g_health_map_open;
static int ml_map_tab_held,ml_map_tab_armed,ml_editor_key_held,ml_editor_active,ml_map_toggled;

static float ml_tab_age;
static void ml_map_reset(void){
 ml_map_tab_armed=ml_map_toggled=0;
 ml_tab_age=0.f;
 __atomic_store_n(&g_health_map_open,0,__ATOMIC_RELEASE);
}
static void ml_map_input(uint32_t state,float dt){
 unsigned long pid=0;
 void *window=ml_horn_foreground?ml_horn_foreground():NULL;
 int focused=window && ml_horn_window_process &&
             ml_horn_window_process(window,&pid) && pid==GetCurrentProcessId();
 if(!g_smoke_key_query)return;
 int tab=(g_smoke_key_query(0x09)&0x8000)!=0;
 int editor=(g_smoke_key_query(0x77)&0x8000)!=0;
 int escape=(g_smoke_key_query(0x1b)&0x8000)!=0;
 if(focused && editor && !ml_editor_key_held)ml_editor_active=!ml_editor_active;
 if(focused && escape)ml_editor_active=0;
 int gameplay=focused && state==HF_STATE_MISSION && !ml_editor_active &&
              !__atomic_load_n(&g_menu_open,__ATOMIC_ACQUIRE) &&
              !(g_smoke_key_query(0x12)&0x8000) && !(g_smoke_key_query(0x11)&0x8000);
 /* A tap toggles the map. A sustained press hides the schematic only
    while held. Never keep a stale estimate across focus or menu changes. */
 if(!gameplay || escape)ml_map_reset();
 else if(tab){
  if(!ml_map_tab_held){ml_map_tab_armed=1;ml_tab_age=0.f;}
  if(ml_map_tab_armed && dt>0.f)ml_tab_age+=dt;
 }else if(ml_map_tab_armed){
  ml_map_toggled=ml_tab_age<.35f && !ml_map_toggled;
  ml_map_tab_armed=0;
 }
 ml_map_tab_held=tab;
 ml_editor_key_held=editor;
 __atomic_store_n(&g_health_map_open,ml_map_toggled || ml_map_tab_armed,__ATOMIC_RELEASE);
}
static int ml_health_map_open(void){
 return __atomic_load_n(&g_health_map_open,__ATOMIC_ACQUIRE)!=0;
}


