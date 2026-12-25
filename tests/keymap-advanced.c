#define main mapping_baseline_main
#include "scrcpy-mapping.c"
#undef main
static int forwarded_pointer;
static void input_enter(void *d,struct proxy *p,uint32_t serial,struct proxy *surface,int32_t x,int32_t y){(void)d;(void)p;(void)serial;(void)surface;(void)x;(void)y;}
static void input_leave(void *d,struct proxy *p,uint32_t serial,struct proxy *surface){(void)d;(void)p;(void)serial;(void)surface;}
static void input_motion(void *d,struct proxy *p,uint32_t t,int32_t x,int32_t y){(void)d;(void)p;(void)t;(void)x;(void)y;++forwarded_pointer;}
static void input_button(void *d,struct proxy *p,uint32_t serial,uint32_t t,uint32_t b,uint32_t state){(void)d;(void)p;(void)serial;(void)t;(void)b;(void)state;++forwarded_pointer;}
static void input_axis(void *d,struct proxy *p,uint32_t t,uint32_t axis,int32_t value){(void)d;(void)p;(void)t;(void)axis;(void)value;++forwarded_pointer;}
static void input_frame(void *d,struct proxy *p){(void)d;(void)p;++forwarded_pointer;}
static void input_source(void *d,struct proxy *p,uint32_t source){(void)d;(void)p;(void)source;++forwarded_pointer;}
static void input_stop(void *d,struct proxy *p,uint32_t t,uint32_t axis){(void)d;(void)p;(void)t;(void)axis;++forwarded_pointer;}
static void input_discrete(void *d,struct proxy *p,uint32_t axis,int32_t steps){(void)d;(void)p;(void)axis;(void)steps;++forwarded_pointer;}
static const struct interface repaint_pool_i={.name="wl_shm_pool"},repaint_buffer_i={.name="wl_buffer"};
static struct proxy repaint_pool={&repaint_pool_i},repaint_buffer={&repaint_buffer_i};
static struct proxy *repaint_marshal(struct proxy *p,uint32_t op,union argument *a,const struct interface *i,uint32_t v){
  (void)p;(void)op;(void)a;(void)v;
  if(i==&repaint_pool_i)return &repaint_pool;
  if(i==&repaint_buffer_i)return &repaint_buffer;
  return 0;
}
static int repaint_listen(struct proxy *p,void(**listener)(void),void *data){(void)p;(void)listener;(void)data;return 0;}
static void repaint_destroy(struct proxy *p){(void)p;}
static uint32_t repaint_version(struct proxy *p){(void)p;return 1;}
static int repaint_flush(struct wl_display *display){(void)display;return 0;}
static void setup(struct object *s,struct keymap_overlay *h,int kind) {
  scrcpy_mapping_cancel();memset(map_held,0,sizeof(map_held));memset(map_mouse_latched,0,sizeof(map_mouse_latched));map_fd=-1;unavailable=0;sequence_count=0;
  *s=(struct object){.app=1,.has_bounds=1,.app_id="org.test",.bw=464,.bh=824};objects=s;
  tasks[0]=(struct task){.id=5,.x=760,.y=154,.width=464,.height=824,.package="org.test"};task_count=1;
  *h=(struct keymap_overlay){.passive=1,.task=5,.package="org.test",.model={.count=1,
    .points={{.key=17,.nx=32768,.ny=32768,.kind=kind,.ex=49152,.ey=32768,.duration=100,.repeats=3}}}};
  if(kind==KEYMAP_MOUSE_TOUCH){h->model.points[0].key=0;h->model.points[0].source=KEYMAP_SOURCE_POINTER;}
  if(kind==KEYMAP_LOOK){h->model.points[0].look_width=8192;h->model.points[0].look_height=8192;h->model.points[0].sensitivity_x=h->model.points[0].sensitivity_y=100;}
  assert(keymap_valid(&h->model,1));
}
/* A window with one control of every lasting sort, for the scenarios below. */
enum { RICH_NOTCH=2560 };
static struct proxy rich_root;
static struct object rich_s,rich_pointer,rich_keyboard;
static struct keymap_overlay rich_h;
static void rich_setup(void) {
  static void (*callbacks[])(void)={0,0,(void (*)(void))keyboard_leave};
  scrcpy_mapping_cancel();memset(map_held,0,sizeof(map_held));memset(map_mouse_latched,0,sizeof(map_mouse_latched));
  map_fd=-1;unavailable=0;sequence_count=0;absolute_pointer_enabled=0;scale_has_viewporter=1;hwc_scale_120=120;
  keymap_display=0;keymap_sync_proxy=0;keymap_event_queue=0; /* no host connection: nothing to repaint */
  rich_s=(struct object){.app=1,.has_bounds=1,.app_id="org.test",.bw=464,.bh=824,.p=&rich_root,.hints=&rich_h,.next=&rich_pointer};
  rich_s.viewport=&rich_s;objects=&rich_s;
  rich_pointer=(struct object){.pointer_surface=&rich_root,.next=&rich_keyboard};
  rich_keyboard=(struct object){.keyboard_focus=&rich_s,.listener=callbacks};
  tasks[0]=(struct task){.id=5,.x=760,.y=154,.width=464,.height=824,.package="org.test"};task_count=1;
  rich_h=(struct keymap_overlay){.passive=1,.task=5,.package="org.test",.model={.count=6}};
  struct keymap_point *p=rich_h.model.points;
  p[0]=(struct keymap_point){.nx=16384,.ny=49152};keymap_set_kind(&p[0],KEYMAP_DPAD);p[0].ramp_ms=0;
  p[1]=(struct keymap_point){.key=57,.nx=50000,.ny=50000};keymap_set_kind(&p[1],KEYMAP_BASIC);p[1].end_mode=KEYMAP_END_HOLD;
  p[2]=(struct keymap_point){.key=16,.nx=50000,.ny=10000};keymap_set_kind(&p[2],KEYMAP_BASIC);p[2].duration=250;
  p[3]=(struct keymap_point){.key=18,.nx=40000,.ny=10000};keymap_set_kind(&p[3],KEYMAP_REPEAT);p[3].duration=100;
  p[4]=(struct keymap_point){.nx=1000,.ny=1000};keymap_set_kind(&p[4],KEYMAP_MOUSE_TOUCH);
  p[5]=(struct keymap_point){.nx=32768,.ny=32768,.source=KEYMAP_SOURCE_POINTER};keymap_set_kind(&p[5],KEYMAP_ZOOM);
  p[4].source=p[5].source=KEYMAP_SOURCE_POINTER;
  assert(keymap_valid(&rich_h.model,1));
  if(!fake_ms)fake_ms=700000;
  fake_ms+=5000;
}
static int rich_key(int key,int state){return scrcpy_mapping_key(&rich_s,&rich_h,key,state);}
static void rich_point(int x,int y){rich_pointer.csd_x=x;rich_pointer.csd_y=y;absolute_pointer_update(&rich_pointer,x*256,y*256,1);}
static int rich_count(int from,int action,int pointer) {
  int n=0;
  for(int i=from;i<sequence_count;++i)if(sequence[i][0]==2&&sequence[i][1]==action&&(pointer<0||sequence[i][9]==pointer))++n;
  return n;
}
/* Joystick: opposite keys, diagonals and the ramp. One finger from the first
 * key down to the last key up, wherever the keys take it in between. */
