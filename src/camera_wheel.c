#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static HHOOK wheel_hook;
static DWORD wheel_thread;
static HWND wheel_window;
static volatile LONG wheel_enabled, wheel_regular, wheel_raw;
static int wheel_remainder;
static volatile LONG arm_key_edges;
unsigned exolab_camera_arm_edges(void){return (unsigned)InterlockedExchange(&arm_key_edges,0);}

static LRESULT CALLBACK camera_message(int code, WPARAM removed, LPARAM data){
 if(code>=0 && removed==PM_REMOVE && InterlockedCompareExchange(&wheel_enabled,0,0)){
  const MSG *message=(const MSG*)data;
  HWND window=__atomic_load_n(&wheel_window,__ATOMIC_ACQUIRE);
  if(message->hwnd==window && message->message==WM_KEYDOWN &&
     !(message->lParam & (1L<<30)) && (message->wParam=='1' || message->wParam=='2'))
   InterlockedOr(&arm_key_edges,1L<<(message->wParam-'1'));
  if(message->hwnd==window && message->message==WM_MOUSEWHEEL)
   InterlockedExchangeAdd(&wheel_regular,GET_WHEEL_DELTA_WPARAM(message->wParam));
  else if(message->hwnd==window && message->message==WM_INPUT){
   RAWINPUT input;
   UINT bytes=sizeof input;
   if(GetRawInputData((HRAWINPUT)message->lParam,RID_INPUT,&input,&bytes,sizeof input.header)==bytes &&
      input.header.dwType==RIM_TYPEMOUSE && (input.data.mouse.usButtonFlags&RI_MOUSE_WHEEL))
    InterlockedExchangeAdd(&wheel_raw,(SHORT)input.data.mouse.usButtonData);
  }
 }
 return CallNextHookEx(NULL,code,removed,data);
}

int exolab_camera_wheel(void *window,int enabled){
 HWND foreground=(HWND)window;
 DWORD thread=foreground?GetWindowThreadProcessId(foreground,NULL):0;
 if(thread!=wheel_thread || foreground!=wheel_window){
  InterlockedExchange(&wheel_enabled,0);
  if(wheel_hook && !UnhookWindowsHookEx(wheel_hook))return 0;
  wheel_hook=NULL;
  wheel_thread=thread;
  __atomic_store_n(&wheel_window,foreground,__ATOMIC_RELEASE);
  wheel_remainder=0;
  InterlockedExchange(&arm_key_edges,0);
  InterlockedExchange(&wheel_regular,0);
  InterlockedExchange(&wheel_raw,0);
 }
 if(enabled && thread && !wheel_hook)
  wheel_hook=SetWindowsHookExW(WH_GETMESSAGE,camera_message,NULL,thread);
 InterlockedExchange(&wheel_enabled,enabled && wheel_hook!=NULL);
 int regular=InterlockedExchange(&wheel_regular,0);
 int raw=InterlockedExchange(&wheel_raw,0);
 if(!enabled){wheel_remainder=0;return 0;}
 /* A wheel message can also arrive as raw input in the same update. */
 int delta=regular?regular:raw;
 if(delta>8*WHEEL_DELTA)delta=8*WHEEL_DELTA;
 if(delta< -8*WHEEL_DELTA)delta= -8*WHEEL_DELTA;
 wheel_remainder+=delta;
 int notches=wheel_remainder/WHEEL_DELTA;
 wheel_remainder%=WHEEL_DELTA;
 return notches;
}
