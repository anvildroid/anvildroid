#define socket test_socket
#define connect test_connect
#define send test_send
#define recv test_recv
#define getsockopt test_getsockopt
#define syscall test_syscall
#include "../native/bridge/bridge.c"
#undef syscall
#include <assert.h>
#include <string.h>
#include <stdarg.h>
extern long syscall(long, ...);
static int packets, unavailable, packet_size;
static unsigned char last[32];
static unsigned char sequence[4096][32];
static long sequence_time[4096];
static int sequence_count;
/* A settable monotonic clock: contact timing is checked without sleeping. */
static long fake_ms;
long test_syscall(long number,...) {
  va_list list;va_start(list,number);
  long a=va_arg(list,long),b=va_arg(list,long),c=va_arg(list,long);va_end(list);
  if(number==228&&fake_ms) {
    struct {long sec,nsec;} *stamp=(void *)b;
    stamp->sec=fake_ms/1000;stamp->nsec=fake_ms%1000*1000000;return 0;
  }
  return syscall(number,a,b,c);
}
int __android_log_print(int l,const char*t,const char*f,...){(void)l;(void)t;(void)f;return 0;}
static const char *test_fake_touch="";
int __system_property_get(const char *key,char *value) {
  if(strstr(key,"fake_touch"))return snprintf(value,92,"%s",test_fake_touch);
  return snprintf(value,128,"%d",strstr(key,"width")?1984:1164);
}
int test_socket(int domain,int type,int protocol){(void)domain;(void)type;(void)protocol;return 999;}
int test_getsockopt(int fd,int level,int name,void *value,unsigned *size) {
  (void)fd;(void)level;assert(name==17&&*size==12);
  int *peer=value;peer[0]=123;peer[1]=2000;peer[2]=2000;return 0;
}
int test_connect(int fd,const void *address,unsigned length) {
  (void)fd;
  const char *p=address;
  assert(length==2+1+strlen("scrcpy_00000000"));
  assert(!p[2]&&!memcmp(p+3,"scrcpy_00000000",length-3));
  return unavailable?-1:0;
}
long test_recv(int fd,void *data,size_t size,int flags) {
  (void)fd;(void)flags;assert(size==1);*(char*)data=0;return 1;
}
long test_send(int fd,const void *data,size_t size,int flags) {
  (void)fd;(void)flags;assert(size==32||size==21);memcpy(last,data,size);if(sequence_count<4096){memset(sequence[sequence_count],0,32);sequence_time[sequence_count]=fake_ms;memcpy(sequence[sequence_count++],data,size);}packet_size=(int)size;++packets;return unavailable==2?(long)size-1:(long)size;
}
static void keyboard_leave(void *data,struct proxy *proxy,uint32_t serial,struct proxy *surface) {
  (void)data;(void)proxy;(void)serial;(void)surface;
}
/* Issue 30: a held mouse finger and keyboard Taps are independent pointers.
 * The mouse contact keeps one id from press to release, every Tap lasts its
 * authored duration, and nothing sends ACTION_CANCEL. */