static void joystick_cases(void) {
  int lifts,cancels;
  struct keymap_point *stick=&rich_h.model.points[0];
  rich_setup();
  int rx=8192*464/464,ry=8192*464/824; /* the radius is physical: the short edge */
  /* Left, then right as well: the two cancel out and the finger returns to
   * the centre without lifting; letting left go leaves right. */
  assert(rich_key(30,1)&&map_count==1&&sequence_count==2);
  assert(map_advanced[0].lx==16384-rx&&map_advanced[0].ly==49152);
  fake_ms+=8;rich_key(32,1);assert(map_advanced[0].lx==16384&&map_advanced[0].ly==49152&&map_advanced[0].down);
  fake_ms+=8;rich_key(30,0);assert(map_advanced[0].lx==16384+rx&&map_count==1);
  /* Right released before left is pressed: that is a lift and a new touch. */
  fake_ms+=8;rich_key(32,0);assert(!map_count&&last[1]==1);
  fake_ms+=2;rich_key(30,1);assert(map_count==1&&map_advanced[0].lx==16384-rx);
  /* Diagonal, then one key released: straight along the other axis. */
  rich_key(17,1);assert(map_advanced[0].lx==16384-rx*46341/65536&&map_advanced[0].ly==49152-ry*46341/65536);
  rich_key(30,0);assert(map_advanced[0].lx==16384&&map_advanced[0].ly==49152-ry&&map_count==1);
  /* All four at once is the centre, still one finger. */
  rich_key(30,1);rich_key(31,1);rich_key(32,1);
  assert(map_advanced[0].lx==16384&&map_advanced[0].ly==49152&&map_advanced[0].down);
  rich_key(30,0);rich_key(31,0);rich_key(32,0);assert(map_count==1&&map_advanced[0].ly==49152-ry);
  rich_key(17,0);assert(!map_count);
  assert(!stream_fingers(0,&lifts,&cancels)&&lifts==2&&!cancels&&rich_count(0,0,-1)==2);
  /* Ramp: the finger glides to each new target in ramp_ms, starting from
   * wherever it is, and a release in the middle lifts it there, once. */
  rich_setup();stick->ramp_ms=80;assert(keymap_valid(&rich_h.model,1));
  long start=fake_ms;
  rich_key(30,1);assert(sequence_count==1&&last[1]==0&&map_advanced[0].lx==16384);
  scrcpy_mapping_tick();
  fake_ms=start+40;scrcpy_mapping_tick();assert(map_advanced[0].lx==16384-rx/2);
  /* Right joins half way: back towards the centre from the half-way point. */
  rich_key(32,1);assert(map_advanced[0].lx==16384-rx/2);
  fake_ms=start+80;scrcpy_mapping_tick();assert(map_advanced[0].lx==16384-rx/4);
  /* Left goes: on to the right edge, a full ramp from where the finger is. */
  rich_key(30,0);int from_x=map_advanced[0].lx,previous=from_x;
  for(int t=10;t<=80;t+=10) {
    fake_ms=start+80+t;scrcpy_mapping_tick();
    assert(map_advanced[0].lx>previous&&map_advanced[0].lx<=16384+rx);previous=map_advanced[0].lx;
    assert(map_advanced[0].lx==from_x+(16384+rx-from_x)*t/80);
  }
  assert(previous==16384+rx);
  int settled=sequence_count;
  fake_ms+=500;scrcpy_mapping_tick();assert(sequence_count==settled); /* at rest: no packets */
  /* Up as well, then everything released mid-ramp. */
  rich_key(17,1);fake_ms+=30;scrcpy_mapping_tick();
  assert(map_advanced[0].ly<49152&&map_advanced[0].ly>49152-ry*46341/65536);
  int mid_x=map_advanced[0].lx,mid_y=map_advanced[0].ly;
  rich_key(32,0);rich_key(17,0);
  assert(!map_count&&last[1]==1&&stream_pixel(sequence_count-1,0)==760+(463*mid_x+32767)/65535&&
    stream_pixel(sequence_count-1,1)==154+(823*mid_y+32767)/65535);
  settled=sequence_count;
  for(int i=0;i<10;++i){fake_ms+=20;scrcpy_mapping_tick();}
  assert(sequence_count==settled&&!stream_fingers(0,&lifts,&cancels)&&lifts==1&&!cancels);
  /* A joystick that goes down just before a poll is charged its own few
   * milliseconds, and does not cost the other contacts their interval. */
  rich_setup();stick->ramp_ms=80;rich_h.model.points[2].duration=50;
  rich_key(57,1);scrcpy_mapping_tick();          /* slot 0: a held button */
  fake_ms+=16;scrcpy_mapping_tick();
  rich_key(16,1);long tapped=fake_ms;            /* slot 1: a 50 ms Tap */
  rich_key(57,0);assert(map_count==1&&!map_points[0]);
  fake_ms+=13;rich_key(17,1);                    /* the joystick takes slot 0 */
  assert(map_advanced[0].point.kind==KEYMAP_DPAD);
  fake_ms+=3;scrcpy_mapping_tick();
  assert(map_advanced[0].ly==49152-ry*3/80);     /* 3 ms of ramp, not 16 */
  fake_ms=tapped+49;scrcpy_mapping_tick();assert(map_count==2);
  fake_ms=tapped+50;scrcpy_mapping_tick();assert(map_count==1&&map_advanced[0].point.kind==KEYMAP_DPAD);
  rich_key(17,0);rich_key(16,0);assert(!map_count&&!stream_fingers(0,&lifts,&cancels)&&lifts==3);
}
/* Ten contacts is all Android has. An eleventh is refused whole: no packet,
 * nothing queued for later, and the ten that are down are not touched. */
