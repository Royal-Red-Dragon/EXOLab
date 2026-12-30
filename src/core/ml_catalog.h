#ifndef MECHLAB_CATALOG_H
#define MECHLAB_CATALOG_H
#include "ml_json.h"
#include "ml_api.h"
#include "ml_win.h"
#define ML_FRAMES 24
#define ML_EQUIPMENT 160
#define ML_SLOTS 8
#define ML_PROFILES 24
#define ML_PATH 512
#define ML_DATA_BYTES 65536
#define ML_EQUIPMENT_DESCRIPTION_BYTES 320

typedef struct MlSlot {
 char id[64],kind[20],position[48];
} MlSlot;
typedef struct MlFrame {
 char id[96],name[64],designation[32],description[200];
 char armor[24],health[24],speed[24],innates[128];
 char source_mod[96];
 int slots;MlSlot slot[ML_SLOTS];
} MlFrame;
typedef struct MlEquipment {
 char id[96],name[72],kind[20],description[ML_EQUIPMENT_DESCRIPTION_BYTES];
 char designation[32],subcategory[40];
 char category[40]; /* passive picker grouping; no loadout ID changes */
 char preview_bmp[96], source_folder[ML_PATH];
 uint32_t mount_mask; /* left arm = 1, right arm = 2; 0 = catalog-only, not mount-restricted */
 MlReactorValues reactor; /* valid only for kind=reactor; additive equipment API */
} MlEquipment;
typedef struct MlProfile {
 char name[64],frame_id[96],item_ids[ML_SLOTS][96];
} MlProfile;
static MlFrame g_frames[ML_FRAMES];static int g_frame_count;
static MlEquipment g_equip[ML_EQUIPMENT];static int g_equip_count;
static MlProfile g_profiles[ML_PROFILES];static int g_profile_count;
static MlJDoc g_json;
static char g_catalog_source_folder[ML_PATH];
static char g_read_buffer[ML_DATA_BYTES+1];
static char g_path[ML_PATH],g_io[ML_DATA_BYTES+1];
static char g_profile_dir[ML_PATH];
static int ml_str_len(const char*s){int n=0;if(!s)return 0;while(s[n]&&n<100000)n++;return n;}
static void ml_copy(char*dest,int cap,const char*src){
 if(!dest||cap<=0)return;int n=0;
 if(src)while(src[n]&&n<cap-1){dest[n]=src[n];n++;}dest[n]=0;
}
static int ml_equal(const char*a,const char*b){
 if(!a||!b)return 0;int i=0;while(a[i]&&b[i]){if(a[i]!=b[i])return 0;i++;}return !a[i]&&!b[i];
}
static int ml_is_builtin_frame(const char *id){
 return ml_equal(id,"somethinglurks.frame.scout")||ml_equal(id,"somethinglurks.frame.soldier")||
        ml_equal(id,"somethinglurks.frame.assault");
}
static int ml_frame_paused(const char *id){
 return ml_equal(id,"somethinglurks.frame.soldier");
}
static void ml_cat(char*d,int cap,const char*s){int n=ml_str_len(d);if(n<cap)ml_copy(d+n,cap-n,s);}
static int ml_safe_id(const char*s){
 int n=ml_str_len(s);if(n<3||n>94)return 0;
 for(int i=0;i<n;i++){char c=s[i];
  if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='-'||c=='_'))return 0;
 }
 return 1;
}
static int ml_read_file(const char*path,char*dest,int capacity){
 void*f=CreateFileA(path,ML_FILE_READ,ML_FILE_SHARE_READ,0,ML_OPEN_EXISTING,ML_FILE_NORMAL,0);
 if(f==ML_INVALID_HANDLE)return -1;
 unsigned long got=0;int ok=ReadFile(f,dest,(unsigned long)(capacity-1),&got,0);
 CloseHandle(f);if(!ok||got>=(unsigned long)capacity-1)return -1;
 dest[got]=0;return (int)got;
}
static int ml_write_file(const char*path,const char*data,int length){
 void*f=CreateFileA(path,ML_FILE_WRITE,0,0,ML_CREATE_ALWAYS,ML_FILE_NORMAL,0);
 if(f==ML_INVALID_HANDLE)return 0;
 unsigned long wrote=0;int ok=WriteFile(f,data,(unsigned long)length,&wrote,0);CloseHandle(f);
 return ok&&wrote==(unsigned long)length;
}
static int ml_json_obj_string(int o,const char*key,char*out,int capacity){
 int k=mlj_get(&g_json,o,key);
 mlj_string(&g_json,k,out,capacity);return out[0]!=0;
}
static MlReactorValues ml_reactor_standard(void){
 MlReactorValues r={sizeof(MlReactorValues),100.f,12.5f,1.5f,100.f,12.5f,1.25f,.5f};
 return r;
}
static int ml_json_float(int obj,const char*key,float*out,float min,float max){
 int t=mlj_get(&g_json,obj,key);
 if(t<0||g_json.tok[t].type!=MLJ_PRIM||!out)return 0;
 const char*p=g_json.text+g_json.tok[t].start;int n=g_json.tok[t].len;
 int i=0,neg=0,digits=0;float val=0.f,frac=1.f;
 if(i<n && p[i]=='-'){neg=1;i++;}
 while(i<n && p[i]>='0'&&p[i]<='9'){val=val*10.f+(p[i++]-'0');digits++;}
 if(i<n&&p[i]=='.'){i++;while(i<n&&p[i]>='0'&&p[i]<='9'){frac*=.1f;val+=(p[i++]-'0')*frac;digits++;}}
 if(!digits||i!=n)return 0;
 if(neg)val=-val;
 if(!(val>=min && val<=max))return 0;
 *out=val;return 1;
}
static int ml_add_frame(MlFrame *frame){
 if(ml_frame_paused(frame->id))return 0;
 if(!ml_safe_id(frame->id)||!frame->name[0]||frame->slots<1||frame->slots>ML_SLOTS)return 0;
 for(int i=0;i<g_frame_count;i++)if(ml_equal(g_frames[i].id,frame->id))return 0;
 if(g_frame_count>=ML_FRAMES)return 0;
 g_frames[g_frame_count++]=*frame;return 1;
}
static void ml_add_equipment(MlEquipment*e){
 if(!ml_safe_id(e->id)||!e->name[0]||g_equip_count>=ML_EQUIPMENT)return;
 for(int i=0;i<g_equip_count;i++)if(ml_equal(g_equip[i].id,e->id))return;
 g_equip[g_equip_count++]=*e;
}
static int ml_catalog_read(const char*data,int len,const char*source_mod){
 if(!mlj_parse(&g_json,data,len))return 0;
 int root=0; if(g_json.tok[0].type!=MLJ_OBJ)return 0;
 int ver=mlj_get(&g_json,root,"schema_version");
 if(ver<0||g_json.tok[ver].type!=MLJ_PRIM||g_json.tok[ver].len!=1||data[g_json.tok[ver].start]!='1')return 0;
 int frames=mlj_get(&g_json,root,"frames");
 if(frames>=0&&g_json.tok[frames].type==MLJ_ARR){
  for(int i=frames+1;i<g_json.tok[frames].next;i=g_json.tok[i].next){
   if(g_json.tok[i].type!=MLJ_OBJ)continue;
   MlFrame f={0};
   ml_json_obj_string(i,"id",f.id,sizeof f.id);
   ml_json_obj_string(i,"name",f.name,sizeof f.name);
   ml_json_obj_string(i,"designation",f.designation,sizeof f.designation);
   ml_json_obj_string(i,"description",f.description,sizeof f.description);
   ml_json_obj_string(i,"armor_class",f.armor,sizeof f.armor);
   ml_json_obj_string(i,"health_class",f.health,sizeof f.health);
   ml_json_obj_string(i,"speed_class",f.speed,sizeof f.speed);
   ml_copy(f.source_mod,sizeof f.source_mod,source_mod);
   int innate=mlj_get(&g_json,i,"innate_abilities");
   if(innate>=0&&g_json.tok[innate].type==MLJ_ARR)
    for(int a=innate+1;a<g_json.tok[innate].next;a=g_json.tok[a].next){
      char tmp[64];mlj_string(&g_json,a,tmp,sizeof tmp);
      if(tmp[0]){if(f.innates[0])ml_cat(f.innates,sizeof f.innates,", ");ml_cat(f.innates,sizeof f.innates,tmp);}
    }
   int slots=mlj_get(&g_json,i,"slots");
   if(slots>=0&&g_json.tok[slots].type==MLJ_ARR)
    for(int s=slots+1;s<g_json.tok[slots].next&&f.slots<ML_SLOTS;s=g_json.tok[s].next){
       if(g_json.tok[s].type!=MLJ_OBJ)continue;
       MlSlot*dest=&f.slot[f.slots];
       ml_json_obj_string(s,"id",dest->id,sizeof dest->id);
       ml_json_obj_string(s,"kind",dest->kind,sizeof dest->kind);
       ml_json_obj_string(s,"position",dest->position,sizeof dest->position);
       if(dest->id[0]&&dest->kind[0])f.slots++;
    }
   ml_add_frame(&f);
  }
 }
 const char*kinds[4]={"weapons","passives","utilities","reactors"};
 const char*kindvals[4]={"weapon","passive","utility","reactor"};
 for(int type=0;type<4;type++){
  int arr=mlj_get(&g_json,root,kinds[type]);
  if(arr<0||g_json.tok[arr].type!=MLJ_ARR)continue;
  for(int j=arr+1;j<g_json.tok[arr].next;j=g_json.tok[j].next){
   if(g_json.tok[j].type!=MLJ_OBJ)continue;
   MlEquipment e={0};ml_json_obj_string(j,"id",e.id,sizeof e.id);
   ml_json_obj_string(j,"name",e.name,sizeof e.name);
   if(type==0)ml_json_obj_string(j,"designation",e.designation,sizeof e.designation);
   ml_json_obj_string(j,"description",e.description,sizeof e.description);
   ml_json_obj_string(j,"category",e.category,sizeof e.category);
   ml_json_obj_string(j,"subcategory",e.subcategory,sizeof e.subcategory);
   ml_json_obj_string(j,"preview_image",e.preview_bmp,sizeof e.preview_bmp);
   ml_copy(e.source_folder,sizeof e.source_folder,g_catalog_source_folder);
   ml_copy(e.kind,sizeof e.kind,kindvals[type]);
   if(type==3){
    e.reactor=ml_reactor_standard();
    int st=mlj_get(&g_json,j,"stats");
    if(st>=0 && g_json.tok[st].type==MLJ_OBJ){
     ml_json_float(st,"heat_capacity",&e.reactor.heat_capacity,1.f,100000.f);
     ml_json_float(st,"heat_dissipation",&e.reactor.heat_dissipation,0.f,100000.f);
     ml_json_float(st,"cooling_delay",&e.reactor.heat_cooling_delay,0.f,60.f);
     ml_json_float(st,"fuel_capacity",&e.reactor.fuel_capacity,0.f,100000.f);
     ml_json_float(st,"fuel_recharge",&e.reactor.fuel_recharge,0.f,100000.f);
     ml_json_float(st,"fuel_recharge_delay",&e.reactor.fuel_recharge_delay,0.f,60.f);
     ml_json_float(st,"overheat_recovery_fraction",&e.reactor.restart_fraction,.05f,.95f);
    }
   }
   int supported=mlj_get(&g_json,j,"supported_positions");
   if(supported>=0 && g_json.tok[supported].type==MLJ_ARR){
    for(int p=supported+1;p<g_json.tok[supported].next;p=g_json.tok[p].next){
     char v[32]={0};mlj_string(&g_json,p,v,sizeof v);
     if(ml_equal(v,"left_arm"))e.mount_mask|=1u;
     if(ml_equal(v,"right_arm"))e.mount_mask|=2u;
    }
   }
   ml_add_equipment(&e);
  }
 }
 return 1;
}
static void ml_catalog_scout_fallback(void){
 MlFrame f={0};
 ml_copy(f.id,sizeof f.id,"somethinglurks.frame.scout");
 ml_copy(f.name,sizeof f.name,"Scout Frame");ml_copy(f.designation,sizeof f.designation,"EXO-45S");
 ml_copy(f.description,sizeof f.description,"Patriot-based reconnaissance chassis. Built-in sprint, jump-jets and reactor systems.");
 ml_copy(f.armor,sizeof f.armor,"light");ml_copy(f.health,sizeof f.health,"light");ml_copy(f.speed,sizeof f.speed,"fast");
 ml_copy(f.innates,sizeof f.innates,"Sprint, Jump-Jets");
 ml_copy(f.source_mod,sizeof f.source_mod,"somethinglurks.scout-frame");
 const char *ids[]={"weapon.left_arm","weapon.right_arm","passive.1","passive.2","utility.1","utility.2","reactor.1"};
 const char *kinds[]={"weapon","weapon","passive","passive","utility","utility","reactor"};
 const char *pos[]={"Left Arm","Right Arm","Passive 1","Passive 2","Support Utility","Auxiliary Utility","Reactor"};
 f.slots=7;
 for(int i=0;i<7;i++){ml_copy(f.slot[i].id,sizeof f.slot[i].id,ids[i]);ml_copy(f.slot[i].kind,sizeof f.slot[i].kind,kinds[i]);ml_copy(f.slot[i].position,sizeof f.slot[i].position,pos[i]);}
 ml_add_frame(&f);
}
static int ml_scan_manifest(const char*folder,const char*id){
 if(!folder||!folder[0])return 0;
 ml_copy(g_path,sizeof g_path,folder);
 int n=ml_str_len(g_path);
 if(n>ML_PATH-32)return 0;
 if(g_path[n-1]!='\\'&&g_path[n-1]!='/')ml_cat(g_path,sizeof g_path,"\\");
 ml_cat(g_path,sizeof g_path,"mechlab-pack.json");
 int size=ml_read_file(g_path,g_read_buffer,sizeof g_read_buffer);
 ml_copy(g_catalog_source_folder,sizeof g_catalog_source_folder,folder);
 int loaded=size>0 && ml_catalog_read(g_read_buffer,size,id);
 g_catalog_source_folder[0]=0;
 return loaded;
}
static void ml_scan_addons(HfMod*mod){
 const HfApi *a=HF_API(mod);
 g_frame_count=g_equip_count=0;int scouted=0,manifests=0,self_loaded=0;
 for(uint32_t i=0;i<512;i++){
  HfModInfo info={0};info.size=sizeof info;
  if(!a->mods(mod,i,&info))break;
  if(!info.loaded||!info.id)continue;
  if(ml_equal(info.id,"somethinglurks.scout-frame"))scouted=1;
  if(ml_scan_manifest(info.folder,info.id)){
   manifests++;
   if(ml_equal(info.id,"somethinglurks.mech-lab"))self_loaded=1;
  }
 }
 if(!self_loaded&&a->mod_folder)
  manifests+=ml_scan_manifest(a->mod_folder(mod),"somethinglurks.mech-lab");
 if(scouted)ml_catalog_scout_fallback();
 /* Core passive remains discoverable even if a particular HF build excludes
  * the caller from mods() enumeration. Deduplication uses the stable ID. */
 MlEquipment native_cooling={0};
 ml_copy(native_cooling.id,sizeof native_cooling.id,"somethinglurks.passive.internal-cooling-matrix");
 ml_copy(native_cooling.name,sizeof native_cooling.name,"Internal Cooling Matrix");
 ml_copy(native_cooling.kind,sizeof native_cooling.kind,"passive");
 ml_copy(native_cooling.category,sizeof native_cooling.category,"reactor");
 ml_copy(native_cooling.description,sizeof native_cooling.description,"+50% reactor cooling rate. The Scout frame adapter implements this upgrade.");
 ml_add_equipment(&native_cooling);
 MlEquipment standard_reactor={0};
 ml_copy(standard_reactor.id,sizeof standard_reactor.id,"somethinglurks.reactor.standard");
 ml_copy(standard_reactor.name,sizeof standard_reactor.name,"MGR-45 Standard");
 ml_copy(standard_reactor.kind,sizeof standard_reactor.kind,"reactor");
 standard_reactor.reactor=ml_reactor_standard();
 ml_copy(standard_reactor.description,sizeof standard_reactor.description,"Balanced reactor: 100 heat, 12.5 cooling/sec, 100 fuel, 12.5 fuel/sec recharge.");
 ml_add_equipment(&standard_reactor);
 a->log(mod,"EXOLAB REGISTRY: %d manifests, %d frames, %d equipment; Scout detected=%d",manifests,g_frame_count,g_equip_count,scouted);
}
/* Local profiles: versioned, bounded, and never written to installed mod folders. */
static void ml_profiles_path(char *out,int cap){
 ml_copy(out,cap,g_profile_dir);ml_cat(out,cap,"\\profiles.json");
}
static void ml_profile_directory(void){
 g_profile_dir[0]=0;
 if(GetEnvironmentVariableA("LOCALAPPDATA",g_profile_dir,ML_PATH-40)>=ML_PATH-40 || !g_profile_dir[0]){
  ml_copy(g_profile_dir,ML_PATH,".");
 }
 ml_cat(g_profile_dir,ML_PATH,"\\SomethingLurks");CreateDirectoryA(g_profile_dir,0);
 ml_cat(g_profile_dir,ML_PATH,"\\MechLab");CreateDirectoryA(g_profile_dir,0);
}
/* Profile data remains positional for backward compatibility. Legacy Scout v1
 * had one passive; v2 introduced two passives. v3 introduces a second utility
 * at index 5 for both built-in frames, shifting their reactor to index 6.
 * All migrations happen ONLY on load. A v3 reload must be idempotent. */
