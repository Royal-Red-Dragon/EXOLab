/* Calibration only. Sample zone HP before damage and on the next update.
   Deltas are evidence, never an input to damage scaling. */
typedef struct {
 uint32_t target,unit,node; uint64_t resource,time;
 int32_t hp[38];
} PrecisionProbe;
static PrecisionProbe precision_probe;
static uint32_t precision_busy;
static int precision_read_hp(HfMod *mod,PrecisionProbe *p){
 HfHealthManager *manager=hf_global_HealthManager(mod);
 const HfApi *api=HF_API(mod);
 uintptr_t records,descriptors,owner;
 uint32_t index,count;
 struct {uint64_t resource;uint32_t entity,unit;} id;
 return manager && exolab_component_index(api,(uintptr_t)manager+0x1030,p->target,&index) &&
  !api->read((uintptr_t)&manager->count,&count,4) && index<count &&
  !api->read((uintptr_t)&manager->descriptors,&descriptors,8) && descriptors &&
  !api->read(descriptors+8ull*index,&owner,8) && owner &&
  !api->read(owner,&id,sizeof id) && id.entity==p->target && id.unit==p->unit && id.resource==p->resource &&
  !api->read((uintptr_t)&manager->records,&records,8) && records &&
  !api->read(records+0x1b8ull*index+0xf8,p->hp,sizeof p->hp);
}
static void precision_capture(HfMod *mod,PrecisionSample s,uint64_t resource,uint32_t unit){
 uint32_t free_slot=0;
 if(!__atomic_compare_exchange_n(&precision_busy,&free_slot,1,0,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED))return;
 precision_probe=(PrecisionProbe){s.target,unit,s.node,resource,s.time,{0}};
 int ok=precision_read_hp(mod,&precision_probe);
 __atomic_store_n(&precision_busy,ok?2:0,__ATOMIC_RELEASE);
}
static void precision_poll(HfMod *mod){
 if(__atomic_load_n(&precision_busy,__ATOMIC_ACQUIRE)!=2)return;
 uint32_t ready=2;
 if(!__atomic_compare_exchange_n(&precision_busy,&ready,1,0,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED))return;
 PrecisionProbe p=precision_probe;
 uint64_t age=GetTickCount64()-p.time;
 unsigned changes=0;
 if(age<180 && precision_read_hp(mod,&p)){
  for(unsigned i=0;i<38;i++)if(precision_probe.hp[i]>0 && precision_probe.hp[i]<=1000000 && p.hp[i]<precision_probe.hp[i]){
   if(++changes<=6)HF_API(mod)->log(mod,"EXOLAB PRECISION delta target=%u resource=%016llx node=%u zone=%u hp=%d->%d age=%u",
    p.target,(unsigned long long)p.resource,p.node,i,precision_probe.hp[i],p.hp[i],(unsigned)age);
  }
  if(!changes && age<70){__atomic_store_n(&precision_busy,2,__ATOMIC_RELEASE);return;}
 }
 __atomic_store_n(&precision_busy,0,__ATOMIC_RELEASE);
}
