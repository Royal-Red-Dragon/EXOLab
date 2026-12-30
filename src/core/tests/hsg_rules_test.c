#include "ml_hsg_rules.h"
#include <assert.h>
int main(void){
 HsgMode left={0},right={0};
 assert(!left.grape && !right.grape && hsg_count(0)==36 && hsg_count(1)==12);
 assert(hsg_standard(0)==165 && hsg_durable(0)==53);
 assert(hsg_standard(1)==110 && hsg_durable(1)==70);
 assert(hsg_radius(1)<hsg_radius(0)/3);
 assert(!hsg_begin(&left,1));
 assert(hsg_begin(&left,0) && !hsg_begin(&left,0));
 hsg_advance(&left,.65f);assert(!left.grape && left.wait>0);
 hsg_advance(&left,.007f);assert(left.grape && !left.wait && !right.grape);
 assert(hsg_begin(&left,0) && hsg_begin(&right,0));
 hsg_advance(&left,.7f);hsg_advance(&right,.7f);assert(!left.grape && right.grape);
 assert(hsg_node(0)==747556395u && hsg_node(1)==810899879u && hsg_node(2)==527219247u && hsg_node(3)==hsg_node(0));
 uint32_t arms[]={867,868};
 assert(hsg_self_hit(867,866,866,arms,1,0));
 assert(hsg_self_hit(868,867,866,arms,2,1));
 assert(hsg_self_hit(868,866,866,arms,2,4));
 assert(!hsg_self_hit(867,866,866,arms,2,0));
 assert(!hsg_self_hit(912,866,866,arms,3,0));
 assert(!hsg_self_hit(867,912,866,arms,3,0));
 assert(!hsg_self_hit(867,866,866,arms,3,8));
 float base[16]={0},tip[16]={0},o[3],f[3];
 base[5]=1;tip[13]=1.955f;
 assert(hsg_bore(base,tip,o,f) && o[1]>2.f && f[1]==1.f);
 tip[13]=-1.955f;assert(!hsg_bore(base,tip,o,f));
 tip[13]=0;assert(!hsg_bore(base,tip,o,f));
 tip[13]=2;tip[12]=1;assert(!hsg_bore(base,tip,o,f));
 return 0;
}
