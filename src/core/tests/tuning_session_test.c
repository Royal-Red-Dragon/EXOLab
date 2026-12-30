#include <assert.h>
#include <string.h>
#include <stdint.h>
static int ml_safe_id(const char*s){return *s!=0;}
static int ml_equal(const char*a,const char*b){return !strcmp(a,b);}
#include "ml_tuning_rules.h"
typedef void HfMod;
typedef struct {
 int (*share_set)(HfMod*,uint64_t,const void*,unsigned);
 unsigned (*share_get)(HfMod*,uint64_t,void*,unsigned);
 void (*log)(HfMod*,const char*,...);
} HfApi;
enum {HF_SESSION_SOLO,HF_SESSION_HOST,HF_SESSION_JOINER};
static HfApi mock_api;
#define HF_API(mod) (&mock_api)
static unsigned g_native_refresh;
static MlTuneFile tune_live,tune_personal;
static void ml_external_stats_dirty(void){}
#include "ml_tune_sync.h"
#include "ml_editor_rows.h"
static unsigned char rows[512][64];
static unsigned sizes[512],writes;
static int write_row(HfMod*m,uint64_t key,const void*data,unsigned n){
 unsigned i=key-TUNE_SHARE;assert(i<512 && n<=64);writes++;
 memcpy(rows[i],data,n);sizes[i]=n;return 0;
}
static unsigned read_row(HfMod*m,uint64_t key,void*data,unsigned n){
 unsigned i=key-TUNE_SHARE;assert(i<512);
 memcpy(data,rows[i],sizes[i]<n?sizes[i]:n);return sizes[i];
}
static void logmsg(HfMod*m,const char*s,...){}
int main(void){
 mock_api=(HfApi){write_row,read_row,logmsg};
 MlEditorRow row={.owner=42};
 ml_editor_offer(&row,0,800,800);assert(!row.mask);
 ml_editor_offer(&row,0,1200,800);assert(row.mask==1 && row.value[0]==1200);
 ml_editor_offer(&row,0,1750,800);assert(row.value[0]==1200);
 ml_editor_offer(&row,2,8,2);assert(row.mask==1);
 assert(ml_editor_valid(&row,42) && !ml_editor_valid(&row,43));
 MlTuneFile old={.version=1},host={.version=1};
 for(unsigned i=0;i<25;i++){
  MlTune *r=&old.rows[old.count++];
  strcpy(r->id,tune_pairs[i][1]);r->value[T_HP]=3;
 }
 old.rows[25]=old.rows[0];strcpy(old.rows[25].id,tune_pairs[0][0]);old.rows[25].value[T_HP]=7;old.count++;
 tune_migrate(&host,&old);assert(host.count==25);
 for(unsigned i=0;i<25;i++){
  const MlTune *a=tune_find(&host,tune_pairs[i][0]);
  assert(a && a==tune_find(&host,tune_pairs[i][1]) && a->value[T_HP]==(i?3:7));
 }
 tune_live=tune_personal=host;
 tune_session(0,HF_SESSION_HOST,42,1,1);assert(writes==51);
 tune_session(0,HF_SESSION_HOST,42,1,1);assert(writes==51);
 tune_personal=tune_live=(MlTuneFile){.version=1};
 tune_update(&tune_personal,&old.rows[0]);
 tune_live=tune_personal;
 rows[2][49]^=1;
 tune_session(0,HF_SESSION_JOINER,42,2,1);
 assert(tune_state==TUNE_WAIT && !tune_live.count);
 rows[2][49]^=1;
 tune_session(0,HF_SESSION_JOINER,42,2,1);
 assert(tune_state==TUNE_GUEST && tune_live.count==25 && tune_personal.count==1);
 tune_session(0,HF_SESSION_JOINER,43,3,1);
 assert(tune_state==TUNE_WAIT && !tune_live.count && writes==51);
 MlTuneFile defaults={.version=1};
 assert(tune_publish(0,tune_manifest(43,&defaults),&defaults));
 tune_session(0,HF_SESSION_JOINER,43,3,1);
 assert(tune_state==TUNE_GUEST && !tune_live.count);
 tune_session(0,HF_SESSION_SOLO,0,4,1);
 assert(tune_state==TUNE_LOCAL && !memcmp(&tune_live,&tune_personal,sizeof tune_live));
 tune_session(0,HF_SESSION_JOINER,43,5,1);
 tune_session(0,HF_SESSION_HOST,44,6,1);
 assert(tune_state==TUNE_LOCAL && tune_live.count==1 && writes==55);
}

