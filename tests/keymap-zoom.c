/* Zoom control: the mouse wheel drives a two-finger pinch. Host-only; the
 * scrcpy socket is the recording mock from scrcpy-mapping.c. */
#define main mapping_baseline_main
#include "scrcpy-mapping.c"
#undef main
static struct proxy root;
static struct object s,pointer,keyboard;
static struct keymap_overlay h;
enum { TASK_X=760,TASK_Y=154,TASK_W=464,TASK_H=824,NOTCH=2560 };
static int action(int i){return sequence[i][1];}
static int finger(int i){return sequence[i][9];}
static int px(int i){return sequence[i][10]<<24|sequence[i][11]<<16|sequence[i][12]<<8|sequence[i][13];}
static int py(int i){return sequence[i][14]<<24|sequence[i][15]<<16|sequence[i][16]<<8|sequence[i][17];}
/* Distance between the two pinch fingers after the last pair of packets. */
static int gap(void){return px(sequence_count-1)-px(sequence_count-2);}
static int inside(int i){return px(i)>=TASK_X&&px(i)<TASK_X+TASK_W&&py(i)>=TASK_Y&&py(i)<TASK_Y+TASK_H;}
static void fresh(void) {
  scrcpy_mapping_cancel();memset(map_held,0,sizeof(map_held));memset(map_mouse_latched,0,sizeof(map_mouse_latched));
  map_fd=-1;unavailable=0;sequence_count=0;absolute_pointer_enabled=0;scale_has_viewporter=1;
  s=(struct object){.app=1,.has_bounds=1,.app_id="org.test",.bw=TASK_W,.bh=TASK_H,.p=&root,.hints=&h,.next=&pointer};
  s.viewport=&s;objects=&s;
  pointer=(struct object){.pointer_surface=&root,.next=&keyboard};
  keyboard=(struct object){.keyboard_focus=&s};
  tasks[0]=(struct task){.id=5,.x=TASK_X,.y=TASK_Y,.width=TASK_W,.height=TASK_H,.package="org.test"};task_count=1;
  h=(struct keymap_overlay){.passive=1,.task=5,.package="org.test",.model={.count=1,.points={{.nx=32768,.ny=32768}}}};
  keymap_set_kind(&h.model.points[0],KEYMAP_ZOOM);
  assert(keymap_valid(&h.model,1));
}
static void point_at(int x,int y){absolute_pointer_update(&pointer,x*256,y*256,1);}
static int wheel(int value){return absolute_pointer_axis(&pointer,0,value);}
static void rest(void){map_zoom_last-=MAP_ZOOM_IDLE_MS+50;scrcpy_mapping_tick();}
int main(void) {
  struct keymap_point *zoom=&h.model.points[0];
  /* Wheel up: two fingers land either side of the pointer, then move apart. */
  fresh();point_at(992,566);assert(!sequence_count);
  assert(wheel(-NOTCH)==1&&sequence_count==4&&map_count==2);
  assert(action(0)==0&&action(1)==0&&action(2)==2&&action(3)==2);
  assert(finger(0)!=finger(1)&&finger(2)==finger(0)&&finger(3)==finger(1));
  assert(py(0)==566&&py(1)==566&&py(2)==566&&py(3)==566);
  assert(px(0)+px(1)>=2*992-1&&px(0)+px(1)<=2*992+1); /* symmetric about the pointer */
  int landed=px(1)-px(0),opened=gap();
  assert(landed>=72&&landed<=76&&opened>landed); /* 8% of the short edge each side */
  assert(opened*100>=landed*113&&opened*100<=landed*117); /* one notch: 15% */
  /* More steps continue the same pinch: moves only, no second touch-down. */
  assert(wheel(-NOTCH)==1&&sequence_count==6&&action(4)==2&&action(5)==2&&map_count==2);
  int wider=gap();assert(wider>opened);
  scrcpy_mapping_tick();assert(sequence_count==6&&map_count==2); /* not idle yet */
  /* Wheel down inside the same pinch closes it again by the same ratio. */
  assert(wheel(NOTCH)==1&&sequence_count==8&&gap()>=opened-1&&gap()<=opened+1);
  /* Idle wheel: both fingers lift, once. */
  rest();assert(sequence_count==10&&action(8)==1&&action(9)==1&&!map_count);
  for(int i=0;i<10;++i)assert(!map_advanced[i].owner&&!map_points[i]);
  scrcpy_mapping_tick();assert(sequence_count==10);
  /* Wheel down starts a new pinch from the wide distance and closes it. */
  assert(wheel(NOTCH)==1&&sequence_count==14&&action(10)==0&&action(11)==0&&map_count==2);
  int wide=px(11)-px(10);assert(wide>=220&&wide<=224&&gap()<wide); /* 24% each side */
  /* Fingers never meet: at the closest distance they lift, and the next step
   * starts over from the wide distance. */
  int steps=0,closest=gap();
  while(map_count&&steps<40){wheel(NOTCH);++steps;if(map_count)closest=gap();}
  assert(!map_count&&steps>2&&steps<40&&closest>=36);
  assert(action(sequence_count-1)==1&&action(sequence_count-2)==1);
  assert(px(sequence_count-3)-px(sequence_count-4)>=36); /* last move stopped at 4% each side */
  int before=sequence_count;
  assert(wheel(NOTCH)==1&&action(before)==0&&px(before+1)-px(before)==wide&&map_count==2);
  rest();assert(!map_count);
  /* Zooming in stops before the fingers leave the task, then lifts. */
  before=sequence_count;steps=0;
  while((!steps||map_count)&&steps<40){wheel(-NOTCH);++steps;}
  assert(!map_count&&steps>4&&steps<40);
  for(int i=before;i<sequence_count;++i)assert(inside(i));
  assert(px(sequence_count-3)-px(sequence_count-4)<=TASK_W*9/10+2); /* 45% each side at most */
  /* Pointer on the task edge: the pinch centre moves inward. */
  fresh();point_at(TASK_X+2,TASK_Y+1);
  assert(wheel(NOTCH)==1&&sequence_count==4&&map_count==2);
  for(int i=0;i<4;++i)assert(inside(i)&&px(i)>TASK_X&&py(i)>TASK_Y);
  assert(px(1)-px(0)>=220);
  rest();
  /* "Centre: this spot" pinches around the control, wherever the pointer is. */
  fresh();zoom->invert_y=KEYMAP_ZOOM_AT_SPOT;zoom->nx=20000;zoom->ny=49152;assert(keymap_valid(&h.model,1));
  point_at(1100,300);
  assert(wheel(-NOTCH)==1&&sequence_count==4);
  assert((px(0)+px(1))/2>=TASK_X+140&&(px(0)+px(1))/2<=TASK_X+142&&py(0)>=TASK_Y+616&&py(0)<=TASK_Y+618);
  rest();
  /* Without a pointer position the pinch also falls back to the control's spot. */
  fresh();
  assert(wheel(-NOTCH)==1&&sequence_count==4&&(px(0)+px(1))/2>=TASK_X+231&&(px(0)+px(1))/2<=TASK_X+232);
  rest();
  /* Zoom speed scales each step; tiny smooth-scroll steps add up. */
  fresh();point_at(992,566);wheel(-NOTCH);int normal=map_advanced[0].ramp;rest();
  zoom->sensitivity_x=200;wheel(-NOTCH);assert(map_advanced[0].ramp>normal);rest();
  zoom->sensitivity_x=100;before=sequence_count;
  wheel(-1);assert(sequence_count==before+2&&map_count==2); /* landed, too small to move */
  for(int i=1;i<10;++i)wheel(-256);
  assert(map_advanced[0].ramp>normal-normal/50&&map_advanced[0].ramp<=normal);rest();
  /* The horizontal wheel and a zero step never start a pinch. */
  before=sequence_count;assert(absolute_pointer_axis(&pointer,1,NOTCH)==0&&sequence_count==before);
  assert(wheel(0)==1&&sequence_count==before&&!map_count);
  /* A held Mouse touch finger is not disturbed, and keeps following the mouse. */
  fresh();h.model.count=2;h.model.points[1]=(struct keymap_point){.nx=1000,.ny=1000};
  keymap_set_kind(&h.model.points[1],KEYMAP_MOUSE_TOUCH);assert(keymap_valid(&h.model,1));
  point_at(900,400);
  assert(absolute_pointer_button(&pointer,272,1)&&map_count==1&&map_advanced[0].point.kind==KEYMAP_MOUSE_TOUCH);
  before=sequence_count;
  assert(wheel(-NOTCH)==1&&map_count==3&&sequence_count==before+4);
  for(int i=before;i<sequence_count;++i)assert(finger(i)==1||finger(i)==2);
  before=sequence_count;point_at(910,410);
  assert(sequence_count==before+1&&finger(before)==0&&action(before)==2&&map_count==3);
  rest();assert(map_count==1&&map_advanced[0].down&&action(sequence_count-1)==1&&finger(sequence_count-1)!=0);
  wheel(-NOTCH);assert(map_count==3);
  before=sequence_count;
  assert(absolute_pointer_button(&pointer,272,0)&&map_count==2); /* releasing the click keeps the pinch */
  assert(sequence_count==before+1&&finger(before)==0&&action(before)==1);
  assert(absolute_pointer_button(&pointer,272,1)&&map_count==3&&map_advanced[0].point.kind==KEYMAP_MOUSE_TOUCH);
  rest();assert(map_count==1);
  assert(absolute_pointer_button(&pointer,272,0)&&!map_count);
  /* A held joystick keeps its contact through a pinch as well. */
  fresh();h.model.count=2;h.model.points[1]=(struct keymap_point){.nx=16384,.ny=49152};
  keymap_set_kind(&h.model.points[1],KEYMAP_DPAD);assert(keymap_valid(&h.model,1));
  point_at(992,566);
  assert(scrcpy_mapping_key(&s,&h,17,1)&&map_count==1);
  wheel(-NOTCH);assert(map_count==3);
  rest();assert(map_count==1&&map_advanced[0].point.kind==KEYMAP_DPAD&&map_advanced[0].down);
  scrcpy_mapping_key(&s,&h,17,0);assert(!map_count);
  /* Slow continuous scrolling outlives every timed control: time alone never
   * lifts or re-presses a pinch finger while wheel steps keep coming. */
  fresh();point_at(992,566);wheel(-NOTCH/4);before=sequence_count;
  for(int i=0;i<12;++i){map_advanced_advance(100);map_zoom_last=map_monotonic_ms();scrcpy_mapping_tick();wheel(-NOTCH/4);}
  assert(map_count==2&&sequence_count==before+24);
  for(int i=before;i<sequence_count;++i)assert(action(i)==2);
  rest();assert(!map_count);
  /* Fewer than two free contacts: the step is swallowed and nothing is sent. */
  fresh();point_at(992,566);assert(map_connect());
  for(int i=0;i<9;++i)map_points[i]=769;
  before=sequence_count;assert(wheel(-NOTCH)==1&&sequence_count==before&&!map_count);
  memset(map_points,0,sizeof(map_points));
  /* "Ctrl + scroll": plain scroll keeps its old path, Ctrl + scroll pinches. */
  fresh();zoom->activation=KEYMAP_ZOOM_CTRL;assert(keymap_valid(&h.model,1));point_at(992,566);
  assert(wheel(-NOTCH)==0&&!sequence_count&&!map_count&&!map_zoom_wheel(&pointer));
  absolute_pointer_enabled=1;point_at(992,566);before=sequence_count;
  assert(wheel(-NOTCH)==1&&sequence_count==before+1&&packet_size==21&&!map_count); /* ordinary wheel packet */
  absolute_pointer_enabled=0;
  keyboard.keyboard_mods=4;before=sequence_count;
  assert(map_zoom_wheel(&pointer)&&wheel(-NOTCH)==1&&sequence_count==before+4&&map_count==2);
  keyboard.keyboard_mods=0;
  assert(wheel(-NOTCH)==0&&map_count==2); /* Ctrl let go: no more steps, */
  rest();assert(!map_count);              /* and the fingers lift when idle */
  keyboard.keyboard_mods=1;assert(wheel(-NOTCH)==0&&!map_count); /* Shift is not Ctrl */
  /* "Scroll" owns the wheel's companion events over the game, never without a Zoom. */
  fresh();assert(map_zoom_wheel(&pointer));
  zoom->kind=KEYMAP_BASIC;zoom->source=KEYMAP_SOURCE_KEY;zoom->key=30;
  point_at(992,566);assert(!map_zoom_wheel(&pointer)&&wheel(-NOTCH)==0&&!sequence_count&&!map_count);
  /* Cancel paths lift both fingers; the next step starts a new pinch. */
  fresh();point_at(992,566);wheel(-NOTCH);assert(map_count==2);
  scrcpy_mapping_cancel();assert(!map_count&&last[1]==3);
  for(int i=0;i<10;++i)assert(!map_advanced[i].owner&&!map_points[i]);
  before=sequence_count;rest();assert(sequence_count==before);
  point_at(992,566);before=sequence_count;
  assert(wheel(-NOTCH)==1&&action(before)==0&&action(before+1)==0&&map_count==2);
  /* F3 turns mapping off: fingers lift, and the wheel is no longer taken. */
  s.keymap_disabled=1;scrcpy_mapping_tick();assert(!map_count&&last[1]==3);
  before=sequence_count;assert(wheel(-NOTCH)==0&&sequence_count==before&&!map_zoom_wheel(&pointer));
  s.keymap_disabled=0;
  /* Opening the editor. */
  point_at(992,566);wheel(-NOTCH);assert(map_count==2);
  struct keymap_overlay editor={.task=5,.package="org.test"};
  s.overlay=&editor;scrcpy_mapping_tick();assert(!map_count&&last[1]==3);
  before=sequence_count;assert(wheel(-NOTCH)==0&&sequence_count==before);
  /* Try inside the editor plays the draft, Zoom included. */
  editor.testing=1;editor.model=h.model;point_at(992,566);
  assert(wheel(-NOTCH)==1&&map_count==2);
  editor.testing=0;scrcpy_mapping_tick();assert(!map_count);
  s.overlay=0;
  /* Resizing the window, and Android moving or resizing the task. */
  point_at(992,566);wheel(-NOTCH);assert(map_count==2);
  s.resize.dragging=1;scrcpy_mapping_tick();assert(!map_count&&last[1]==3);
  before=sequence_count;assert(wheel(-NOTCH)==0&&sequence_count==before);
  s.resize.dragging=0;
  point_at(992,566);wheel(-NOTCH);assert(map_count==2);
  tasks[0].width=400;before=sequence_count;
  assert(wheel(-NOTCH)==1&&!map_count&&sequence_count==before+1&&last[1]==3);
  tasks[0].width=TASK_W;
  /* Keyboard focus in another window: the wheel is not a pinch there. */
  struct object other={.app=1};keyboard.keyboard_focus=&other;
  before=sequence_count;assert(wheel(-NOTCH)==0&&sequence_count==before&&!map_count);
  keyboard.keyboard_focus=&s;
  /* A dead control socket clears the pinch instead of leaving fingers down. */
  point_at(992,566);wheel(-NOTCH);assert(map_count==2);
  unavailable=2;assert(wheel(-NOTCH)==1&&!map_count&&map_fd<0);
  for(int i=0;i<10;++i)assert(!map_advanced[i].owner&&!map_points[i]);
  unavailable=0;
  return 0;
}