static int count_action(int from,int action,int pointer) {
  int n=0;
  for(int i=from;i<sequence_count;++i)if(sequence[i][0]==2&&sequence[i][1]==action&&sequence[i][9]==pointer&&!sequence[i][2])++n;
  return n;
}
static void taps_last(int from,int pointer,int duration,int expected) {
  long down=-1;int taps=0;
  for(int i=from;i<sequence_count;++i) {
    if(sequence[i][0]!=2||sequence[i][9]!=pointer||sequence[i][2])continue;
    if(sequence[i][1]==0){assert(down<0);down=sequence_time[i];}
    if(sequence[i][1]==1){assert(down>=0&&sequence_time[i]-down>=duration);down=-1;++taps;}
  }
  assert(down<0&&taps==expected);
}
static void held_mouse_with_taps(int full) {
  scrcpy_mapping_cancel();memset(map_held,0,sizeof(map_held));
  memset(map_mouse_latched,0,sizeof(map_mouse_latched));map_fd=-1;unavailable=0;
  static const struct interface surface_i={.name="wl_surface"},subsurface_i={.name="wl_subsurface"};
  struct proxy root={&surface_i},child={&surface_i},sub_proxy={&subsurface_i};
  struct object s={.app=1,.has_bounds=1,.app_id="org.test",.p=&root};
  struct object layer={.p=&child};
  /* The app's own layer starts at the task origin. */
  struct object sublayer={.p=&sub_proxy,.protocol_name="wl_subsurface",.surface=&layer,.parent=&s,.x=760,.y=154};
  struct object keyboard={.keyboard_focus=&s};
  struct object pointer={.pointer_surface=&root};
  s.viewport=&s;scale_has_viewporter=1;absolute_pointer_enabled=0;
  s.next=&sublayer;sublayer.next=&layer;layer.next=&keyboard;keyboard.next=&pointer;objects=&s;
  tasks[0]=(struct task){.id=5,.x=760,.y=154,.width=464,.height=824,.package="org.test"};task_count=1;
  int32_t ax=860*256,ay=354*256,bx=900*256,by=400*256; /* task pixels 100,200 then 140,246 */
  int32_t cx=140*256,cy=246*256; /* the second point again, relative to the layer */
  if(full) {
    /* 1984x1164 canvas shown at half size: window pixels are canvas/2. */
    s.app=0;s.full_ui=1;s.app_id="Waydroid";s.viewport=0;
    s.full_canvas_w=1984;s.full_canvas_h=1164;s.full_w=992;s.full_h=582;
    tasks[1]=(struct task){.id=1,.package="com.android.launcher3",.width=1984,.height=1164};task_count=2;
    ax=430*256;ay=177*256;bx=450*256;by=200*256;cx=70*256;cy=123*256;
    /* Without a profile or a listed app the canvas mouse stays Android's. */
    assert(!absolute_pointer_update(&pointer,ax*2,ay*2,1)&&!absolute_pointer_button(&pointer,272,1));
    absolute_pointer_button(&pointer,272,0);assert(!map_count&&!map_mouse_latched[0]);
  }
  struct keymap_overlay h={.passive=1,.task=5,.package="org.test",.model={.count=2,.points={
    {.key=2,.nx=10000,.ny=60000,.kind=KEYMAP_BASIC,.end_mode=KEYMAP_END_RELEASE,.duration=50},
    {.key=3,.nx=20000,.ny=60000,.kind=KEYMAP_BASIC,.end_mode=KEYMAP_END_RELEASE,.duration=50}}}};
  s.hints=&h;test_fake_touch="org.test";
  int from=sequence_count;fake_ms=100000;
#define MOVE(x,y) do{int32_t mx=(x),my=(y);pointer.csd_x=mx/256;pointer.csd_y=my/256;\
    mx=full_ui_input(pointer.pointer_surface,mx,0);my=full_ui_input(pointer.pointer_surface,my,1);\
    assert(absolute_pointer_update(&pointer,mx,my,1));}while(0)
  MOVE(ax,ay);
  assert(absolute_pointer_button(&pointer,272,1)&&map_count==1);
  int mouse=last[9];
  assert(last[1]==0&&last[13]==(unsigned char)(760+100)&&last[17]==(unsigned char)(154+200));
  scrcpy_mapping_tick();
  fake_ms+=20;MOVE(bx,by);assert(last[1]==2&&last[9]==mouse);
  assert(last[12]==(760+140)>>8&&last[13]==(unsigned char)(760+140)&&last[17]==(unsigned char)(154+246));
  /* Key 1 goes down 5 ms before the poll that serves the long-held mouse. */
  fake_ms+=25;assert(scrcpy_mapping_key(&s,&h,2,1)&&map_count==2);
  int tap=last[9];assert(tap!=mouse&&last[1]==0);
  fake_ms+=5;scrcpy_mapping_tick();assert(map_count==2);
  fake_ms+=10;assert(scrcpy_mapping_key(&s,&h,2,0)&&map_count==2); /* released at 15 ms */
  fake_ms+=40;scrcpy_mapping_tick();assert(map_count==1);
  /* Key 2, pressed for 5 ms only, while the mouse keeps moving. */
  fake_ms+=10;assert(scrcpy_mapping_key(&s,&h,3,1)&&map_count==2&&last[9]==tap);
  fake_ms+=5;scrcpy_mapping_key(&s,&h,3,0);
  fake_ms+=5;MOVE(ax,ay);assert(last[1]==2&&last[9]==mouse);
  fake_ms+=30;scrcpy_mapping_tick();assert(map_count==2);
  fake_ms+=50;scrcpy_mapping_tick();assert(map_count==1);
  /* Key 1 twice within one Tap: the second press is a contact of its own. */
  fake_ms+=10;scrcpy_mapping_key(&s,&h,2,1);
  fake_ms+=20;scrcpy_mapping_key(&s,&h,2,0);
  fake_ms+=10;scrcpy_mapping_key(&s,&h,2,1);assert(map_count==3&&last[1]==0);
  int second=last[9];assert(second!=tap&&second!=mouse);
  fake_ms+=10;scrcpy_mapping_tick();
  fake_ms+=10;scrcpy_mapping_key(&s,&h,2,0);
  for(int i=0;i<3;++i){fake_ms+=50;scrcpy_mapping_tick();}
  assert(map_count==1);
  /* A key held past its Tap does not replay, and its release sends nothing. */
  fake_ms+=10;scrcpy_mapping_key(&s,&h,3,1);
  for(int i=0;i<3;++i){fake_ms+=50;scrcpy_mapping_tick();}
  int before=packets;assert(map_count==1);
  scrcpy_mapping_key(&s,&h,3,1);scrcpy_mapping_key(&s,&h,3,0);assert(packets==before&&map_count==1);
  /* The pointer crossing onto another layer of the same window is not a leave. */
  absolute_pointer_leave(&pointer);pointer.pointer_surface=0;
  map_pointer_enter(&pointer,&child);pointer.pointer_surface=&child;assert(map_count==1);
  fake_ms+=10;MOVE(ax,ay);MOVE(cx,cy);assert(last[1]==2&&last[9]==mouse);
  assert(last[12]==(760+140)>>8&&last[13]==(unsigned char)(760+140)&&last[17]==(unsigned char)(154+246));
  absolute_pointer_leave(&pointer);pointer.pointer_surface=0;
  map_pointer_enter(&pointer,&root);pointer.pointer_surface=&root;assert(map_count==1);
  fake_ms+=10;MOVE(ax,ay);MOVE(bx,by);assert(last[1]==2&&last[9]==mouse);
  assert(absolute_pointer_button(&pointer,272,0)&&!map_count&&last[1]==1&&last[9]==mouse);
