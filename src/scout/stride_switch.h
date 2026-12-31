/* Native side owns eligibility and speed. Lua only changes a live Scout's
   state machine after crossing the midpoint of the authorized speed ramp. */
static uint32_t sc8_want[4],sc8_active[4],sc8_status,sc8_reports;
void exolab_sc8_request(unsigned slot,uint32_t unit,float weight){
 if(slot>=4)return;
 uint32_t old=__atomic_load_n(sc8_want+slot,__ATOMIC_ACQUIRE);
 uint32_t next=unit && weight>=(old==unit?.42f:.58f)?unit:0;
 __atomic_store_n(sc8_want+slot,next,__ATOMIC_RELEASE);
}
int exolab_sc8_running(uint32_t unit){
 if(unit)for(unsigned i=0;i<4;i++)
  if(unit==__atomic_load_n(sc8_active+i,__ATOMIC_ACQUIRE))return 1;
 return 0;
}
HF_MOD_EXPORT uint32_t exolab_sc8_get(unsigned slot){
 return slot<4?__atomic_load_n(sc8_want+slot,__ATOMIC_ACQUIRE):0;
}
HF_MOD_EXPORT void exolab_sc8_ack(unsigned slot,uint32_t unit,unsigned result){
 if(slot<4){
  if(result==2 && unit && exolab_sc8_get(slot)==unit)
   __atomic_store_n(sc8_active+slot,unit,__ATOMIC_RELEASE);
  else if(result==1 || result>=4){
   uint32_t expected=unit;
   __atomic_compare_exchange_n(sc8_active+slot,&expected,0,0,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
  }
 }
 __atomic_store_n(&sc8_status,result,__ATOMIC_RELEASE);
}
static void sc8_report(HfMod* mod){
 unsigned status=__atomic_exchange_n(&sc8_status,0,__ATOMIC_ACQ_REL);
 if(status && (sc8_reports++<18 || status>=4))
  HF_API(mod)->log(mod,"EXOLAB SCOUT R8: %s",status==1?"walk restored":status==2?"sprint graph active":status==3?"Lua controller ready":status==4?"graph API unavailable":status==5?"unit lookup failed":status==6?"transfer failed; walk fallback requested":"unit expired");
}

