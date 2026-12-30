#pragma once
#include "ml_reticle_rules.h"
/* Tile order matches build-reticles.ps1. Share one render-thread texture with guidance. */
enum {RT_AMC,RT_SCOPE,RT_EMPTY,RT_CAN,RT_CANNON,RT_CENTER,RT_DEAD,RT_GENERIC,
 RT_GRAPE,RT_HOW,RT_LASER,RT_LOCK,RT_LOCK_SMALL,RT_SEEK,RT_SEEK_SMALL,RT_MG,
 RT_PLASMA,RT_RAIL,RT_HEAVY,RT_LIGHT,RT_CHIN=20,RT_SPIN=21,RT_BARS=44,RT_PULSE=54};
static uint8_t rt_pixels[512*512*4];
static unsigned rt_ready,rt_scope_side,rt_state[2];
static HfImage *rt_image;
static void rt_load(HfMod *mod){
 char path[ML_PATH];ml_copy(path,sizeof path,g_outline_path);
 int n=ml_str_len(path);
 while(n && path[n-1]!='/' && path[n-1]!='\\')--n;
 if(!n)return;
 path[n]=0;ml_cat(path,sizeof path,"exolab_reticles.rgba");
 void *f=CreateFileA(path,ML_FILE_READ,ML_FILE_SHARE_READ,0,ML_OPEN_EXISTING,ML_FILE_NORMAL,0);
 unsigned long bytes=0;
 if(f!=ML_INVALID_HANDLE){
  if(ReadFile(f,rt_pixels,sizeof rt_pixels,&bytes,0) && bytes==sizeof rt_pixels)
   __atomic_store_n(&rt_ready,1,__ATOMIC_RELEASE);
  CloseHandle(f);
 }
 HF_API(mod)->log(mod,"EXOLAB HUD: reticle atlas bytes=%lu",bytes);
}
int exolab_reticle_tile(const HfDraw*d,unsigned id,float x,float y,float diameter,HfColour color){
 if(!d->image || !d->image_create || id>=64 || !__atomic_load_n(&rt_ready,__ATOMIC_ACQUIRE))return 0;
 if(!rt_image)rt_image=d->image_create(512,512,rt_pixels);
 if(!rt_image)return 0;
 static const unsigned span[]={132,124,108,124,124,132,116,116,124,84,124,100,84,132,100,68,120,132,108,76};
 MlSettings prefs=ml_prefs();
 color=ml_pref_alpha(color,prefs.opacity);
 float half=diameter*72.f/(id<20?span[id]:id==RT_CHIN?100:id<44?124:id<54?132:120);
 float u=(id%8)*.125f,v=(id/8)*.125f;
 HfRect src={u,v,u+.125f,v+.125f},dst={x-half,y-half,x+half,y+half};
 d->image(rt_image,&dst,&src,color);
 return 1;
}
static int rt_has(const char*s,const char*key){
 if(s)for(;*s;s++){
  unsigned i=0;while(key[i] && s[i]==key[i])i++;
  if(!key[i])return 1;
 }
 return 0;
}
static unsigned rt_kind(uint64_t resource,unsigned side){
 int feed=ml_expansion_feed(resource);
 if(feed==MLA_AMC_FEED)return RT_AMC;
 if(feed==MLA_HSG_FEED)return RT_CAN;
 if(feed==MLA_RAIL_FEED)return RT_RAIL;
 if(feed==MLA_HOWITZER_FEED)return RT_HOW;
 const char*id=ml_combat_weapon_id(resource,side);
 if(rt_has(id,"plasma"))return RT_PLASMA;
 if(rt_has(id,"guillotine")||rt_has(id,"gladius")||rt_has(id,"laser"))return RT_LASER;
 if(rt_has(id,"gatling")||rt_has(id,"drumbeat")||rt_has(id,"eagle-roar")||rt_has(id,"machine-gun"))return RT_MG;
 if(rt_has(id,"cannon")||rt_has(id,"suffrage")||rt_has(id,"flak"))return RT_CANNON;
 return RT_GENERIC;
}
static unsigned rt_motion(HfMod*,const MlCombatOwner*,unsigned,unsigned);

