#pragma once
#include <stdint.h>
typedef struct {unsigned compact,dynamic,center,opacity,animate,labels,precision;} MlSettings;
#define ML_PREF_DEFAULT {0,100,100,100,1,1,1}
static inline unsigned ml_first_station(unsigned compact,unsigned count){
 return compact && count?count-1:0;
}
static inline int ml_pref_valid(MlSettings s){
 return s.compact<=1 && s.animate<=1 && s.labels<=1 && s.precision<=1 &&
  s.dynamic>=50 && s.dynamic<=200 && !(s.dynamic%10) &&
  s.center>=50 && s.center<=200 && !(s.center%10) &&
  s.opacity>=10 && s.opacity<=100 && !(s.opacity%10);
}
static inline unsigned ml_pref_pack(MlSettings s){
 return s.dynamic | s.center<<8 | s.opacity<<16 | s.compact<<24 |
  s.animate<<25 | s.labels<<26 | s.precision<<27;
}
static inline MlSettings ml_pref_unpack(unsigned v){
 return (MlSettings){v>>24&1,v&255,v>>8&255,v>>16&255,v>>25&1,v>>26&1,v>>27&1};
}
static inline unsigned ml_pref_alpha(unsigned color,unsigned percent){
 return (color&0xffffffu)|((((color>>24)*percent+50)/100)<<24);
}
static inline int ml_pref_encode(MlSettings s,char out[64]){
 unsigned values[]={1,s.compact,s.dynamic,s.center,s.opacity,s.animate,s.labels,s.precision};
 int n=0;
 for(unsigned i=0;i<8;i++){
  unsigned v=values[i];
  if(v>=100)out[n++]='0'+v/100;
  if(v>=10)out[n++]='0'+v/10%10;
  out[n++]='0'+v%10;out[n++]=i==7?'\n':' ';
 }
 out[n]=0;return n;
}
static inline int ml_pref_decode(const char *p,int length,MlSettings *out){
 unsigned v[8]={0};int n=0;
 for(unsigned i=0;i<8;i++){
  int start=n;
  while(n<length && p[n]>='0' && p[n]<='9'){
   if(n-start>=3)return 0;
   v[i]=v[i]*10+p[n++]-'0';
  }
  if(n==start || n>=length || p[n++]!=(i==7?'\n':' '))return 0;
 }
 MlSettings s={v[1],v[2],v[3],v[4],v[5],v[6],v[7]};
 if(n!=length || v[0]!=1 || !ml_pref_valid(s))return 0;
 *out=s;return 1;
}