#undef MOVE
  assert(count_action(from,0,mouse)==1&&count_action(from,1,mouse)==1);
  if(full) {
    /* A click on Android's own area outside the app task is not a finger. */
    tasks[0].y=300;scrcpy_mapping_cancel();
    int32_t ox=full_ui_input(&root,430*256,0),oy=full_ui_input(&root,100*256,1);
    assert(!absolute_pointer_update(&pointer,ox,oy,1)&&!absolute_pointer_button(&pointer,272,1)&&!map_count);
    absolute_pointer_button(&pointer,272,0);
  }
  for(int i=from;i<sequence_count;++i)assert(sequence[i][0]==2&&sequence[i][1]!=3&&!sequence[i][2]);
  taps_last(from,tap,50,4);taps_last(from,second,50,1);
  test_fake_touch="";fake_ms=0;objects=0;task_count=1;
}
/* Replays the recorded touch packets as Android sees them: a finger goes down
 * only while it is up, and moves or lifts only while it is down. The patched
 * scrcpy server ends every finger on one ACTION_CANCEL. Returns how many
 * fingers are still down. */
static __attribute__((unused)) int stream_fingers(int from,int *lifts,int *cancels) {
  int down[10]={0},held=0;
  assert(sequence_count<4096);
  if(lifts)*lifts=0;
  if(cancels)*cancels=0;
  for(int i=from;i<sequence_count;++i) {
    if(sequence[i][0]!=2||sequence[i][2])continue; /* wheel, or the real mouse id */
    int action=sequence[i][1],id=sequence[i][9];
    if(action==3){memset(down,0,sizeof(down));if(cancels)++*cancels;continue;}
    assert(id<10&&(action==0||action==1||action==2));
    if(action==0){assert(!down[id]);down[id]=1;}
    else assert(down[id]);
    if(action==1){down[id]=0;if(lifts)++*lifts;}
  }
  for(int i=0;i<10;++i)held+=down[i];
  return held;
}
static __attribute__((unused)) int stream_pixel(int i,int axis) {
  const unsigned char *p=sequence[i]+10+axis*4;
  return p[0]<<24|p[1]<<16|p[2]<<8|p[3];
}
/* Taps that share a spot or a trigger, Taps on a mouse button, and what a
 * plain left click does beside a keys-only profile. */
