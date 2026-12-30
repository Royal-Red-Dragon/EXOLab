#pragma once
#include "ml_settings_rules.h"
static unsigned ml_pref_live;
static char ml_pref_path[ML_PATH];
static MlSettings ml_prefs(void){
 unsigned v=__atomic_load_n(&ml_pref_live,__ATOMIC_ACQUIRE);
 return v?ml_pref_unpack(v):(MlSettings)ML_PREF_DEFAULT;
}
unsigned exolab_compact_layout(void){return ml_prefs().compact;}
float exolab_dynamic_scale(void){return ml_prefs().dynamic*.01f;}
unsigned exolab_arm_labels(void){return ml_prefs().labels;}
static void ml_pref_load(void){
 if(!g_profile_dir[0])ml_profile_directory();
 ml_copy(ml_pref_path,ML_PATH,g_profile_dir);
 ml_cat(ml_pref_path,ML_PATH,"\\exolab-settings.txt");
 char data[64];MlSettings s=ML_PREF_DEFAULT;
 int n=ml_read_file(ml_pref_path,data,sizeof data);
 ml_pref_decode(data,n,&s);
 __atomic_store_n(&ml_pref_live,ml_pref_pack(s),__ATOMIC_RELEASE);
}
static int ml_pref_save(MlSettings s){
 if(!ml_pref_valid(s) || !ml_pref_path[0] || ml_str_len(ml_pref_path)+5>ML_PATH)return 0;
 char data[64],tmp[ML_PATH];
 ml_copy(tmp,sizeof tmp,ml_pref_path);ml_cat(tmp,sizeof tmp,".tmp");
 int n=ml_pref_encode(s,data);
 if(!ml_write_file(tmp,data,n) || !MoveFileExA(tmp,ml_pref_path,ML_MOVE_REPLACE|ML_MOVE_WRITE_THROUGH)){
  DeleteFileA(tmp);return 0;
 }
 __atomic_store_n(&ml_pref_live,ml_pref_pack(s),__ATOMIC_RELEASE);
 return 1;
}
