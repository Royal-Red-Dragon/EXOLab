#ifndef ML_JSON_H
#define ML_JSON_H
/* Small bounded read-only JSON tree parser. Strict nesting, no allocation.
 * String values are returned verbatim except escaped sequences remain escaped;
 * manifest IDs/names with backslashes are rejected by the caller. */
#define MLJ_TOK 4096
#define MLJ_DEPTH 24
#define MLJ_STR 1
#define MLJ_OBJ 2
#define MLJ_ARR 3
#define MLJ_PRIM 4
typedef struct MlJTok {int type,start,len,next;} MlJTok;
typedef struct MlJDoc {const char *text;int len,pos,n,err;MlJTok tok[MLJ_TOK];} MlJDoc;
static void mlj_ws(MlJDoc*d){while(d->pos<d->len&&(d->text[d->pos]==' '||d->text[d->pos]=='\n'||d->text[d->pos]=='\r'||d->text[d->pos]=='\t'))d->pos++;}
static int mlj_parse_value(MlJDoc*d,int depth){
 if(d->err||depth>MLJ_DEPTH||d->n>=MLJ_TOK){d->err=1;return -1;}
 mlj_ws(d);if(d->pos>=d->len){d->err=1;return -1;}
 int id=d->n++,start=d->pos;
 MlJTok*t=&d->tok[id];t->start=start;t->len=0;t->next=0;
 char c=d->text[d->pos];
 if(c=='"'){
  t->type=MLJ_STR;d->pos++;t->start=d->pos;
  while(d->pos<d->len){c=d->text[d->pos++];
   if(c=='"'){t->len=d->pos-1-t->start;t->next=d->n;return id;}
   if(c=='\\'){if(d->pos>=d->len){d->err=1;break;}d->pos++;}
   else if((unsigned char)c<32){d->err=1;break;}
  }
  d->err=1;return -1;
 }
 if(c=='{'||c=='['){
  t->type=c=='{'?MLJ_OBJ:MLJ_ARR;char end=c=='{'?'}':']';d->pos++;
  mlj_ws(d);if(d->pos<d->len&&d->text[d->pos]==end){d->pos++;t->len=d->pos-start;t->next=d->n;return id;}
  int count=0;
  for(;;){
   if(++count>2048){d->err=1;return -1;}
   if(c=='{'){
    int key=mlj_parse_value(d,depth+1);
    if(key<0||d->tok[key].type!=MLJ_STR){d->err=1;return -1;}
    mlj_ws(d);if(d->pos>=d->len||d->text[d->pos++]!=':'){d->err=1;return -1;}
   }
   if(mlj_parse_value(d,depth+1)<0)return -1;
   mlj_ws(d);if(d->pos>=d->len){d->err=1;return -1;}
   char delim=d->text[d->pos++];
   if(delim==end)break;
   if(delim!=','){d->err=1;return -1;}
  }
  t->len=d->pos-start;t->next=d->n;return id;
 }
 t->type=MLJ_PRIM;
 while(d->pos<d->len){c=d->text[d->pos];
  if(c==','||c=='}'||c==']'||c==' '||c=='\n'||c=='\r'||c=='\t')break;
  d->pos++;
 }
 if(d->pos==start){d->err=1;return -1;}
 t->len=d->pos-start;t->next=d->n;return id;
}
static int mlj_parse(MlJDoc*d,const char*str,int size){
 d->text=str;d->len=size;d->pos=d->n=d->err=0;
 if(mlj_parse_value(d,0)<0)return 0;
 mlj_ws(d);return !d->err&&d->pos==d->len;
}
static int mlj_same(const MlJDoc*d,int t,const char*str){
 if(t<0||t>=d->n||d->tok[t].type!=MLJ_STR)return 0;
 int n=d->tok[t].len,i=0;for(;str[i]&&i<n;i++)if(d->text[d->tok[t].start+i]!=str[i])return 0;
 return !str[i]&&i==n;
}
static int mlj_get(const MlJDoc*d,int object,const char*key){
 if(object<0||object>=d->n||d->tok[object].type!=MLJ_OBJ)return -1;
 int i=object+1,end=d->tok[object].next;
 while(i<end){int v=i+1;if(mlj_same(d,i,key))return v;
  if(v>=d->n||d->tok[v].next<=v)return -1;
  i=d->tok[v].next;
 }
 return -1;
}
static void mlj_string(const MlJDoc*d,int t,char*out,int capacity){
 if(capacity<=0)return;out[0]=0;
 if(t<0||t>=d->n||d->tok[t].type!=MLJ_STR)return;
 int n=d->tok[t].len;if(n>=capacity)n=capacity-1;
 for(int i=0;i<n;i++){char c=d->text[d->tok[t].start+i];
  if(c=='\\'){out[0]=0;return;}out[i]=c;
 }
 out[n]=0;
}
#endif
