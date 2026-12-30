#ifndef EXOLAB_ML_REGISTRATION_DETAILS_H
#define EXOLAB_ML_REGISTRATION_DETAILS_H

enum { ML_CHASSIS_TABLE=314, ML_CHASSIS_TABLE_SLOTS=12 };
enum MlChassisOwnerKind { ML_CHASSIS_OTHER, ML_CHASSIS_EXOLAB, ML_CHASSIS_VANILLA };

typedef struct MlChassisTableOwner {
 uint64_t resource;
 uint32_t record,reserved;
} MlChassisTableOwner;

static struct {
 MlChassisTableOwner owners[ML_CHASSIS_TABLE_SLOTS];
 char labels[ML_CHASSIS_TABLE_SLOTS][96];
 enum MlChassisOwnerKind kinds[ML_CHASSIS_TABLE_SLOTS];
 unsigned published,confirmed,attempts;
 float wait;
} ml_chassis_table;

static int ml_chassis_table_has(const MlChassisTableOwner *owners,uint64_t resource){
 if(!resource)return 0;
 for(unsigned i=0;i<ML_CHASSIS_TABLE_SLOTS;i++)
  if(owners[i].resource==resource)return 1;
 return 0;
}

static const struct {uint64_t resource;const char *name;} stock[]={
  {HF_ENTITY_EXO45_PATRIOT_EXOSUIT,"EXO-45 Patriot Exosuit"},
  {HF_ENTITY_EXO49_EMANCIPATOR_EXOSUIT,"EXO-49 Emancipator Exosuit"},
  {HF_ENTITY_EXO51_LUMBERER_EXOSUIT,"EXO-51 Lumberer Exosuit"},
  {HF_ENTITY_EXO55_BREAKTHROUGH_EXOSUIT,"EXO-55 Breakthrough Exosuit"},
  {HF_ENTITY_SCOUT_STRIDER,"Scout Strider"},
  {HF_ENTITY_REINFORCED_SCOUT_STRIDER,"Reinforced Scout Strider"}
 };

static enum MlChassisOwnerKind ml_chassis_owner_label(HfMod *mod,uint64_t resource,char label[96],const char *logged_name){
 for(unsigned i=0;i<sizeof stock/sizeof stock[0];i++)
  if(stock[i].resource==resource){ml_copy(label,96,stock[i].name);return ML_CHASSIS_VANILLA;}
 static const char *const own[]={"EXOLab Scout chassis 1","EXOLab Scout chassis 2",
  "EXOLab Scout chassis 3","EXOLab Scout chassis 4","EXOLab Assault chassis 1","EXOLab Assault chassis 2"};
 for(unsigned i=0;i<sizeof own/sizeof own[0];i++){
  uint64_t expected=0;
  if(i<EXOLAB_SCOUT_POOL)exolab_scout_registration_issue(i,&expected);
  else exolab_assault_registration_issue(i-EXOLAB_SCOUT_POOL,&expected);
  if(expected==resource){ml_copy(label,96,own[i]);return ML_CHASSIS_EXOLAB;}
 }
 const HfApi *api=HF_API(mod);
 HfFn_EncyclopediaRecord lookup=hf_fn_EncyclopediaRecord(mod);
 HfFn_EngineText engine_text=hf_fn_EngineText(mod);
 const uint8_t *record=lookup?lookup(resource):NULL;
 uint32_t text_id=0;
 if(record && engine_text && !api->read((uintptr_t)record,&text_id,sizeof text_id) && text_id){
  const uint8_t *name=engine_text(text_id);
  if(name)for(unsigned i=0;i<95;i++){
   unsigned char ch=0;
   if(api->read((uintptr_t)name+i,&ch,1))break;
   label[i]=(char)ch;
   if(!ch){
    if(i && label[0]!='<' && label[0]!='[' && label[0]!='#')return ML_CHASSIS_OTHER;
    break;
   }
   if(ch<32)break;
  }
 }
 if(logged_name && logged_name[0]){ml_copy(label,96,logged_name);return ML_CHASSIS_OTHER;}
 static const char prefix[]="Unnamed entity 0x";
 static const char hex[]="0123456789abcdef";
 ml_copy(label,96,prefix);
 for(unsigned i=0;i<16;i++)label[sizeof prefix-1+i]=hex[(resource>>(60u-4u*i))&15u];
 label[sizeof prefix-1+16]=0;
 return ML_CHASSIS_OTHER;
}

/* Loader messages corroborate why a specific chassis was rejected even if
   the native table cannot be inspected. Match the registered resource hash. */
static char ml_registration_log[512*1024+1];
static char ml_registration_names[ML_CHASSIS_TABLE_SLOTS][96];

static int ml_registration_prefix(const char *at,const char *prefix){
 while(*prefix && *prefix==*at){at++;prefix++;}
 return !*prefix;
}

static uint64_t ml_registration_hex_id(const char *text){
 uint64_t id=0;
 for(unsigned i=0;i<16;i++){
  const unsigned ch=(unsigned char)text[i];
  if(ch>='0' && ch<='9')id=(id<<4)|(ch-'0');
  else if(ch>='a' && ch<='f')id=(id<<4)|(ch-'a'+10u);
  else if(ch>='A' && ch<='F')id=(id<<4)|(ch-'A'+10u);
  else return 0;
 }
 return text[16]==',' || text[16]==' '?id:0;
}