static void ml_upgrade_scout_profile(MlProfile*p,int file_schema){
 if(!p || file_schema>=2 || !ml_equal(p->frame_id,"somethinglurks.frame.scout"))return;
 ml_copy(p->item_ids[5],sizeof p->item_ids[5],p->item_ids[4]);
 ml_copy(p->item_ids[4],sizeof p->item_ids[4],p->item_ids[3]);
 p->item_ids[3][0]=0;
}
static void ml_upgrade_utilities_profile(MlProfile*p,int file_schema){
 if(!p || file_schema>=3)return;
 if(!ml_equal(p->frame_id,"somethinglurks.frame.scout") &&
    !ml_equal(p->frame_id,"somethinglurks.frame.soldier"))return;
 ml_copy(p->item_ids[6],sizeof p->item_ids[6],p->item_ids[5]);
 p->item_ids[5][0]=0; /* New auxiliary utility is initially empty. */
}
/* v0.13.19: preserve existing smoke selections on upgrade from Support to
 * Auxiliary. Never overwrite a deliberately equipped auxiliary item. */
static int ml_move_smoke_to_aux(MlProfile*p){
 if(!p)return 0;
 if(!ml_equal(p->frame_id,"somethinglurks.frame.scout") &&
    !ml_equal(p->frame_id,"somethinglurks.frame.soldier"))return 0;
 if(!ml_equal(p->item_ids[4],"somethinglurks.utility.smoke-launchers"))return 0;
 if(p->item_ids[5][0] && !ml_equal(p->item_ids[5],"none"))return 0;
 ml_copy(p->item_ids[5],sizeof p->item_ids[5],p->item_ids[4]);
 p->item_ids[4][0]=0;
 return 1;
}
static void ml_upgrade_profile_layout(MlProfile*p,int file_schema){
 ml_upgrade_scout_profile(p,file_schema);
 ml_upgrade_utilities_profile(p,file_schema);
}
/* Backward compatibility: unclassified third-party utilities are SUPPORT.
 * New auxiliary utilities explicitly use category="auxiliary". */
