#pragma once
/* Each host-only shared row contains data, never entity IDs or offsets.
   A clear bit restores the local SDK base, including on a default host. */
typedef struct {uint64_t owner;uint32_t mask;float value[13];} MlEditorRow;
_Static_assert(sizeof(MlEditorRow)==64,"SDK share limit");
static int ml_editor_valid(const MlEditorRow*r,uint64_t host){
 if(!host || host!=r->owner || r->mask>=8192)return 0;
 for(unsigned k=0;k<13;k++)if(r->mask&(1u<<k)){
  float max=k==2?6:k>=3&&k<=7?2047:k>=8?20000:999999;
  if(!(r->value[k]>=(k==0?1.f:0.f) && r->value[k]<=max))return 0;
 }
 return 1;
}
static void ml_editor_offer(MlEditorRow*r,unsigned k,double now,double base){
 if(now==base || (r->mask&(1u<<k)))return;
 MlEditorRow candidate=*r;
 candidate.mask|=1u<<k;candidate.value[k]=(float)now;
 if(ml_editor_valid(&candidate,r->owner))*r=candidate;
}
