#ifndef EXOLAB_ML_MOUSE_HANDOFF_H
#define EXOLAB_ML_MOUSE_HANDOFF_H

typedef struct MlCursorInfo {
 uint32_t size,flags;
 void *cursor;
 long x,y;
} MlCursorInfo;
static int (ML_CALL *ml_cursor_info)(MlCursorInfo*);
static void *(ML_CALL *ml_set_cursor)(void*);
static short (ML_CALL *ml_mouse_button)(int);
static int (ML_CALL *ml_mouse_post)(void*,uint32_t,uintptr_t,intptr_t);
static float ml_mouse_mission_age;
static int ml_mouse_cleared;
static uint32_t ml_mouse_previous_state;

static void ml_mouse_init(void *user32){
 if(!user32)return;
 ml_cursor_info=(void*)GetProcAddress(user32,"GetCursorInfo");
 ml_set_cursor=(void*)GetProcAddress(user32,"SetCursor");
 ml_mouse_button=(void*)GetProcAddress(user32,"GetAsyncKeyState");
 ml_mouse_post=(void*)GetProcAddress(user32,"PostMessageW");

}

static void *ml_mouse_game_window(void){
 if(!ml_horn_foreground || !ml_horn_window_process)return NULL;
 unsigned long pid=0;
 void *window=ml_horn_foreground();
 return window && ml_horn_window_process(window,&pid) && pid==GetCurrentProcessId()?window:NULL;
}

/* Native menus may acquire input seconds after HellForge closes the modal.
 * A fresh native-menu click or the EXOLab key can request the same recovery.
 * Queue it after the physical click ends so the game can finish that click. */
static void ml_native_input_handoff(HfMod *mod,uint32_t state,uint32_t presenter,int recover_key,float dt){
 enum { ML_RECOVER_NONE,ML_RECOVER_KEY,ML_RECOVER_CLICK };
 static int after_modal,manual,native_done,left_was_down;
 static uint32_t last_presenter;
 static float close_window,settle;
 const int closed=__atomic_exchange_n(&g_menu_input_handoff,0u,__ATOMIC_ACQ_REL)!=0;
 if(state!=HF_STATE_SHIP && state!=HF_STATE_PREPARE_MISSION && state!=HF_STATE_MISSION){
  after_modal=manual=native_done=left_was_down=0;
  last_presenter=0;
  close_window=settle=0.f;
  return;
 }
 if(closed){
  after_modal=1;
  native_done=0;
  close_window=2.f;
  settle=.12f;
 }
 if(last_presenter!=presenter){
  last_presenter=presenter;
  native_done=0;
  manual=ML_RECOVER_NONE;
  left_was_down=1;
  settle=.12f;
 }
 if(presenter && recover_key)manual=ML_RECOVER_KEY;
 if(dt>0.f && dt<=.3f){
  if(close_window>0.f)close_window-=dt;
  if(settle>0.f)settle-=dt;
 }
 const int closing=!presenter && close_window>0.f;
 if((!presenter && !after_modal && !closing) || !ml_mouse_post || !ml_mouse_button)return;
 void *window=ml_mouse_game_window();
 if(!window){
  after_modal=manual=0;
  left_was_down=1;
  close_window=0.f;
  return;
 }
 const int modal=__atomic_load_n(&g_menu_open,__ATOMIC_ACQUIRE)!=0;
 const int left_down=(ml_mouse_button(1)&0x8000)!=0;
 if(presenter && !modal && left_down && !left_was_down && !manual)manual=ML_RECOVER_CLICK;
 left_was_down=left_down;
 if(modal && manual==ML_RECOVER_CLICK)manual=ML_RECOVER_NONE;
 const int native=presenter && (manual || (after_modal && !native_done && settle<=0.f));
 if((!native && !closing) || modal || left_down ||
    ((ml_mouse_button(2)|ml_mouse_button(4))&0x8000))return;
 const unsigned long thread=ml_horn_window_process(window,NULL);
 if(!thread)return;
 const int inactive=ml_mouse_post(window,0x001cu,0,(intptr_t)thread);
 const int active=ml_mouse_post(window,0x001cu,1,(intptr_t)thread);
 if(!inactive || !active)HF_API(mod)->log(mod,"EXOLAB MENU INPUT: %s activation queued=%d/%d presenter=%u",
                 manual==ML_RECOVER_KEY?"recovery key":manual==ML_RECOVER_CLICK?"native left click":
                 native?"native menu acquired input":"EXOLab closed",
                 inactive,active,presenter);
 if(native)native_done=1;
 manual=0;
 close_window=0.f;
}

static void ml_mouse_tick(HfMod *mod,uint32_t state,int menu_open,float dt){
 if(state!=ml_mouse_previous_state){
  ml_mouse_previous_state=state;
  ml_mouse_mission_age=0.f;
  ml_mouse_cleared=0;
 }
 if(state!=HF_STATE_MISSION || menu_open || ml_health_map_open() ||
    ml_mouse_mission_age>=5.f || !ml_mouse_game_window())return;
 if(dt>0.f && dt<=.5f)ml_mouse_mission_age+=dt;
 if(ml_mouse_mission_age<.2f || !ml_cursor_info || !ml_set_cursor)return;
 MlCursorInfo cursor={.size=sizeof cursor};
 if(ml_cursor_info(&cursor) && (cursor.flags&1u) && cursor.cursor){
  ml_set_cursor(NULL);
  if(!ml_mouse_cleared)HF_API(mod)->log(mod,"EXOLAB MOUSE: cleared visible cursor at gameplay handoff");
  ml_mouse_cleared=1;
 }
}
#endif
