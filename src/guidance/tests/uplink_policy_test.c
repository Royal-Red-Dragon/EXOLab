#include <assert.h>
#include "../ballista_uplink_policy.h"
int main(void){
 assert(sl_uplink_range(350.f,0)==350.f);
 assert(sl_uplink_range(350.f,1)==402.5f);
 assert(sl_uplink_range(650.f,1)>747.f&&sl_uplink_range(650.f,1)<748.f);
 assert(sl_uplink_range(800.f,1)==800.f);
 assert(sl_uplink_string_eq(SL_UPLINK_EQUIPMENT_ID,"somethinglurks.utility.super-destroyer-guidance-uplink"));
 assert(!sl_uplink_string_eq(SL_UPLINK_EQUIPMENT_ID,"somethinglurks.utility.smoke-launchers"));
 assert(!sl_uplink_string_eq("abc","abcd"));
 assert(!sl_uplink_string_eq("abcd","abc"));
 assert(sl_uplink_acquire(1.4f,0)>1.39f && sl_uplink_acquire(1.4f,0)<1.41f);
 assert(sl_uplink_acquire(1.4f,1)==1.4f);
 assert(sl_uplink_acquire(11.f,1)==10.f);
 assert(sl_uplink_range(350.f,2)==612.5f);
 assert(sl_uplink_acquire(1.4f,2)>.39f && sl_uplink_acquire(1.4f,2)<.41f);
 assert(sl_uplink_acquire(.5f,2)==.25f);
 return 0;
}