static int ml_utility_in_slot(const MlEquipment*e,const MlSlot*s){
 if(!e||!s||!ml_equal(e->kind,"utility"))return 0;
 if(ml_equal(e->id,"somethinglurks.utility.smoke-launchers"))
  return ml_equal(s->id,"utility.1") || ml_equal(s->id,"utility.2");
 int auxiliary=ml_equal(e->category,"auxiliary");
 if(ml_equal(s->id,"utility.1"))return !auxiliary;
 if(ml_equal(s->id,"utility.2"))return auxiliary;
 return 1;
}
static void ml_profile_load(HfMod*mod){
 g_profile_count=0;
 if(!g_profile_dir[0])ml_profile_directory();
 ml_profiles_path(g_path,sizeof g_path);
 int n=ml_read_file(g_path,g_read_buffer,sizeof g_read_buffer);
 if(n<=0||!mlj_parse(&g_json,g_read_buffer,n)||g_json.tok[0].type!=MLJ_OBJ)return;
 int active_json=mlj_get(&g_json,0,"active_profile");
 int active_saved=-1;
 if(active_json>=0 && g_json.tok[active_json].type==MLJ_PRIM){
  /* The local profile file is generated by Mech Lab itself; validate strictly. */
  const MlJTok *t=&g_json.tok[active_json];
  int v=0,valid=t->len>0 && t->len<=2;
  for(int i=t->start;i<t->start+t->len&&valid;i++){char c=g_json.text[i];if(c<'0'||c>'9')valid=0;else v=v*10+c-'0';}
  if(valid)active_saved=v;
 }
 int file_schema=1;
 int schema_token=mlj_get(&g_json,0,"schema_version");
 if(schema_token>=0 && g_json.tok[schema_token].type==MLJ_PRIM){
  const MlJTok*t=&g_json.tok[schema_token];
  if(t->len==1 && g_json.text[t->start]>='1' && g_json.text[t->start]<='9')file_schema=(int)(g_json.text[t->start]-'0');
 }
 int arr=mlj_get(&g_json,0,"profiles");if(arr<0||g_json.tok[arr].type!=MLJ_ARR)return;
 for(int i=arr+1;i<g_json.tok[arr].next&&g_profile_count<ML_PROFILES;i=g_json.tok[i].next){
  if(g_json.tok[i].type!=MLJ_OBJ)continue;
  MlProfile p={0};
  ml_json_obj_string(i,"name",p.name,sizeof p.name);
  ml_json_obj_string(i,"frame_id",p.frame_id,sizeof p.frame_id);
  int slots=mlj_get(&g_json,i,"item_ids");
  if(slots>=0&&g_json.tok[slots].type==MLJ_ARR){int si=0;
   for(int j=slots+1;j<g_json.tok[slots].next&&si<ML_SLOTS;j=g_json.tok[j].next,si++)
    mlj_string(&g_json,j,p.item_ids[si],sizeof p.item_ids[si]);
  }
  ml_upgrade_profile_layout(&p,file_schema);
  for(unsigned slot=0;slot<ML_SLOTS;slot++)
   if(ml_equal(p.item_ids[slot],"somethinglurks.passive.ammunition-micro-foundry"))
    p.item_ids[slot][0]=0;
  if(file_schema<3 && ml_move_smoke_to_aux(&p))HF_API(mod)->log(mod,"EXOLAB UTILITY MIGRATION: profile=%s MKS-9 Support -> Auxiliary (save profile to persist)",p.name);
  if(p.name[0]&&ml_safe_id(p.frame_id))g_profiles[g_profile_count++]=p;
 }
 g_active_profile=active_saved>=0&&active_saved<g_profile_count?active_saved:(g_profile_count?0:-1);
 HF_API(mod)->log(mod,"EXOLAB: loaded %d local profiles, selected=%d",g_profile_count,g_active_profile);
}
static int ml_safe_text(const char*s){
 int n=ml_str_len(s);if(n>95)return 0;
 for(int i=0;i<n;i++)if((unsigned char)s[i]<32||s[i]=='"'||s[i]=='\\')return 0;
 return 1;
}
static int ml_json_append(char*dest,int cap,int pos,const char*s){
 while(*s&&pos<cap-1)dest[pos++]=*s++;
 dest[pos]=0;return pos;
}
static int ml_profile_save(void){
 int pos=0;g_io[0]=0;
 pos=ml_json_append(g_io,sizeof g_io,pos,"{\n  \"schema_version\": 3,\n  \"active_profile\": ");
 char activebuf[3]={ (char)('0'+((g_active_profile<0?0:g_active_profile)/10)), (char)('0'+((g_active_profile<0?0:g_active_profile)%10)), 0 };
 pos=ml_json_append(g_io,sizeof g_io,pos,activebuf[0]=='0'?activebuf+1:activebuf);
 pos=ml_json_append(g_io,sizeof g_io,pos,",\n  \"profiles\": [\n");
 for(int i=0;i<g_profile_count;i++){
  MlProfile*p=&g_profiles[i];
  if(!ml_safe_text(p->name)||!ml_safe_id(p->frame_id))return 0;
  pos=ml_json_append(g_io,sizeof g_io,pos,"    {\"name\":\"");
  pos=ml_json_append(g_io,sizeof g_io,pos,p->name);
  pos=ml_json_append(g_io,sizeof g_io,pos,"\",\"frame_id\":\"");
  pos=ml_json_append(g_io,sizeof g_io,pos,p->frame_id);
  pos=ml_json_append(g_io,sizeof g_io,pos,"\",\"item_ids\":[");
  for(int s=0;s<ML_SLOTS;s++){
   if(p->item_ids[s][0]&&!ml_safe_id(p->item_ids[s]))return 0;
   pos=ml_json_append(g_io,sizeof g_io,pos,"\"");
   pos=ml_json_append(g_io,sizeof g_io,pos,p->item_ids[s]);
   pos=ml_json_append(g_io,sizeof g_io,pos,s==ML_SLOTS-1?"\"]}":"\",");
  }
  pos=ml_json_append(g_io,sizeof g_io,pos,i==g_profile_count-1?"\n":",\n");
 }
 pos=ml_json_append(g_io,sizeof g_io,pos,"  ]\n}\n");
 if(pos>=sizeof g_io-2)return 0;
 if(!g_profile_dir[0])ml_profile_directory();
 ml_profiles_path(g_path,sizeof g_path);
 char tmp[ML_PATH];ml_copy(tmp,sizeof tmp,g_path);ml_cat(tmp,sizeof tmp,".tmp");
 if(!ml_write_file(tmp,g_io,pos))return 0;
 if(!MoveFileExA(tmp,g_path,ML_MOVE_REPLACE|ML_MOVE_WRITE_THROUGH)){
  DeleteFileA(tmp);return 0;
 }
 return 1;
}
#endif