static void eleventh_contact(void) {
  int lifts,cancels;
  rich_setup();
  struct keymap_point *p=rich_h.model.points;
  rich_h.model.count=15;
  for(int i=0;i<9;++i) {
    p[6+i]=(struct keymap_point){.key=33+i,.nx=3000+6000*i,.ny=30000};
    keymap_set_kind(&p[6+i],KEYMAP_BASIC);p[6+i].end_mode=KEYMAP_END_HOLD;
  }
  assert(keymap_valid(&rich_h.model,1));
  rich_point(900,400);
  for(int i=0;i<9;++i)assert(rich_key(33+i,1));
  assert(rich_key(17,1)&&map_count==10);
  int stick=last[9],full=sequence_count;
  scrcpy_mapping_tick();
  /* Tap, held button, repeat, mouse click and wheel: all refused, silently. */
  assert(rich_key(16,1)&&rich_key(57,1)&&rich_key(18,1));
  assert(absolute_pointer_button(&rich_pointer,272,1));
  assert(absolute_pointer_axis(&rich_pointer,0,-RICH_NOTCH));
  for(int i=0;i<5;++i){fake_ms+=40;scrcpy_mapping_tick();absolute_pointer_axis(&rich_pointer,0,-RICH_NOTCH);}
  assert(sequence_count==full&&map_count==10);
  /* The joystick that is already down still answers its other keys. */
  rich_key(32,1);assert(sequence_count==full+1&&last[1]==2&&last[9]==stick);
  rich_key(32,0);assert(sequence_count==full+2&&last[1]==2&&last[9]==stick);
  for(int i=0;i<10;++i)assert(map_advanced[i].owner&&map_advanced[i].down);
  /* A slot frees. Nothing refused earlier appears by itself, even though the
   * keys and the button are still held... */
  rich_key(33,0);assert(map_count==9&&sequence_count==full+3&&last[1]==1);
  for(int i=0;i<5;++i){fake_ms+=40;scrcpy_mapping_tick();}
  assert(rich_key(16,1)&&rich_key(57,1)&&absolute_pointer_button(&rich_pointer,272,1));
  assert(sequence_count==full+3&&map_count==9);
  /* ...their release sends nothing, and the next press works. */
  rich_key(16,0);rich_key(57,0);rich_key(18,0);absolute_pointer_button(&rich_pointer,272,0);
  assert(sequence_count==full+3&&map_count==9);
  assert(absolute_pointer_button(&rich_pointer,272,1)&&map_count==10&&last[1]==0);
  int finger=last[9];
  assert(rich_key(16,1)&&map_count==10&&sequence_count==full+4); /* full again */
  rich_key(16,0);
  assert(absolute_pointer_button(&rich_pointer,272,0)&&map_count==9&&last[1]==1&&last[9]==finger);
  assert(rich_key(16,1)&&map_count==10&&last[1]==0);
  rich_key(16,0);fake_ms+=250;scrcpy_mapping_tick();assert(map_count==9&&last[1]==1);
  /* A pinch needs two free contacts: with one it is refused, with two it runs. */
  full=sequence_count;
  absolute_pointer_axis(&rich_pointer,0,-RICH_NOTCH);assert(sequence_count==full&&map_count==9);
  rich_key(34,0);assert(map_count==8);
  absolute_pointer_axis(&rich_pointer,0,-RICH_NOTCH);assert(map_count==10&&sequence_count==full+5);
  fake_ms+=200;scrcpy_mapping_tick();assert(map_count==8);
  for(int i=2;i<9;++i)rich_key(33+i,0);
  rich_key(17,0);
  assert(!map_count&&!stream_fingers(0,&lifts,&cancels)&&!cancels&&lifts==rich_count(0,0,-1));
}
/* Whatever ends mapping while contacts are held ends all of them with one
 * ACTION_CANCEL (the control server lifts every finger on it): no lift before
 * or after, nothing left down, and keys or buttons that are still physically
 * held bring nothing back until they have been released and pressed again. */
static void every_contact_ends_once(void) {
  enum { TASK_MOVED, TASK_RESIZED, TASK_REPLACED, WINDOW_RESIZE, F3_OFF, EDITOR, FOCUS_LOST, POINTER_LEFT, CAUSES };
  struct keymap_overlay editor={.task=5,.package="org.test"};
  for(int cause=0;cause<CAUSES;++cause) {
    int lifts,cancels;
    rich_setup();rich_point(900,400);
    assert(rich_key(17,1)&&rich_key(57,1)&&rich_key(16,1)&&rich_key(18,1));
    assert(absolute_pointer_button(&rich_pointer,272,1));
    assert(absolute_pointer_axis(&rich_pointer,0,-RICH_NOTCH)&&map_count==7);
    fake_ms+=30;scrcpy_mapping_tick();rich_point(910,410);rich_key(32,1);
    fake_ms+=30;scrcpy_mapping_tick();
    assert(map_count==7&&stream_fingers(0,&lifts,&cancels)==7&&!lifts&&!cancels);
    int held=sequence_count;
    if(cause==TASK_MOVED)tasks[0].x+=40;
    if(cause==TASK_RESIZED)tasks[0].height-=24;
    if(cause==TASK_REPLACED)tasks[0].id=6;
    if(cause==WINDOW_RESIZE)rich_s.resize.dragging=1;
    if(cause==F3_OFF)rich_s.keymap_disabled=1;
    if(cause==EDITOR)rich_s.overlay=&editor;
    if(cause==FOCUS_LOST){keymap_kleave(&rich_keyboard,0,10,&rich_root);assert(map_count==7);keymap_finish_keyboard_leaves(0);}
    if(cause==POINTER_LEFT){absolute_pointer_leave(&rich_pointer);assert(map_count==7);keymap_finish_pointer_leaves(0);}
    fake_ms+=16;scrcpy_mapping_tick();
    assert(!map_count&&sequence_count==held+1&&sequence[held][1]==3);
    for(int i=0;i<10;++i)assert(!map_advanced[i].owner&&!map_points[i]);
    /* While the cause lasts, and after it has passed: silence. */
    for(int pass=0;pass<2;++pass) {
      for(int i=0;i<12;++i){fake_ms+=50;scrcpy_mapping_tick();}
      if(cause<F3_OFF||cause>EDITOR||pass) { /* F3 and the editor take the keys themselves */
        rich_key(17,1);rich_key(57,1);rich_key(16,1);rich_key(18,1);rich_key(32,1);
        absolute_pointer_button(&rich_pointer,272,1);
      }
      rich_point(905+pass,405);
      assert(sequence_count==held+1&&!map_count);
      tasks[0]=(struct task){.id=5,.x=760,.y=154,.width=464,.height=824,.package="org.test"};
      rich_s.resize.dragging=0;rich_s.keymap_disabled=0;rich_s.overlay=0;
      if(cause==FOCUS_LOST) {
        /* Focus returns with the compositor's list of keys still held. */
        const uint32_t still[]={17,57,16,18,32};
        rich_keyboard.keyboard_focus=&rich_s;scrcpy_mapping_reconcile_keys(still,5);
      }
    }
    /* The releases arrive at last: nothing to lift. */
    rich_key(17,0);rich_key(57,0);rich_key(16,0);rich_key(18,0);rich_key(32,0);
    absolute_pointer_button(&rich_pointer,272,0);
    fake_ms+=300;scrcpy_mapping_tick();
    assert(sequence_count==held+1&&!map_count);
    assert(!stream_fingers(0,&lifts,&cancels)&&!lifts&&cancels==1);
    /* Fresh presses play again. */
    rich_point(900,400);
    assert(rich_key(17,1)&&map_count==1&&last[1]==2);
    assert(absolute_pointer_button(&rich_pointer,272,1)&&map_count==2&&last[1]==0);
    rich_key(17,0);absolute_pointer_button(&rich_pointer,272,0);
    assert(!map_count&&!stream_fingers(0,&lifts,&cancels)&&lifts==2&&cancels==1);
  }
}
/* Hold-to-look camera: a flick turns exactly as far as the same distance
 * moved slowly, along one axis or both. */
