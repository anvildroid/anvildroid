/* Switching schemes from inside Android: the library reader, the two-file
 * transaction, the Ctrl+Shift+Q hotkey and the list under the editor's title.
 * Host only, in a temporary directory; no Android, no desktop session.
 *
 *   keymap-scheme-switch --switch <generation> <runtime> <package> <id|"">
 * runs one switch in ./keymaps and prints "<result> <controls> <name>", so
 * the Python suite can check that the desktop side accepts what it wrote. */
#define KEYMAP_BASE "."
#define main lifecycle_main
#include "display-lifecycle.c"
#undef main
extern char *mkdtemp(char *);
extern int chdir(const char *);
extern int setenv(const char *,const char *,int);
extern int rmdir(const char *);
extern int printf(const char *,...);
#define RUNTIME "r-test"
#define PKG "org.test.app"
#define GEN "01234567890123456789012345678901"
#define ID_B "s-00000000000000000000000000000001"
#define ID_C "s-00000000000000000000000000000002"
#define HEADER "ANVIL_KEYMAP 1 " RUNTIME " " PKG
#define P_A HEADER " 1\n30 100 200 1\n"
#define P_A2 HEADER " 1\n30 111 222 1\n"
#define P_B HEADER " 1\n31 300 400 0\n"
#define P_C HEADER " 0\n"
#define J_A HEADER " 1\\n30 100 200 1\\n"
#define J_A2 HEADER " 1\\n30 111 222 1\\n"
#define J_B HEADER " 1\\n31 300 400 0\\n"
#define J_C HEADER " 0\\n"
#define NAME_B "Ranked \\u00e9\\\"x"
#define SHOWN_B "Ranked ?\"x"
#define HEAD "{\"version\":1,\"runtime\":\"" RUNTIME "\",\"package\":\"" PKG "\",\"selected\":\""
#define SCHEME(id,name,profile) "{\"id\":\"" id "\",\"name\":\"" name "\",\"profile\":\"" profile "\",\"reference\":null}"
#define LIBRARY(selected,a,b,c) HEAD selected "\",\"schemes\":[" SCHEME("default","Default",a) "," SCHEME(ID_B,NAME_B,b) "," SCHEME(ID_C,"Empty",c) "]}"
#define ACTIVE_FILE "keymaps/" PKG
#define LIBRARY_FILE "keymaps/.schemes-" PKG
static int leaked;
static void key(void *d,struct proxy *p,uint32_t a,uint32_t b,uint32_t k,uint32_t s) {
  (void)d;(void)p;(void)a;(void)b;(void)k;(void)s;++leaked;
}
static void put(const char *name,const char *text) {
  int fd=openat(-100,name,1|PROFILE_CREAT|01000,0600);assert(fd>=0);
  assert(write(fd,text,strlen(text))==(long)strlen(text));close(fd);
}
static const char *get(const char *name) {
  static char data[8][8192];static int turn;char *b=data[turn++%8];
  int fd=openat(-100,name,0);if(fd<0)return "";
  long n=read(fd,b,8191);close(fd);assert(n>=0);b[n]=0;return b;
}
static int exists(const char *name) {int fd=openat(-100,name,0);if(fd>=0)close(fd);return fd>=0;}
static int parses(const char *json,struct keymap_scheme_list *list) {
  return keymap_schemes_parse(json,(long)strlen(json),RUNTIME,PKG,list);
}
/* The text with its first `from` replaced by `to`. */
static const char *change(const char *text,const char *from,const char *to) {
  static char out[4][8192];static int turn;char *b=out[turn++%4];
  const char *at=strstr(text,from);assert(at);
  snprintf(b,8192,"%.*s%s%s",(int)(at-text),text,to,at+strlen(from));return b;
}
static void test_reader(void) {
  struct keymap_scheme_list list;const char *json=LIBRARY("default",J_A,J_B,J_C);char text[64];
  assert(parses(json,&list)&&list.count==3&&list.selected==0);
  assert(!strcmp(list.items[0].id,"default")&&!strcmp(list.items[1].id,ID_B)&&!strcmp(list.items[2].id,ID_C));
  /* Names are shown with the in-window font: anything else becomes '?'. */
  assert(!strcmp(list.items[0].name,"Default")&&!strcmp(list.items[1].name,SHOWN_B)&&!strcmp(list.items[2].name,"Empty"));
  assert(keymap_json_decode(json,list.items[2].profile,list.items[2].profile_end,text,sizeof(text),0)==(int)strlen(P_C)&&!strcmp(text,P_C));
  assert(parses(LIBRARY(ID_C,J_A,J_B,J_C),&list)&&list.selected==2);
  assert(keymap_scheme_index(&list,ID_B)==1&&keymap_scheme_index(&list,"s-ffffffffffffffffffffffffffffffff")==-1&&keymap_scheme_index(&list,"../x")==-1);
  /* Keys in any order, JSON whitespace, a reference object: still the same library. */
  const char *loose="{ \"schemes\" : [ {\"reference\":{\"width\":1920,\"height\":1080,\"orientation\":\"landscape\"},\"profile\":\"" J_B
    "\",\"name\":\"B\",\"id\":\"" ID_B "\"}, " SCHEME("default","Default",J_A) " ],\n \"selected\":\"" ID_B "\", \"package\":\"" PKG
    "\", \"runtime\":\"" RUNTIME "\", \"version\":1 }\n";
  assert(parses(loose,&list)&&list.count==2&&list.selected==0&&!strcmp(list.items[0].name,"B"));
  /* A surrogate pair and raw UTF-8 are one character each; 48 of them fit. */
  assert(parses(change(json,"Empty","\\ud83d\\ude00\xc3\xa9"),&list)&&!strcmp(list.items[2].name,"??"));
  char long_name[400]="",too_long[408]="";
  for(int i=0;i<48;++i)snprintf(long_name+strlen(long_name),sizeof(long_name)-strlen(long_name),"\\u00e9");
  snprintf(too_long,sizeof(too_long),"%sx",long_name);
  assert(parses(change(json,"Empty",long_name),&list)&&strlen(list.items[2].name)==48);
  assert(!parses(change(json,"Empty",too_long),&list));
  /* Scope, shape and ids: anything unexpected refuses the whole library. */
  assert(!keymap_schemes_parse(json,(long)strlen(json),"r-other",PKG,&list));
  assert(!keymap_schemes_parse(json,(long)strlen(json),RUNTIME,"org.other.app",&list));
  const char *bad[]={
    LIBRARY("s-ffffffffffffffffffffffffffffffff",J_A,J_B,J_C), /* selects nothing */
    LIBRARY("../../etc/passwd",J_A,J_B,J_C),
    LIBRARY("",J_A,J_B,J_C),
    HEAD ID_B "\",\"schemes\":[" SCHEME(ID_B,"B",J_B) "]}",      /* no Default */
    HEAD "default\",\"schemes\":[" SCHEME("default","A",J_A) "," SCHEME("default","B",J_B) "]}",
    HEAD "default\",\"schemes\":[]}",
    HEAD "default\",\"schemes\":[" SCHEME("default","",J_A) "]}", /* unnamed */
    HEAD "default\",\"schemes\":[" SCHEME("default","A",J_A) "," SCHEME("S-00000000000000000000000000000001","B",J_B) "]}",
    HEAD "default\",\"schemes\":[" SCHEME("default","A",J_A) "," SCHEME("s-0000000000000000000000000000001","B",J_B) "]}",
    HEAD "default\",\"schemes\":[" SCHEME("default","A",J_A) "," SCHEME("s-000000000000000000000000000000011","B",J_B) "]}",
    HEAD "default\",\"schemes\":[" SCHEME("default","A",J_A) "],\"extra\":1}",
    HEAD "default\",\"selected\":\"default\",\"schemes\":[" SCHEME("default","A",J_A) "]}",
    HEAD "default\",\"schemes\":[{\"id\":\"default\",\"name\":\"A\",\"profile\":\"" J_A "\"}]}", /* no reference */
    HEAD "default\",\"schemes\":[{\"id\":\"default\",\"id\":\"default\",\"name\":\"A\",\"profile\":\"" J_A "\",\"reference\":null}]}",
    HEAD "default\",\"schemes\":[" SCHEME("default","A\nB",J_A) "]}", /* raw control character */
    HEAD "default\",\"schemes\":[" SCHEME("default","A\\qB",J_A) "]}",
    HEAD "default\",\"schemes\":[" SCHEME("default","A\\u12",J_A) "]}",
    "[" SCHEME("default","A",J_A) "]","{}","","null"};
  for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);++i)assert(!parses(bad[i],&list));
  assert(!parses(change(json,"\"version\":1","\"version\":2"),&list)&&!parses(change(json,"\"version\":1","\"version\":1.0"),&list));
  assert(!parses(change(json,"\"version\":1","\"version\":10"),&list)&&!parses(change(json,"\"version\":1","\"version\":\"1\""),&list));
  assert(!parses(change(json,"]}","]}x"),&list)&&!parses(change(json,"]}","]}{}"),&list));
  /* Every truncation of a valid library is refused. */
  char cut[4096];
  for(size_t n=0;n<strlen(json);++n){memcpy(cut,json,n);cut[n]=0;assert(!keymap_schemes_parse(cut,(long)n,RUNTIME,PKG,&list));}
  /* Sixteen schemes at most. */
  char many[8192]=HEAD "default\",\"schemes\":[" SCHEME("default","A",J_A);
  for(int i=1;i<17;++i) {
    if(i==16){snprintf(many+strlen(many),sizeof(many)-strlen(many),"]}");assert(parses(many,&list)&&list.count==16);many[strlen(many)-2]=0;}
    snprintf(many+strlen(many),sizeof(many)-strlen(many),",{\"id\":\"s-%032d\",\"name\":\"N\",\"profile\":\"" J_C "\",\"reference\":null}",i);
  }
  snprintf(many+strlen(many),sizeof(many)-strlen(many),"]}");assert(!parses(many,&list));
}
static void test_rewrite(void) {
  struct keymap_scheme_list list;const char *json=LIBRARY("default",J_A,J_B,J_C);char out[4096],text[256];
  assert(parses(json,&list));
  /* Two splices and nothing else: the id, and the profile of the scheme left. */
  long n=keymap_schemes_rewrite(json,(long)strlen(json),&list,1,P_A2,(long)strlen(P_A2),out,sizeof(out)-1);
  assert(n>0);out[n]=0;assert(!strcmp(out,LIBRARY(ID_B,J_A2,J_B,J_C)));
  assert(!keymap_schemes_rewrite(json,(long)strlen(json),&list,0,P_A2,(long)strlen(P_A2),out,sizeof(out))); /* already selected */
  assert(!keymap_schemes_rewrite(json,(long)strlen(json),&list,3,P_A2,(long)strlen(P_A2),out,sizeof(out)));
  assert(!keymap_schemes_rewrite(json,(long)strlen(json),&list,-1,P_A2,(long)strlen(P_A2),out,sizeof(out)));
  assert(!keymap_schemes_rewrite(json,(long)strlen(json),&list,1,P_A2,(long)strlen(P_A2),out,(long)strlen(json)-4)); /* no room */
  assert(!keymap_schemes_rewrite(json,(long)strlen(json),&list,1,"caf\xc3\xa9\n",6,out,sizeof(out)));          /* not profile text */
  assert(!keymap_schemes_rewrite(json,(long)strlen(json),&list,1,"a\x01\n",3,out,sizeof(out)));
  /* Quotes, backslashes, tabs and CRs come back out as they went in. */
  const char *odd="a\"b\\c\td\r\n";
  n=keymap_schemes_rewrite(json,(long)strlen(json),&list,2,odd,(long)strlen(odd),out,sizeof(out)-1);
  assert(n>0);out[n]=0;assert(parses(out,&list)&&list.selected==2);
  assert(keymap_json_decode(out,list.items[0].profile,list.items[0].profile_end,text,sizeof(text),0)==(int)strlen(odd)&&!strcmp(text,odd));
  /* A library whose "selected" comes after the schemes is spliced the same way. */
  const char *loose="{\"schemes\":[" SCHEME(ID_B,"B",J_B) "," SCHEME("default","Default",J_A) "],\"selected\":\"" ID_B
    "\",\"package\":\"" PKG "\",\"runtime\":\"" RUNTIME "\",\"version\":1}";
  assert(parses(loose,&list)&&list.selected==0);
  n=keymap_schemes_rewrite(loose,(long)strlen(loose),&list,1,P_C,(long)strlen(P_C),out,sizeof(out)-1);
  assert(n>0);out[n]=0;
  assert(!strcmp(out,"{\"schemes\":[" SCHEME(ID_B,"B",J_C) "," SCHEME("default","Default",J_A) "],\"selected\":\"default"
    "\",\"package\":\"" PKG "\",\"runtime\":\"" RUNTIME "\",\"version\":1}"));
}
static int run(const char *want,struct keymap_model *m,char *name) {
  *m=(struct keymap_model){.selected=-1,.count=-1};name[0]=0;
  return keymap_scheme_switch(GEN,RUNTIME,PKG,want,m,name,KEYMAP_SCHEME_NAME_SIZE);
}
/* Result -2, and neither file nor the lock is left any different. */
static void refused(const char *active,const char *library,const char *want,int expect) {
  struct keymap_model m;char name[KEYMAP_SCHEME_NAME_SIZE];
  put(ACTIVE_FILE,active);put(LIBRARY_FILE,library);
  assert(run(want,&m,name)==expect&&m.count==-1&&!name[0]);
  assert(!strcmp(get(ACTIVE_FILE),active)&&!strcmp(get(LIBRARY_FILE),library)&&!exists("keymaps/.scheme-lock"));
}
static void test_transaction(void) {
  struct keymap_model m;char name[KEYMAP_SCHEME_NAME_SIZE];
  /* No library at all is the single Default scheme: nothing to switch to. */
  put(ACTIVE_FILE,P_A);
  assert(run("",&m,name)==0&&!strcmp(get(ACTIVE_FILE),P_A)&&!exists(LIBRARY_FILE)&&!exists("keymaps/.scheme-lock"));
  /* Next, in the library's order. The active profile was edited after the
   * library last saw it (P_A2): it is what the scheme left behind keeps. */
  put(ACTIVE_FILE,P_A2);put(LIBRARY_FILE,LIBRARY("default",J_A,J_B,J_C));
  assert(run("",&m,name)==1&&!strcmp(name,SHOWN_B)&&m.count==1&&m.points[0].key==31&&m.selected==-1);
  assert(!strcmp(get(ACTIVE_FILE),P_B)&&!strcmp(get(LIBRARY_FILE),LIBRARY(ID_B,J_A2,J_B,J_C)));
  assert(!exists("keymaps/.scheme-lock")); /* lock and journal are gone */
  assert(run("",&m,name)==1&&!strcmp(name,"Empty")&&m.count==0);
  assert(!strcmp(get(ACTIVE_FILE),P_C)&&!strcmp(get(LIBRARY_FILE),LIBRARY(ID_C,J_A2,J_B,J_C)));
  assert(run("",&m,name)==1&&!strcmp(name,"Default")&&m.count==1&&m.points[0].nx==111); /* wraps */
  assert(!strcmp(get(ACTIVE_FILE),P_A2)&&!strcmp(get(LIBRARY_FILE),LIBRARY("default",J_A2,J_B,J_C)));
  /* By id, as the editor's list asks. */
  assert(run(ID_C,&m,name)==1&&!strcmp(name,"Empty")&&!strcmp(get(ACTIVE_FILE),P_C));
  assert(run(ID_C,&m,name)==0&&!strcmp(get(LIBRARY_FILE),LIBRARY(ID_C,J_A2,J_B,J_C))); /* already there */
  assert(run("default",&m,name)==1&&!strcmp(get(ACTIVE_FILE),P_A2));
  /* A missing active profile is the empty one, and stays out of the way. */
  assert(!unlinkat(-100,ACTIVE_FILE,0));
  assert(run(ID_B,&m,name)==1&&!strcmp(get(ACTIVE_FILE),P_B)&&!strcmp(get(LIBRARY_FILE),LIBRARY(ID_B,J_C,J_B,J_C)));
  /* Only a scheme of this library can be named; never a path. */
  const char *library=LIBRARY("default",J_A,J_B,J_C);
  refused(P_A,library,"s-ffffffffffffffffffffffffffffffff",-2);
  refused(P_A,library,"../../../etc/passwd",-2);
  refused(P_A,library,".schemes-" PKG,-2);
  refused(P_A,library,"Empty",-2); /* a name is not an id */
  /* A stored profile that is not a profile of this app, a library that does
   * not parse, an active file that is not a profile: nothing is written. */
  refused(P_A,LIBRARY("default",J_A,"garbage\\n",J_C),"",-2);
  refused(P_A,LIBRARY("default",J_A,"ANVIL_KEYMAP 1 " RUNTIME " org.other.app 0\\n",J_C),"",-2);
  refused(P_A,LIBRARY("default",J_A,"ANVIL_KEYMAP 1 r-other " PKG " 0\\n",J_C),"",-2);
  refused(P_A,LIBRARY("default",J_A,J_B,J_C) "x","",-2);
  refused("corrupt\n",library,"",-2);
  refused(P_A,HEAD "default\",\"schemes\":[" SCHEME("default","Default",J_A) "]}","",0); /* one scheme */
  /* While the desktop app (or anything alive) holds the library: busy. */
  put(ACTIVE_FILE,P_A);put(LIBRARY_FILE,library);
  assert(keymap_scheme_lock(GEN));
  assert(run("",&m,name)==-1&&!strcmp(get(ACTIVE_FILE),P_A)&&!strcmp(get(LIBRARY_FILE),library)&&exists("keymaps/.scheme-lock"));
  keymap_scheme_unlock();assert(!exists("keymaps/.scheme-lock"));
  /* A lock left by a writer that no longer exists is taken over. */
  assert(!mkdir("keymaps/.scheme-lock",0700));put("keymaps/.scheme-lock/pid","2147483646 1 " GEN "\n");
  assert(run("",&m,name)==1&&!strcmp(get(ACTIVE_FILE),P_B)&&!exists("keymaps/.scheme-lock"));
  /* A dead writer's leftovers without "ready" replaced nothing, or everything:
   * they are removed as the host removes them, and the switch goes on. */
  put(ACTIVE_FILE,P_A);put(LIBRARY_FILE,library);
  assert(!mkdir("keymaps/.scheme-lock",0700));put("keymaps/.scheme-lock/pid","2147483646 1 " GEN "\n");
  put("keymaps/.scheme-lock/old-a",P_A);put("keymaps/.scheme-lock/new-a","half");put("keymaps/.scheme-lock/record",PKG " 1 1\n");
  assert(run("",&m,name)==1&&!strcmp(get(ACTIVE_FILE),P_B)&&!exists("keymaps/.scheme-lock"));
  /* ...but never one whose "ready" says files may be half replaced. */
  put(ACTIVE_FILE,P_A);put(LIBRARY_FILE,library);
  assert(!mkdir("keymaps/.scheme-lock",0700));put("keymaps/.scheme-lock/pid","2147483646 1 " GEN "\n");put("keymaps/.scheme-lock/ready","ready");
  assert(run("",&m,name)==-1&&!strcmp(get(ACTIVE_FILE),P_A)&&exists("keymaps/.scheme-lock/ready"));
  assert(!unlinkat(-100,"keymaps/.scheme-lock/ready",0)&&!unlinkat(-100,"keymaps/.scheme-lock/pid",0)&&!rmdir("keymaps/.scheme-lock"));
  assert(!unlinkat(-100,ACTIVE_FILE,0)&&!unlinkat(-100,LIBRARY_FILE,0));
}
static struct object app,keyboard,pointer;
static void tap(unsigned code) {keymap_key(&keyboard,0,1,1,code,1);keymap_key(&keyboard,0,1,1,code,0);}
/* Ctrl and Shift go down (the game sees them, as always), then Q. */
static void hotkey(void) {
  keymap_key(&keyboard,0,1,1,29,1);keymap_key(&keyboard,0,1,1,42,1);keyboard.keyboard_mods=5;
  int before=leaked;
  keymap_key(&keyboard,0,1,1,16,1);keymap_key(&keyboard,0,1,1,16,1);keymap_key(&keyboard,0,1,1,16,0);
  assert(leaked==before); /* the Q itself never reaches the app */
  keyboard.keyboard_mods=0;keymap_key(&keyboard,0,1,1,42,0);keymap_key(&keyboard,0,1,1,29,0);
}
static void test_hotkey(void) {
  static void(*listeners[])(void)={0,0,0,(void(*)(void))key};
  app=(struct object){.app=1,.app_id=PKG,.has_bounds=1,.bw=800,.bh=600};
  keyboard=(struct object){.keyboard_focus=&app,.listener=listeners};
  app.next=&keyboard;objects=&app;
  tasks[0]=(struct task){.id=7,.package=PKG,.width=800,.height=600};task_count=1;
  put(ACTIVE_FILE,P_A);put(LIBRARY_FILE,LIBRARY("default",J_A,J_B,J_C));
  keymap_io_poll();
  assert(app.hints&&app.hints->passive==1&&app.hints->model.count==1&&app.hints->model.points[0].key==30);
  /* A (key 30) is held and owns a contact when the hotkey arrives. */
  keymap_key(&keyboard,0,1,1,30,1);assert(!leaked&&(app.hints->active_keys[0]&(1u<<30)));
  map_count=1;map_points[0]=30;
  hotkey();
  assert(keymap_switch_task==7&&!strcmp(keymap_switch_package,PKG));
  assert(!map_count&&!app.hints->active_keys[0]); /* contact cancelled at once */
  assert(!strcmp(get(ACTIVE_FILE),P_A));          /* the disk waits for the IO thread */
  int seen=leaked;
  keymap_io_poll();
  assert(!keymap_switch_task&&app.hints->passive==1&&app.hints->model.count==1&&app.hints->model.points[0].key==31&&app.hints->task==7);
  assert(app.hints->notice_ticks>0&&!strcmp(app.hints->notice,"Controls: " SHOWN_B));
  assert(!strcmp(get(ACTIVE_FILE),P_B)&&!strcmp(get(LIBRARY_FILE),LIBRARY(ID_B,J_A,J_B,J_C))&&!exists("keymaps/.scheme-lock"));
  keymap_key(&keyboard,0,1,1,30,0);assert(leaked==seen); /* the held key's release is swallowed */
  /* The new mapping is live without a restart: S is a control now, A is not. */
  tap(31);assert(leaked==seen);
  tap(30);assert(leaked==seen+2);
  /* Next: a scheme with no controls. The layer only carries the message. */
  seen=leaked;hotkey();keymap_io_poll();
  assert(app.hints&&app.hints->passive==2&&!app.hints->model.count&&!app.hints->close_pending);
  assert(!strcmp(app.hints->notice,"Controls: Empty")&&!strcmp(get(ACTIVE_FILE),P_C));
  tap(31);assert(leaked==seen+6); /* Ctrl and Shift (4 events), then S unmapped */
  /* Next wraps round to the first scheme. */
  hotkey();keymap_io_poll();
  assert(app.hints->passive==1&&app.hints->model.points[0].key==30&&!strcmp(app.hints->notice,"Controls: Default"));
  assert(!strcmp(get(ACTIVE_FILE),P_A)&&!strcmp(get(LIBRARY_FILE),LIBRARY("default",J_A,J_B,J_C)));
  /* Not the hotkey: Q alone, Ctrl+Q, Shift+Q, Ctrl+Shift+Alt+Q all pass. */
  unsigned others[]={0,4,1,5|8,5|64};
  for(unsigned i=0;i<sizeof(others)/sizeof(*others);++i) {
    keyboard.keyboard_mods=others[i];seen=leaked;tap(16);
    assert(leaked==seen+2&&!keymap_switch_task);
  }
  keyboard.keyboard_mods=0;keymap_io_poll();assert(!strcmp(get(ACTIVE_FILE),P_A));
  /* Controls that use Ctrl or Shift keep the chord for the game. */
  {int kept=app.hints->model.points[0].key;const int mods[]={29,97,42,54};
   for(unsigned i=0;i<4;++i){app.hints->model.points[0].key=mods[i];keyboard.keyboard_mods=5;seen=leaked;tap(16);
     assert(leaked==seen+2&&!keymap_switch_task);}
   app.hints->model.points[0].key=kept;keyboard.keyboard_mods=0;}
  /* One scheme only: says so, changes nothing. */
  put(LIBRARY_FILE,HEAD "default\",\"schemes\":[" SCHEME("default","Default",J_A) "]}");
  hotkey();assert(keymap_switch_task==7);keymap_io_poll();
  assert(strstr(app.hints->notice,"Only one scheme")&&app.hints->model.points[0].key==30&&!strcmp(get(ACTIVE_FILE),P_A));
  assert(!unlinkat(-100,LIBRARY_FILE,0));
  hotkey();keymap_io_poll();assert(strstr(app.hints->notice,"Only one scheme"));
  /* A library that cannot be read, and one that is busy. */
  put(LIBRARY_FILE,"{broken");
  hotkey();keymap_io_poll();assert(strstr(app.hints->notice,"could not be read")&&!strcmp(get(ACTIVE_FILE),P_A));
  put(LIBRARY_FILE,LIBRARY("default",J_A,J_B,J_C));
  assert(keymap_scheme_lock(GEN));
  /* (the poll's own profile probe needs the lock too, so take it after) */
  keymap_scheme_unlock();hotkey();assert(keymap_scheme_lock(GEN));
  keymap_scheme_switch_poll(RUNTIME,GEN);keymap_scheme_unlock();
  assert(strstr(app.hints->notice,"in use")&&!strcmp(get(ACTIVE_FILE),P_A));
  /* A window whose task is unknown cannot switch. */
  task_count=0;hotkey();assert(!keymap_switch_task&&strstr(app.hints->notice,"cannot be switched"));
  task_count=1;
  /* Refused while the editor is open: the draft owns the active profile. */
  tap(60);keymap_io_poll();assert(app.overlay&&!app.overlay->testing);
  seen=leaked;hotkey();
  assert(!keymap_switch_task&&app.overlay->status_error&&strstr(app.overlay->status,"Save or cancel")&&leaked==seen);
  keymap_io_poll();assert(!strcmp(get(ACTIVE_FILE),P_A)&&!strcmp(get(LIBRARY_FILE),LIBRARY("default",J_A,J_B,J_C)));
  /* Even a request that slipped in before the editor opened is dropped. */
  keymap_switch_task=7;snprintf(keymap_switch_package,sizeof(keymap_switch_package),PKG);
  keymap_io_poll();assert(!keymap_switch_task&&!strcmp(get(ACTIVE_FILE),P_A));
  /* In Try the keys belong to the game under test; the hotkey does nothing. */
  app.overlay->testing=1;hotkey();assert(!keymap_switch_task);app.overlay->testing=0;
}
static void click(struct keymap_rect r) {
  assert(r.w>0&&r.h>0);pointer.csd_x=r.x+r.w/2;pointer.csd_y=r.y+r.h/2;
  keymap_overlay_button(&pointer,272,1);keymap_overlay_button(&pointer,272,0);
}
static struct keymap_rect scheme_row(struct keymap_overlay *f,int index) {
  if(!f->scheme_open)click(keymap_bar_layout(f,800).scheme);
  assert(f->scheme_open);
  struct keymap_scheme_menu g=keymap_scheme_menu_layout(f,800,600);
  assert(g.rows==f->schemes.count&&g.box.y>=28&&g.box.x>=0&&g.box.x+g.box.w<=800&&g.box.y+g.box.h<=600);
  return g.row[index];
}
/* "Editing: <scheme>" opens the app's schemes; picking one edits it. */
static void test_editor_list(void) {
  struct keymap_overlay *f=app.overlay;assert(f);
  pointer=(struct object){.overlay_focus=&app};
  f->piece.width=800;f->piece.height=600;
  assert(f->schemes.count==3&&f->schemes.selected==0&&!strcmp(f->scheme,"Default")&&!strcmp(f->schemes.name[1],SHOWN_B)&&!strcmp(f->schemes.id[2],ID_C));
  struct keymap_bar b=keymap_bar_layout(f,800);
  assert(b.scheme.w>60&&b.scheme.x+b.scheme.w<=b.undo.x&&keymap_canvas_hit_at(f,800,600,b.scheme.x+3,b.scheme.y+3)==39);
  click(b.scheme);assert(f->scheme_open);
  uint32_t *pixels=calloc(800*600,4);assert(pixels);keymap_editor_paint(pixels,800,600,f);
  struct keymap_scheme_menu g=keymap_scheme_menu_layout(f,800,600);
  assert(pixels[(g.row[0].y+3)*800+g.row[0].x+3]==0xff167cbb&&pixels[(g.row[1].y+3)*800+g.row[1].x+3]==0xff293748); /* the one being edited is marked */
  char hint[128];assert(strstr(keymap_editor_hint(f,hint,sizeof(hint)),"Pick the scheme"));
  /* Esc, the title again, a click elsewhere or a right-click only close it. */
  tap(1);assert(!f->scheme_open&&!f->close_pending&&!f->confirm_discard);
  click(b.scheme);click(b.scheme);assert(!f->scheme_open);
  click(b.scheme);click((struct keymap_rect){500,400,2,2});assert(!f->scheme_open&&!f->model.placing&&f->model.count==1);
  click(b.scheme);pointer.csd_x=500;pointer.csd_y=400;keymap_overlay_button(&pointer,273,1);keymap_overlay_button(&pointer,273,0);
  assert(!f->scheme_open&&!f->menu_open);
  click(scheme_row(f,0));assert(!f->scheme_open&&!f->scheme_switch&&!f->confirm_switch); /* the current one: nothing to do */
  /* An unchanged draft switches at once; input waits for the IO thread. */
  click(scheme_row(f,1));assert(!f->scheme_open&&f->scheme_switch==1&&!f->confirm_switch);
  assert(strstr(keymap_editor_hint(f,hint,sizeof(hint)),"Switching"));
  click(keymap_bar_layout(f,800).cancel);tap(1);tap(60);assert(!f->close_pending&&!f->confirm_discard&&f->scheme_switch==1);
  keymap_io_poll();
  assert(app.overlay==f&&!f->scheme_switch&&!f->close_pending&&f->schemes.selected==1&&!strcmp(f->scheme,SHOWN_B));
  assert(f->model.count==1&&f->model.points[0].key==31&&f->model.selected==-1&&!keymap_editor_dirty(f)&&!f->history);
  assert(!f->status_error&&!strcmp(f->status,"Now editing: " SHOWN_B));
  assert(!strcmp(get(ACTIVE_FILE),P_B)&&!strcmp(get(LIBRARY_FILE),LIBRARY(ID_B,J_A,J_B,J_C))&&!exists("keymaps/.scheme-lock"));
  assert(app.hints&&app.hints->model.points[0].key==31); /* what plays after Cancel is the scheme now active */
  assert(exists("keymap-editing")); /* still one edit session */
  /* A changed draft asks first. Stay keeps everything. */
  assert(keymap_add(&f->model,400,300,800,600));assert(keymap_assign(&f->model,44));f->model.selected=-1;
  assert(keymap_editor_dirty(f));
  struct keymap_model draft=f->model;
  click(scheme_row(f,2));assert(f->confirm_switch&&!f->scheme_switch);
  struct keymap_switch_confirm c=keymap_switch_confirm_layout(800,600);
  assert(c.save.w>=60&&c.save.x+c.save.w<=c.discard.x&&c.discard.x+c.discard.w<=c.keep.x&&c.keep.x+c.keep.w<=c.box.x+c.box.w);
  keymap_editor_paint(pixels,800,600,f);assert(pixels[(c.discard.y+4)*800+c.discard.x+20]==0xff8d3349);
  click(keymap_bar_layout(f,800).save);assert(!f->save_pending&&f->confirm_switch); /* modal */
  click(c.keep);assert(!f->confirm_switch&&!f->scheme_switch&&keymap_same_controls(&draft,&f->model));
  click(scheme_row(f,2));tap(1);assert(!f->confirm_switch&&!f->scheme_switch&&!f->close_pending); /* Esc stays too */
  keymap_io_poll();assert(f->schemes.selected==1&&!strcmp(get(ACTIVE_FILE),P_B));
  /* Discard: the scheme left behind keeps what was last saved. */
  click(scheme_row(f,2));click(c.discard);assert(!f->confirm_switch&&f->scheme_switch==1&&!f->scheme_save);
  keymap_io_poll();
  assert(f->schemes.selected==2&&!strcmp(f->scheme,"Empty")&&!f->model.count&&!keymap_editor_dirty(f));
  assert(!strcmp(get(ACTIVE_FILE),P_C)&&!strcmp(get(LIBRARY_FILE),LIBRARY(ID_C,J_A,J_B,J_C)));
  /* Save: the draft is written to its own scheme, then the other one opens. */
  assert(keymap_add(&f->model,400,300,800,600));assert(keymap_assign(&f->model,45));f->model.selected=-1;
  click(scheme_row(f,0));assert(f->confirm_switch);
  click(c.save);assert(f->scheme_switch==1&&f->scheme_save);
  keymap_io_poll();
  assert(f->schemes.selected==0&&!strcmp(f->scheme,"Default")&&f->model.count==1&&f->model.points[0].key==30&&!keymap_editor_dirty(f));
  assert(!strcmp(get(ACTIVE_FILE),P_A));
  struct keymap_scheme_list list;const char *library=get(LIBRARY_FILE);char stored[512];struct keymap_model kept;
  assert(parses(library,&list)&&list.selected==0);
  int size=keymap_json_decode(library,list.items[2].profile,list.items[2].profile_end,stored,sizeof(stored),0);
  assert(size>0&&keymap_profile_parse(stored,size,PKG,RUNTIME,&kept)&&kept.count==1&&kept.points[0].key==45);
  /* Enter answers Save. A draft that cannot be saved is explained instead. */
  f->model.points[0].nx=999;assert(keymap_editor_dirty(f));
  click(scheme_row(f,1));assert(f->confirm_switch);tap(28);assert(f->scheme_switch==1&&f->scheme_save);
  keymap_io_poll();assert(f->schemes.selected==1&&f->model.points[0].key==31);
  assert(parses(get(LIBRARY_FILE),&list)&&strstr(get(LIBRARY_FILE),"30 999 200 1"));
  assert(keymap_add(&f->model,400,300,800,600));f->model.selected=-1; /* no key */
  click(scheme_row(f,0));assert(f->confirm_switch);click(c.save);
  assert(!f->confirm_switch&&!f->scheme_switch&&f->status_error&&strstr(f->status,"has no key yet")&&f->model.selected==1);
  keymap_io_poll();assert(f->schemes.selected==1);
  f->binding_capture=0;f->model.selected=1;keymap_remove(&f->model);keymap_status_clear(f);f->model.error=0;
  /* A switch that fails says so and leaves the draft and the scheme alone. */
  put(LIBRARY_FILE,"{broken");
  f->scheme_target=0;f->scheme_save=0;f->scheme_switch=1;keymap_io_poll();
  assert(!f->scheme_switch&&f->status_error&&strstr(f->status,"Could not switch")&&f->schemes.selected==1&&f->model.points[0].key==31);
  put(LIBRARY_FILE,LIBRARY(ID_B,J_A,J_B,J_C));
  /* Without the list (library unreadable when the editor opened) the title is text. */
  struct keymap_scheme_names names=f->schemes;f->schemes.count=0;
  b=keymap_bar_layout(f,800);assert(!b.scheme.w&&b.title.w&&keymap_canvas_hit_at(f,800,600,b.title.x+3,b.title.y+3)==-1);
  f->scheme_open=1;assert(!keymap_scheme_menu_layout(f,800,600).box.w);f->scheme_open=0;
  f->schemes=names;
  /* Many schemes in a short window: the list scrolls and stays inside. */
  f->schemes.count=16;for(int i=3;i<16;++i){snprintf(f->schemes.name[i],sizeof(f->schemes.name[i]),"Scheme %d",i);snprintf(f->schemes.id[i],sizeof(f->schemes.id[i]),"s-%032d",i);}
  f->piece.height=300;f->scheme_open=1;f->scheme_scroll=0;
  g=keymap_scheme_menu_layout(f,800,300);
  assert(g.rows<16&&g.rows>=8&&g.box.y+g.box.h<=300&&g.note.y+g.note.h<=g.box.y+g.box.h);
  assert(keymap_overlay_axis(&pointer,0,256)&&f->scheme_scroll==1);
  for(int i=0;i<40;++i)keymap_overlay_axis(&pointer,0,256);
  g=keymap_scheme_menu_layout(f,800,300);assert(g.scroll==16-g.rows&&keymap_canvas_hit_at(f,800,300,g.row[g.rows-1].x+3,g.row[g.rows-1].y+3)==915);
  keymap_editor_paint(pixels,800,300,f);
  f->scheme_open=0;f->schemes=names;f->piece.height=600;
  /* Saving after a switch saves the scheme now being edited. */
  f->model.points[0].ny=777;click(keymap_bar_layout(f,800).save);assert(f->save_pending);
  keymap_io_poll();assert(f->close_pending&&f->close_result==2);
  assert(strstr(get(ACTIVE_FILE),"31 300 777 0"));
  keymap_overlay_destroy(&app);keymap_io_poll();assert(!exists("keymap-editing"));
  free(pixels);
}
int main(int argc,char **argv) {
  if(argc==6&&!strcmp(argv[1],"--switch")) {
    struct keymap_model m={.selected=-1};char name[KEYMAP_SCHEME_NAME_SIZE]="";
    int result=keymap_scheme_switch(argv[2],argv[3],argv[4],argv[5],&m,name,sizeof(name));
    printf("%d %d %s\n",result,result==1?m.count:-1,name);
    return 0;
  }
  char path[]="/tmp/anvil-scheme-switch-XXXXXX";assert(mkdtemp(path));assert(!chdir(path));
  setenv("ANVILDROID_RUNTIME_ID",RUNTIME,1);
  setenv("ANVILDROID_RUNTIME_GENERATION",GEN,1);
  assert(!mkdir("keymaps",0700));
  test_reader();
  test_rewrite();
  test_transaction();
  setup();wl_display_connect(0);
  test_hotkey();
  test_editor_list();
  keymap_hints_destroy(&app);objects=0;
  unlinkat(-100,"keymap-scheme-protocol",0);unlinkat(-100,"keymap-reply",0);
  assert(!unlinkat(-100,ACTIVE_FILE,0)&&!unlinkat(-100,LIBRARY_FILE,0));
  assert(!rmdir("keymaps"));assert(!chdir("/tmp"));assert(!rmdir(path));
  const char message[]="Keymap scheme switch: PASS\n";
  assert(write(1,message,sizeof(message)-1)==sizeof(message)-1);
  return 0;
}