static void taps_and_plain_clicks(int full) {
  scrcpy_mapping_cancel();memset(map_held,0,sizeof(map_held));
  memset(map_mouse_latched,0,sizeof(map_mouse_latched));map_fd=-1;unavailable=0;
  memset(&map_fake_touch_hints,0,sizeof(map_fake_touch_hints));
  static const struct interface surface_i={.name="wl_surface"};
  struct proxy root={&surface_i};
  struct object s={.app=1,.has_bounds=1,.app_id="org.test",.p=&root};
  struct object keyboard={.keyboard_focus=&s};
  struct object pointer={.pointer_surface=&root};
  s.viewport=&s;scale_has_viewporter=1;absolute_pointer_enabled=0;
  s.next=&keyboard;keyboard.next=&pointer;objects=&s;
  tasks[0]=(struct task){.id=5,.x=760,.y=154,.width=464,.height=824,.package="org.test"};task_count=1;
  int32_t ax=860*256,ay=354*256;
  if(full) {
    s.app=0;s.full_ui=1;s.app_id="Waydroid";s.viewport=0;
    s.full_canvas_w=1984;s.full_canvas_h=1164;s.full_w=992;s.full_h=582;
    tasks[1]=(struct task){.id=1,.package="com.android.launcher3",.width=1984,.height=1164};task_count=2;
    ax=430*256;ay=177*256;
  }
  ax=full_ui_input(&root,ax,0);ay=full_ui_input(&root,ay,1);
  struct keymap_overlay h={.passive=1,.task=5,.package="org.test",.model={.count=3,.points={
    {.key=2,.nx=10000,.ny=60000,.kind=KEYMAP_BASIC,.end_mode=KEYMAP_END_RELEASE,.duration=50},
    {.key=3,.nx=10000,.ny=60000,.kind=KEYMAP_REPEAT,.duration=100,.repeats=3},
    {.key=273,.source=KEYMAP_SOURCE_MOUSE,.nx=40000,.ny=20000,.kind=KEYMAP_BASIC,
     .end_mode=KEYMAP_END_RELEASE,.duration=80}}}};
  s.hints=&h;test_fake_touch="";
  int from=sequence_count,lifts,cancels;fake_ms=200000;
  /* Repeat tap held on a spot, with Taps on the very same spot: two fingers,
   * and the repeat keeps its own rhythm to the millisecond. */
  long start=fake_ms;
  assert(scrcpy_mapping_key(&s,&h,3,1)&&map_count==1);
  int repeat=last[9],spot_x=stream_pixel(sequence_count-1,0),spot_y=stream_pixel(sequence_count-1,1);
  scrcpy_mapping_tick();
  for(int t=10;t<=350;t+=10) {
    fake_ms=start+t;scrcpy_mapping_tick();
    if(t==30||t==180||t==200||t==220)assert(scrcpy_mapping_key(&s,&h,2,1)&&last[1]==0&&last[9]!=repeat&&
      stream_pixel(sequence_count-1,0)==spot_x&&stream_pixel(sequence_count-1,1)==spot_y);
    /* 20 ms presses; at 200 and 220 the key goes down again inside its own Tap. */
    if(t==50||t==190||t==210||t==230){int before=packets;scrcpy_mapping_key(&s,&h,2,0);assert(packets==before);}
    if(t==210)assert(map_count==3); /* two Taps of key 2 and the repeat's slot */
  }
  int beats=0;
  for(int i=from;i<sequence_count;++i)if(sequence[i][9]==repeat) {
    assert(sequence[i][1]==(beats&1)&&sequence_time[i]==start+beats*100);++beats;
  }
  assert(beats==4&&map_count==1); /* down 0, up 100, down 200, up 300: its slot stays */
  int taps=0;long down_at[10]={0};
  for(int i=from;i<sequence_count;++i)if(sequence[i][9]!=repeat) {
    if(sequence[i][1]==0)down_at[sequence[i][9]]=sequence_time[i];
    if(sequence[i][1]==1){assert(sequence_time[i]-down_at[sequence[i][9]]==50);++taps;}
  }
  assert(taps==4);
  assert(scrcpy_mapping_key(&s,&h,3,0)&&!map_count);
  assert(!stream_fingers(from,&lifts,&cancels)&&lifts==6&&!cancels);
  /* A Tap on a mouse button lasts its duration like one on a key: letting the
   * button go early does not cut it, and a second click is a finger of its own. */
  from=sequence_count;start=fake_ms+=10;
  absolute_pointer_update(&pointer,ax,ay,1);assert(sequence_count==from);
  assert(absolute_pointer_button(&pointer,273,1)&&map_count==1&&last[1]==0);
  int click=last[9];
  fake_ms=start+5;assert(absolute_pointer_button(&pointer,273,0)&&map_count==1&&sequence_count==from+1);
  fake_ms=start+40;scrcpy_mapping_tick();assert(map_count==1);
  fake_ms=start+60;assert(absolute_pointer_button(&pointer,273,1)&&map_count==2&&last[1]==0&&last[9]!=click);
  int again=last[9];
  fake_ms=start+79;scrcpy_mapping_tick();assert(map_count==2);
  fake_ms=start+80;scrcpy_mapping_tick();assert(map_count==1&&last[1]==1&&last[9]==click);
  /* Held past its duration it lifts on time; the late release sends nothing. */
  fake_ms=start+140;scrcpy_mapping_tick();assert(!map_count&&last[1]==1&&last[9]==again);
  int quiet=packets;
  fake_ms=start+200;assert(absolute_pointer_button(&pointer,273,0)&&packets==quiet&&!map_mouse_latched[1]);
  taps_last(from,click,80,1);taps_last(from,again,80,1);
  assert(!stream_fingers(from,&lifts,&cancels)&&lifts==2&&!cancels);
  /* A cancelled mouse Tap stays gone: no lift later, and no new touch until
   * the button has been released. */
  fake_ms+=10;absolute_pointer_button(&pointer,273,1);assert(map_count==1);
  scrcpy_mapping_cancel();quiet=packets;
  fake_ms+=100;scrcpy_mapping_tick();absolute_pointer_button(&pointer,273,1);
  assert(absolute_pointer_button(&pointer,273,0)&&packets==quiet&&!map_count);
  /* Keys-only profile, app not listed under "Mouse as touch": a plain left
   * click is not the mapper's. It stays Android's real mouse beside the
   * injected Tap, in an app window and in the Full Android window alike. */
  h.model.count=2;from=sequence_count;
  fake_ms+=10;assert(scrcpy_mapping_key(&s,&h,2,1)&&map_count==1);
  quiet=packets;
  assert(!map_pointer_profile(&pointer));
  assert(!absolute_pointer_update(&pointer,ax,ay,1)&&!absolute_pointer_button(&pointer,272,1));
  assert(!absolute_pointer_button(&pointer,272,0)&&!absolute_pointer_axis(&pointer,0,2560));
  assert(packets==quiet&&map_count==1&&!map_mouse_latched[0]);
  /* With the Android 16 absolute pointer, an app window sends that click as
   * the scrcpy mouse pointer into the stream the Tap finger is in. Hover and
   * the wheel are already held back while a finger is down; the button is not. */
  absolute_pointer_enabled=1;
  if(full) {
    assert(!absolute_pointer_update(&pointer,ax,ay,1)&&!absolute_pointer_button(&pointer,272,1));
    assert(!absolute_pointer_button(&pointer,272,0)&&packets==quiet);
  } else {
    assert(absolute_pointer_update(&pointer,ax,ay,1)&&packets==quiet);
    assert(absolute_pointer_axis(&pointer,0,2560)&&packets==quiet);
    assert(absolute_pointer_button(&pointer,272,1)&&packets==quiet+1&&last[1]==0&&last[2]==255&&last[9]==255);
    assert(absolute_pointer_button(&pointer,272,0)&&packets==quiet+2&&last[1]==1&&last[2]==255);
  }
  absolute_pointer_enabled=0;assert(map_count==1&&!map_mouse_latched[0]);
  scrcpy_mapping_key(&s,&h,2,0);fake_ms+=50;scrcpy_mapping_tick();assert(!map_count);
  /* Listed under "Mouse as touch", the same click is a second finger. */
  test_fake_touch="org.test";
  fake_ms+=10;assert(scrcpy_mapping_key(&s,&h,2,1)&&map_count==1);
  int tap=last[9];
  assert(absolute_pointer_update(&pointer,ax,ay,1));
  assert(absolute_pointer_button(&pointer,272,1)&&map_count==2&&last[1]==0&&!last[2]&&last[9]!=tap);
  int finger=last[9];
  assert(stream_pixel(sequence_count-1,0)==860&&stream_pixel(sequence_count-1,1)==354);
  scrcpy_mapping_key(&s,&h,2,0);fake_ms+=50;scrcpy_mapping_tick();
  assert(map_count==1&&last[1]==1&&last[9]==tap); /* the Tap ends; the click stays down */
  assert(absolute_pointer_button(&pointer,272,0)&&!map_count&&last[1]==1&&last[9]==finger);
  for(int i=from;i<sequence_count;++i)assert(sequence[i][1]!=3);
  test_fake_touch="";fake_ms=0;objects=0;task_count=1;
  memset(&map_fake_touch_hints,0,sizeof(map_fake_touch_hints));
}
/* Quick presses of a long Tap must not use up every contact: a new press
 * lifts the Tap nearest its end and still lands. */
