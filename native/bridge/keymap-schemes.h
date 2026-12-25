/* SPDX-License-Identifier: MIT
 * The scheme library of one app, as the bridge needs it to switch schemes
 * while a game runs. The desktop app keeps every scheme of a package in a JSON
 * sidecar next to the active profile (services/runtime-keymap.py):
 *
 *   {"version":1,"runtime":R,"package":P,"selected":ID,
 *    "schemes":[{"id":ID,"name":TEXT,"profile":TEXT,"reference":null|{..}},..]}
 *
 * The file is untrusted text. This reader accepts exactly that shape (keys in
 * any order, each once, JSON whitespace between tokens) and nothing else; a
 * file it does not understand is never rewritten. A switch changes two
 * things only, by splicing the original bytes: the "selected" id, and the
 * stored profile of the scheme that was selected, which receives the active
 * profile (the active file is the truth for the selected scheme). */
#ifndef ANVIL_KEYMAP_SCHEMES_H
#define ANVIL_KEYMAP_SCHEMES_H
#define KEYMAP_SCHEME_LIMIT 16
#define KEYMAP_SCHEME_META_LIMIT 400000
#define KEYMAP_SCHEME_ID_SIZE 36
#define KEYMAP_SCHEME_NAME_SIZE 49
struct keymap_scheme {
  char id[KEYMAP_SCHEME_ID_SIZE], name[KEYMAP_SCHEME_NAME_SIZE];
  long profile, profile_end; /* raw JSON string content, between the quotes */
};
struct keymap_scheme_list {
  int count, selected;
  long selected_at, selected_end;
  struct keymap_scheme items[KEYMAP_SCHEME_LIMIT];
};
/* What the editor keeps of it: ids to ask for, names to show. */
struct keymap_scheme_names {
  int count, selected;
  char id[KEYMAP_SCHEME_LIMIT][KEYMAP_SCHEME_ID_SIZE];
  char name[KEYMAP_SCHEME_LIMIT][KEYMAP_SCHEME_NAME_SIZE];
};
struct keymap_json { const char *s; long n, i; };
static void keymap_json_space(struct keymap_json *j) {
  while(j->i<j->n&&(j->s[j->i]==' '||j->s[j->i]=='\t'||j->s[j->i]=='\n'||j->s[j->i]=='\r'))++j->i;
}
static int keymap_json_char(struct keymap_json *j,char c) {
  keymap_json_space(j);
  if(j->i<j->n&&j->s[j->i]==c){++j->i;return 1;}
  return 0;
}
static int keymap_json_hex(char c) {
  return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;
}
/* A JSON string; start/end bound its raw content. Escapes are checked here. */
static int keymap_json_string(struct keymap_json *j,long *start,long *end) {
  keymap_json_space(j);
  if(j->i>=j->n||j->s[j->i]!='"')return 0;
  *start=++j->i;
  while(j->i<j->n&&j->s[j->i]!='"') {
    unsigned char c=(unsigned char)j->s[j->i++];
    if(c<32)return 0;
    if(c!='\\')continue;
    if(j->i>=j->n)return 0;
    char e=j->s[j->i++];
    if(e=='u') {
      if(j->n-j->i<4)return 0;
      for(int k=0;k<4;++k)if(keymap_json_hex(j->s[j->i++])<0)return 0;
    } else if(e!='"'&&e!='\\'&&e!='/'&&e!='b'&&e!='f'&&e!='n'&&e!='r'&&e!='t')return 0;
  }
  if(j->i>=j->n)return 0;
  *end=j->i++;
  return 1;
}
static int keymap_json_unit(const char *s) {
  return keymap_json_hex(s[0])<<12|keymap_json_hex(s[1])<<8|keymap_json_hex(s[2])<<4|keymap_json_hex(s[3]);
}
/* Decodes a checked string. Exact mode (ids, profiles) admits printable ASCII
 * plus tab, CR and LF and fails on anything else. Display mode (names) turns
 * every other code point into one '?'. Returns the length, or -1. */
