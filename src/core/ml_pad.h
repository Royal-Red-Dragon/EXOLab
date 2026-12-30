#pragma once
#include "ml_pad_rules.h"
typedef unsigned long (__stdcall *MlPadRead)(unsigned long,MlPad*);
static MlPadRead pad_read;
static unsigned pad_state,pad_movement;
static int pad_zoom;
static void pad_init(void){
 typedef void *(__stdcall *Loader)(const char*,void*,unsigned long);
 Loader load=(Loader)GetProcAddress(GetModuleHandleA("kernel32.dll"),"LoadLibraryExA");
 if(!load)return;
 const char *names[]={"xinput1_4.dll","xinput9_1_0.dll"};
 for(int i=0;i<2 && !pad_read;i++){
  void *dll=load(names[i],0,0x800);
  if(dll)pad_read=(MlPadRead)GetProcAddress(dll,"XInputGetState");
 }
}
static MlPad pad_poll(void){
 MlPad p={0};
 if(pad_read)for(unsigned i=0;i<4;i++)if(!pad_read(i,&p))return p;
 return (MlPad){0};
}
int exolab_pad_key(unsigned vk){
 unsigned s=__atomic_load_n(&pad_state,__ATOMIC_ACQUIRE);
 return vk==1?(s>>16&1):vk==2?(s>>17&1):vk=='R'?!!(s&PAD_X):vk=='E'?!!(s&PAD_A):0;
}
unsigned exolab_pad_move(void){return __atomic_load_n(&pad_movement,__ATOMIC_ACQUIRE);}
static unsigned pad_tick(int active){
 MlPad p=active?pad_poll():(MlPad){0};
 unsigned s=p.buttons|(p.lt>35?65536u:0)|(p.rt>35?131072u:0);
 unsigned prev=__atomic_exchange_n(&pad_state,s,__ATOMIC_ACQ_REL);
 unsigned edges=s&~prev;
 pad_zoom=!!(edges&PAD_UP)-!!(edges&PAD_DOWN);
 __atomic_store_n(&pad_movement,pad_move(p),__ATOMIC_RELEASE);
 return pad_actions(p.buttons);
}
/* Render thread owns the virtual cursor. Do not synthesize system mouse events. */
static int pad_cursor,pad_latch;
static float pad_x,pad_y,pad_mx,pad_my;
static unsigned pad_last,pad_letter;
static const char pad_letters[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -";
static void pad_menu_begin(void){
 pad_cursor=0;pad_latch=1;pad_last=pad_letter=0;
}
static int pad_menu_input(const HfDraw *d,HfInput *in,float dt){

 if(!ml_horn_foreground || !ml_horn_window_process)return 0;
 unsigned long pid=0;void *w=ml_horn_foreground();
 if(!w || !ml_horn_window_process(w,&pid) || pid!=GetCurrentProcessId()){
  pad_menu_begin();return 0;
 }
 MlPad p=pad_poll();
 unsigned b=p.buttons;
 if(pad_latch){
  pad_last=b;pad_latch=0;pad_mx=in->x;pad_my=in->y;
  pad_x=d->width*.5f;pad_y=d->height*.5f;
 }
 unsigned edge=b&~pad_last,up=pad_last&~b;pad_last=b;
 if(in->pressed || in->wheel || in->x!=pad_mx || in->y!=pad_my)pad_cursor=0;
 pad_mx=in->x;pad_my=in->y;
 float x=pad_axis(p.lx),y=pad_axis(p.ly),scroll=pad_axis(p.ry);
 if(x || y || scroll || edge)pad_cursor=1;
 if(!pad_cursor)return 0;

 if(g_edit_name){
  unsigned n=sizeof(pad_letters)-1;
  if(edge&(PAD_UP|PAD_RIGHT))pad_letter=(pad_letter+1)%n;
  if(edge&(PAD_DOWN|PAD_LEFT))pad_letter=(pad_letter+n-1)%n;
  if(in->key_count<16 && (edge&(PAD_A|PAD_X|PAD_Y))){
   unsigned key=pad_letters[pad_letter];
   in->keys[in->key_count++]=edge&PAD_X?8:edge&PAD_Y?13:key=='-'?0xbd:key;
  }
  edge&=~(PAD_A|PAD_UP|PAD_DOWN);
 }
 if(!(dt>0 && dt<.1f))dt=.016f;
 pad_x+=x*dt*1200;pad_y-=y*dt*1200;
 if(pad_x<1)pad_x=1;if(pad_x>d->width-2)pad_x=d->width-2;
 if(pad_y<1)pad_y=1;if(pad_y>d->height-2)pad_y=d->height-2;
 in->x=pad_x;in->y=pad_y;
 static float remainder;
 remainder+=scroll*dt*12;
 int ticks=(int)remainder;remainder-=ticks;
 in->wheel+=ticks+!!(edge&PAD_UP)-!!(edge&PAD_DOWN);
 if(edge&PAD_A)in->pressed|=HF_MOUSE_LEFT;
 if(up&PAD_A)in->released|=HF_MOUSE_LEFT;
 if(b&PAD_A)in->down|=HF_MOUSE_LEFT;
 return (edge&PAD_B)!=0;
}
