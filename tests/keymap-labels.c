/* Labels per control and the hint opacity: model helpers, the V5 wire format
 * and its storage. Host only, no Android. */
#include "../native/bridge/bridge.c"
#include <assert.h>
extern char *mkdtemp(char *);
extern int rmdir(const char *);
int __android_log_print(int l,const char*t,const char*f,...){(void)l;(void)t;(void)f;return 0;}
#define ROW_A "30 100 200 0 0 0 0 50 1 0 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
#define ROW_B "57 300 400 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
#define V5 "ANVIL_KEYMAP 5 r-one com.game.test 2\n" ROW_A ROW_B
static int parses(const char *text,struct keymap_model *m) {
  return keymap_profile_parse(text,(int)strlen(text),"com.game.test","r-one",m);
}
int main(void){
  struct keymap_model m={.count=2,.selected=-1},loaded;
  m.points[0]=(struct keymap_point){.key=30,.nx=100,.ny=200,.duration=50,.repeats=1,.end_mode=KEYMAP_END_RELEASE};
  m.points[1]=(struct keymap_point){.key=57,.nx=300,.ny=400,.hold=1};
  assert(sizeof(struct keymap_point)==31*sizeof(int)+KEYMAP_LABEL_SIZE); /* no padding */
  assert(keymap_valid(&m,1)&&!keymap_model_extended(&m));
  /* Defaults: no label, the opacity every profile had before. */
  assert(!strcmp(keymap_model_label(&m,0),"")&&!strcmp(keymap_point_text(&m.points[1]),""));
  assert(!strcmp(keymap_model_label(&m,-1),"")&&!strcmp(keymap_model_label(&m,2),""));
  assert(keymap_model_hint_opacity(&m)==100&&m.hint_opacity==0);
  /* An unlabelled default profile is still written as V4, byte for byte. */
  char wire[KEYMAP_PROFILE_LIMIT+1];
  int size=keymap_profile_format(wire,sizeof(wire),"com.game.test","r-one",&m);
  assert(size>0&&!strcmp(wire,"ANVIL_KEYMAP 4 r-one com.game.test 2\n" ROW_A ROW_B));

  /* Setting labels: 12 printable ASCII characters at most. */
  assert(keymap_model_set_label(&m,0,"Jump")&&m.dirty==1&&!strcmp(keymap_model_label(&m,0),"Jump"));
  m.dirty=0;assert(keymap_model_set_label(&m,0,"Jump")&&m.dirty==0); /* unchanged */
  assert(keymap_model_set_label(&m,1,"Reload 12345")&&m.dirty==1);  /* exactly 12 */
  assert(!keymap_model_set_label(&m,1,"Reload 123456")&&!strcmp(keymap_model_label(&m,1),"Reload 12345"));
  const char *refused[]={"a\nb","tab\there","caf\xc3\xa9","\x7f","\x1b[31m","\x80"};
  for(unsigned i=0;i<sizeof(refused)/sizeof(*refused);++i) {
    assert(!keymap_model_set_label(&m,1,refused[i]));assert(keymap_label_length(refused[i])==-1);
    assert(!strcmp(keymap_model_label(&m,1),"Reload 12345"));
  }
  assert(!keymap_model_set_label(&m,2,"x")&&!keymap_model_set_label(&m,-1,"x")&&!keymap_model_set_label(0,0,"x"));
  assert(keymap_label_length("")==0&&keymap_label_length(" ~")==2&&keymap_label_length(0)==-1);
  /* A shorter label leaves no bytes of the longer one behind: memcmp stays exact. */
  struct keymap_point clean=m.points[1];assert(keymap_point_set_text(&clean,"R"));
  for(int i=1;i<KEYMAP_LABEL_SIZE;++i)assert(!clean.label[i]);
  assert(keymap_point_set_text(&clean,0)&&!clean.label[0]);
  /* A point whose buffer was corrupted is invalid and reads as unlabelled. */
  struct keymap_model broken=m;memset(broken.points[0].label,'A',KEYMAP_LABEL_SIZE);
  assert(!keymap_valid(&broken,1)&&!strcmp(keymap_model_label(&broken,0),""));
  broken=m;broken.points[0].label[2]=7;assert(!keymap_valid(&broken,1));
  broken=m;broken.points[0].label[8]='x';assert(!keymap_valid(&broken,1)); /* text after the terminator */
  assert(!keymap_profile_format(wire,sizeof(wire),"com.game.test","r-one",&broken));

  /* Hint opacity: 10-100, 100 is the default and is not stored. */
  m.dirty=0;
  assert(!keymap_model_set_hint_opacity(&m,9)&&!keymap_model_set_hint_opacity(&m,101)&&!keymap_model_set_hint_opacity(&m,0));
  assert(!keymap_model_set_hint_opacity(&m,-50)&&keymap_model_hint_opacity(&m)==100&&!m.dirty);
  assert(keymap_model_set_hint_opacity(&m,100)&&!m.dirty&&m.hint_opacity==0);
  assert(keymap_model_set_hint_opacity(&m,60)&&m.dirty&&keymap_model_hint_opacity(&m)==60);
  broken=m;broken.hint_opacity=5;assert(!keymap_valid(&broken,1)&&keymap_model_hint_opacity(&broken)==100);
  broken.hint_opacity=101;assert(!keymap_valid(&broken,1));
  broken.hint_opacity=100;assert(keymap_valid(&broken,1)&&keymap_model_hint_opacity(&broken)==100);
  /* 100 draws the pixel that was always drawn; lower values scale all four
   * premultiplied channels. */
  assert(keymap_hint_pixel(0x70355c70,100)==0x70355c70&&keymap_hint_pixel(0xff8de8ff,100)==0xff8de8ff);
  assert(keymap_hint_pixel(0xff8de8ff,50)==0x80477480&&keymap_hint_pixel(0xc8640000,10)==0x140a0000);
  assert(keymap_hint_pixel(0xff000000,0)==keymap_hint_pixel(0xff000000,10)&&keymap_hint_pixel(0x12345678,250)==0x12345678);
  for(int percent=10;percent<=100;++percent) {
    uint32_t pixel=keymap_hint_pixel(0x70355c70,percent);
    assert((pixel>>24)>=((pixel>>16)&255)&&(pixel>>24)>=((pixel>>8)&255)&&(pixel>>24)>=(pixel&255));
  }

  /* The wire format: V5 only when needed, labels in hex, in row order. */
  size=keymap_profile_format(wire,sizeof(wire),"com.game.test","r-one",&m);
  assert(size>0&&!strcmp(wire,V5 "hints 60\nlabel 0 4a756d70\nlabel 1 52656c6f6164203132333435\n"));
  assert(keymap_profile_parse(wire,size,"com.game.test","r-one",&loaded));
  assert(keymap_model_same(&m,&loaded)&&!memcmp(m.points,loaded.points,sizeof(m.points)));
  assert(!strcmp(keymap_model_label(&loaded,0),"Jump")&&keymap_model_hint_opacity(&loaded)==60);
  /* Labels follow their control when another is removed, and a new one has none. */
  loaded.selected=0;keymap_remove(&loaded);
  assert(loaded.count==1&&!strcmp(keymap_model_label(&loaded,0),"Reload 12345"));
  assert(keymap_add(&loaded,10,10,800,600)&&!strcmp(keymap_model_label(&loaded,1),""));
  assert(!keymap_model_same(&m,&loaded));
  keymap_set_kind(&loaded.points[0],KEYMAP_SWIPE);assert(!strcmp(keymap_model_label(&loaded,0),"Reload 12345"));
  /* Each feature alone. */
  struct keymap_model only=m;assert(keymap_model_set_hint_opacity(&only,100));assert(keymap_model_set_label(&only,0,""));
  size=keymap_profile_format(wire,sizeof(wire),"com.game.test","r-one",&only);
  assert(size>0&&!strcmp(wire,V5 "label 1 52656c6f6164203132333435\n"));
  assert(!keymap_model_same(&m,&only));
  assert(keymap_model_set_label(&only,1,0)&&keymap_model_set_hint_opacity(&only,10));
  size=keymap_profile_format(wire,sizeof(wire),"com.game.test","r-one",&only);
  assert(size>0&&!strcmp(wire,V5 "hints 10\n")&&parses(wire,&loaded)&&keymap_model_hint_opacity(&loaded)==10);
  assert(keymap_model_set_hint_opacity(&only,100));
  size=keymap_profile_format(wire,sizeof(wire),"com.game.test","r-one",&only);
  assert(size>0&&!strncmp(wire,"ANVIL_KEYMAP 4 ",15));
  /* Characters that matter to HTML or a shell are stored and returned as data. */
  assert(keymap_model_set_label(&only,0,"<b>&\"';$(x)"));
  size=keymap_profile_format(wire,sizeof(wire),"com.game.test","r-one",&only);
  assert(size>0&&!strcmp(wire,V5 "label 0 3c623e2622273b24287829\n"));
  assert(parses(wire,&loaded)&&!strcmp(keymap_model_label(&loaded,0),"<b>&\"';$(x)"));

  /* Accepted spellings a writer never produces but the grammar allows. */
  assert(parses(V5 "hints 100\n",&loaded)&&loaded.hint_opacity==0&&keymap_model_hint_opacity(&loaded)==100);
  assert(parses(V5 "label 1 20\n",&loaded)&&!strcmp(keymap_model_label(&loaded,1)," "));
  assert(parses("ANVIL_KEYMAP 5 r-one com.game.test 0\nhints 99\n",&loaded)&&loaded.count==0);
  const char *bad[]={
    V5,                                         /* V5 needs an extra line */
    "ANVIL_KEYMAP 5 r-one com.game.test 0\n",
    "ANVIL_KEYMAP 4 r-one com.game.test 2\n" ROW_A ROW_B "hints 60\n",
    "ANVIL_KEYMAP 4 r-one com.game.test 2\n" ROW_A ROW_B "label 0 41\n",
    "ANVIL_KEYMAP 6 r-one com.game.test 2\n" ROW_A ROW_B "hints 60\n",
    "ANVIL_KEYMAP 5 r-one com.game.test 0\nlabel 0 41\n",
    V5 "hints 9\n", V5 "hints 101\n", V5 "hints 0\n", V5 "hints 050\n", V5 "hints 1000\n", V5 "hints\n", V5 "hints \n",
    V5 "hints 60 \n", V5 "hints  60\n", V5 " hints 60\n", V5 "hints\t60\n", V5 "hints 60\r\n", V5 "hints 60", V5 "hints -60\n",
    V5 "hints 60\nhints 60\n", V5 "label 0 41\nhints 60\n", V5 "hints 60\n\n", V5 "\nhints 60\n",
    V5 "label 2 41\n", V5 "label 64 41\n", V5 "label 00 41\n", V5 "label 01 41\n", V5 "label -1 41\n", V5 "label 100 41\n",
    V5 "label 0 41\nlabel 0 42\n", V5 "label 1 41\nlabel 0 42\n",
    V5 "label 0\n", V5 "label 0 \n", V5 "label 0 4\n", V5 "label 0 414\n", V5 "label 0 4A\n", V5 "label 0 4g\n",
    V5 "label 0 1f\n", V5 "label 0 7f\n", V5 "label 0 0a\n", V5 "label 0 00\n", V5 "label 0 c3a9\n", V5 "label 0 ff\n",
    V5 "label 0 41414141414141414141414141\n", V5 "label 0 41 \n", V5 "label 0 41 42\n", V5 "label  0 41\n",
    V5 "label 0  41\n", V5 "label 0 41\r\n", V5 "label 0 41", V5 "label 0 Jump\n", V5 "LABEL 0 41\n", V5 "name 0 41\n",
    V5 "label 0 41\nEND\n", V5 ROW_A, V5 "label 0 41\n" ROW_A,
    "ANVIL_KEYMAP 5 r-one com.game.test 2\n" ROW_A "label 0 41\n" ROW_B,
    "ANVIL_KEYMAP 5 r-one com.game.test 2\n" ROW_A ROW_A "label 0 41\n",  /* rows still validated */
    "ANVIL_KEYMAP 5 r-one com.game.test 1\n30 100 200 1\nlabel 0 41\n"    /* V5 rows have 31 fields */
  };
  for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);++i) {
    struct keymap_model before={.count=7,.selected=3},probe=before;
    assert(!parses(bad[i],&probe));
    assert(probe.count==7&&probe.selected==3); /* a refused file leaves the model alone */
  }
  /* The largest profile still fits: 64 controls, each with a 12-character label. */
  struct keymap_model full={.count=64,.selected=-1};
  for(int i=0;i<64;++i) {
    full.points[i]=(struct keymap_point){.key=100+i,.nx=65535,.ny=65535,.kind=KEYMAP_SWIPE,.ex=65535,.ey=65535,.duration=5000,.repeats=20};
    assert(keymap_model_set_label(&full,i,"~~~~~~~~~~~~"));
  }
  assert(keymap_model_set_hint_opacity(&full,10)&&keymap_valid(&full,1));
  size=keymap_profile_format(wire,sizeof(wire),"com.game.test","r-one",&full);
  assert(size>0&&size<=KEYMAP_PROFILE_LIMIT&&keymap_profile_parse(wire,size,"com.game.test","r-one",&loaded));
  assert(keymap_model_same(&full,&loaded)&&!strcmp(keymap_model_label(&loaded,63),"~~~~~~~~~~~~"));
  wire[size-1]=' ';assert(!keymap_profile_parse(wire,size,"com.game.test","r-one",&loaded));
  wire[size-1]='\n';assert(!keymap_profile_parse(wire,size-1,"com.game.test","r-one",&loaded)); /* length must match */
  char small[64];assert(!keymap_profile_format(small,sizeof(small),"com.game.test","r-one",&m));

  /* Storage: saved as V5, loaded back, and an old file is not rewritten on load. */
  char path[]="/tmp/anvil-keymap-labels-XXXXXX";assert(mkdtemp(path));
  int dir=open(path,PROFILE_DIRECTORY|PROFILE_NOFOLLOW);assert(dir>=0);
  assert(keymap_save(dir,"com.game.test","r-one",&m));
  assert(keymap_load(dir,"com.game.test","r-one",&loaded)==1&&keymap_model_same(&m,&loaded));
  int fd=openat(dir,"com.game.test",PROFILE_NOFOLLOW);char saved[512]={0};assert(fd>=0);
  assert(read(fd,saved,sizeof(saved)-1)>0);close(fd);
  assert(!strcmp(saved,V5 "hints 60\nlabel 0 4a756d70\nlabel 1 52656c6f6164203132333435\n"));
  /* Clearing both features writes V4 again, readable by older builds. */
  assert(keymap_model_set_label(&m,0,"")&&keymap_model_set_label(&m,1,"")&&keymap_model_set_hint_opacity(&m,100));
  assert(keymap_save(dir,"com.game.test","r-one",&m));
  fd=openat(dir,"com.game.test",PROFILE_NOFOLLOW);memset(saved,0,sizeof(saved));assert(fd>=0);
  assert(read(fd,saved,sizeof(saved)-1)>0);close(fd);
  assert(!strcmp(saved,"ANVIL_KEYMAP 4 r-one com.game.test 2\n" ROW_A ROW_B));
  assert(!unlinkat(dir,"com.game.test",0));close(dir);assert(!rmdir(path));
  return 0;
}
