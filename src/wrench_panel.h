/* Compact per-target snapshot. Render thread never dereferences vehicle records. */
typedef struct MwLine {uint32_t hp,max,name,slot,zone;} MwLine;
typedef struct MwPanel {unsigned count;MwLine lines[6*39];} MwPanel;
static MwPanel mw_panel,mw_stage;
static unsigned char mw_busy;
extern unsigned exolab_wrench_zones(HfMod*,uint32_t,unsigned,MwLine*);
extern const char *exolab_wrench_name(uint32_t);
static void mw_publish(HfMod *mod,unsigned id){
 mw_stage.count=0;
 if(id){
  mw_stage.count=exolab_wrench_zones(mod,id,0,mw_stage.lines);
  const HfApi *api=HF_API(mod);
  const HfMountManager *mounts=hf_global_MountManager(mod);
  uintptr_t records;
  uint32_t index,children[5];
  if(mw_stage.count && mounts && exolab_component_index(api,(uintptr_t)mounts+0x20,id,&index) &&
     !api->read((uintptr_t)&mounts->records,&records,8) && records &&
     !api->read(records+24ull*index,children,sizeof children)){
   for(unsigned i=0;i<5;i++){
    if(!children[i] || children[i]==UINT32_MAX || children[i]==id)continue;
    unsigned j=0;while(j<i && children[j]!=children[i])j++;
    if(j==i)mw_stage.count+=exolab_wrench_zones(mod,children[i],i+1,mw_stage.lines+mw_stage.count);
   }
  }
 }
 if(!__atomic_test_and_set(&mw_busy,__ATOMIC_ACQUIRE)){
  mw_panel=mw_stage;
  __atomic_clear(&mw_busy,__ATOMIC_RELEASE);
 }
}
static char *mw_number(char *p,unsigned n){
 if(n>=10)p=mw_number(p,n/10);
 *p++='0'+n%10;*p=0;return p;
}
static char *mw_label(char *p,const char *s){while(*s)*p++=*s++;*p=0;return p;}
static int mw_draw(const HfDraw *d){
 static MwPanel frame;
 if(__atomic_test_and_set(&mw_busy,__ATOMIC_ACQUIRE))return 1;
 frame=mw_panel;
 __atomic_clear(&mw_busy,__ATOMIC_RELEASE);
 if(!frame.count)return 0;
 unsigned rows=(unsigned)(d->height*.66f/18.f);
 if(rows<10)rows=10;
 unsigned columns=(frame.count+rows-1)/rows;
 rows=(frame.count+columns-1)/columns;
 float width=246.f,spacing=18.f;
 float scale=d->width*.92f/(width*columns);
 if(scale>1.f)scale=1.f;
 float left=d->width*.5f+72.f;
 if(left+width*columns*scale>d->width-12)left=d->width-12-width*columns*scale;
 float top=d->height*.5f-rows*spacing*.5f;
 d->rect(left,top-28,left+width*columns*scale,top+rows*spacing+5,HF_RGBA(10,18,24,226),HF_RGBA(118,159,165,175),1);
 d->text(left+9,top-21,"MONKEY WRENCH   /   VEHICLE HP",13,HF_FACE_TITLE,HF_ALIGN_LEFT,HF_RGBA(124,230,205,255));
 for(unsigned i=0;i<frame.count;i++){
  MwLine line=frame.lines[i];
  char label[56]={0},value[32]={0},*p=label;
  const char *name=exolab_wrench_name(line.name);
  if(line.slot){p=mw_label(p,"Mount ");p=mw_number(p,line.slot);p=mw_label(p,"  ");}
  if(!line.zone){if(!line.slot)mw_label(p,"Hull");}
  else if(name && !line.slot)mw_label(p,name);
  else mw_number(mw_label(p,"Zone "),line.zone);
  mw_number(mw_label(mw_number(value,line.hp)," / "),line.max);
  float x=left+(i/rows)*width*scale,y=top+(i%rows)*spacing;
  HfColour color=line.hp==0?HF_RGBA(255,103,90,255):line.hp<line.max?HF_RGBA(255,202,95,255):HF_RGBA(122,224,190,255);
  d->text(x+8*scale,y,label,13*scale,HF_FACE_BODY,HF_ALIGN_LEFT,HF_RGBA(233,239,243,255));
  d->text(x+(width-9)*scale,y,value,13*scale,HF_FACE_BODY,HF_ALIGN_RIGHT,color);
 }
 return 1;
}
