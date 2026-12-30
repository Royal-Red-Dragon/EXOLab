#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#define ML_CALL
typedef struct HfMod {int unused;} HfMod;
static void log_message(HfMod *mod,const char *message,...){(void)mod;(void)message;}
static const struct {void (*log)(HfMod *,const char *,...);} api={log_message};
#define HF_API(mod) (&api)
enum {HF_STATE_NONE,HF_STATE_SHIP,HF_STATE_PREPARE_MISSION,HF_STATE_MISSION};
static uint32_t g_menu_input_handoff,g_menu_open;
static int window_handle,foreground=1,click_held;
static unsigned messages;
static void *mouse_window(void){return foreground?&window_handle:NULL;}
static unsigned long window_thread(void *window,unsigned long *pid){
    assert(window==&window_handle);
    if(pid)*pid=42;
    return 23;
}
static void *(*ml_horn_foreground)(void)=mouse_window;
static unsigned long (*ml_horn_window_process)(void*,unsigned long*)=window_thread;
static unsigned long GetCurrentProcessId(void){return 42;}
static void *GetProcAddress(void *dll,const char *name){(void)dll;(void)name;return NULL;}
static int ml_health_map_open(void){return 0;}
#include "../ml_mouse_handoff.h"

static short button(int id){return id==1 && click_held?(short)0x8000:0;}
static int post(void *window,uint32_t kind,uintptr_t active,intptr_t thread){
    assert(window==&window_handle && kind==0x001c && thread==23);
    assert(active==(messages&1u));
    messages++;
    return 1;
}

int main(void){
    ml_mouse_post=post;
    ml_mouse_button=button;
    assert(!messages);
    ml_native_input_handoff(NULL,HF_STATE_SHIP,14,0,.2f);
    assert(!messages);
    g_menu_input_handoff=1;
    ml_native_input_handoff(NULL,HF_STATE_SHIP,0,0,.05f);
    assert(messages==2);
    for(unsigned i=0;i<35;i++)ml_native_input_handoff(NULL,HF_STATE_SHIP,0,0,.25f);
    ml_native_input_handoff(NULL,HF_STATE_SHIP,14,0,.02f);
    assert(messages==2);
    click_held=1;
    ml_native_input_handoff(NULL,HF_STATE_SHIP,14,0,.15f);
    assert(messages==2);
    click_held=0;
    ml_native_input_handoff(NULL,HF_STATE_SHIP,14,0,.02f);
    ml_native_input_handoff(NULL,HF_STATE_SHIP,14,0,.2f);
    assert(messages==4);
    ml_native_input_handoff(NULL,HF_STATE_MISSION,1,0,.2f);
    assert(messages==6);
    click_held=1;
    ml_native_input_handoff(NULL,HF_STATE_MISSION,1,1,.02f);
    assert(messages==6);
    click_held=0;
    ml_native_input_handoff(NULL,HF_STATE_MISSION,1,0,.02f);
    assert(messages==8);
    foreground=0;
    ml_native_input_handoff(NULL,HF_STATE_MISSION,1,1,.2f);
    foreground=1;
    ml_native_input_handoff(NULL,HF_STATE_MISSION,2,0,.2f);
    assert(messages==8);
    click_held=1;
    ml_native_input_handoff(NULL,HF_STATE_MISSION,2,0,.02f);
    ml_native_input_handoff(NULL,HF_STATE_MISSION,2,0,.2f);
    assert(messages==8);
    click_held=0;
    ml_native_input_handoff(NULL,HF_STATE_MISSION,2,0,.02f);
    ml_native_input_handoff(NULL,HF_STATE_MISSION,2,0,.2f);
    assert(messages==10);
    g_menu_open=1;
    click_held=1;
    ml_native_input_handoff(NULL,HF_STATE_MISSION,2,0,.02f);
    g_menu_open=0;
    click_held=0;
    ml_native_input_handoff(NULL,HF_STATE_MISSION,2,0,.02f);
    assert(messages==10);
    click_held=1;
    ml_native_input_handoff(NULL,HF_STATE_MISSION,2,0,.02f);
    ml_native_input_handoff(NULL,HF_STATE_MISSION,0,0,.02f);
    ml_native_input_handoff(NULL,HF_STATE_MISSION,14,0,.02f);
    click_held=0;
    ml_native_input_handoff(NULL,HF_STATE_MISSION,14,0,.02f);
    assert(messages==10);
    puts("Menu input: native-menu clicks recover once on release; modal, focus, transition, and key recovery checks passed.");
    return 0;
}
