#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#define ML_CALL
#define ML_WIN
#define HF_PACKAGE_RESIDENT 2
typedef struct {} HfMod;
typedef struct {uint32_t local,entity;} HfPlayerEvent;
static int exolab_mock_allow;
typedef struct { void *wwise_world; } HfGame;
typedef struct { void *unit_source,*source_object,*post; } HfWwiseApi;
static HfGame game;
static HfWwiseApi wwise;
static HfGame *hf_global_Game(HfMod *mod){return &game;}
static HfWwiseApi *hf_global_WwiseApi(HfMod *mod){return &wwise;}
static int read_memory(uintptr_t addr,void *out,size_t n){memcpy(out,(const void*)addr,n);return 0;}
static void log_fn(HfMod *m,const char *s,...){}
typedef struct {
 int (*read)(uintptr_t,void *,size_t);
 uintptr_t (*module_base)(const char *,size_t *);
 void (*log)(HfMod *,const char *,...);
 uint64_t (*resource_hash)(const char *);
 int (*load_package)(HfMod *,uint64_t);
} HfApi;
static uintptr_t mock_module_base(const char *n,size_t *s){return 0;}
static HfApi mock_api={.read=read_memory,.log=log_fn,.module_base=mock_module_base};
#define HF_API(mod) (&mock_api)
static uint32_t hf_wwise_id(const char *s){return 0;}
static void *GetProcAddress(void *module,const char *name){return NULL;}
static void *GetModuleHandleA(const char *name){return NULL;}
static void *(*g_smoke_unit_lookup)(uint32_t);
static int (*g_smoke_key_query)(int);
typedef uint8_t (*HfFn_UnitHasNode)(uint32_t,uint32_t);
typedef uint32_t (*HfFn_UnitNode)(uint32_t,uint32_t);
static uint8_t has_node(uint32_t unit,uint32_t name){assert(unit==70&&name==0x51c902bf);return 1;}
static uint32_t find_node(uint32_t unit,uint32_t name){assert(unit==70&&name==0x51c902bf);return 9;}
static HfFn_UnitHasNode hf_fn_UnitHasNode(HfMod *m){return has_node;}
static HfFn_UnitNode hf_fn_UnitNode(HfMod *m){return find_node;}
uintptr_t exolab_unit_entry(const HfApi *a,uintptr_t b,size_t c,uintptr_t d,unsigned e,unsigned f){return 0;}
#define ML_PATH 512
static char g_sfx_root[ML_PATH];
static void ml_copy(char *a,size_t b,const char *c){snprintf(a,b,"%s",c);}
static void ml_cat(char *a,size_t b,const char *c){strncat(a,c,b-strlen(a)-1);}
static int ml_read_file(const char *a,char *b,size_t c){
 assert(!strcmp(a,"sfx/exolab_warhorn_gain.bnk") || !strcmp(a,"sfx/exolab_warhorn.bnk"));
 memcpy(b,"BKHD",4);b[4]=strstr(a,"_gain")!=NULL;
 return 8;
}
static unsigned long GetCurrentProcessId(void){return 1;}
enum { EXOLAB_SQUAD_SIZE=4 };
#include "ml_coop_crew.h"
static int remote_horn;
int exolab_coop_crew_remote(HfMod *mod,unsigned index,uint32_t *unit,MlCrewPose *pose){
 (void)mod;
 if(index || !remote_horn)return 0;
 *unit=70;
 *pose=(MlCrewPose){.flags=ML_CREW_HORN};
 return 1;
}
#include "ml_warhorn.h"
static int query_count,load_count,events_registered;
static _Bool engine_ready(void){return 1;}
static int query_event(uint32_t event,uint32_t *count,void *objects){
 assert(event>=1&&event<=3&&!objects&&!*count);
 query_count++;*count=events_registered?1:0;return events_registered?3:15;
}
static int load_bank(const void *b,uint32_t size,uint32_t *out){
 assert(!memcmp(b,"BKHD",4)&&size==8);*out=136;load_count++;
 if(((const char*)b)[4])return 15;
 events_registered=1;return 1;
}
int exolab_entity_unit(HfMod *m,uint32_t id,uint64_t resource,uint32_t *out){
 assert(id==50 && resource==UINT64_C(0x4D1C334D294DFA97));
 *out=71;return 1;
}
static uint32_t fake_world[0x4150/4];
static uint32_t posted[16],stopped[16],posted_count,stopped_count;
static void *lookup(uint32_t id){assert(id==70||id==71);return id==70?(void*)&game:(void*)&wwise;}
static uint32_t source(void *world,void *unit,uint32_t node){
 assert(world==fake_world&&(unit==&game?(node==9||node==0):node==0));return unit==&game?(exolab_mock_allow?UINT32_MAX:19):20;
}
static uint32_t object(void *world,uint32_t source_id){assert(world==fake_world&&(source_id==19||source_id==20||source_id==21));return source_id+10;}
static uint32_t post(void *world,uint32_t event,uint32_t game_object,uint32_t flags){
 assert(world==fake_world&&!flags);assert(game_object==(exolab_mock_allow==1?30:29));
 posted[posted_count++]=event;return 500+posted_count;
}
static void stop(uint32_t id,int32_t ms,int curve){
 assert(!ms&&curve==4);stopped[stopped_count++]=id;
}
static uint32_t cuts[32],cut_count;
static int cut(uint32_t event,int action,uint64_t object,int32_t fade,int curve,uint32_t playing){
 assert((event==1||event==2)&&action==0&&object==(exolab_mock_allow==1?30u:29u)&&!fade&&curve==4&&!playing);
 cuts[cut_count++]=event;
 return 1;
}
int main(void){
 HfMod *mod=NULL;
 game.wwise_world=fake_world;fake_world[0x4148/4]=21;
 wwise.unit_source=(void*)source;wwise.source_object=(void*)object;wwise.post=(void*)post;
 g_smoke_unit_lookup=lookup;ml_horn_stop_playing=stop;ml_horn_event_action=cut;
 ml_horn_start_event=1;ml_horn_loop_event=2;ml_horn_stop_event=3;
 ml_warhorn_step(mod,70,1,.01f,0);assert(posted_count==0);
 ml_warhorn_step(mod,70,1,.01f,1);assert(posted_count==1&&posted[0]==1);
 ml_warhorn_step(mod,70,1,.30f,1);assert(posted_count==1);
 ml_warhorn_step(mod,70,1,.01f,1);assert(posted_count==2&&posted[1]==2&&cut_count==0);
 ml_warhorn_step(mod,70,1,4.40f,1);assert(posted_count==3&&posted[2]==2&&cut_count==0);
 ml_warhorn_step(mod,70,0,.01f,1);assert(posted_count==4&&posted[3]==3&&cut_count==2&&cuts[0]==1&&cuts[1]==2&&stopped_count==0);
 ml_warhorn_step(mod,70,0,.01f,1);assert(posted_count==4&&cut_count==2);
 ml_warhorn_step(mod,70,1,.01f,1);ml_warhorn_step(mod,0,1,.01f,1);
 assert(posted_count==5&&cut_count==4);
 ml_warhorn_step(mod,70,1,.01f,1);assert(posted_count==5);
 ml_warhorn_step(mod,70,0,.01f,1);ml_warhorn_step(mod,70,1,.01f,1);
 ml_warhorn_step(mod,70,0,.01f,1);
 assert(posted_count==7&&posted[6]==3&&cut_count==6);
 exolab_mock_allow=1;ml_horn_avatar=50;
 ml_warhorn_step(mod,70,1,.01f,1);assert(posted_count==8&&ml_horn_route==ML_HORN_PILOT);
 ml_warhorn_step(mod,70,0,.01f,1);assert(posted_count==9);
 ml_horn_engine_ready=engine_ready;ml_horn_query_event=query_event;ml_horn_load_bank=load_bank;
 strcpy(g_sfx_root,"sfx/");
 events_registered=0;
 assert(ml_warhorn_check_bank(mod));
 assert(query_count==6&&load_count==2&&events_registered);
 assert(ml_warhorn_check_bank(mod));
 assert(query_count==6&&load_count==2);
 exolab_mock_allow=0;
 remote_horn=1;
 ml_warhorn_remote_tick(mod,0,.01f);
 assert(posted_count==10 && posted[9]==1);
 ml_warhorn_remote_tick(mod,0,.35f);
 assert(posted_count==11 && posted[10]==2);
 remote_horn=0;
 ml_warhorn_remote_tick(mod,0,.01f);
 assert(posted_count==12 && posted[11]==3 && cut_count==10);
 return 0;
}