static void rt_publish(HfMod*mod,const MlCombatOwner *arm,unsigned side,int valid){
 unsigned kind=rt_kind(arm->resource,side);
 const MlHudArm *a=&rt_ammo[side];
 unsigned flags=0;
 if(valid && a->present && !a->lost){
  flags=rt_availability(a->ammo.current,a->ammo.maximum,a->spare,a->reserve_only,
   a->reload_seconds,a->reserve_unknown,kind==RT_PLASMA || (a->frame_heat && a->frame_heat!=3));
  if(a->energy_state==ML_ENERGY_FIRING)flags|=RT_FIRE;
 }
 unsigned motion=rt_motion(mod,arm,side,kind);
 __atomic_store_n(&rt_state[side],kind|flags|(motion<<16),__ATOMIC_RELEASE);
}
static HfColour rt_precision(HfColour c){
 uint64_t f=__atomic_load_n(&precision_flash,__ATOMIC_ACQUIRE);
 if((f&7)>=2 && f>>32==__atomic_load_n(&g_hud_unit,__ATOMIC_ACQUIRE) &&
    ((GetTickCount64()-(f>>3))&0x1fffffff)<280)return HF_RGBA(255,210,85,255);
 return c;
}
static int rt_weapon(const HfDraw*d,unsigned side,float x,float y,float radius,HfColour color,int scope,float dt,float *edge){
 unsigned state=__atomic_load_n(&rt_state[side],__ATOMIC_ACQUIRE);
 unsigned kind=scope?RT_SCOPE:state&255,tile=kind,motion=state>>16;
 float scale=d->height/1080.f,diam=radius*2;
 if(scale<.8f)scale=.8f;
 float min=kind==RT_MG?14:kind==RT_AMC?18:16;
 if(diam<min*scale)diam=min*scale;
 if(kind==RT_MG && diam>30*scale)diam=30*scale;
 if(scope)diam=34*scale;
 MlSettings prefs=ml_prefs();
 if((kind==RT_AMC || scope) && prefs.precision && prefs.animate)color=rt_precision(color);
 if(kind==RT_CAN){
  float wide=(diam+22*scale),tight=diam<24*scale?24*scale:diam;
  diam=wide+(tight-wide)*(motion/1000.f);
  if(motion>=500)tile=RT_GRAPE;
 }
 if(kind==RT_LASER && prefs.animate){
  static float phase[2];
  if((state&RT_FIRE) && dt>0 && dt<1){
   phase[side]+=dt*(16.f+.032f*__atomic_load_n(&g_hud_heat,__ATOMIC_ACQUIRE));
   phase[side]-=24*(int)(phase[side]/24);
  }
  unsigned frame=(unsigned)phase[side]%24;
  tile=frame?RT_SPIN+frame-1:RT_LASER;
 }
 if(kind==RT_RAIL && prefs.animate)tile=RT_BARS+motion%10;
 if(kind==RT_PLASMA && prefs.animate && motion)tile=RT_PULSE+((GetTickCount64()/85)%10);
 diam*=prefs.dynamic*.01f;
 HfColour ink=state&RT_DIM?(color&0xffffffu)|(105u<<24):color;
 if(!exolab_reticle_tile(d,tile,x,y,diam,ink))return 0;
 if(state&RT_OUT)exolab_reticle_tile(d,RT_EMPTY,x,y,diam,HF_RGBA(255,65,55,255));
 float sign=side?1.f:-1.f;
 float offset=diam*.5f+5*scale;
 if(!scope && offset<18*scale)offset=18*scale;
 *edge=x+sign*(offset+13*scale);
 if(d->text && prefs.labels){
  color=ml_pref_alpha(color,prefs.opacity);
  float tx=x+sign*offset;
  d->text(tx+1,y+1,side?"R":"L",12*scale,HF_FACE_TITLE,side?HF_ALIGN_LEFT:HF_ALIGN_RIGHT,ml_pref_alpha(HF_RGBA(0,0,0,230),prefs.opacity));
  d->text(tx,y,side?"R":"L",12*scale,HF_FACE_TITLE,side?HF_ALIGN_LEFT:HF_ALIGN_RIGHT,color);
 }
 return 1;
}
