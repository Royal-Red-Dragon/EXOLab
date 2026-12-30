#pragma once
#include <stdint.h>
#include "ml_tune_pairs.h"
enum { T_HP,T_ARMOR,T_RATE,T_AMMO,T_SPREAD,T_HIT,T_HEAT,T_COOL,T_FUEL,T_UTILITY,T_DELAY,T_RELOAD,T_SPEED,T_REACH,T_TOTAL };
typedef struct {char id[96];int8_t value[T_TOTAL];} MlTune;
typedef struct {uint32_t version,count;MlTune rows[192];} MlTuneFile;
static int tune_bounds(int field){return field==T_ARMOR?2:10;}
static int tune_valid(const MlTuneFile *f,int n){
 if(n<8 || f->version!=1 || f->count>192 || (unsigned)n!=8+f->count*sizeof(MlTune))return 0;
 for(unsigned i=0;i<f->count;i++){
  const MlTune *r=f->rows+i;
  if(r->id[95] || !ml_safe_id(r->id))return 0;
  for(unsigned j=0;j<i;j++)if(ml_equal(r->id,f->rows[j].id))return 0;
  for(int k=0;k<T_TOTAL;k++)if(r->value[k]<-tune_bounds(k)||r->value[k]>tune_bounds(k))return 0;
 }
 return 1;
}
static float tune_mul(const MlTune*t,int k){return t?1.f+.05f*t->value[k]:1.f;}
static const MlTune *tune_find(const MlTuneFile*f,const char*id){
 id=tune_key(id);
 if(id && *id)for(unsigned i=0;i<f->count;i++)if(ml_equal(f->rows[i].id,id))return &f->rows[i];
 return 0;
}
static int tune_changed(const MlTune*t){
 for(int k=0;k<T_TOTAL;k++)if(t->value[k])return 1;
 return 0;
}
static int tune_update(MlTuneFile*f,const MlTune*t){
 MlTune row=*t;
 const char *key=tune_key(t->id);
 if(key!=t->id){__builtin_memset(row.id,0,sizeof row.id);for(int k=0;key[k];k++)row.id[k]=key[k];t=&row;}
 unsigned i=0;
 while(i<f->count && !ml_equal(t->id,f->rows[i].id))i++;
 if(!tune_changed(t)){
  if(i<f->count)f->rows[i]=f->rows[--f->count];
  return 1;
 }
 if(i>=192)return 0;
 f->rows[i]=*t;
 if(i==f->count)f->count++;
 return 1;
}

/* v251 stored per-side records. Prefer the left entry in a conflict. */
static void tune_migrate(MlTuneFile *out,const MlTuneFile *src){
 out->version=1;out->count=0;
 for(int pass=0;pass<2;pass++)for(unsigned i=0;i<src->count;i++){
  const MlTune *r=src->rows+i;
  if((tune_key(r->id)==r->id)==pass)tune_update(out,r);
 }
}
