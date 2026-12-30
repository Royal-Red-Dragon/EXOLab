#pragma once
#include <stdint.h>
enum PrecisionTier { P_STANDARD=1, P_VULNERABLE, P_CRITICAL, P_SURGICAL };
typedef struct {uint64_t resource; uint32_t node,tier;} PrecisionZone;
typedef struct {uint32_t damage,feed,target,node; uint64_t time;} PrecisionSample;
static unsigned precision_lookup(const PrecisionZone *zones,unsigned count,uint64_t resource,uint32_t node){
 if(!resource || node==UINT32_MAX)return P_STANDARD;
 unsigned result=P_STANDARD;
 for(unsigned i=0;i<count;i++){
  if(zones[i].resource!=resource || zones[i].node!=node)continue;
  if(result!=P_STANDARD || zones[i].tier<2 || zones[i].tier>4)return P_STANDARD;
  result=zones[i].tier;
 }
 return result;
}
static int precision_accept(PrecisionSample s,uint32_t target,unsigned feed,uint64_t now){
 return s.damage && s.target && target==s.target && s.feed && feed==s.feed &&
        s.node!=UINT32_MAX && now-s.time<=60;
}
static int32_t precision_scale(int32_t amount,unsigned tier){
 return tier>=2 && tier<=4 && amount>0 && amount<=INT32_MAX/(int)tier ? amount*(int)tier : amount;
}
