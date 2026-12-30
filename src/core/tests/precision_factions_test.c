#include <assert.h>
#include "ml_precision_targets.h"
int main(void){
 unsigned tiers[5]={0},variants=0;
 for(unsigned i=0;i<sizeof precision_zones/sizeof *precision_zones;i++){
  PrecisionZone z=precision_zones[i];
  assert(z.resource && z.node<38 && z.tier>=2 && z.tier<=4);
  assert(precision_registered(z.resource));
  assert(precision_tier(z.resource,z.node)==z.tier);
  int seen=0;
  for(unsigned j=0;j<i;j++)if(precision_zones[j].resource==z.resource)seen=1;
  variants+=!seen;
  tiers[z.tier]++;
 }
 assert(variants==117 && tiers[2]==103 && tiers[3]==66 && tiers[4]==61);
 assert(!precision_registered(0) && !precision_registered(UINT64_MAX));
 assert(precision_tier(UINT64_C(0xD37E8D120D2836E3),16)==1);
 assert(precision_tier(UINT64_C(0xD37E8D120D2836E3),17)==3);
 assert(precision_tier(UINT64_C(0xEF570293245A17C2),10)==4);
 assert(precision_tier(UINT64_C(0x9E2E17F2CCCCAFDD),16)==3);
 assert(precision_tier(UINT64_C(0x9E2E17F2CCCCAFDD),19)==1);
 assert(precision_tier(UINT64_C(0x9E2E17F2CCCCAFDD),22)==2);
 assert(precision_tier(UINT64_C(0xA381A11C07D3EB94),1)==4);
 assert(precision_tier(UINT64_C(0x965EAE5A51ACDD4A),3)==4);
 assert(precision_tier(UINT64_C(0x965EAE5A51ACDD4A),13)==2);
 assert(precision_tier(UINT64_C(0x965EAE5A51ACDD4A),0)==1);
 return 0;
}
