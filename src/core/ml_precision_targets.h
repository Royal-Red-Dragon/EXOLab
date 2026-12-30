#pragma once
#include "ml_precision_rules.h"
/* Build 25480438. Keys are HealthComponentData array indices. */
#define PRECISION_GUNSHIP UINT64_C(0x282EB766C1FFA6A1)
#define PRECISION_CANNON UINT64_C(0x2CF3488C4845F8BD)
static const PrecisionZone precision_zones[]={
#include "ml_precision_registry.inc"
};
static inline int precision_registered(uint64_t resource){
 for(unsigned i=0;i<sizeof precision_zones/sizeof *precision_zones;i++)
  if(precision_zones[i].resource==resource)return 1;
 return 0;
}
typedef struct {uintptr_t settings,zone; unsigned calls; int conflict;} PrecisionTrace;
static inline void precision_observe(PrecisionTrace *t,uintptr_t settings,uintptr_t zone){
 if(!t)return;
 if(t->calls && (t->settings!=settings || t->zone!=zone))t->conflict=1;
 t->settings=settings;t->zone=zone;t->calls++;
}
static inline unsigned precision_index(PrecisionTrace t,uintptr_t expected){
 if(!expected || !t.calls || t.conflict || t.settings!=expected || t.zone<expected)return UINT32_MAX;
 uintptr_t offset=t.zone-expected;
 if(offset<0x208 || offset>=0x208+38*0x228 || (offset-0x208)%0x228)return UINT32_MAX;
 return (unsigned)((offset-0x208)/0x228);
}
static inline unsigned precision_tier(uint64_t resource,unsigned index){
 return precision_lookup(precision_zones,sizeof precision_zones/sizeof *precision_zones,resource,index);
}
