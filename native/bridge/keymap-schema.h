/* SPDX-License-Identifier: MIT
 * Original bounded native keymap wire codec. No automatic file migration.
 *
 * V5 is V4 (the same 31-field rows) followed by one or more extra lines:
 *   hints <percent>       at most once, first; 10-100, no leading zero
 *   label <index> <hex>   index of a row, strictly increasing; the label as
 *                         2-24 lower-case hex digits, each byte ASCII 32-126
 * Extra lines are exact: single spaces, LF only, nothing else. A V5 file with
 * no extra line is refused, and so is an extra line in a V1-V4 file. Hex keeps
 * the label out of the line grammar entirely (no spaces, no "END", no
 * escapes). A profile with no label and the default opacity is written as V4,
 * so builds that predate V5 keep reading it; they refuse "5" as an unknown
 * version rather than misread it. */
#ifndef ANVIL_KEYMAP_SCHEMA_H
#define ANVIL_KEYMAP_SCHEMA_H
#define KEYMAP_V4_FIELDS 31
static int keymap_profile_row(const char **cursor,int values[KEYMAP_V4_FIELDS],int fields) {
  const char *s=*cursor;
  for(int i=0;i<fields;++i) {
    while(*s==' '||*s=='\t')++s;
    int value=0,digits=0;
    while(*s>='0'&&*s<='9') {
      if(++digits>15 || value>(65535-(*s-'0'))/10)return 0;
      value=value*10+(*s++-'0');
    }
    if(!digits||(*s!=' '&&*s!='\t'&&*s!='\r'&&*s!='\n'))return 0;
    values[i]=value;
  }
  while(*s==' '||*s=='\t')++s;
  if(*s=='\r')++s;
  if(*s++!='\n')return 0;
  *cursor=s;return 1;
}
static int keymap_profile_word(const char **cursor,const char *word) {
  const char *s=*cursor;
  while(*word)if(*s++!=*word++)return 0;
  *cursor=s;return 1;
}
static int keymap_profile_hex(char c) {
  return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;
}
/* The lines after the rows of a V5 profile, up to the terminating NUL. */
static int keymap_profile_extras(const char *s,struct keymap_model *m) {
  int lines=0,last=-1;
  while(*s) {
    if(!lines&&keymap_profile_word(&s,"hints ")) {
      int value=0,digits=0;
      if(*s<'1'||*s>'9')return 0;
      while(*s>='0'&&*s<='9') {
        if(++digits>3)return 0;
        value=value*10+(*s++-'0');
      }
      if(value<KEYMAP_HINT_OPACITY_MIN||value>KEYMAP_HINT_OPACITY_DEFAULT)return 0;
      m->hint_opacity=value==KEYMAP_HINT_OPACITY_DEFAULT?0:value;
    } else if(keymap_profile_word(&s,"label ")) {
      int index=0,length=0;char text[KEYMAP_LABEL_MAX+1]={0};
      if(*s=='0')++s;
      else {
        if(*s<'1'||*s>'9')return 0;
        index=*s++-'0';
        if(*s>='0'&&*s<='9')index=index*10+(*s++-'0');
      }
      if(*s++!=' '||index<=last||index>=m->count)return 0;
      while(*s!='\n') {
        int high=keymap_profile_hex(s[0]),low=high<0?-1:keymap_profile_hex(s[1]);
        if(low<0||length==KEYMAP_LABEL_MAX||high*16+low<32||high*16+low>126)return 0;
        text[length++]=(char)(high*16+low);s+=2;
      }
      if(!length||!keymap_point_set_text(&m->points[index],text))return 0;
      last=index;
    } else return 0;
    if(*s++!='\n')return 0;
    ++lines;
  }
  return lines>0;
}
static int keymap_profile_parse(const char *bytes,int length,const char *pkg,const char *runtime,struct keymap_model *m) {
  if(length<1||length>KEYMAP_PROFILE_LIMIT||bytes[length])return 0;
  for(int i=0;i<length;++i)if(!bytes[i])return 0;
  if(length<14||memcmp(bytes,"ANVIL_KEYMAP",12)||(bytes[12]!=' '&&bytes[12]!='\t'))return 0;
  int header_end=0;while(bytes[header_end]&&bytes[header_end]!='\n')++header_end;
  if(!bytes[header_end])return 0;
  for(int i=0;i<header_end;++i) {
    unsigned char c=(unsigned char)bytes[i];
    if(c=='\r'&&i==header_end-1)continue;
    if(c!='\t'&&(c<32||c>126))return 0;
  }
  char r[129],p[241],version[16],count_text[16];int used=0;
  if(sscanf(bytes,"ANVIL_KEYMAP %15s %128s %240s %15s%n",version,r,p,count_text,&used)!=4||
     !used||used>header_end||strcmp(r,runtime)||strcmp(p,pkg))return 0;
  int extended=!strcmp(version,"5");
  int fields=!strcmp(version,"1")?4:!strcmp(version,"2")?9:!strcmp(version,"3")?19:!strcmp(version,"4")||extended?31:0;
  int count=keymap_number(count_text,KEYMAP_POINTS);
  if(!fields||count<0)return 0;
  struct keymap_model parsed={.count=count,.selected=-1};const char *cursor=bytes+used;
  while(*cursor==' '||*cursor=='\t')++cursor;
  if(*cursor=='\r')++cursor;
  if(*cursor++!='\n')return 0;
  for(int i=0;i<count;++i) {
    int v[KEYMAP_V4_FIELDS]={0};if(!keymap_profile_row(&cursor,v,fields))return 0;
    if(fields<19&&v[4]>KEYMAP_AIM)return 0;
    if(fields==19&&v[4]>KEYMAP_LOOK)return 0;
    parsed.points[i]=(struct keymap_point){.key=v[0],.nx=v[1],.ny=v[2],.hold=v[3],.kind=v[4],
      .ex=v[5],.ey=v[6],.duration=v[7],.repeats=v[8],.source=v[9],.end_mode=v[10],.radius=v[11],
      .ramp_ms=v[12],.look_width=v[13],.look_height=v[14],.sensitivity_x=v[15],.sensitivity_y=v[16],
      .invert_y=v[17],.activation=v[18],.up_key=v[19],.left_key=v[20],.down_key=v[21],.right_key=v[22],
      .walk_key=v[23],.walk_radius=v[24],.suspend_key=v[25],.drag_shot=v[26],.skill_mode=v[27],
      .cancel_key=v[28],.cancel_x=v[29],.cancel_y=v[30]};
  }
  if(extended&&!keymap_profile_extras(cursor,&parsed))return 0;
  if((!extended&&cursor-bytes!=length)||!keymap_valid(&parsed,1))return 0;
  *m=parsed;return 1;
}
static int keymap_profile_format(char *data,size_t capacity,const char *pkg,const char *runtime,const struct keymap_model *m) {
  if(!keymap_valid(m,1))return 0;
  int used=snprintf(data,capacity,"ANVIL_KEYMAP %d %s %s %d\n",keymap_model_extended(m)?5:4,runtime,pkg,m->count);
  if(used<0||(size_t)used>=capacity)return 0;
  for(int i=0;i<m->count;++i) {
    const struct keymap_point *p=&m->points[i];
    int n=snprintf(data+used,capacity-(size_t)used,
      "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
      p->key,p->nx,p->ny,p->hold,p->kind,p->ex,p->ey,p->duration,p->repeats,p->source,p->end_mode,p->radius,
      p->ramp_ms,p->look_width,p->look_height,p->sensitivity_x,p->sensitivity_y,p->invert_y,p->activation,
      p->up_key,p->left_key,p->down_key,p->right_key,p->walk_key,p->walk_radius,p->suspend_key,
      p->drag_shot,p->skill_mode,p->cancel_key,p->cancel_x,p->cancel_y);
    if(n<0||(size_t)n>=capacity-(size_t)used)return 0;
    used+=n;
  }
  if(keymap_model_hint_opacity(m)!=KEYMAP_HINT_OPACITY_DEFAULT) {
    int n=snprintf(data+used,capacity-(size_t)used,"hints %d\n",keymap_model_hint_opacity(m));
    if(n<0||(size_t)n>=capacity-(size_t)used)return 0;
    used+=n;
  }
  for(int i=0;i<m->count;++i) {
    const char *text=m->points[i].label;char hex[KEYMAP_LABEL_MAX*2+1];int length=0;
    if(!text[0])continue;
    for(;text[length];++length) {
      hex[length*2]="0123456789abcdef"[(unsigned char)text[length]>>4];
      hex[length*2+1]="0123456789abcdef"[text[length]&15];
    }
    hex[length*2]=0;
    int n=snprintf(data+used,capacity-(size_t)used,"label %d %s\n",i,hex);
    if(n<0||(size_t)n>=capacity-(size_t)used)return 0;
    used+=n;
  }
  return used<=KEYMAP_PROFILE_LIMIT?used:0;
}
#endif