static void long_taps_leave_room(void) {
  scrcpy_mapping_cancel();memset(map_held,0,sizeof(map_held));
  memset(map_mouse_latched,0,sizeof(map_mouse_latched));map_fd=-1;unavailable=0;
  struct object s={.app=1,.has_bounds=1,.app_id="org.test"};objects=&s;
  tasks[0]=(struct task){.id=5,.x=760,.y=154,.width=464,.height=824,.package="org.test"};task_count=1;
  struct keymap_overlay h={.passive=1,.task=5,.package="org.test",.model={.count=2,.points={
    {.key=2,.nx=10000,.ny=60000,.kind=KEYMAP_BASIC,.end_mode=KEYMAP_END_RELEASE,.duration=2000},
    {.key=3,.nx=30000,.ny=30000,.kind=KEYMAP_BASIC,.end_mode=KEYMAP_END_RELEASE,.duration=50}}}};
  assert(keymap_valid(&h.model,1));
  fake_ms=300000;
  for(int i=0;i<12;++i){
    scrcpy_mapping_key(&s,&h,2,1);fake_ms+=40;scrcpy_mapping_key(&s,&h,2,0);fake_ms+=40;scrcpy_mapping_tick();
    assert(map_count<=10);
  }
  assert(map_count==10);
  int before=packets;
  assert(scrcpy_mapping_key(&s,&h,3,1)&&packets-before==2&&last[1]==0&&map_count==10);
  scrcpy_mapping_key(&s,&h,3,0);
  scrcpy_mapping_cancel();assert(map_count==0);
  objects=0;task_count=0;
}
int main(void) {
  long_taps_leave_room();
  held_mouse_with_taps(0);held_mouse_with_taps(1);
  taps_and_plain_clicks(0);taps_and_plain_clicks(1);
  packets=0;memset(last,0,sizeof(last));
  struct object s={.app=1,.has_bounds=1,.app_id="org.test"};objects=&s;
  tasks[0]=(struct task){.id=5,.x=760,.y=154,.width=464,.height=824,.package="org.test"};task_count=1;
  struct keymap_overlay h={.passive=1,.task=5,.package="org.test",.model={.count=2,.points={{.key=30,.nx=0,.ny=0},{.key=17,.nx=65535,.ny=65535}}}};
  assert(scrcpy_mapping_key(&s,&h,30,1)==1&&packets==1&&map_count==1);
  assert(last[10]==0&&last[11]==0&&last[12]==2&&last[13]==248);
  assert(scrcpy_mapping_key(&s,&h,17,1)==1&&packets==2&&last[9]==1);
  assert(scrcpy_mapping_key(&s,&h,30,0)==1&&packets==3&&last[9]==0);
  assert(scrcpy_mapping_key(&s,&h,17,1)==1&&packets==3);
  assert(scrcpy_mapping_key(&s,&h,17,0)==1&&packets==4&&last[9]==1&&map_count==0);
  scrcpy_mapping_key(&s,&h,30,1);scrcpy_mapping_cancel();
  assert(last[1]==3&&map_count==0);
  int before=packets;h.task=6;
  assert(scrcpy_mapping_key(&s,&h,30,1)==1&&packets==before);
  scrcpy_mapping_key(&s,&h,30,0);h.task=5;map_fd=-1;unavailable=1;
  assert(scrcpy_mapping_key(&s,&h,30,1)==1&&packets==before&&map_count==0);
  assert(scrcpy_mapping_key(&s,&h,31,1)==0);
  /* Full UI retains the Waydroid host identity, but injects into its app
   * task in Android coordinates, independent of host fit/letterboxing. */
  scrcpy_mapping_key(&s,&h,30,0);unavailable=0;map_fd=-1;
  s.app=0;s.full_ui=1;s.app_id="Waydroid";
  s.full_canvas_w=1984;s.full_canvas_h=1164;s.full_w=992;s.full_h=700;
  tasks[1]=(struct task){.id=1,.package="com.android.launcher3",.width=1984,.height=1164};
  task_count=2;
  assert(scrcpy_mapping_key(&s,&h,30,1)==1&&packets==before+1);
  assert(last[10]==0&&last[11]==0&&last[12]==2&&last[13]==248);
  assert(last[14]==0&&last[15]==0&&last[16]==0&&last[17]==154);
  assert(scrcpy_mapping_key(&s,&h,30,0)==1&&map_count==0);
  tasks[0].id=9;
  before=packets;
  assert(scrcpy_mapping_key(&s,&h,30,1)==1&&packets==before);
  /* Android16 must use absolute display coordinates, not accelerated REL
   * deltas. Parent and child events must agree even at nonzero task origins. */
  s.full_ui=0;s.app=1;s.app_id="org.test";
  struct proxy root={0},child={0},sub_proxy={0};
  s.p=&root;s.viewport=&s;scale_has_viewporter=1;objects=&s;
  scrcpy_mapping_key(&s,&h,30,0);tasks[0].id=5;task_count=1;map_fd=-1;absolute_pointer_enabled=1;
  struct object pointer={.pointer_surface=&root};
  assert(absolute_pointer_update(&pointer,810*256,234*256,1));
  assert(pointer.absolute_x==810&&pointer.absolute_y==234&&last[1]==7&&packet_size==32);
  assert(absolute_pointer_button(&pointer,0x110,1)&&last[1]==0&&pointer.absolute_buttons==1);
  assert(absolute_pointer_update(&pointer,820*256,244*256,1)&&last[1]==2);
  absolute_pointer_leave(&pointer);assert(last[1]==1&&!pointer.absolute_buttons&&!pointer.absolute_valid);
  struct object layer={.p=&child};
  struct object sublayer={.p=&sub_proxy,.protocol_name="wl_subsurface",.surface=&layer,.parent=&s,.x=760,.y=154};
  s.next=&sublayer;sublayer.next=&layer;pointer.pointer_surface=&child;
  assert(absolute_pointer_update(&pointer,50*256,80*256,0));
  assert(pointer.absolute_x==810&&pointer.absolute_y==234);
  assert(absolute_pointer_axis(&pointer,0,10*256)&&packet_size==21);
  assert(last[15]==0xf8&&last[16]==0); /* wheel down -> Android -1 */
  before=packets;map_count=1;
  absolute_pointer_update(&pointer,51*256,81*256,1);
  assert(packets==before); /* No mouse hover mixed into active keymap fingers. */
  map_count=0;absolute_pointer_enabled=0;
  assert(!absolute_pointer_update(&pointer,1,1,1));
  /* A new/empty profile has no passive hints. Try still releases a held
   * contact on keyboard-only focus loss, with the pointer staying put. */
  scrcpy_mapping_cancel();memset(map_held,0,sizeof(map_held));
  struct keymap_overlay draft={.testing=1,.task=5,.package="org.test",.model={.count=1,
    .points={{.key=30,.nx=32768,.ny=32768,.hold=1}}}};
  s.overlay=&draft;assert(!s.hints);
  void (*keyboard_callbacks[])(void)={0,0,(void (*)(void))keyboard_leave};
  struct object keyboard={.keyboard_focus=&s,.listener=keyboard_callbacks};
  layer.next=&keyboard;
  assert(scrcpy_mapping_key(&s,&draft,30,1)&&map_count==1&&last[1]==0);
  keymap_kleave(&keyboard,0,10,&root);
  assert(map_count==1&&keyboard.keyboard_leave_pending);
  keymap_finish_keyboard_leaves(0);
  assert(!keyboard.keyboard_focus&&!map_count&&last[1]==3);
  before=packets;map_advanced_advance(100);
  assert(!map_count&&packets==before);
  return 0;
}