static int keymap_json_decode(const char *s,long start,long end,char *out,int size,int display) {
  int used=0;
  for(long i=start;i<end;) {
    unsigned char c=(unsigned char)s[i++];int code=c;
    if(c=='\\') {
      char e=s[i++];
      if(e=='u') {
        code=keymap_json_unit(s+i);i+=4;
        /* A surrogate pair is one character. */
        if(code>=0xd800&&code<0xdc00&&end-i>=6&&s[i]=='\\'&&s[i+1]=='u') {
          int low=keymap_json_unit(s+i+2);
          if(low>=0xdc00&&low<0xe000){i+=6;code=0x10000;}
        }
      } else code=e=='n'?'\n':e=='r'?'\r':e=='t'?'\t':e=='b'?8:e=='f'?12:e;
    } else if(c>=0x80) {
      if(!display)return -1;
      if((c&0xc0)==0x80)continue; /* rest of a UTF-8 sequence already counted */
      code=0x10000;
    }
    int plain=code>=32&&code<=126;
    if(!display&&!plain&&code!='\n'&&code!='\r'&&code!='\t')return -1;
    if(used>=size-1)return -1;
    out[used++]=plain||!display?(char)code:'?';
  }
  out[used]=0;
  return used;
}
/* Any JSON value, skipped; nesting is bounded. */
static int keymap_json_skip(struct keymap_json *j,int depth) {
  long a,b;
  keymap_json_space(j);
  if(j->i>=j->n||depth>4)return 0;
  char c=j->s[j->i];
  if(c=='"')return keymap_json_string(j,&a,&b);
  if(c=='{'||c=='[') {
    char close=c=='{'?'}':']';
    ++j->i;
    if(keymap_json_char(j,close))return 1;
    do {
      if(c=='{'&&(!keymap_json_string(j,&a,&b)||!keymap_json_char(j,':')))return 0;
      if(!keymap_json_skip(j,depth+1))return 0;
    } while(keymap_json_char(j,','));
    return keymap_json_char(j,close);
  }
  long from=j->i;
  while(j->i<j->n&&((j->s[j->i]>='0'&&j->s[j->i]<='9')||(j->s[j->i]>='a'&&j->s[j->i]<='z')||
        j->s[j->i]=='-'||j->s[j->i]=='+'||j->s[j->i]=='.'||j->s[j->i]=='E'))++j->i;
  return j->i>from;
}
static int keymap_json_key(struct keymap_json *j,char *out,int size) {
  long a,b;
  return keymap_json_string(j,&a,&b)&&keymap_json_decode(j->s,a,b,out,size,0)>0&&keymap_json_char(j,':');
}
static int keymap_scheme_id_valid(const char *id) {
  if(!strcmp(id,"default"))return 1;
  if(id[0]!='s'||id[1]!='-')return 0;
  for(int i=2;i<34;++i)if(!((id[i]>='0'&&id[i]<='9')||(id[i]>='a'&&id[i]<='f')))return 0;
  return !id[34];
}
static int keymap_scheme_parse_one(struct keymap_json *j,struct keymap_scheme *out) {
  unsigned seen=0;char key[16];long a,b;
  if(!keymap_json_char(j,'{'))return 0;
  do {
    if(!keymap_json_key(j,key,sizeof(key)))return 0;
    unsigned bit=!strcmp(key,"id")?1:!strcmp(key,"name")?2:!strcmp(key,"profile")?4:!strcmp(key,"reference")?8:0;
    if(!bit||(seen&bit))return 0;
    seen|=bit;
    if(bit==8){if(!keymap_json_skip(j,0))return 0;continue;}
    if(!keymap_json_string(j,&a,&b))return 0;
    if(bit==1&&(keymap_json_decode(j->s,a,b,out->id,sizeof(out->id),0)<1||!keymap_scheme_id_valid(out->id)))return 0;
    if(bit==2&&keymap_json_decode(j->s,a,b,out->name,sizeof(out->name),1)<1)return 0;
    if(bit==4){out->profile=a;out->profile_end=b;}
  } while(keymap_json_char(j,','));
  return seen==15&&keymap_json_char(j,'}');
}
static int keymap_schemes_parse(const char *json,long length,const char *runtime,const char *pkg,
                                struct keymap_scheme_list *out) {
  struct keymap_json j={json,length,0};unsigned seen=0;
  char key[16],text[256],selected[KEYMAP_SCHEME_ID_SIZE]="";long a,b;
  *out=(struct keymap_scheme_list){.selected=-1};
  if(!json||length<2||length>KEYMAP_SCHEME_META_LIMIT||!keymap_json_char(&j,'{'))return 0;
  do {
    if(!keymap_json_key(&j,key,sizeof(key)))return 0;
    unsigned bit=!strcmp(key,"version")?1:!strcmp(key,"runtime")?2:!strcmp(key,"package")?4:
      !strcmp(key,"selected")?8:!strcmp(key,"schemes")?16:0;
    if(!bit||(seen&bit))return 0;
    seen|=bit;
    if(bit==1) {
      keymap_json_space(&j);
      if(j.i>=j.n||j.s[j.i]!='1')return 0;
      ++j.i;
      /* Only the integer 1: "1.0", "10" and "1e0" are something else. */
      if(j.i<j.n&&((j.s[j.i]>='0'&&j.s[j.i]<='9')||j.s[j.i]=='.'||j.s[j.i]=='e'||j.s[j.i]=='E'))return 0;
    } else if(bit==16) {
      if(!keymap_json_char(&j,'['))return 0;
      do {
        if(out->count==KEYMAP_SCHEME_LIMIT||!keymap_scheme_parse_one(&j,&out->items[out->count]))return 0;
        for(int i=0;i<out->count;++i)if(!strcmp(out->items[i].id,out->items[out->count].id))return 0;
        ++out->count;
      } while(keymap_json_char(&j,','));
      if(!keymap_json_char(&j,']'))return 0;
    } else {
      if(!keymap_json_string(&j,&a,&b))return 0;
      if(bit==8) {
        if(keymap_json_decode(json,a,b,selected,sizeof(selected),0)<1||!keymap_scheme_id_valid(selected))return 0;
        out->selected_at=a;out->selected_end=b;
      } else if(keymap_json_decode(json,a,b,text,sizeof(text),0)<1||strcmp(text,bit==2?runtime:pkg))return 0;
    }
  } while(keymap_json_char(&j,','));
  if(!keymap_json_char(&j,'}'))return 0;
  keymap_json_space(&j);
  if(j.i!=j.n||seen!=31)return 0;
  int has_default=0;
  for(int i=0;i<out->count;++i) {
    if(!strcmp(out->items[i].id,"default"))has_default=1;
    if(!strcmp(out->items[i].id,selected))out->selected=i;
  }
  return has_default&&out->selected>=0;
}
static int keymap_scheme_index(const struct keymap_scheme_list *list,const char *id) {
  for(int i=0;i<list->count;++i)if(!strcmp(list->items[i].id,id))return i;
  return -1;
}
/* The sidecar after a switch to `target`. `active` is the active profile as
 * it is on disk; it becomes the stored profile of the scheme left behind.
 * Returns the new length, or 0 when it cannot be written. */
