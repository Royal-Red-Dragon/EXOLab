#include <assert.h>
#include <string.h>
#include <stdint.h>
static int ml_safe_id(const char*s){return *s!=0;}
static int ml_equal(const char*a,const char*b){return !strcmp(a,b);}
#include "ml_tuning_rules.h"
#include "ml_passive_rules.h"
int main(void){
 MlTuneFile f={.version=1};MlTune arm={"somethinglurks.weapon.breakthrough-shield-left",{0}};
 arm.value[T_HP]=5;
 assert(tune_update(&f,&arm) && f.count==1);
 assert(tune_mul(tune_find(&f,"somethinglurks.weapon.breakthrough-shield-left"),T_HP)==1.25f);
 assert(tune_mul(tune_find(&f,"somethinglurks.weapon.breakthrough-shield-right"),T_HP)==1.25f);
 assert(tune_valid(&f,8+sizeof arm) && !tune_valid(&f,8));
 f.rows[0].value[T_ARMOR]=3;assert(!tune_valid(&f,8+sizeof arm));
 arm.value[T_HP]=0;assert(tune_update(&f,&arm) && !f.count);
 assert(ml_armor_balance(1,-2,1.f).armor==0 && ml_armor_balance(6,2,1.f).armor==6);
}
