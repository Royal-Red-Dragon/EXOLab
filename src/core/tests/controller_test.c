#include <assert.h>
#define HF_MOD_EXPORT
#include "ml_bindings_api.h"
#include "ml_pad_rules.h"
int main(void){
 assert(!pad_actions(0) && !pad_actions(PAD_UP|PAD_DOWN|PAD_X));
 assert(pad_actions(PAD_LEFT)==(1u<<ML_BIND_ARM_LEFT_SECONDARY));
 assert(pad_actions(PAD_RIGHT)==(1u<<ML_BIND_ARM_RIGHT_SECONDARY));
 assert(pad_actions(PAD_A)==((1u<<ML_BIND_TERTIARY)|(1u<<ML_BIND_JETS)));
 assert(pad_actions(PAD_LB|PAD_RB)==((1u<<ML_BIND_SUPPORT)|(1u<<ML_BIND_AUXILIARY)));
 assert(pad_actions(PAD_LS|128u|PAD_Y|PAD_B)==((1u<<ML_BIND_SPRINT)|(1u<<ML_BIND_OPTICS)|(1u<<ML_BIND_HORN)));
 assert(pad_move((MlPad){.lx=-20000,.ly=22000})==(128|32));
 assert(pad_move((MlPad){.lx=20000,.ly=-22000})==(256|64));
 assert(pad_axis(-32768)==-1 && pad_axis(32767)>.99f && !pad_axis(6000));
}