static long keymap_schemes_rewrite(const char *json,long length,const struct keymap_scheme_list *list,int target,
                                   const char *active,long active_length,char *out,long capacity) {
  if(target<0||target>=list->count||list->selected<0||target==list->selected)return 0;
  const struct keymap_scheme *old=&list->items[list->selected];
  int id_first=list->selected_at<old->profile;
  long cut[2][2]={{list->selected_at,list->selected_end},{old->profile,old->profile_end}};
  if(!id_first){cut[0][0]=old->profile;cut[0][1]=old->profile_end;cut[1][0]=list->selected_at;cut[1][1]=list->selected_end;}
  if(cut[0][0]<0||cut[0][1]<cut[0][0]||cut[1][0]<cut[0][1]||cut[1][1]<cut[1][0]||cut[1][1]>length)return 0;
  long used=0,from=0;
  for(int part=0;part<2;++part) {
    for(long i=from;i<cut[part][0];++i){if(used>=capacity)return 0;out[used++]=json[i];}
    if((part==0)==id_first) {
      for(const char *c=list->items[target].id;*c;++c){if(used>=capacity)return 0;out[used++]=*c;}
    } else for(long i=0;i<active_length;++i) {
      unsigned char c=(unsigned char)active[i];
      char escape=c=='"'||c=='\\'?(char)c:c=='\n'?'n':c=='\r'?'r':c=='\t'?'t':0;
      if(!escape&&(c<32||c>126))return 0;
      if(used+2>capacity)return 0;
      if(escape)out[used++]='\\';
      out[used++]=escape?escape:(char)c;
    }
    from=cut[part][1];
  }
  for(long i=from;i<length;++i){if(used>=capacity)return 0;out[used++]=json[i];}
  return used<=KEYMAP_SCHEME_META_LIMIT?used:0;
}
#endif
