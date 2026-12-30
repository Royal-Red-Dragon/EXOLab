#pragma once
int exolab_hsg_block_backblast(uint32_t source);
uint32_t exolab_gr8_effect(uint32_t source);
static uint64_t assault_explosion(void *queue,const float *position,uint32_t type,uint32_t source,
 uint32_t owner,uint64_t creditor,uint64_t a7,uint64_t a8,uint64_t a9,uint64_t a10,uint64_t a11,
 uint64_t a12,uint64_t a13,uint64_t a14,uint64_t a15){
 if(type==HF_EXPLOSION_GR8_RECOILLESS_RIFLE_BACKBLAST){
  if(exolab_hsg_block_backblast(source))return 0;
  type=exolab_gr8_effect(source);
  if(!type)return 0;
 }
 /* These mapped types are the Patriot's stock contact/crash effects. Match
    the actual source, since a mounted arm can share its owner's chassis. */
 uint32_t ready=__atomic_load_n(&assault_blasts_ready,__ATOMIC_ACQUIRE);
 for(unsigned i=0;i<2;i++){
  if((ready&(1u<<i)) && type==assault_contact[i].donor && assault_own_chassis(assault_fire_mod,source)){
   type=assault_contact[i].blast;
   if(!__atomic_exchange_n(&assault_contact_reported,1u,__ATOMIC_RELAXED))
    HF_API(assault_fire_mod)->log(assault_fire_mod,"EXOLAB ASSAULT CONTACT: source=%u tuned collision type=%u",source,type);
   break;
  }
 }
 return assault_explosion_next(queue,position,type,source,owner,creditor,a7,a8,a9,a10,a11,a12,a13,a14,a15);
}

