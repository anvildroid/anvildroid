#define ANVIL_KEYMAP_EDITOR 1
#include "../native/bridge/bridge.c"
#include <assert.h>
int __android_log_print(int l,const char *t,const char *f,...) {(void)l;(void)t;(void)f;return 0;}
static void click(struct object *p,struct keymap_rect r) {
  assert(r.w>0&&r.h>0);p->csd_x=r.x+r.w/2;p->csd_y=r.y+r.h/2;
  keymap_overlay_button(p,272,1);keymap_overlay_button(p,272,0);
}
static void at(struct object *p,int x,int y) {click(p,(struct keymap_rect){x,y,1,1});}
static int tool_row(struct keymap_overlay *f,int tool) {
  for(int row=0;row<keymap_palette_count(f);++row)if(keymap_palette_tool(f,row)==tool)return row;
  return -1;
}
static void click_row(struct object *p,struct keymap_overlay *f,int row) {
  assert(row>=0);f->palette_scroll=0;
  while(!keymap_type_rect(f,row).w)keymap_editor_scroll(f,1);
  click(p,keymap_type_rect(f,row));
}
/* Opens Add and clicks a tool, going through "More controls..." when needed. */
static void pick(struct object *p,struct keymap_overlay *f,int tool) {
  if(f->panel_hidden)click(p,keymap_layout(f->piece.width,f->piece.height,1).toggle);
  if(!f->type_open)click(p,keymap_layout(f->piece.width,f->piece.height,0).add);
  assert(f->type_open&&!f->palette_more);
  if(tool_row(f,tool)<0){click_row(p,f,tool_row(f,KT_MORE));assert(f->type_open&&f->palette_more);}
  click_row(p,f,tool_row(f,tool));
}
static void choose_type(struct object *p,struct keymap_overlay *f,int kind) {
  pick(p,f,kind);
  assert(!f->type_open&&f->placement_kind==kind&&f->model.placing);
}
static void premultiplied(const uint32_t *pixels,size_t n) {
  for(size_t i=0;i<n;++i){unsigned a=pixels[i]>>24;assert(((pixels[i]>>16)&255)<=a&&((pixels[i]>>8)&255)<=a&&(pixels[i]&255)<=a);}
}
static void (*key_sink[])(void)={0,0,0,0,0,0};
static void press(struct object *owner,unsigned code) {
  struct object keyboard={.keyboard_focus=owner,.listener=key_sink};
  keymap_key(&keyboard,0,1,1,code,1);keymap_key(&keyboard,0,1,1,code,0);
}
static void field(struct object *p,struct keymap_overlay *f,int id,int side) {
  int fields[32],n=keymap_inspector_fields(f,fields),index=-1;
  for(int i=0;i<n;++i)if(fields[i]==id)index=i;
  assert(index>=0);f->inspector_scroll=index;
  struct keymap_rect r=keymap_layout(f->piece.width,f->piece.height,0).properties[0];
  p->csd_x=side<0?r.x+4:side>0?r.x+r.w-4:r.x+r.w/2;p->csd_y=r.y+r.h/2;
  keymap_overlay_button(p,272,1);keymap_overlay_button(p,272,0);
}
static void test_ui(int w,int h) {
  struct keymap_overlay f={.piece={.width=w,.height=h}};f.model.selected=-1;
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  struct keymap_layout l=keymap_layout(w,h,0);
  assert(keymap_ui_hit(l,l.save.x+2,l.save.y+2)==2);
  choose_type(&pointer,&f,KEYMAP_BASIC);
  click(&pointer,l.toggle);assert(f.panel_hidden);
  at(&pointer,w/2,h/2);assert(f.model.count==1&&f.binding_capture);
  assert(!f.model.points[0].key); /* Placement click never becomes Mouse1. */
  assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,57));f.binding_capture=0;
  int nx=f.model.points[0].nx,ny=f.model.points[0].ny;
  click(&pointer,keymap_layout(w,h,1).toggle);assert(!f.panel_hidden);
  assert(f.model.points[0].nx==nx&&f.model.points[0].ny==ny);
  click(&pointer,l.save);assert(f.save_pending);f.save_pending=0;
  size_t n=(size_t)w*h;uint32_t *pixels=calloc(n+2,4);assert(pixels);
  pixels[0]=0x12345678;pixels[n+1]=0x87654321;
  for(int page=0;page<2;++page)for(int row=0;f.palette_more=page,row<keymap_palette_count(&f);++row){
    f.type_open=1;f.palette_scroll=row;
    struct keymap_rect r=keymap_type_rect(&f,row);
    assert(r.x>=0&&r.y>=0&&r.x+r.w<=w&&r.y+r.h<=h);
    assert(keymap_type_hit(&f,r.x+2,r.y+2)==40+row);
    assert(*keymap_tool_label(keymap_palette_tool(&f,row))&&*keymap_tool_description(keymap_palette_tool(&f,row)));
    keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  }
  f.type_open=0;f.palette_more=0;keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  /* Every state the redesign draws stays inside the buffer, at every size. */
  f.model.selected=0;f.binding_capture=1;f.capture_field=KP_BIND;
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  f.binding_capture=0;f.model.placing=1;f.placement_kind=KEYMAP_SKILL;f.pointer_valid=1;f.pointer_x=3;f.pointer_y=h-2;
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  f.model.placing=0;f.confirm_discard=1;
  struct keymap_confirm c=keymap_confirm_layout(w,h);
  struct keymap_rect inside[]={c.box,c.discard,c.keep};
  for(int i=0;i<3;++i)assert(inside[i].x>=0&&inside[i].y>=0&&inside[i].x+inside[i].w<=w&&inside[i].y+inside[i].h<=h&&inside[i].h>=24);
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  f.confirm_discard=0;f.panel_hidden=1;keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  /* Hidden panel: Save, Cancel and the status line stay reachable. */
  struct keymap_layout hidden=keymap_layout(w,h,1);
  assert(keymap_ui_hit(hidden,hidden.save.x+2,hidden.save.y+2)==2&&keymap_ui_hit(hidden,hidden.cancel.x+2,hidden.cancel.y+2)==5);
  assert(hidden.status.w>0&&hidden.save.x+hidden.save.w<=w&&hidden.cancel.x+hidden.cancel.w<=w);
  click(&pointer,hidden.save);assert(f.save_pending);f.save_pending=0;f.panel_hidden=0;
  f.dragging=1;f.drag_moved=1;keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);f.dragging=0;f.drag_moved=0;
  f.notice_ticks=5;snprintf(f.notice,sizeof(f.notice),"Controls off - F3 turns them on");f.disabled=1;
  keymap_hints_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  assert(pixels[0]==0x12345678&&pixels[n+1]==0x87654321);
  /* Hit targets a pointer has to land on are at least 24 px where they fit. */
  if(h>=200){
    assert(l.up.h>=24&&l.down.h>=24&&l.detach.h>=24&&l.detach.w>=60);
    assert(keymap_point_hit(&f.model,w,h,w/2+16,h/2-34)==100&&keymap_point_hit(&f.model,w,h,w/2+36,h/2-14)==100);
  }
  free(pixels);free(f.history);
}
static void test_authoring(void) {
  struct keymap_overlay f={.piece={.width=1000,.height=700},.baseline_valid=1};f.model.selected=-1;f.baseline=f.model;
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  struct keymap_layout l=keymap_layout(1000,700,0);
  choose_type(&pointer,&f,KEYMAP_BASIC);at(&pointer,250,250);
  assert(f.model.count==1&&f.binding_capture&&f.model.points[0].key==0);
  keymap_overlay_button(&pointer,273,1);keymap_overlay_button(&pointer,273,0);
  assert(!f.binding_capture&&f.model.points[0].source==KEYMAP_SOURCE_MOUSE&&f.model.points[0].key==273);
  struct keymap_point *q=&f.model.points[0];assert(q->duration==50&&q->end_mode==KEYMAP_END_RELEASE);
  /* Click the label, then bind Space; the opening click cannot bind Mouse1. */
  at(&pointer,250,250);assert(f.binding_capture&&q->key==273);
  assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,57));f.binding_capture=0;
  /* The same label supports dragging when movement exceeds click slop. */
  pointer.csd_x=250;pointer.csd_y=250;keymap_overlay_button(&pointer,272,1);
  pointer.csd_x=300;pointer.csd_y=280;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(q->nx==keymap_normalize(300,1000)&&q->ny==keymap_normalize(280,700)&&!f.binding_capture);
  click(&pointer,l.undo);assert(q->nx==keymap_normalize(250,1000));
  click(&pointer,l.redo);assert(q->nx==keymap_normalize(300,1000));
  field(&pointer,&f,KP_END,0);assert(keymap_effective_hold(q));
  click(&pointer,l.clone);assert(f.model.count==2&&f.binding_capture&&!f.model.points[1].key);
  assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,19));f.binding_capture=0;
  click(&pointer,l.test);assert(f.testing&&!f.save_pending);
  assert(!keymap_overlay_axis(&pointer,0,256));
  click(&pointer,(struct keymap_rect){12,12,184,30});assert(!f.testing&&!f.close_pending&&!f.save_pending);
  /* Choosing another tool preserves the current control and arms a placement. */
  struct keymap_point before=f.model.points[1];choose_type(&pointer,&f,KEYMAP_SWIPE);
  assert(!memcmp(&before,&f.model.points[1],sizeof(before)));at(&pointer,420,400);
  assert(f.model.count==3&&f.model.points[2].kind==KEYMAP_SWIPE&&f.binding_capture);
  assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,44));f.binding_capture=0;
  field(&pointer,&f,KP_DURATION,1);assert(f.model.points[2].duration==300);
  field(&pointer,&f,KP_DURATION,0);assert(f.numeric_capture);
  f.numeric_value=750;keymap_numeric_apply(&f);assert(!f.numeric_capture&&f.model.points[2].duration==750);
  /* Cancel on a changed draft asks first; Keep editing leaves it untouched. */
  struct keymap_model draft=f.model;
  click(&pointer,l.cancel);assert(f.confirm_discard&&!f.close_pending&&!f.ack_pending);
  click(&pointer,l.save);assert(!f.save_pending&&f.confirm_discard); /* modal */
  click(&pointer,keymap_confirm_layout(1000,700).keep);
  assert(!f.confirm_discard&&!f.close_pending&&keymap_same_controls(&draft,&f.model));
  click(&pointer,l.cancel);click(&pointer,keymap_confirm_layout(1000,700).discard);
  assert(f.close_pending&&f.ack_pending==3&&!f.save_pending);
  free(f.history);
  /* The shooter starter is two existing MIT controls, added by one click. */
  f=(struct keymap_overlay){.piece={.width=1000,.height=700}};f.model.selected=-1;
  pick(&pointer,&f,KT_FPS);assert(!f.type_open&&!f.model.placing&&!f.status_error);
  assert(f.model.points[1].nx<keymap_normalize(keymap_layout(1000,700,0).panel.x,1000)); /* not under the panel */
  assert(f.model.count==2&&f.model.points[0].kind==KEYMAP_LOOK&&f.model.points[0].activation);
  assert(f.model.points[1].kind==KEYMAP_BASIC&&f.model.points[1].source==KEYMAP_SOURCE_MOUSE&&f.model.points[1].key==272&&keymap_effective_hold(&f.model.points[1]));
  assert(keymap_valid(&f.model,1));free(f.history);
}
static void test_capture_then_drag(void) {
  struct keymap_overlay f={.piece={.width=1000,.height=700}};f.model.selected=-1;
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  assert(keymap_add(&f.model,250,250,1000,700));keymap_set_kind(&f.model.points[0],KEYMAP_BASIC);
  assert(keymap_assign(&f.model,44));
  assert(keymap_add(&f.model,500,400,1000,700));keymap_set_kind(&f.model.points[1],KEYMAP_BASIC);
  assert(keymap_assign_source(&f.model,KEYMAP_SOURCE_MOUSE,272));
  struct keymap_point *q=&f.model.points[0];f.model.selected=0;
  for(int ring=0;ring<2;++ring){
    int cx=(int)((int64_t)q->nx*999/65535),cy=(int)((int64_t)q->ny*699/65535);
    at(&pointer,cx,cy);assert(f.binding_capture&&!f.model.error);
    pointer.csd_x=cx+(ring?25:0);pointer.csd_y=cy;
    keymap_overlay_button(&pointer,272,1);
    assert(q->source==KEYMAP_SOURCE_KEY&&q->key==44&&!f.model.error&&f.deferred_binding);
    pointer.csd_x=cx+50;pointer.csd_y=cy+30;keymap_overlay_motion(&pointer);
    assert(!f.binding_capture&&!f.model.error);
    keymap_overlay_button(&pointer,272,0);
    assert(q->nx==keymap_normalize(cx+50,1000)&&q->ny==keymap_normalize(cy+30,700));
    assert(q->source==KEYMAP_SOURCE_KEY&&q->key==44&&keymap_valid(&f.model,1));
  }
  int cx=(int)((int64_t)q->nx*999/65535),cy=(int)((int64_t)q->ny*699/65535);
  at(&pointer,cx,cy);assert(f.binding_capture);
  /* With capture armed, a true click still binds M1, and checks conflicts
   * on release rather than turning a possible drag into a failed binding. */
  keymap_overlay_button(&pointer,272,1);assert(!f.model.error&&q->key==44);
  keymap_overlay_button(&pointer,272,0);assert(f.model.error==1&&f.binding_capture&&q->key==44);
  f.model.selected=1;keymap_remove(&f.model);f.model.selected=0;f.model.error=0;
  keymap_overlay_button(&pointer,272,1);assert(q->key==44);
  keymap_overlay_button(&pointer,272,0);assert(!f.binding_capture&&q->source==KEYMAP_SOURCE_MOUSE&&q->key==272);
  free(f.history);
}
static void test_availability_affordance(void) {
  struct keymap_overlay f={.piece={.width=1000,.height=700}};f.model.selected=-1;
  assert(keymap_add(&f.model,250,250,1000,700));
  struct keymap_point *q=&f.model.points[0];keymap_set_kind(q,KEYMAP_LOOK);q->key=19;
  assert(!keymap_editor_can_clone(&f));
  int fields[32],count=keymap_inspector_fields(&f,fields),row=-1;
  for(int i=0;i<count;++i)if(fields[i]==KP_CAPTURE)row=i;
  assert(row>=0);char text[100];
  const char *states[]={"unavailable","Camera","starting","active"};
  for(int state=0;state<4;++state){
    f.capture_status=state;
    assert(strstr(keymap_property_label(&f,row,text,sizeof(text)),states[state]));
    assert(!strstr(text,"API"));
    assert(keymap_property_enabled(&f,row)==(state!=0));
  }
  f.capture_status=0;keymap_property_action(&f,row,0);assert(!q->activation);
  f.capture_status=1;keymap_property_action(&f,row,0);assert(q->activation);
  f.capture_status=0;assert(keymap_property_enabled(&f,row)); /* Can leave saved capture mode. */
  keymap_property_action(&f,row,0);assert(q->activation==KEYMAP_CAMERA_AUTO);
  assert(strstr(keymap_property_label(&f,row,text,sizeof(text)),"always on"));
  keymap_property_action(&f,row,0);assert(!q->activation&&!keymap_property_enabled(&f,row));
  int singletons[]={KEYMAP_LOOK,KEYMAP_MOUSE_TOUCH,KEYMAP_WALK,KEYMAP_ZOOM};
  for(unsigned i=0;i<sizeof(singletons)/sizeof(singletons[0]);++i){
    keymap_set_kind(q,singletons[i]);assert(!keymap_editor_can_clone(&f));
    keymap_editor_clone(&f);assert(f.model.count==1);
  }
  keymap_set_kind(q,KEYMAP_BASIC);assert(keymap_editor_can_clone(&f));
  free(f.history);
}
static void test_automatic_camera_authoring(void) {
  struct keymap_overlay f={.piece={.width=1000,.height=700},.capture_status=1};f.model.selected=-1;
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  choose_type(&pointer,&f,KEYMAP_LOOK);at(&pointer,400,350);
  struct keymap_point *q=&f.model.points[0];
  assert(q->kind==KEYMAP_LOOK&&q->activation==KEYMAP_CAMERA_AUTO&&q->key==63&&q->suspend_key==56);
  assert(!f.binding_capture&&keymap_valid(&f.model,1));
  char label[100];assert(!strcmp(keymap_point_label(q,label,sizeof(label)),"F5"));
  field(&pointer,&f,KP_BIND,0);assert(f.binding_capture);
  assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,87));f.binding_capture=0;
  field(&pointer,&f,KP_CAPTURE,0);assert(q->activation==KEYMAP_CAMERA_HOLD&&!f.binding_capture);
  field(&pointer,&f,KP_CAPTURE,0);assert(q->activation==KEYMAP_CAMERA_TOGGLE);
  field(&pointer,&f,KP_CAPTURE,0);assert(q->activation==KEYMAP_CAMERA_AUTO);
  click(&pointer,keymap_layout(1000,700,0).test);assert(f.testing&&!f.save_pending);
  free(f.history);
  f=(struct keymap_overlay){.piece={.width=1000,.height=700}};
  keymap_editor_fps(&f,400,350);
  assert(f.model.count==2&&f.model.points[0].activation==KEYMAP_CAMERA_AUTO);
  assert(f.model.points[0].key==63&&f.model.points[1].key==272&&keymap_valid(&f.model,1));
}
static void test_inspector(void) {
  struct keymap_overlay f={.piece={.width=1000,.height=700},.capture_status=1};f.model.selected=-1;
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  choose_type(&pointer,&f,KEYMAP_DPAD);at(&pointer,250,250);
  struct keymap_point *q=&f.model.points[0];assert(q->key==17&&!f.binding_capture);
  field(&pointer,&f,KP_DIRECTIONS,0);assert(q->up_key==103&&q->left_key==105&&q->key==103);
  field(&pointer,&f,KP_UP,0);assert(f.binding_capture&&f.capture_field==KP_UP);
  assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,16));f.binding_capture=0;assert(q->key==16);
  field(&pointer,&f,KP_WALK_KEY,0);assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,42));f.binding_capture=0;
  field(&pointer,&f,KP_WALK_RADIUS,0);f.numeric_value=35;keymap_numeric_apply(&f);assert(q->walk_radius==35);
  field(&pointer,&f,KP_RAMP,-1);assert(q->ramp_ms==60);
  field(&pointer,&f,KP_WALK_KEY,0);keymap_editor_clear_optional(&f);assert(!q->walk_key&&!q->walk_radius&&keymap_valid(&f.model,1));
  choose_type(&pointer,&f,KEYMAP_SKILL);at(&pointer,400,400);q=&f.model.points[1];
  assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,18));f.binding_capture=0;
  field(&pointer,&f,KP_SKILL_MODE,0);assert(q->skill_mode==1);
  field(&pointer,&f,KP_CANCEL_KEY,0);assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,19));f.binding_capture=0;
  field(&pointer,&f,KP_CANCEL_X,0);f.numeric_value=80;keymap_numeric_apply(&f);assert(q->cancel_x>52000);
  field(&pointer,&f,KP_CANCEL_KEY,0);keymap_editor_clear_optional(&f);assert(!q->cancel_key&&!q->cancel_x&&keymap_valid(&f.model,1));
  /* Wheel and small-window scrolling expose fields without cycling pages. */
  f.piece.width=300;f.piece.height=120;f.inspector_scroll=0;
  assert(keymap_overlay_axis(&pointer,0,256)&&f.inspector_scroll==1);
  assert(keymap_overlay_axis(&pointer,0,-256)&&f.inspector_scroll==0);
  free(f.history);
}
static struct keymap_overlay fresh(void) {
  struct keymap_overlay f={.piece={.width=1000,.height=700},.baseline_valid=1};
  f.model.selected=-1;f.baseline=f.model;return f;
}
/* Esc only backs out of the step in progress; leaving a changed draft asks. */
static void test_escape_and_discard(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  struct keymap_layout l=keymap_layout(1000,700,0);
  choose_type(&pointer,&f,KEYMAP_BASIC);
  press(&owner,1);assert(!f.model.placing&&!f.close_pending&&!f.confirm_discard&&!f.model.count);
  at(&pointer,300,300);assert(!f.model.count); /* The cancelled tool places nothing. */
  press(&owner,1);assert(f.close_pending&&f.ack_pending==3); /* Unchanged draft: no question. */
  free(f.history);f=fresh();
  choose_type(&pointer,&f,KEYMAP_BASIC);at(&pointer,300,300);
  press(&owner,1);assert(f.model.count==1&&!f.binding_capture&&!f.close_pending&&!f.confirm_discard);
  press(&owner,1);assert(f.confirm_discard&&!f.close_pending&&!f.ack_pending);
  press(&owner,30);assert(f.confirm_discard&&!f.model.points[0].key); /* modal: no stray binding */
  press(&owner,1);assert(!f.confirm_discard&&!f.close_pending&&f.model.count==1);
  press(&owner,60);assert(f.confirm_discard&&!f.close_pending); /* F2 asks as well */
  press(&owner,60);assert(f.confirm_discard&&!f.close_pending);
  click(&pointer,keymap_confirm_layout(1000,700).keep);assert(!f.confirm_discard);
  click(&pointer,l.cancel);assert(f.confirm_discard);
  press(&owner,28);assert(f.close_pending&&f.ack_pending==3&&!f.save_pending);
  free(f.history);
  /* Deleting what was added returns to the saved state: nothing to discard. */
  f=fresh();choose_type(&pointer,&f,KEYMAP_BASIC);at(&pointer,300,300);
  press(&owner,1);press(&owner,111);assert(!f.model.count);
  press(&owner,1);assert(f.close_pending&&!f.confirm_discard);
  free(f.history);
}
static void test_singletons(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  int tools[]={KEYMAP_LOOK,KEYMAP_MOUSE_TOUCH,KEYMAP_WALK};
  for(int i=0;i<3;++i){
    choose_type(&pointer,&f,tools[i]);at(&pointer,200+i*150,300);
    assert(f.model.count==i+1&&keymap_valid(&f.model,1));
    f.model.selected=-1;pick(&pointer,&f,tools[i]);
    assert(!f.type_open&&!f.model.placing&&f.model.count==i+1&&f.model.selected==i);
    assert(f.status_error&&strstr(f.status,"Only one")&&strstr(f.status,keymap_control_name(&f.model.points[i])));
    at(&pointer,600+i*30,600);assert(f.model.count==i+1&&keymap_valid(&f.model,1)); /* the refused tool places nothing */
  }
  /* The shooter starter and F6 cannot smuggle a second camera in either. */
  pick(&pointer,&f,KT_FPS);assert(f.model.count==3&&f.status_error&&strstr(f.status,"Mouse camera"));
  choose_type(&pointer,&f,KEYMAP_BASIC);at(&pointer,500,500);
  assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,44));f.binding_capture=0;
  for(int i=0;i<12;++i){press(&owner,64);assert(keymap_valid(&f.model,0)&&f.model.points[3].kind!=KEYMAP_LOOK&&f.model.points[3].kind!=KEYMAP_MOUSE_TOUCH);}
  /* Aim point needs the left button; say who holds it and add nothing. */
  free(f.history);f=fresh();
  pick(&pointer,&f,KT_SHOOT);assert(f.model.placing);at(&pointer,400,400);
  assert(f.model.count==1&&f.model.points[0].source==KEYMAP_SOURCE_MOUSE&&f.model.points[0].key==272);
  assert(keymap_effective_hold(&f.model.points[0])&&!f.binding_capture&&keymap_valid(&f.model,1));
  pick(&pointer,&f,KEYMAP_AIM);assert(!f.model.placing&&f.status_error&&strstr(f.status,"left mouse")&&strstr(f.status,"Hold"));
  /* A second Shoot falls back to asking for a key. */
  pick(&pointer,&f,KT_SHOOT);at(&pointer,500,300);
  assert(f.model.count==2&&!f.model.points[1].key&&f.binding_capture&&keymap_valid(&f.model,0));
  free(f.history);
}
/* Zoom: one per game, under "More controls...", with no key to bind. */
static void test_zoom(void) {
  struct keymap_overlay f=fresh();char text[100];
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  click(&pointer,keymap_layout(1000,700,0).add);assert(f.type_open&&tool_row(&f,KEYMAP_ZOOM)<0); /* not on the first page */
  click_row(&pointer,&f,tool_row(&f,KT_MORE));assert(f.palette_more&&tool_row(&f,KEYMAP_ZOOM)>=0);
  assert(!strcmp(keymap_tool_label(KEYMAP_ZOOM),"Zoom")&&!strcmp(keymap_tool_description(KEYMAP_ZOOM),"Mouse wheel pinches with two fingers"));
  assert(!strcmp(keymap_tool_label(KT_FPS),"Starter: shooter")&&!strcmp(keymap_tool_label(KT_BACK),"< Back"));
  for(int tool=0;tool<KT_COUNT;++tool)for(const char *c=keymap_tool_description(tool);*c;++c)assert(*c>=32&&*c<=126);
  f.type_open=0;f.palette_more=0;
  choose_type(&pointer,&f,KEYMAP_ZOOM);at(&pointer,300,400);
  struct keymap_point *q=&f.model.points[0];
  assert(f.model.count==1&&f.model.selected==0&&q->kind==KEYMAP_ZOOM&&q->source==KEYMAP_SOURCE_POINTER&&!q->key);
  assert(q->sensitivity_x==100&&q->activation==KEYMAP_ZOOM_SCROLL&&q->invert_y==KEYMAP_ZOOM_AT_POINTER);
  assert(q->nx==keymap_normalize(300,1000)&&q->ny==keymap_normalize(400,700));
  assert(!f.binding_capture&&!f.status_error&&strstr(f.status,"Zoom added")&&keymap_valid(&f.model,1)&&keymap_editor_dirty(&f));
  assert(!strcmp(keymap_control_name(q),"Zoom")&&!strcmp(keymap_point_label(q,text,sizeof(text)),"SCROLL"));
  /* Its marker has no key label to click, and a double click asks for no key. */
  assert(keymap_point_hit(&f.model,1000,700,300,400)==200);
  at(&pointer,300,400);at(&pointer,300,400);assert(!f.binding_capture);
  int fields[32],n=keymap_inspector_fields(&f,fields);
  assert(n==3&&fields[0]==KP_ZOOM_TRIGGER&&fields[1]==KP_ZOOM_CENTRE&&fields[2]==KP_SENSX);
  assert(!strcmp(keymap_property_label(&f,0,text,sizeof(text)),"Zoom with: Scroll"));
  assert(!strcmp(keymap_property_label(&f,1,text,sizeof(text)),"Centre: mouse pointer"));
  assert(!strcmp(keymap_property_label(&f,2,text,sizeof(text)),"- Zoom speed: 100% +"));
  assert(strstr(keymap_editor_hint(&f,text,sizeof(text)),"where the mouse points"));
  field(&pointer,&f,KP_ZOOM_TRIGGER,0);f.inspector_scroll=0;
  assert(q->activation==KEYMAP_ZOOM_CTRL&&!strcmp(keymap_property_label(&f,0,text,sizeof(text)),"Zoom with: Ctrl + scroll"));
  assert(!strcmp(keymap_point_label(q,text,sizeof(text)),"CTRL+SCROLL"));
  field(&pointer,&f,KP_ZOOM_CENTRE,0);f.inspector_scroll=0;
  assert(q->invert_y==KEYMAP_ZOOM_AT_SPOT&&!strcmp(keymap_property_label(&f,1,text,sizeof(text)),"Centre: this spot"));
  assert(strstr(keymap_editor_hint(&f,text,sizeof(text)),"spot the zoom should centre on"));
  field(&pointer,&f,KP_SENSX,1);assert(q->sensitivity_x==110);
  field(&pointer,&f,KP_SENSX,-1);field(&pointer,&f,KP_SENSX,-1);assert(q->sensitivity_x==90);
  for(int i=0;i<20;++i)field(&pointer,&f,KP_SENSX,-1);
  assert(q->sensitivity_x==10&&keymap_valid(&f.model,1)); /* never below the saved minimum */
  field(&pointer,&f,KP_SENSX,0);assert(f.numeric_capture);
  press(&owner,4);press(&owner,11);press(&owner,11);press(&owner,28); /* types 300, Enter */
  assert(!f.numeric_capture&&q->sensitivity_x==300);f.inspector_scroll=0;
  field(&pointer,&f,KP_ZOOM_TRIGGER,0);field(&pointer,&f,KP_ZOOM_CENTRE,0);f.inspector_scroll=0;
  assert(q->activation==KEYMAP_ZOOM_SCROLL&&q->invert_y==KEYMAP_ZOOM_AT_POINTER&&keymap_valid(&f.model,1));
  /* A second Zoom is refused by name, and nothing is placed. */
  f.model.selected=-1;pick(&pointer,&f,KEYMAP_ZOOM);
  assert(!f.type_open&&!f.model.placing&&f.model.count==1&&f.model.selected==0);
  assert(f.status_error&&!strcmp(f.status,"Only one Zoom per game; the existing one is selected"));
  at(&pointer,600,600);assert(f.model.count==1);
  f.model.selected=0;assert(!keymap_editor_can_clone(&f));keymap_editor_clone(&f);assert(f.model.count==1);
  /* It lives beside Mouse touch and ordinary keys, and Try accepts it. */
  choose_type(&pointer,&f,KEYMAP_MOUSE_TOUCH);at(&pointer,500,300);
  choose_type(&pointer,&f,KEYMAP_BASIC);at(&pointer,500,500);
  assert(keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,44));f.binding_capture=0;
  assert(f.model.count==3&&keymap_valid(&f.model,1));
  for(int i=0;i<3;++i)assert(!keymap_control_problem(&f.model,i));
  /* F6 on another control never makes a second Zoom. */
  f.model.selected=2;
  for(int i=0;i<12;++i){press(&owner,64);assert(keymap_valid(&f.model,0)&&f.model.points[2].kind!=KEYMAP_ZOOM);}
  /* Paints with the palette page that holds it, and as a passive marker. */
  uint32_t *pixels=calloc(1000*700,4);assert(pixels);
  f.model.selected=0;keymap_editor_paint(pixels,1000,700,&f);premultiplied(pixels,1000*700);
  f.type_open=1;f.palette_more=1;keymap_editor_paint(pixels,1000,700,&f);premultiplied(pixels,1000*700);
  f.type_open=0;f.passive=1;keymap_hints_paint(pixels,1000,700,&f);premultiplied(pixels,1000*700);
  free(pixels);
  /* Delete removes it, and then a new one may be placed. */
  f.passive=0;f.model.selected=0;press(&owner,111);
  assert(f.model.count==2&&keymap_kind_index(&f.model,KEYMAP_ZOOM)<0);
  choose_type(&pointer,&f,KEYMAP_ZOOM);at(&pointer,200,200);assert(f.model.count==3&&f.model.points[2].kind==KEYMAP_ZOOM);
  free(f.history);
}
static void test_double_click_tap(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  at(&pointer,300,300);assert(!f.model.count&&!f.binding_capture);
  at(&pointer,500,300);assert(!f.model.count); /* two separate single clicks */
  at(&pointer,502,301);
  assert(f.model.count==1&&f.model.selected==0&&f.binding_capture&&f.capture_field==KP_BIND);
  struct keymap_point *q=&f.model.points[0];
  assert(q->kind==KEYMAP_BASIC&&!q->key&&!keymap_effective_hold(q)&&q->nx==keymap_normalize(502,1000));
  press(&owner,57);assert(q->key==57&&!f.binding_capture&&keymap_valid(&f.model,1));
  /* The panel and existing controls never start a double-click Tap. */
  struct keymap_layout l=keymap_layout(1000,700,0);
  click(&pointer,l.status);click(&pointer,l.status);assert(f.model.count==1);
  at(&pointer,502,321);at(&pointer,502,321);assert(f.model.count==1&&f.binding_capture);
  char hint[128];f.model.selected=-1;f.binding_capture=0;
  assert(strstr(keymap_editor_hint(&f,hint,sizeof(hint)),"Double-click"));
  free(f.history);
}
/* A second joystick takes spare keys, so each of its keys can be rebound. */
static void test_second_joystick(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  struct keymap_layout l=keymap_layout(1000,700,0);
  choose_type(&pointer,&f,KEYMAP_DPAD);at(&pointer,200,400);
  choose_type(&pointer,&f,KEYMAP_DPAD);at(&pointer,500,400);
  struct keymap_point *q=&f.model.points[1];
  assert(f.model.count==2&&!f.model.points[0].up_key&&q->up_key==103&&q->key==103&&keymap_valid(&f.model,1));
  field(&pointer,&f,KP_UP,0);assert(f.binding_capture);
  press(&owner,23);assert(q->up_key==23&&q->key==23&&q->left_key==105&&!f.binding_capture&&keymap_valid(&f.model,1));
  field(&pointer,&f,KP_LEFT,0);press(&owner,30); /* A belongs to the first joystick */
  assert(q->left_key==105&&f.binding_capture&&f.model.error==1&&strstr(f.status,"A is already used by Joystick (marked red)")&&f.problem==1);
  press(&owner,36);assert(q->left_key==36&&!f.model.error&&!f.status[0]);
  field(&pointer,&f,KP_DOWN,0);press(&owner,23);assert(q->down_key==108&&strstr(f.status,"this Joystick"));
  press(&owner,1);
  /* Switching the second one to W A S D would collide: refused, by name. */
  field(&pointer,&f,KP_DIRECTIONS,0);field(&pointer,&f,KP_DIRECTIONS,0);
  assert(q->up_key!=17&&keymap_valid(&f.model,1));
  click(&pointer,l.clone);q=&f.model.points[2];
  assert(f.model.count==3&&q->kind==KEYMAP_DPAD&&q->up_key&&keymap_valid(&f.model,1)&&!f.model.error&&!f.binding_capture);
  field(&pointer,&f,KP_RIGHT,0);press(&owner,50);assert(q->right_key==50&&keymap_valid(&f.model,1));
  /* A joystick dropped where W A S D are already Taps also gets spare keys. */
  free(f.history);f=fresh();
  int wasd[]={17,30,31,32};
  for(int i=0;i<4;++i){assert(keymap_add(&f.model,100+i*80,200,1000,700));keymap_set_kind(&f.model.points[i],KEYMAP_BASIC);assert(keymap_assign(&f.model,wasd[i]));}
  choose_type(&pointer,&f,KEYMAP_DPAD);at(&pointer,300,500);
  assert(f.model.count==5&&f.model.points[4].up_key==103&&keymap_valid(&f.model,1));
  pick(&pointer,&f,KT_WASD_TAP);
  assert(f.model.count==7&&f.model.points[5].kind==KEYMAP_DPAD&&f.model.points[5].up_key==23&&f.model.points[6].key==57&&keymap_valid(&f.model,1));
  free(f.history);
}
static void test_messages_and_numbers(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  struct keymap_layout l=keymap_layout(1000,700,0);char text[128];
  choose_type(&pointer,&f,KEYMAP_DPAD);at(&pointer,200,400);
  choose_type(&pointer,&f,KEYMAP_BASIC);
  assert(strstr(keymap_editor_hint(&f,text,sizeof(text)),"click the game where the button is"));
  at(&pointer,500,300);
  assert(strstr(keymap_editor_hint(&f,text,sizeof(text)),"Press a key or mouse button for this Tap"));
  press(&owner,17); /* W is the joystick's */
  assert(f.binding_capture&&!f.model.points[1].key&&f.model.error==1&&f.problem==1);
  assert(!strcmp(f.status,"W is already used by Joystick (marked red)")&&!strcmp(keymap_editor_hint(&f,text,sizeof(text)),f.status));
  keymap_overlay_button(&pointer,273,1);keymap_overlay_button(&pointer,273,0);
  assert(f.model.points[1].key==273&&!f.model.error&&!f.problem);
  assert(!strcmp(keymap_point_label(&f.model.points[1],text,sizeof(text)),"Mouse R"));
  assert(strstr(keymap_property_label(&f,0,text,sizeof(text)),"Right mouse")&&!strstr(text,"M2"));
  assert(!strcmp(keymap_label(12,text,sizeof(text)),"-")&&!strcmp(keymap_label(111,text,sizeof(text)),"DEL"));
  /* Save with a control that has no key: name it, select it, wait for a key. */
  choose_type(&pointer,&f,KEYMAP_SWIPE);at(&pointer,400,500);press(&owner,1);
  f.model.selected=0;click(&pointer,l.save);
  assert(!f.save_pending&&f.model.selected==2&&f.binding_capture&&strstr(f.status,"Swipe has no key yet"));
  press(&owner,44);assert(f.model.points[2].key==44&&!f.model.error);
  click(&pointer,l.test);assert(f.testing);press(&owner,1);assert(!f.testing&&!f.close_pending);
  /* Typing a number starts from the value shown; the first digit replaces it. */
  f.model.selected=2;
  field(&pointer,&f,KP_DURATION,0);assert(f.numeric_capture&&f.numeric_value==250);
  assert(strstr(keymap_property_label(&f,0,text,sizeof(text)),"250"));
  press(&owner,28);assert(!f.numeric_capture&&f.model.points[2].duration==250);
  field(&pointer,&f,KP_DURATION,0);press(&owner,4);press(&owner,8);press(&owner,6);press(&owner,28);
  assert(!f.numeric_capture&&f.model.points[2].duration==375);
  field(&pointer,&f,KP_DURATION,0);press(&owner,14);assert(f.numeric_value==37);press(&owner,11);press(&owner,28);
  assert(f.model.points[2].duration==370);
  field(&pointer,&f,KP_DURATION,0);press(&owner,10);press(&owner,28); /* 9 ms is below the minimum */
  assert(f.numeric_capture&&f.model.points[2].duration==370&&strstr(f.status,"out of range for Duration"));
  press(&owner,1);assert(!f.numeric_capture&&!f.close_pending&&!f.confirm_discard);
  /* Switching controls off inside the editor says what it did. */
  click(&pointer,l.playback);assert(owner.keymap_disabled&&f.disabled&&strstr(f.status,"Controls off"));
  click(&pointer,l.playback);assert(!f.disabled&&strstr(f.status,"Controls on"));
  free(f.history);
}
static void test_cancel_point_and_drag(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  choose_type(&pointer,&f,KEYMAP_SKILL);at(&pointer,400,400);press(&owner,18);
  struct keymap_point *q=&f.model.points[0];
  field(&pointer,&f,KP_CANCEL_KEY,0);press(&owner,19);
  assert(q->cancel_key==19&&q->cancel_x>q->nx&&q->cancel_y<q->ny&&keymap_valid(&f.model,1)); /* beside the skill */
  int hx=(int)((int64_t)q->cancel_x*999/65535),hy=(int)((int64_t)q->cancel_y*699/65535);
  assert(keymap_point_hit(&f.model,1000,700,hx+10,hy-10)==700);
  pointer.csd_x=hx;pointer.csd_y=hy;keymap_overlay_button(&pointer,272,1);assert(f.dragging==5);
  pointer.csd_x=700;pointer.csd_y=150;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(q->cancel_x==keymap_normalize(700,1000)&&q->cancel_y==keymap_normalize(150,700)&&keymap_valid(&f.model,1));
  /* A drag carries on under the docked panel, which steps aside meanwhile. */
  struct keymap_layout l=keymap_layout(1000,700,0);
  int cx=(int)((int64_t)q->nx*999/65535),cy=(int)((int64_t)q->ny*699/65535);
  pointer.csd_x=cx+20;pointer.csd_y=cy+18;keymap_overlay_button(&pointer,272,1);
  pointer.csd_x=cx+60;pointer.csd_y=cy+18;keymap_overlay_motion(&pointer);assert(keymap_panel_lifted(&f));
  pointer.csd_x=l.save.x+5;pointer.csd_y=l.save.y+5;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(q->nx==keymap_normalize(l.save.x+5,1000)&&!f.save_pending&&!keymap_panel_lifted(&f));
  /* The placement ghost needs the pointer; leaving the window drops it. */
  choose_type(&pointer,&f,KEYMAP_BASIC);pointer.csd_x=300;pointer.csd_y=200;f.dirty=0;
  keymap_overlay_motion(&pointer);assert(f.pointer_valid&&f.pointer_x==300&&f.pointer_y==200&&f.dirty);
  keymap_overlay_pointer_cancel(&pointer);assert(!f.pointer_valid);
  free(f.history);
}
/* Passive markers: every joystick key and mouse bindings light up, and a
 * switched-off mapping looks switched off. */
