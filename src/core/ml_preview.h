/* Optional third-party equipment thumbnails: uncompressed, 24/32-bit Windows
 * BMP with dimensions up to 128 x 128. Only scanned from trusted installed
 * mod folders, never absolute paths or traversal paths. Loaded on game thread;
 * image_create is called lazily inside overlay draw, per documented SDK17. */
#ifndef ML_PREVIEW_H
#define ML_PREVIEW_H
#define ML_PREVIEW_PIXELS 128
#define ML_PREVIEW_BYTES (ML_PREVIEW_PIXELS*ML_PREVIEW_PIXELS*4)
#define ML_PREVIEW_BMP_LIMIT (54+ML_PREVIEW_BYTES+256)
static uint8_t ml_preview_rgba[ML_EQUIPMENT][ML_PREVIEW_BYTES];
static uint8_t ml_preview_file[ML_PREVIEW_BMP_LIMIT];
static uint16_t ml_preview_w[ML_EQUIPMENT],ml_preview_h[ML_EQUIPMENT];
static HfImage*ml_preview_tex[ML_EQUIPMENT];
static uint16_t ml_preview_u16(const uint8_t*p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t ml_preview_u32(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int ml_preview_safe(const char*s){
 if(!s||!s[0]||s[0]=='\\'||s[0]=='/')return 0;
 for(int i=0;s[i]&&i<94;i++){
  if(s[i]==':'||s[i]=='*'||s[i]=='?'||s[i]=='|'||s[i]=='<'||s[i]=='>')return 0;
  if(s[i]=='.'&&s[i+1]=='.')return 0;
  if(s[i]=='\\')return 0;
 }
 return ml_str_len(s)<94;
}
static void ml_preview_load(HfMod*mod){
 const HfApi*a=HF_API(mod);int total=0;
 for(int i=0;i<g_equip_count;i++){
  const MlEquipment*e=&g_equip[i];
  if(!e->source_folder[0]||!ml_preview_safe(e->preview_bmp))continue;
  char path[ML_PATH];ml_copy(path,sizeof path,e->source_folder);
  if(ml_str_len(path)+ml_str_len(e->preview_bmp)>ML_PATH-3)continue;
  ml_cat(path,sizeof path,"\\");ml_cat(path,sizeof path,e->preview_bmp);
  void*handle=CreateFileA(path,ML_FILE_READ,ML_FILE_SHARE_READ,0,ML_OPEN_EXISTING,ML_FILE_NORMAL,0);
  if(handle==ML_INVALID_HANDLE)continue;
  unsigned long got=0;int ok=ReadFile(handle,ml_preview_file,ML_PREVIEW_BMP_LIMIT,&got,0);
  CloseHandle(handle);if(!ok||got<54||got>=ML_PREVIEW_BMP_LIMIT)continue;
  const uint8_t *bmp=ml_preview_file;
  if(bmp[0]!='B'||bmp[1]!='M'||ml_preview_u32(bmp+30)!=0||ml_preview_u32(bmp+14)<40)continue;
  uint32_t off=ml_preview_u32(bmp+10),width=ml_preview_u32(bmp+18);
  int32_t height=(int32_t)ml_preview_u32(bmp+22);
  int flip=height>0;uint32_t h=(uint32_t)(height>0?height:-height);
  uint16_t bpp=ml_preview_u16(bmp+28);
  if(ml_preview_u16(bmp+26)!=1||(bpp!=24&&bpp!=32)||!width||!h||
     width>ML_PREVIEW_PIXELS||h>ML_PREVIEW_PIXELS)continue;
  uint32_t stride=((width*bpp+31u)/32u)*4u;
  if(off>=got||stride*h>got-off)continue;
  uint8_t*out=ml_preview_rgba[i];
  for(uint32_t y=0;y<h;y++){
   const uint8_t*src=bmp+off+(flip?h-1u-y:y)*stride;
   for(uint32_t x=0;x<width;x++){
    const uint8_t*p=src+x*(bpp/8u);
    uint8_t*dst=out+(y*width+x)*4u;
    dst[0]=p[2];dst[1]=p[1];dst[2]=p[0];dst[3]=255;
   }
  }
  ml_preview_w[i]=(uint16_t)width;ml_preview_h[i]=(uint16_t)h;total++;
 }
 a->log(mod,"EXOLAB PREVIEW: loaded %d optional equipment BMP thumbnails",total);
}
static void ml_preview_draw(const HfDraw*d,int idx,float x,float y,float w,float h){
 if(idx<0||idx>=g_equip_count||!ml_preview_w[idx])return;
 if(!ml_preview_tex[idx]&&d->image_create)
  ml_preview_tex[idx]=d->image_create(ml_preview_w[idx],ml_preview_h[idx],ml_preview_rgba[idx]);
 if(ml_preview_tex[idx]&&d->image){
  HfRect r={x,y,x+w,y+h};d->image(ml_preview_tex[idx],&r,NULL,HF_RGBA(255,255,255,255));
 }
}
#endif
