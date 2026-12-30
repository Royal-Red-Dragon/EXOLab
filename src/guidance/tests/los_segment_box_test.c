#include <assert.h>
#include <stdio.h>
#include "../spearhead_los_math.h"
#define CHECK(f,t,expect) do {int z=sl_segment_hits_box(f,t,mn,mx); if(z!=(expect)){printf("line %d got %d expected %d\n",__LINE__,z,expect);return 1;}n++;}while(0)
int main(){
 int n=0; const float mn[3]={2.f,-1.f,-1.f},mx[3]={4.f,1.f,1.f};
 const float a[]={0.f,0.f,0.f},b[]={6.f,0.f,0.f}; CHECK(a,b,1);
 const float c[]={0.f,2.f,0.f},cb[]={6.f,2.f,0.f};CHECK(c,cb,0);
 const float d[]={0.f,0.f,2.f},e[]={6.f,0.f,2.f};CHECK(d,e,0);
 const float f[]={0.f,0.f,0.f},g[]={1.9f,0.f,0.f};CHECK(f,g,0);
 const float h[]={3.f,0.f,0.f},i[]={5.f,0.f,0.f};CHECK(h,i,1);
 const float j[]={6.f,0.f,0.f},k[]={0.f,0.f,0.f};CHECK(j,k,1);
 const float l[]={0.f,1.f,0.f},m[]={6.f,1.f,0.f};CHECK(l,m,1);
 const float o[]={3.f,1.1f,0.f},p[]={3.f,3.f,0.f};CHECK(o,p,0);
 const float q[]={3.f,0.f,0.f},r[]={3.f,0.f,0.f};CHECK(q,r,1);
 const float u[]={5.f,0.f,0.f},v[]={5.f,0.f,0.f};CHECK(u,v,0);
 printf("LOS segment-box tests PASS (%d)\n",n);
}