static void test_passive_feedback(void) {
  static const struct interface surface_interface={.name="wl_surface"};
  static struct proxy surface={&surface_interface};
  struct keymap_overlay *h=calloc(1,sizeof(*h));assert(h);
  h->passive=1;h->piece.surface=&surface;h->model.selected=-1;
  assert(keymap_add(&h->model,100,100,400,240));keymap_set_kind(&h->model.points[0],KEYMAP_DPAD);
  assert(keymap_add(&h->model,300,100,400,240));keymap_set_kind(&h->model.points[1],KEYMAP_BASIC);
  h->model.points[1].source=KEYMAP_SOURCE_MOUSE;h->model.points[1].key=272;
  assert(keymap_valid(&h->model,1));
  struct object owner={.app=1,.app_id="org.test",.hints=h},pointer={.pointer_surface=&surface};
  struct object keyboard={.keyboard_focus=&owner,.listener=key_sink};
  owner.next=&pointer;pointer.next=&keyboard;objects=&owner;
  int wasd[]={17,30,31,32};
  for(int i=0;i<4;++i){
    keymap_key(&keyboard,0,1,1,(unsigned)wasd[i],1);assert(keymap_hint_active(h,&h->model.points[0])&&!keymap_hint_active(h,&h->model.points[1]));
    keymap_key(&keyboard,0,1,1,(unsigned)wasd[i],0);h->flash_ticks[wasd[i]]=0;assert(!keymap_hint_active(h,&h->model.points[0]));
  }
  map_mouse_latched[0]=1;keymap_hints_poll("r-test");
  assert(keymap_hint_active(h,&h->model.points[1])&&!keymap_hint_active(h,&h->model.points[0])&&h->dirty);
  map_mouse_latched[0]=0;keymap_hints_poll("r-test");
  assert(keymap_hint_active(h,&h->model.points[1])); /* a short click still shows */
  for(int i=0;i<4;++i)keymap_hints_poll("r-test");
  assert(!keymap_hint_active(h,&h->model.points[1]));
  uint32_t *on=calloc(400*240,4),*off=calloc(400*240,4);assert(on&&off);
  keymap_hints_paint(on,400,240,h);
  keymap_toggle(&owner,0);assert(h->disabled&&h->notice_ticks>0&&strstr(h->notice,"Controls off"));
  keymap_hints_paint(off,400,240,h);
  int ring=100*400+100+27,slash=100*400+100,banner=0;
  assert(on[ring]!=off[ring]&&on[slash]!=off[slash]);
  for(int x=0;x<400;++x)if(off[20*400+x])banner=1;
  assert(banner);
  for(int i=0;i<60;++i)keymap_hints_poll("r-test");
  assert(!h->notice_ticks&&!h->close_pending); /* real markers outlive their message */
  keymap_hints_paint(off,400,240,h);
  for(int x=0;x<400;++x)assert(!off[20*400+x]);
  assert(off[ring]!=on[ring]); /* still drawn as off */
  /* A window without controls gets a message-only layer that then goes away. */
  struct object bare={.app=1,.app_id="org.bare"};
  keymap_notice(&bare,"Window too small to edit controls (needs 300 x 120)",0);assert(!bare.hints);
  objects=0;free(on);free(off);free(h);
}
int main(int argc, char **argv) {
  test_authoring();
  test_escape_and_discard();
  test_singletons();
  test_zoom();
  test_double_click_tap();
  test_second_joystick();
  test_messages_and_numbers();
  test_cancel_point_and_drag();
  test_passive_feedback();
  test_inspector();
  test_capture_then_drag();
  test_availability_affordance();
  test_automatic_camera_authoring();
  test_ui(1200, 700);
  test_ui(800, 600);
  test_ui(600, 420);
  test_ui(500, 350);
  test_ui(300, 120);
  if (argc > 1 && (!strcmp(argv[1], "--render") || !strcmp(argv[1], "--hints") || !strcmp(argv[1], "--palette") || !strcmp(argv[1], "--fps") || !strcmp(argv[1], "--skill") || !strcmp(argv[1], "--movement") ||
      !strcmp(argv[1], "--more") || !strcmp(argv[1], "--placing") || !strcmp(argv[1], "--waiting") || !strcmp(argv[1], "--confirm") ||
      !strcmp(argv[1], "--hidden") || !strcmp(argv[1], "--panel") || !strcmp(argv[1], "--conflict") || !strcmp(argv[1], "--hints-off"))) {
    int w = 1200, h = 700;
    if (argc == 4) {
      assert(sscanf(argv[2], "%d", &w) == 1);
      assert(sscanf(argv[3], "%d", &h) == 1);
    }
    assert(w >= 300 && w <= 2000 && h >= 120 && h <= 1500);
    uint32_t *p = calloc((size_t)w * h, sizeof(*p));
    assert(p);
    /* Neutral diagnostic canvas, not a screenshot of a running Android app. */
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x)
        p[(size_t)y * w + x] =
            0xff000000u | ((unsigned)(18 + y * 14 / h) << 16) |
            ((unsigned)(27 + x * 12 / w) << 8) | (unsigned)(38 + y * 15 / h);
    struct keymap_overlay f = {0};
    f.model.selected = -1;
    f.piece.width=w;f.piece.height=h;
    snprintf(f.package, sizeof(f.package), "com.shg.sg432");
    int keys[] = {17, 30, 31, 32, 57, 19};
    int xs[] = {180, 120, 180, 240, 650, 770};
    int ys[] = {410, 470, 470, 470, 480, 360};
    for (int i = 0; i < 6; ++i) {
      keymap_add(&f.model, xs[i] * w / 1200, ys[i] * h / 700, w, h);
      keymap_assign(&f.model, keys[i]);
    }
    f.model.selected = 4;
    f.model.points[4].hold = 1;
    if(!strcmp(argv[1],"--palette")||!strcmp(argv[1],"--more")){f.type_open=1;f.palette_more=argv[1][2]=='m';}
    if(!strcmp(argv[1],"--placing")){f.model.selected=-1;f.model.placing=1;f.placement_kind=KEYMAP_SKILL;f.pointer_valid=1;f.pointer_x=w*2/5;f.pointer_y=h/3;}
    if(!strcmp(argv[1],"--waiting")){keymap_add(&f.model,w*2/5,h/3,w,h);keymap_set_kind(&f.model.points[6],KEYMAP_BASIC);f.binding_capture=1;f.capture_field=KP_BIND;}
    if(!strcmp(argv[1],"--confirm"))f.confirm_discard=1;
    if(!strcmp(argv[1],"--hidden"))f.panel_hidden=1;
    if(!strcmp(argv[1],"--conflict")){f.binding_capture=1;f.capture_field=KP_BIND;keymap_editor_assign(&f,KEYMAP_SOURCE_KEY,19);}
    if(!strcmp(argv[1],"--fps")){f.model=(struct keymap_model){.selected=-1};keymap_editor_fps(&f,w/2,h/2);}
    if(!strcmp(argv[1],"--skill")||!strcmp(argv[1],"--movement")){
      f.model=(struct keymap_model){.selected=-1};keymap_add(&f.model,w/2,h/2,w,h);
      struct keymap_point *q=&f.model.points[0];keymap_set_kind(q,!strcmp(argv[1],"--skill")?KEYMAP_SKILL:KEYMAP_DPAD);
      if(q->kind==KEYMAP_SKILL){q->key=16;q->cancel_key=19;q->cancel_x=50000;q->cancel_y=12000;}
    }
    if(!strcmp(argv[1],"--hints-off")){f.disabled=1;f.notice_ticks=60;snprintf(f.notice,sizeof(f.notice),"Controls off - F3 turns them on");}
    if(!strncmp(argv[1],"--hints",7)) {
      f.passive=1;if(!f.disabled)f.active_keys[17/32]=1u<<(17%32);
      keymap_hints_paint(p,w,h,&f);
      for(size_t i=0;i<(size_t)w*h;++i) {
        unsigned a=255-(p[i]>>24);
        unsigned r=((p[i]>>16)&255)+24*a/255;
        unsigned g=((p[i]>>8)&255)+32*a/255;
        unsigned b=(p[i]&255)+44*a/255;
        p[i]=0xff000000u|(r<<16)|(g<<8)|b;
      }
    } else if(!strcmp(argv[1],"--panel")) {
      /* The detached tools window, with its own header. */
      f.detached=1;f.panel.width=w;f.panel.height=h;f.panel_paint=1;keymap_panel_paint(p,w,h,&f);
    } else keymap_editor_paint(p, w, h, &f);
    char header[64];
    int len = snprintf(header, sizeof(header), "P6\n%d %d\n255\n", w, h);
    assert(write(1, header, (unsigned long)len) == len);
    unsigned char *row = calloc((size_t)w, 3);
    assert(row);
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        uint32_t c = p[(size_t)y * w + x];
        row[x * 3] = c >> 16;
        row[x * 3 + 1] = c >> 8;
        row[x * 3 + 2] = c;
      }
      assert(write(1, row, (unsigned long)w * 3) == w * 3);
    }
    free(row);
    free(p);
  }
}
