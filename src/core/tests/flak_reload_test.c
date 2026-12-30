#include <assert.h>
#include <stdint.h>
#include "ml_flak_reload_rules.h"

int main(void){
 uint32_t left[]={4,7,0,8,1},right[]={64,9,6,4,1};
 assert(ml_flak_transfer(left,6)==4);
 assert(left[0]==0 && left[2]==4);
 assert(left[1]==7 && left[3]==8 && left[4]==1);
 for(int i=0;i<20;i++)assert(ml_flak_transfer(left,6)==0);
 assert(left[0]==0 && left[2]==4);
 assert(ml_flak_transfer(right,6)==0);
 assert(right[0]==64 && right[2]==6);
 right[2]=5;
 assert(ml_flak_transfer(right,6)==1);
 assert(right[0]==63 && right[2]==6);
 assert(ml_flak_transfer(right,5)==0);
 uint32_t shell_feed[]={2,7,1,8,1};
 assert(ml_flak_transfer_shell(shell_feed,6)==1);
 assert(shell_feed[0]==1 && shell_feed[2]==2);
 assert(ml_flak_transfer_shell(shell_feed,6)==1);
 assert(shell_feed[0]==0 && shell_feed[2]==3);
 assert(ml_flak_transfer_shell(shell_feed,6)==0);
 assert(ml_flak_transfer_shell(right,6)==0);
 return 0;
}
