#include <stdint.h>
#include <assert.h>
#include <math.h>
#include "../ml_fire_account.h"
static unsigned keys[256],g_menu_open;
static int focus=1;
#define HF_STATE_MISSION 1
static void *front(void){return focus?keys:0;}
static void *(*ml_horn_foreground)(void)=front;
static unsigned long proc(void *w,unsigned long *id){*id=1;return 1;}
static unsigned long (*ml_horn_window_process)(void*,unsigned long*)=proc;
static int GetCurrentProcessId(void){return 1;}
static int key(int k){return keys[k];}
static int (*g_smoke_key_query)(int)=key;
#include "../ml_map_input.h"
static void tab(int down,float dt){keys[9]=down?32768:0;ml_map_input(1,dt);}
int main(void){
 tab(1,.02f);tab(0,.02f);assert(ml_health_map_open());
 tab(1,.02f);tab(0,.02f);assert(!ml_health_map_open());
 tab(1,.5f);assert(ml_health_map_open());tab(0,.02f);assert(!ml_health_map_open());
 tab(1,.02f);focus=0;tab(0,.02f);assert(!ml_health_map_open());focus=1;
 tab(1,.02f);tab(0,.02f);assert(ml_health_map_open());
 for(int held=0;held<2;held++){
  MlFireMeter m={0};float total=0;
  for(int i=0;i<120;i++){
   int fire=i<60 || i>=90;
   total+=ml_fire_seconds(&m,fire,held && fire,1.f/60,.4f);
  }
  assert(fabsf(total-1.5f)<.001f);
 }
 MlFireMeter m={0};
 assert(!ml_fire_seconds(&m,0,1,.25f,.4f));
 assert(!ml_fire_seconds(&m,0,1,.25f,.4f));
 assert(ml_fire_seconds(&m,0,1,.25f,.4f)>.24f);
 assert(!ml_fire_seconds(&m,0,0,.1f,.4f));
 assert(ml_fire_elapsed(.8f)==.3f && !ml_fire_elapsed(-1));
 m=(MlFireMeter){0};
 assert(ml_fire_seconds(&m,1,0,.02f,.4f)>.0f);
 assert(!ml_fire_seconds(&m,0,0,.02f,.4f));
 assert(ml_fire_seconds(&m,1,0,.02f,.4f)==.04f);
 ml_map_reset();assert(!ml_health_map_open());
 return 0;
}
