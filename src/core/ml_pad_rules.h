#pragma once
#include <stdint.h>
enum { PAD_UP=1,PAD_DOWN=2,PAD_LEFT=4,PAD_RIGHT=8,PAD_LS=64,
 PAD_LB=256,PAD_RB=512,PAD_A=4096,PAD_B=8192,PAD_X=16384,PAD_Y=32768 };
typedef struct {uint32_t packet;uint16_t buttons;uint8_t lt,rt;int16_t lx,ly,rx,ry;} MlPad;
_Static_assert(sizeof(MlPad)==16,"XInput state layout");
static inline float pad_axis(int value){
 int magnitude=value<0?-value:value;
 if(magnitude<8500)return 0;
 float f=(magnitude-8500)/24268.f;
 return value<0?-f*f:f*f;
}
static inline unsigned pad_move(MlPad p){
 return (p.ly>10000?32u:p.ly< -10000?64u:0u)|(p.lx>10000?256u:p.lx< -10000?128u:0u);
}
static inline unsigned pad_actions(unsigned b){
 unsigned flags=0;
 if(b&PAD_LS)flags|=1u<<ML_BIND_SPRINT;
 if(b&PAD_A)flags|=(1u<<ML_BIND_JETS)|(1u<<ML_BIND_TERTIARY);
 if(b&PAD_LB)flags|=1u<<ML_BIND_SUPPORT;
 if(b&PAD_RB)flags|=1u<<ML_BIND_AUXILIARY;
 if(b&PAD_LEFT)flags|=1u<<ML_BIND_ARM_LEFT_SECONDARY;
 if(b&PAD_RIGHT)flags|=1u<<ML_BIND_ARM_RIGHT_SECONDARY;
 if(b&PAD_Y)flags|=1u<<ML_BIND_OPTICS;
 if(b&PAD_B)flags|=1u<<ML_BIND_HORN;
 return flags;
}
