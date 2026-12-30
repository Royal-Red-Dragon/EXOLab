/* Offline test of the exact pure profile implementation used at runtime.
 * clang -std=c11 -Wall -Wextra -Werror -Isource tests/target_profile_test.c -o test && ./test */
#include "spearhead_profiles.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 assert(sl_profile_classify(4,3000)==SL_PROFILE_HEAVY);
 assert(sl_profile_classify(2,1000)==SL_PROFILE_HEAVY);
 assert(sl_profile_classify(3,750)==SL_PROFILE_HEAVY);
 assert(sl_profile_classify(1,900)==SL_PROFILE_HEAVY);
 assert(sl_profile_classify(2,500)==SL_PROFILE_ELITE);
 assert(sl_profile_classify(3,325)==SL_PROFILE_ELITE);
 assert(sl_profile_classify(1,325)==SL_PROFILE_ELITE);
 assert(sl_profile_classify(0,160)==SL_PROFILE_CHAFF);
 assert(sl_profile_classify(1,60)==SL_PROFILE_CHAFF);
 assert(sl_profile_classify(0,0)==0);
 assert(sl_profile_classify(20,60)==0);
 for(uint32_t tier=1;tier<=3;tier++){
  assert(sl_profile_permits(SL_PROFILE_HEAVY,tier)==(tier==SL_PROFILE_HEAVY));
  assert(sl_profile_permits(SL_PROFILE_ELITE,tier)==(tier!=SL_PROFILE_CHAFF));
  assert(sl_profile_permits(SL_PROFILE_CHAFF,tier)==(tier!=SL_PROFILE_HEAVY));
 }
 assert(!sl_profile_permits(4,1));assert(!sl_profile_permits(1,0));
 puts("target_profile_test: PASS (16 classification and selection assertions)");
 return 0;
}