static unsigned ml_registration_read_log(HfMod *mod,const char *id,
                                         const MlChassisTableOwner *owners){
 const HfApi *api=HF_API(mod);
 const char *folder=api->logs_folder?api->logs_folder(mod):NULL;
 if(!folder || !*folder || !ml_safe_id(id))return 0;
 char path[ML_PATH];
 ml_copy(path,sizeof path,folder);
 ml_cat(path,sizeof path,"/mod-");
 ml_cat(path,sizeof path,id);
 ml_cat(path,sizeof path,".log");
 void *file=CreateFileA(path,ML_FILE_READ,ML_FILE_SHARE_READ|2u,0,ML_OPEN_EXISTING,ML_FILE_NORMAL,0);
 if(file==ML_INVALID_HANDLE)return 0;
 unsigned long got=0;
 const int ok=ReadFile(file,ml_registration_log,sizeof ml_registration_log-1,&got,0);
 CloseHandle(file);
 if(!ok)return 0;
 ml_registration_log[got]=0;

 unsigned denied=0;
 for(char *line=ml_registration_log;*line;){
  char *end=line;
  while(*end && *end!='\n')end++;
  char *next=*end?end+1:end;
  *end=0;
  char *name=line;
  while(*name && *name!=' ')name++;
  if(*name)name++;
  char *separator=name;
  while(*separator && *separator!=' ' && *separator!=':')separator++;
  const char *message=separator;
  if(ml_registration_prefix(message,": component 314's table is full (12 slots); not registered")){
   *separator=0;
   const uint64_t resource=api->resource_hash(name);
   for(unsigned i=0;i<EXOLAB_SCOUT_POOL+EXOLAB_ASSAULT_POOL;i++){
    uint64_t expected=0;
    if(i<EXOLAB_SCOUT_POOL)exolab_scout_registration_issue(i,&expected);
    else exolab_assault_registration_issue(i-EXOLAB_SCOUT_POOL,&expected);
    if(resource && resource==expected)denied|=1u<<i;
   }
  }else if(owners && ml_registration_prefix(message," registered: entity ")){
   const uint64_t resource=ml_registration_hex_id(message+sizeof " registered: entity "-1);
   if(resource)for(unsigned i=0;i<ML_CHASSIS_TABLE_SLOTS;i++)
    if(owners[i].resource==resource && !ml_registration_names[i][0]){
     *separator=0;
     ml_copy(ml_registration_names[i],sizeof ml_registration_names[i],name);
     break;
    }
  }
  line=next;
 }
 return denied;
}

static int ml_registration_read_table(HfMod *mod,MlChassisTableOwner owners[ML_CHASSIS_TABLE_SLOTS]){
 const HfApi *api=HF_API(mod);
 if(!api->build_id || !ml_equal(api->build_id(),"25480438"))return 0;
 const HfEntityManager *manager=hf_global_EntityManager(mod);
 uintptr_t table=0;
 if(!manager || api->read((uintptr_t)&manager->component_tables+ML_CHASSIS_TABLE*sizeof(void*),&table,sizeof table) ||
    !table || api->read(table,owners,ML_CHASSIS_TABLE_SLOTS*sizeof *owners))return 0;
 /* The six known stock occupants identify the live table independently of
    the instruction bytes and serialized header used in the earlier probe. */
 for(unsigned i=0;i<sizeof stock/sizeof stock[0];i++)
  if(!ml_chassis_table_has(owners,stock[i].resource))return 0;
 for(unsigned i=0;i<ML_CHASSIS_TABLE_SLOTS;i++){
  if(!owners[i].resource || owners[i].resource==UINT64_MAX || owners[i].record>=ML_CHASSIS_TABLE_SLOTS)return 0;
  for(unsigned j=0;j<i;j++)if(owners[i].resource==owners[j].resource)return 0;
 }
 return 1;
}

static void ml_registration_table_tick(HfMod *mod,uint32_t state,float dt){
 if(state!=HF_STATE_SHIP || ml_chassis_table.published || ml_chassis_table.attempts>=5)return;
 const unsigned scout=exolab_scout_registration(),assault=exolab_assault_registration();
 const unsigned scouts=(1u<<EXOLAB_SCOUT_POOL)-1u,assaults=(1u<<EXOLAB_ASSAULT_POOL)-1u;
 if(!((scout&0x100u) && (scout&scouts)!=scouts) &&
    !((assault&0x100u) && (assault&assaults)!=assaults))return;
 ml_chassis_table.wait-=dt;
 if(ml_chassis_table.wait>0.f)return;
 ml_chassis_table.wait=.5f;
 ml_chassis_table.attempts++;
 const HfApi *api=HF_API(mod);
 MlChassisTableOwner owners[ML_CHASSIS_TABLE_SLOTS];
 const int have_owners=ml_registration_read_table(mod,owners);
 if(ml_chassis_table.attempts==1){
  const unsigned denied=ml_registration_read_log(mod,api->mod_id(mod),NULL);
  __atomic_store_n(&ml_chassis_table.confirmed,denied,__ATOMIC_RELEASE);
 }
 if(!have_owners){
  if(ml_chassis_table.attempts==5)
   api->log(mod,"EXOLAB REGISTRATION: unable to verify all 12 live chassis slots");
  return;
 }
 if(api->mods)for(unsigned i=0;i<128;i++){
  HfModInfo info={.size=sizeof info};
  if(!api->mods(mod,i,&info))break;
  if(info.loaded)ml_registration_read_log(mod,info.id,owners);
 }
 for(unsigned i=0;i<ML_CHASSIS_TABLE_SLOTS;i++){
  ml_chassis_table.owners[i]=owners[i];
  ml_chassis_table.kinds[i]=ml_chassis_owner_label(mod,owners[i].resource,ml_chassis_table.labels[i],ml_registration_names[i]);
  api->log(mod,"EXOLAB REGISTRATION: table 314 slot %u owner=%016llx %s",i+1u,
           (unsigned long long)owners[i].resource,ml_chassis_table.labels[i]);
 }
 __atomic_store_n(&ml_chassis_table.published,1u,__ATOMIC_RELEASE);
}
#endif
