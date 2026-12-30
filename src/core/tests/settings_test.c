#include <assert.h>
#include <string.h>
#include "ml_settings_rules.h"
int main(void){
 MlSettings defaults=ML_PREF_DEFAULT,s=defaults;
 assert(ml_pref_valid(defaults) && ml_first_station(defaults.compact,4)==0);
 assert(ml_first_station(1,4)==3);
 assert(ml_pref_alpha(0xF0123456u,50)==0x78123456u);
 assert(ml_pref_alpha(0xFF123456u,100)==0xFF123456u);
 char buf[64];
 for(unsigned mask=0;mask<16;mask++)
 for(unsigned a=50;a<=200;a+=10)
 for(unsigned b=50;b<=200;b+=10)
 for(unsigned c=10;c<=100;c+=10){
  MlSettings v={mask&1,a,b,c,mask>>1&1,mask>>2&1,mask>>3&1};
  int n=ml_pref_encode(v,buf);
  assert(ml_pref_decode(buf,n,&s) && !memcmp(&v,&s,sizeof s));
  s=ml_pref_unpack(ml_pref_pack(v));assert(!memcmp(&v,&s,sizeof s));
 }
 s=defaults;
 assert(!ml_pref_decode(buf,-1,&s));
 assert(!ml_pref_decode(buf,5,&s));
 assert(!ml_pref_decode("1 1 100 100 0 1 1 1\n",20,&s));
 assert(!ml_pref_decode("1 2 100 100 100 1 1 1\n",22,&s));
 assert(!memcmp(&s,&defaults,sizeof s));
 return 0;
}
