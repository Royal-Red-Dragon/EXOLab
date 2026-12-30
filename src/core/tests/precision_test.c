#include "ml_precision_rules.h"
#include <assert.h>
int main(void){
 PrecisionZone zones[]={{10,0,2},{10,11,3},{20,11,4},{20,11,2}};
 assert(precision_lookup(zones,3,10,0)==2);
 assert(precision_lookup(zones,3,10,11)==3);
 assert(precision_lookup(zones,3,20,11)==4);
 assert(precision_lookup(zones,4,20,11)==1);
 assert(precision_lookup(zones,3,30,11)==1);
 assert(precision_lookup(zones,3,10,12)==1);
 PrecisionSample s={77,12,45,0,500};
 assert(precision_accept(s,45,12,540));
 assert(!precision_accept(s,45,12,561));
 assert(!precision_accept(s,45,13,540));
 assert(!precision_accept(s,44,12,540));
 for(int t=1;t<=4;t++)assert(precision_scale(950,t)==950*t);
 assert(precision_scale(-1,4)==-1 && precision_scale(INT32_MAX,4)==INT32_MAX);
 return 0;
}
