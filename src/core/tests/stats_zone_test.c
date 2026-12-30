/* SDK17 HfHealth zone offset smoke test on a synthetic private record. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
 HfHealth h={0};
 h.health=1200;h.armor_118=3;
 h.zone_4_health=385;h.zone_4_armor=2;
 h.zone_5_health=385;h.zone_5_armor=2;
 int count=0,leg4=0,leg5=0;
 for(int z=0;z<38;z++){
  size_t a=(size_t)0x2E0+(size_t)z*0x228;
  size_t p=a+0x10;
  if(p+4>sizeof(HfHealth))break;
  unsigned armor=0;int hp=0;
  memcpy(&armor,(const char*)&h+a,4);memcpy(&hp,(const char*)&h+p,4);
  if(hp>0 && hp<2000000 && armor<100u){
   count++;
   if(z==4){assert(hp==385&&armor==2);leg4=1;}
   if(z==5){assert(hp==385&&armor==2);leg5=1;}
  }
 }
 assert(count==2 && leg4 && leg5);
 puts("SDK17 mapped health-zone scan test passed (left/right legs retained).");
 return 0;
}