static void flick_equals_slow(void) {
  int lifts,cancels;
  struct keymap_point *look=&rich_h.model.points[0];
  int final_x[2],final_y[2],recentres[2],travel[2],travel_y[2];
  for(int diagonal=0;diagonal<2;++diagonal)for(int fast=0;fast<2;++fast) {
    rich_setup();rich_h.model.count=1;
    *look=(struct keymap_point){.key=42,.nx=40000,.ny=30000};keymap_set_kind(look,KEYMAP_LOOK);
    assert(keymap_valid(&rich_h.model,1)&&look->look_width==8192);
    rich_point(800,300);assert(rich_key(42,1)&&map_count==1&&last[1]==0);
    rich_point(800,300);
    for(int step=fast?200:1;step<=200;++step) {
      fake_ms+=fast?0:2;
      absolute_pointer_update(&rich_pointer,(800+step)*256,(300+(diagonal?step*3/2:0))*256,1);
    }
    final_x[fast]=map_advanced[0].lx;final_y[fast]=map_advanced[0].ly;
    assert(stream_fingers(0,&lifts,&cancels)==1&&!cancels);recentres[fast]=lifts;
    /* Distance dragged while down, in task pixels along x. */
    travel[fast]=travel_y[fast]=0;
    for(int i=1;i<sequence_count;++i)if(sequence[i][1]==2) {
      travel[fast]+=stream_pixel(i,0)-stream_pixel(i-1,0);travel_y[fast]+=stream_pixel(i,1)-stream_pixel(i-1,1);
    }
    /* Each lift is at the region's edge, and the next packet lands on the centre. */
    for(int i=0;i<sequence_count;++i)if(sequence[i][1]==1) {
      assert(sequence[i+1][1]==0&&stream_pixel(i+1,0)==stream_pixel(0,0)&&stream_pixel(i+1,1)==stream_pixel(0,1));
      assert(stream_pixel(i,0)==stream_pixel(i-1,0)&&stream_pixel(i,1)==stream_pixel(i-1,1));
    }
    rich_key(42,0);assert(!map_count&&!stream_fingers(0,&lifts,&cancels));
    if(!fast)continue;
    assert(recentres[0]==recentres[1]&&recentres[1]==3);
    /* Stepped and straight paths meet a region's edge a pixel apart on the
     * other axis, so compare what the game adds up: the distance dragged. */
    int dx=final_x[1]-final_x[0],dy=travel_y[1]-travel_y[0];
    assert(dx==0&&dy>=-recentres[0]-1&&dy<=recentres[0]+1);
    assert(travel_y[1]>=(diagonal?300*823/824-5:0)&&travel_y[1]<=(diagonal?300:0));
    if(!diagonal)assert(final_y[1]==final_y[0]&&final_x[1]==40000+keymap_normalize(240,464)-keymap_normalize(40,464)-3*8192);
    assert(travel[1]>=travel[0]-recentres[0]-1&&travel[1]<=travel[0]+recentres[0]+1);
    assert(travel[1]>=200*463/464-5&&travel[1]<=200);
  }
}
int main(void) {
  struct object s;struct keymap_overlay h;
  setup(&s,&h,KEYMAP_DPAD);
  assert(scrcpy_mapping_key(&s,&h,17,1)&&map_count==1);
  assert(sequence_count==2&&sequence[0][1]==0&&sequence[1][1]==2);
  assert(scrcpy_mapping_key(&s,&h,32,1)&&map_count==1);
  assert(map_advanced[0].dx==1&&map_advanced[0].dy==-1&&last[1]==2);
  assert(map_advanced[0].lx==32768+11585&&map_advanced[0].ly==32768-11585);
  scrcpy_mapping_key(&s,&h,30,1);assert(map_advanced[0].dx==0);
  scrcpy_mapping_key(&s,&h,30,0);assert(map_advanced[0].dx==1);
  scrcpy_mapping_key(&s,&h,17,0);assert(map_count==1&&map_advanced[0].dy==0);
  scrcpy_mapping_key(&s,&h,32,0);assert(!map_count&&last[1]==1);
  setup(&s,&h,KEYMAP_SWIPE);
  scrcpy_mapping_key(&s,&h,17,1);int before=packets;
  map_advanced_advance(50);assert(packets==before+1&&last[1]==2&&map_count==1);
  map_advanced_advance(50);assert(packets==before+3&&!map_count&&last[1]==1);
  setup(&s,&h,KEYMAP_REPEAT);
  scrcpy_mapping_key(&s,&h,17,1);before=packets;
  for(int i=0;i<4;++i)map_advanced_advance(50);
  assert(packets==before+2&&last[1]==0&&map_count==1);
  scrcpy_mapping_key(&s,&h,17,0);assert(!map_count);
  setup(&s,&h,KEYMAP_MACRO);
  scrcpy_mapping_key(&s,&h,17,1);
  map_advanced_advance(100); /* release origin */
  map_advanced_advance(100); /* press endpoint */
  int endpoint_x=map_advanced[0].lx,endpoint_y=map_advanced[0].ly;
  assert(endpoint_x==h.model.points[0].ex);
  map_advanced_advance(100); /* release must preserve endpoint, never jump */
  assert(last[1]==1&&map_advanced[0].lx==endpoint_x&&map_advanced[0].ly==endpoint_y);
  for(int i=0;i<4;++i)map_advanced_advance(50);
  assert(!map_count&&!map_advanced[0].owner);
  h.model.points[0].duration=5000;assert(!keymap_valid(&h.model,1));
  setup(&s,&h,KEYMAP_SKILL);
  struct proxy root={0};s.p=&root;s.viewport=&s;scale_has_viewporter=1;
  struct object pointer={.pointer_surface=&root};
  scrcpy_mapping_key(&s,&h,17,1);
  assert(map_advanced_motion(&pointer,960*256,454*256)&&last[1]==2);
  assert(map_advanced[0].lx==keymap_normalize(200,464)&&map_advanced[0].ly==keymap_normalize(300,824));
  scrcpy_mapping_key(&s,&h,17,0);assert(!map_count&&last[1]==1);
  setup(&s,&h,KEYMAP_AIM);s.p=&root;s.viewport=&s;absolute_pointer_enabled=0;
  scrcpy_mapping_key(&s,&h,17,1);
  assert(absolute_pointer_button(&pointer,0x110,1)&&map_count==2);
  assert(absolute_pointer_update(&pointer,860*256,354*256,1));
  assert(absolute_pointer_button(&pointer,0x110,0)&&map_count==1);
  map_advanced_button(&pointer,0x110,1);scrcpy_mapping_key(&s,&h,17,0);assert(!map_count);
  assert(absolute_pointer_button(&pointer,0x110,0)); /* no orphan release to app */
  assert(!absolute_pointer_update(&pointer,860*256,354*256,1)); /* forwarding restored */
  assert(!absolute_pointer_button(&pointer,0x110,1));
  /* Reuse a lower free slot for fire while aim occupies a higher slot. */
  setup(&s,&h,KEYMAP_AIM);s.p=&root;s.viewport=&s;
  h.model.count=2;h.model.points[1]=(struct keymap_point){.key=100,.nx=100,.ny=100};
  scrcpy_mapping_key(&s,&h,100,1); /* basic contact owns slot zero */
  scrcpy_mapping_key(&s,&h,17,1);assert(map_advanced[1].point.kind==KEYMAP_AIM);
  scrcpy_mapping_key(&s,&h,100,0);assert(!map_points[0]);
  assert(absolute_pointer_button(&pointer,0x110,1)&&map_fire_slot==0);
  int fire_x=map_advanced[0].lx,fire_y=map_advanced[0].ly;
  assert(absolute_pointer_update(&pointer,860*256,354*256,1));
  assert(map_advanced[0].lx==fire_x&&map_advanced[0].ly==fire_y);
  assert(map_advanced[1].lx==keymap_normalize(100,464)&&last[9]==1);
  assert(absolute_pointer_button(&pointer,0x110,0));scrcpy_mapping_key(&s,&h,17,0);
  assert(!map_count);
  /* Cancellation owns timers and all contacts; subsequent ticks do nothing. */
  setup(&s,&h,KEYMAP_REPEAT);scrcpy_mapping_key(&s,&h,17,1);
  scrcpy_mapping_cancel();before=packets;
  for(int i=0;i<100;++i)map_advanced_advance(50);
  assert(packets==before&&!map_count);
  /* A task replacement or changed task rectangle cancels before more motion. */
  setup(&s,&h,KEYMAP_REPEAT);scrcpy_mapping_key(&s,&h,17,1);
  tasks[0].width--;map_advanced_advance(50);assert(!map_count);
  setup(&s,&h,KEYMAP_REPEAT);scrcpy_mapping_key(&s,&h,17,1);
  tasks[0].id++;map_advanced_advance(50);assert(!map_count);
  setup(&s,&h,KEYMAP_REPEAT);unavailable=1;before=packets;
  scrcpy_mapping_key(&s,&h,17,1);assert(!map_count&&packets==before);
  /* A short sink write clears all pending state; ticks never reconnect/replay. */
  setup(&s,&h,KEYMAP_SWIPE);scrcpy_mapping_key(&s,&h,17,1);
  unavailable=2;map_advanced_advance(50);assert(!map_count&&map_fd==-1);
  unavailable=0;before=packets;map_advanced_advance(1000);assert(packets==before);
  /* A delayed macro poll finishes without replaying a burst of missed clicks. */
  setup(&s,&h,KEYMAP_MACRO);scrcpy_mapping_key(&s,&h,17,1);before=packets;
  map_advanced_advance(10000);assert(!map_count&&packets==before+1);
  /* Ten Android contacts maximum; an eleventh control cannot queue work. */
  setup(&s,&h,KEYMAP_REPEAT);h.model.count=11;
  for(int i=0;i<11;++i){h.model.points[i]=h.model.points[0];h.model.points[i].key=100+i;}
  for(int i=0;i<11;++i)scrcpy_mapping_key(&s,&h,100+i,1);
  assert(map_count==10);
  scrcpy_mapping_key(&s,&h,100,0);assert(map_count==9);
  before=packets;scrcpy_mapping_key(&s,&h,110,1);assert(map_count==9&&packets==before);
  scrcpy_mapping_key(&s,&h,110,0);scrcpy_mapping_key(&s,&h,110,1);assert(map_count==10);
  scrcpy_mapping_cancel();assert(!map_count);
  /* Swipe hold reaches its endpoint, stays there, and releases without reversal. */
  setup(&s,&h,KEYMAP_SWIPE);h.model.points[0].end_mode=KEYMAP_END_HOLD;
  scrcpy_mapping_key(&s,&h,17,1);map_advanced_advance(100);
  assert(map_count==1&&last[1]==2&&map_advanced[0].lx==49152);
  before=packets;map_advanced_advance(1000);assert(packets==before);
  scrcpy_mapping_key(&s,&h,17,0);assert(!map_count&&last[1]==1);
  /* A bounded tap cannot replay while the original physical key remains held. */
  setup(&s,&h,KEYMAP_BASIC);h.model.points[0].end_mode=KEYMAP_END_RELEASE;
  scrcpy_mapping_key(&s,&h,17,1);map_advanced_advance(100);assert(!map_count);
  before=packets;scrcpy_mapping_key(&s,&h,17,1);assert(packets==before);
  scrcpy_mapping_key(&s,&h,17,0);scrcpy_mapping_key(&s,&h,17,1);assert(map_count==1);
  /* Authored physical radius produces equal pixel displacement on each axis. */
  setup(&s,&h,KEYMAP_DPAD);h.model.points[0].radius=8192;h.model.points[0].ramp_ms=100;
  scrcpy_mapping_key(&s,&h,17,1);assert(sequence_count==1&&last[1]==0);
  map_advanced_advance(50);assert(map_advanced[0].ly<32768&&map_advanced[0].ly>32768-4612);
  map_advanced_advance(50);assert(map_advanced[0].ly==32768-(8192*464/824));
  /* Free mouse is a finger: no hover/wheel packets, release retains last position. */
  setup(&s,&h,KEYMAP_MOUSE_TOUCH);h.model.points[0].key=0;h.model.points[0].source=KEYMAP_SOURCE_POINTER;
  s.p=&root;s.viewport=&s;s.hints=&h;absolute_pointer_enabled=0;
  before=packets;assert(absolute_pointer_update(&pointer,860*256,354*256,1));assert(packets==before);
  assert(absolute_pointer_axis(&pointer,0,256)&&packets==before);
  assert(absolute_pointer_button(&pointer,272,1)&&map_count==1&&last[1]==0);
  assert(absolute_pointer_update(&pointer,870*256,364*256,1)&&last[1]==2);
  int finger_x=map_advanced[0].lx;
  assert(absolute_pointer_button(&pointer,272,0)&&!map_count&&last[1]==1);
  assert(finger_x==keymap_normalize(110,464));
  absolute_pointer_button(&pointer,272,1);scrcpy_mapping_cancel();before=packets;
  absolute_pointer_button(&pointer,272,1);assert(packets==before); /* held, cancelled */
  assert(absolute_pointer_button(&pointer,272,0));assert(packets==before);
  /* App compatibility "Mouse as touch" behaves like a Mouse touch control,
   * without any keymap profile, and never steals an authored left button. */
  setup(&s,&h,KEYMAP_DPAD);s.p=&root;s.viewport=&s;s.hints=0;absolute_pointer_enabled=0;
  memset(&map_fake_touch_hints,0,sizeof(map_fake_touch_hints));
  test_fake_touch="com.other.app";before=packets;
  assert(!absolute_pointer_update(&pointer,860*256,354*256,1));
  assert(!absolute_pointer_button(&pointer,272,1)&&packets==before);
  absolute_pointer_button(&pointer,272,0);
  test_fake_touch="com.other.app,org.test";before=packets;
  assert(absolute_pointer_update(&pointer,860*256,354*256,1)&&packets==before);
  assert(absolute_pointer_button(&pointer,272,1)&&map_count==1&&last[1]==0);
  assert(absolute_pointer_update(&pointer,870*256,364*256,1)&&last[1]==2);
  assert(absolute_pointer_button(&pointer,272,0)&&!map_count&&last[1]==1);
  test_fake_touch="*";
  assert(absolute_pointer_button(&pointer,272,1)&&map_count==1);
  assert(absolute_pointer_button(&pointer,272,0)&&!map_count);
  /* A key-only profile gains the finger; a mouse-bound M1 keeps its binding. */
  s.hints=&h;test_fake_touch="org.test";
  assert(absolute_pointer_button(&pointer,272,1)&&map_count==1&&map_advanced[0].point.kind==KEYMAP_MOUSE_TOUCH);
  assert(absolute_pointer_button(&pointer,272,0)&&!map_count);
  h.model.points[0]=(struct keymap_point){.key=272,.kind=KEYMAP_BASIC,.source=KEYMAP_SOURCE_MOUSE,.nx=60000,.ny=60000,.end_mode=KEYMAP_END_HOLD};
  assert(absolute_pointer_button(&pointer,272,1)&&map_count==1&&map_advanced[0].lx==60000);
  assert(absolute_pointer_button(&pointer,272,0)&&!map_count);
  test_fake_touch="";
  /* Relative hold look seeds its first event and lifts before recentering. */
  setup(&s,&h,KEYMAP_LOOK);s.p=&root;s.viewport=&s;s.hints=&h;
  h.model.points[0].look_width=1000;h.model.points[0].look_height=1000;
  scrcpy_mapping_key(&s,&h,17,1);before=packets;
  assert(absolute_pointer_update(&pointer,860*256,354*256,1)&&packets==before);
  assert(absolute_pointer_update(&pointer,861*256,354*256,1)&&last[1]==2);
  /* 39 px is five and a half regions of 1000: drag to the edge, lift, land on
   * the centre, five times over, then the rest of the motion as one last move. */
  before=sequence_count;absolute_pointer_update(&pointer,900*256,354*256,1);
  assert(sequence_count==before+16&&sequence[before+15][1]==2);
  for(int i=0;i<15;++i)assert(sequence[before+i][1]==(i%3==0?2:i%3==1?1:0));
  assert(map_advanced[0].lx==32768+keymap_normalize(140,464)-keymap_normalize(100,464)-5000);
  assert(scrcpy_mapping_escape()&&!map_count);
  /* Motion beyond eight regions in one event is dropped: the work stays
   * bounded, the finger ends down on the centre and never reverses. */
  setup(&s,&h,KEYMAP_LOOK);h.model.points[0].sensitivity_x=1000;
  scrcpy_mapping_key(&s,&h,17,1);before=sequence_count;
  assert(map_look_delta(0,(int64_t)2147483647*65535/(256*464),0));
  assert(sequence_count==before+3*MAP_LOOK_RECENTRES&&map_advanced[0].lx==32768&&map_advanced[0].down);
  for(int i=0;i<3*MAP_LOOK_RECENTRES;++i)assert(sequence[before+i][1]==(i%3==0?2:i%3==1?1:0));
  /* Captured deltas use the same inverse viewport and HWC scale as hold
   * look. Half-size presentation at 2x HWC scale turns one host pixel into four. */
  setup(&s,&h,KEYMAP_LOOK);s.p=&root;s.viewport=&s;s.hints=&h;
  s.fit_sw=464;s.fit_sh=824;s.fit_w=232;s.fit_h=412;hwc_scale_120=240;
  struct object capture_keyboard={.keyboard_focus=&s};
  pointer=(struct object){.pointer_surface=&root};s.next=&capture_keyboard;capture_keyboard.next=&pointer;
  scrcpy_mapping_key(&s,&h,17,1);map_advanced[0].point.activation=1;
  struct proxy fake_lock={0};keymap_capture.owner=&s;keymap_capture.pointer=&pointer;
  keymap_capture.locked=&fake_lock;keymap_capture.active=1;
  scrcpy_mapping_relative(&s,256,0);assert(map_advanced[0].lx==32768+4*65535/464);
  for(int n=0;n<16;++n)scrcpy_mapping_relative(&s,1,0);
  assert(map_advanced[0].lx==32768+(int)((int64_t)272*4*65535/(256*464)));
  memset(&keymap_capture,0,sizeof(keymap_capture));hwc_scale_120=120;
  /* Mouse touch and hold look both follow pointer motion when authored together. */
  setup(&s,&h,KEYMAP_LOOK);s.p=&root;s.viewport=&s;s.hints=&h;
  h.model.count=2;h.model.points[1]=(struct keymap_point){.kind=KEYMAP_MOUSE_TOUCH,.source=KEYMAP_SOURCE_POINTER,.duration=100,.repeats=1};
  scrcpy_mapping_key(&s,&h,17,1);absolute_pointer_update(&pointer,860*256,354*256,1);
  absolute_pointer_button(&pointer,272,1);assert(map_count==2);
  before=packets;absolute_pointer_update(&pointer,861*256,355*256,1);assert(packets==before+2);
  absolute_pointer_button(&pointer,272,0);scrcpy_mapping_key(&s,&h,17,0);assert(!map_count);
  /* Joystick, look, and fixed fire own independent numeric fingers. */
  setup(&s,&h,KEYMAP_DPAD);s.p=&root;s.viewport=&s;s.hints=&h;
  h.model.count=4;
  h.model.points[1]=(struct keymap_point){.key=42,.kind=KEYMAP_LOOK,.nx=32768,.ny=32768,.duration=100,.repeats=1,.look_width=8192,.look_height=8192,.sensitivity_x=100,.sensitivity_y=100};
  h.model.points[2]=(struct keymap_point){.key=272,.kind=KEYMAP_BASIC,.source=KEYMAP_SOURCE_MOUSE,.nx=60000,.ny=60000,.end_mode=KEYMAP_END_HOLD};
  h.model.points[3]=(struct keymap_point){.kind=KEYMAP_MOUSE_TOUCH,.source=KEYMAP_SOURCE_POINTER,.nx=32768,.ny=32768,.duration=100,.repeats=1};
  scrcpy_mapping_key(&s,&h,17,1);scrcpy_mapping_key(&s,&h,42,1);
  absolute_pointer_update(&pointer,860*256,354*256,1);
  absolute_pointer_button(&pointer,272,1);assert(map_count==3);
  int fire_slot=-1;
  for(int i=0;i<10;++i)if(map_advanced[i].point.source==KEYMAP_SOURCE_MOUSE)fire_slot=i;
  assert(fire_slot>=0&&map_advanced[fire_slot].lx==60000);
  absolute_pointer_update(&pointer,861*256,354*256,1);
  assert(map_advanced[fire_slot].lx==60000&&map_count==3);
  absolute_pointer_button(&pointer,272,0);assert(map_count==2);
  scrcpy_mapping_key(&s,&h,17,0);assert(map_count==1);
  scrcpy_mapping_key(&s,&h,42,0);assert(!map_count);

  /* Exercise the real pointer listeners: active playback consumes raw motion,
   * buttons and wheel even when the optional absolute mouse path is disabled. */
  setup(&s,&h,KEYMAP_MOUSE_TOUCH);s.p=&root;s.viewport=&s;s.hints=&h;
  void (*callbacks[])(void)={(void(*)(void))input_enter,(void(*)(void))input_leave,(void(*)(void))input_motion,(void(*)(void))input_button,(void(*)(void))input_axis,(void(*)(void))input_frame,(void(*)(void))input_source,(void(*)(void))input_stop,(void(*)(void))input_discrete};
  pointer=(struct object){.listener=callbacks};absolute_pointer_enabled=0;
  csd_pointer_enter(&pointer,0,1,&root,860*256,354*256);
  before=packets;csd_pointer_motion(&pointer,0,2,861*256,355*256);
  csd_pointer_axis(&pointer,0,2,0,256);
  csd_pointer_frame(&pointer,0);csd_pointer_source(&pointer,0,0);
  csd_pointer_stop(&pointer,0,2,0);csd_pointer_discrete(&pointer,0,0,1);
  csd_pointer_button(&pointer,0,2,2,273,1);csd_pointer_button(&pointer,0,2,2,273,0);
  assert(packets==before&&!forwarded_pointer);
  csd_pointer_button(&pointer,0,3,3,272,1);assert(map_count==1&&!forwarded_pointer);
  csd_pointer_motion(&pointer,0,4,862*256,356*256);assert(last[1]==2&&!forwarded_pointer);
  csd_pointer_button(&pointer,0,5,5,272,0);assert(!map_count&&last[1]==1&&!forwarded_pointer);
  csd_pointer_button(&pointer,0,5,5,272,1);assert(map_count==1);
  scrcpy_mapping_cancel();pointer.csd_suppress=1;pointer.focus_blocked_button=272;before=packets;
  csd_pointer_button(&pointer,0,5,5,272,0);assert(packets==before&&!map_mouse_latched[0]&&!pointer.focus_blocked_button);
  pointer.csd_suppress=0;
  csd_pointer_button(&pointer,0,5,5,272,1);assert(map_count==1);
  csd_pointer_button(&pointer,0,5,5,272,0);assert(!map_count);
  s.keymap_disabled=1;
  csd_pointer_motion(&pointer,0,6,863*256,357*256);
  csd_pointer_axis(&pointer,0,6,0,256);
  csd_pointer_button(&pointer,0,7,7,272,1);assert(forwarded_pointer==3);
  /* A root-to-child transfer in one dispatch preserves keyboard contacts;
   * a genuine unmatched pointer leave cancels at the dispatch boundary. */
  setup(&s,&h,KEYMAP_DPAD);s.p=&root;s.viewport=&s;s.hints=&h;
  struct proxy child_proxy={0},sub_proxy={0};
  struct object layer={.p=&child_proxy},sub={.p=&sub_proxy,.protocol_name="wl_subsurface",.surface=&layer,.parent=&s};
  pointer=(struct object){.listener=callbacks};
  s.next=&sub;sub.next=&layer;layer.next=&pointer;
  csd_pointer_enter(&pointer,0,10,&root,860*256,354*256);
  scrcpy_mapping_key(&s,&h,17,1);before=packets;
  assert(game_fit_owner(find(&root))==&s);assert(game_fit_owner(find(&child_proxy))==&s);
  csd_pointer_leave(&pointer,0,11,&root);assert(map_count==1&&pointer.keymap_pointer_leave_pending);
  csd_pointer_enter(&pointer,0,12,&child_proxy,860*256,354*256);
  assert(!pointer.keymap_pointer_leave_pending);keymap_finish_pointer_leaves(0);assert(map_count==1);assert(packets==before);
  csd_pointer_leave(&pointer,0,13,&child_proxy);keymap_finish_pointer_leaves(0);
  assert(!map_count&&last[1]==3);
  before=packets;scrcpy_mapping_key(&s,&h,17,1);assert(packets==before);
  scrcpy_mapping_key(&s,&h,17,0);
  /* A key-flash repaint of a letterboxed task must not resize its hints to
   * the outer host frame and cancel a held joystick. A real fit resize must. */
  setup(&s,&h,KEYMAP_DPAD);s.p=&root;s.viewport=&s;s.hints=&h;
  tasks[0].width=448;tasks[0].height=704;
  struct game_fit_state repaint_fit={0};s.fit=&repaint_fit;
  s.fit_sw=448;s.fit_sh=704;s.fit_w=464;s.fit_h=824;s.bw=464;s.bh=824;
  struct game_fit_rect fit_rect=game_fit_area(&s);
  assert(fit_rect.x==0&&fit_rect.y==47&&fit_rect.width==464&&fit_rect.height==729);
  struct proxy repaint_surface={0},repaint_sub={0},repaint_callback={0},repaint_sync={0};
  h.piece.surface=&repaint_surface;h.piece.subsurface=&repaint_sub;
  h.piece.width=fit_rect.width;h.piece.height=fit_rect.height;h.dirty=1;
  real_marshal=repaint_marshal;real_listen=repaint_listen;real_destroy=repaint_destroy;
  get_version=repaint_version;real_display_flush=repaint_flush;
  csd_compositor=csd_subcompositor=csd_shm=&repaint_surface;
  csd_pool_i=&repaint_pool_i;csd_buffer_i=&repaint_buffer_i;
  keymap_display=(struct wl_display *)1;keymap_sync_proxy=&repaint_sync;
  keymap_event_queue=(struct wl_event_queue *)1;keymap_display_blocked=0;
  scrcpy_mapping_key(&s,&h,17,1);assert(map_count==1);
  for(int n=0;n<3;++n){
    before=packets;h.dirty=1;keymap_callback=&repaint_callback;
    keymap_done((void *)(uintptr_t)keymap_display_epoch,&repaint_callback,0);
    assert(map_count==1&&packets==before&&h.piece.width==464&&h.piece.height==729);
    assert(h.sync_x==0&&h.sync_y==47);
  }
  s.fit_w=440;h.dirty=1;keymap_callback=&repaint_callback;
  keymap_done((void *)(uintptr_t)keymap_display_epoch,&repaint_callback,0);
  assert(!map_count&&last[1]==3); /* genuine presentation resize still cancels */
  /* Custom directions retain one joystick; walk changes its physical radius. */
  setup(&s,&h,KEYMAP_DPAD);s.p=&root;s.viewport=&s;s.hints=&h;
  h.model.points[0].key=23;h.model.points[0].up_key=23;h.model.points[0].left_key=36;
  h.model.points[0].down_key=37;h.model.points[0].right_key=38;
  h.model.points[0].walk_key=42;h.model.points[0].walk_radius=40;h.model.points[0].radius=8192;
  assert(keymap_valid(&h.model,1));
  scrcpy_mapping_key(&s,&h,42,1);assert(!map_count);
  scrcpy_mapping_key(&s,&h,23,1);assert(map_count==1);
  int walk_y=map_advanced[0].ly;assert(walk_y==32768-(8192*40/100)*464/824);
  scrcpy_mapping_key(&s,&h,38,1);assert(map_count==1&&map_advanced[0].dx==1);
  scrcpy_mapping_key(&s,&h,42,0);assert(map_advanced[0].ly<walk_y);
  scrcpy_mapping_key(&s,&h,23,0);scrcpy_mapping_key(&s,&h,38,0);assert(!map_count);
  /* Radius projection bounds skill displacement in physical pixels. */
  setup(&s,&h,KEYMAP_SKILL);s.p=&root;s.viewport=&s;s.hints=&h;
  pointer=(struct object){.pointer_surface=&root};s.next=&pointer;
  h.model.points[0].radius=8192;h.model.points[0].cancel_key=46;
  h.model.points[0].cancel_x=60000;h.model.points[0].cancel_y=10000;
  scrcpy_mapping_key(&s,&h,17,1);
  map_advanced_motion(&pointer,1223*256,977*256);
  int64_t sx=(int64_t)(map_advanced[0].lx-32768)*464,sy=(int64_t)(map_advanced[0].ly-32768)*824;
  assert(map_length((uint64_t)(sx*sx+sy*sy))<=8192ULL*464);
  scrcpy_mapping_key(&s,&h,46,1);assert(!map_count&&last[1]==1);
  assert(sequence[sequence_count-2][1]==2);
  scrcpy_mapping_key(&s,&h,17,1);assert(!map_count); /* no replay after cancel */
  setup(&s,&h,KEYMAP_SKILL);h.model.points[0].skill_mode=KEYMAP_SKILL_TOGGLE;
  scrcpy_mapping_key(&s,&h,17,1);scrcpy_mapping_key(&s,&h,17,0);assert(map_count==1);
  scrcpy_mapping_key(&s,&h,17,1);assert(!map_count&&last[1]==1);
  setup(&s,&h,KEYMAP_SKILL);h.model.points[0].skill_mode=KEYMAP_SKILL_IMMEDIATE;
  scrcpy_mapping_key(&s,&h,17,1);assert(!map_count&&sequence_count==2&&last[1]==1);
  before=packets;scrcpy_mapping_key(&s,&h,17,1);assert(packets==before);
  /* Right-click walk converts cursor direction to joystick, never cursor tap. */
  setup(&s,&h,KEYMAP_BASIC);keymap_set_kind(&h.model.points[0],KEYMAP_WALK);
  s.p=&root;s.viewport=&s;s.hints=&h;pointer=(struct object){.pointer_surface=&root};s.next=&pointer;
  absolute_pointer_update(&pointer,1223*256,566*256,1);
  absolute_pointer_button(&pointer,273,1);assert(map_count==1&&sequence[0][1]==0);
  assert(map_advanced[0].lx>32768&&map_advanced[0].ly>=32668&&map_advanced[0].ly<=32868);
  absolute_pointer_button(&pointer,273,0);assert(!map_count&&last[1]==1);
  joystick_cases();eleventh_contact();every_contact_ends_once();flick_equals_slow();
  fake_ms=0;
  return 0;
}
