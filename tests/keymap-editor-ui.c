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
/* Classic panel (small windows): Add, then a row, via "More controls...". */
static void pick_classic(struct object *p,struct keymap_overlay *f,int tool) {
  if(f->panel_hidden)click(p,keymap_layout(f->piece.width,f->piece.height,1).toggle);
  if(!f->type_open)click(p,keymap_layout(f->piece.width,f->piece.height,0).add);
  assert(f->type_open&&!f->palette_more);
  if(tool_row(f,tool)<0){click_row(p,f,tool_row(f,KT_MORE));assert(f->type_open&&f->palette_more);}
  click_row(p,f,tool_row(f,tool));
}
static int tool_index(int tool) {
  for(int i=0;i<KEYMAP_PALETTE_ALL;++i)if(keymap_palette_all[i]==tool)return i;
  return -1;
}
static struct keymap_rect strip_cell(struct keymap_overlay *f,int tool) {
  struct keymap_strip s=keymap_strip_layout(f,f->piece.width,f->piece.height);
  return keymap_strip_cell(&s,tool_index(tool));
}
/* Redesign: opens the palette strip and clicks a tool, scrolling to it. */
static void pick(struct object *p,struct keymap_overlay *f,int tool) {
  assert(keymap_modern(f->piece.width,f->piece.height)&&tool_index(tool)>=0);
  if(!f->strip_open)click(p,keymap_strip_layout(f,f->piece.width,f->piece.height).tab);
  assert(f->strip_open);f->palette_scroll=0;
  for(int i=0;i<KEYMAP_PALETTE_ALL&&!strip_cell(f,tool).w;++i)keymap_editor_scroll(f,1);
  click(p,strip_cell(f,tool));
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
/* Row of a setting in the selected control's popup, with "More..." open. */
static struct keymap_rect popup_row(struct keymap_overlay *f,int id) {
  int w=f->piece.width,h=f->piece.height;
  assert(f->model.selected>=0);f->popup_open=1;f->popup_more=1;f->popup_scroll=0;
  struct keymap_popup u=keymap_popup_layout(f,w,h);int index=-1;
  assert(u.box.w);
  for(int i=0;i<u.count;++i)if(u.fields[i]==id)index=i;
  assert(index>=0);
  if(index>=u.rows)f->popup_scroll=index-u.rows+1;
  u=keymap_popup_layout(f,w,h);
  return u.row[index-u.scroll];
}
/* Clicks that row: its left arrow (-1), its right arrow (+1) or its middle. */
static void field(struct object *p,struct keymap_overlay *f,int id,int side) {
  struct keymap_rect r=popup_row(f,id);
  p->csd_x=side<0?r.x+r.w-100:side>0?r.x+r.w-10:r.x+r.w-55;p->csd_y=r.y+r.h/2;
  assert(keymap_popup_delta(r,id,p->csd_x)==(keymap_field_widget(id)==KW_STEPPER||keymap_field_widget(id)==KW_NUMBER?side:0));
  keymap_overlay_button(p,272,1);keymap_overlay_button(p,272,0);
}
static int inside(struct keymap_rect r,int w,int h) {
  return r.w>0&&r.h>0&&r.x>=0&&r.y>=0&&r.x+r.w<=w&&r.y+r.h<=h;
}
/* Small windows keep the classic side panel: same layout, same flow. */
static void test_classic_ui(int w,int h) {
  struct keymap_overlay f={.piece={.width=w,.height=h}};f.model.selected=-1;
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  struct keymap_layout l=keymap_layout(w,h,0);
  assert(!keymap_modern(w,h)&&keymap_canvas_mode(&f)==1);
  assert(keymap_ui_hit(l,l.save.x+2,l.save.y+2)==2);
  pick_classic(&pointer,&f,KEYMAP_BASIC);assert(!f.type_open&&f.placement_kind==KEYMAP_BASIC&&f.model.placing);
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
  f.model.selected=0;f.binding_capture=1;f.capture_field=KP_BIND;
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  f.binding_capture=0;f.model.placing=1;f.placement_kind=KEYMAP_SKILL;f.pointer_valid=1;f.pointer_x=3;f.pointer_y=h-2;
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  f.model.placing=0;f.confirm_discard=1;
  struct keymap_confirm c=keymap_confirm_layout(w,h);
  assert(inside(c.box,w,h)&&inside(c.discard,w,h)&&inside(c.keep,w,h)&&c.discard.h>=24&&c.keep.h>=24);
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  f.confirm_discard=0;f.panel_hidden=1;keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  /* Hidden panel: Save, Cancel and the status line stay reachable. */
  struct keymap_layout hidden=keymap_layout(w,h,1);
  assert(keymap_ui_hit(hidden,hidden.save.x+2,hidden.save.y+2)==2&&keymap_ui_hit(hidden,hidden.cancel.x+2,hidden.cancel.y+2)==5);
  assert(hidden.status.w>0&&hidden.save.x+hidden.save.w<=w&&hidden.cancel.x+hidden.cancel.w<=w);
  click(&pointer,hidden.save);assert(f.save_pending);f.save_pending=0;f.panel_hidden=0;
  f.dragging=1;f.drag_moved=1;keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);f.dragging=0;f.drag_moved=0;
  f.notice_ticks=5;snprintf(f.notice,sizeof(f.notice),"Controls off - F3 turns them on");f.disabled=1;f.lock_hint=1;
  keymap_hints_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);f.lock_hint=0;
  /* None of the redesign opens here: no popup, no right-click palette, no gear. */
  f.model.selected=0;f.popup_open=1;assert(!keymap_popup_layout(&f,w,h).box.w);
  int cx=(int)(((int64_t)f.model.points[0].nx*(w-1)+32767)/65535),cy=(int)(((int64_t)f.model.points[0].ny*(h-1)+32767)/65535);
  struct keymap_rect gear=keymap_affordance(w,h,cx,cy,1),cross=keymap_affordance(w,h,cx,cy,0);
  assert(inside(gear,w,h)&&inside(cross,w,h));
  assert(keymap_point_hit(&f.model,w,h,gear.x+12,gear.y+12)<800&&keymap_point_hit(&f.model,w,h,cross.x+12,cross.y+12)==100);
  f.popup_open=0;f.panel_hidden=1;pointer.csd_x=20;pointer.csd_y=h-50;
  keymap_overlay_button(&pointer,273,1);keymap_overlay_button(&pointer,273,0);assert(!f.menu_open&&f.model.count==1);
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  assert(pixels[0]==0x12345678&&pixels[n+1]==0x87654321);
  free(pixels);free(f.history);
}
static void test_authoring(void) {
  struct keymap_overlay f={.piece={.width=1000,.height=700},.baseline_valid=1};f.model.selected=-1;f.baseline=f.model;
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  struct keymap_bar l=keymap_bar_layout(&f,1000);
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
  field(&pointer,&f,KP_CLONE,0);assert(f.model.count==2&&f.binding_capture&&!f.model.points[1].key&&!f.popup_open);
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
  assert(f.strip_open&&f.model.points[1].nx<keymap_normalize(keymap_strip_layout(&f,1000,700).box.x,1000)); /* not under the strip */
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
  click(&pointer,keymap_bar_layout(&f,1000).test);assert(f.testing&&!f.save_pending&&!f.popup_open);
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
  struct keymap_bar l=keymap_bar_layout(&f,1000);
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
  assert(tool_row(&f,KEYMAP_ZOOM)<0);f.palette_more=1;assert(tool_row(&f,KEYMAP_ZOOM)>=0);f.palette_more=0; /* classic: second page */
  assert(tool_index(KEYMAP_ZOOM)==7&&!strcmp(keymap_tool_short(KEYMAP_ZOOM),"Zoom")); /* redesign: after Swipe */
  assert(!strcmp(keymap_tool_label(KEYMAP_ZOOM),"Zoom")&&!strcmp(keymap_tool_description(KEYMAP_ZOOM),"Mouse wheel pinches with two fingers"));
  assert(!strcmp(keymap_tool_label(KT_FPS),"Starter: shooter")&&!strcmp(keymap_tool_label(KT_BACK),"< Back"));
  for(int tool=0;tool<KT_COUNT;++tool)for(const char *c=keymap_tool_description(tool);*c;++c)assert(*c>=32&&*c<=126);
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
  assert(n==4&&fields[0]==KP_ZOOM_TRIGGER&&fields[1]==KP_ZOOM_CENTRE&&fields[2]==KP_SENSX&&fields[3]==KP_LABEL);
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
  struct keymap_rect status=keymap_status_rect(&f,1000,700);
  struct keymap_bar bar=keymap_bar_layout(&f,1000);
  click(&pointer,status);click(&pointer,status);assert(f.model.count==1);
  click(&pointer,bar.title);click(&pointer,bar.title);assert(f.model.count==1);
  at(&pointer,502,321);at(&pointer,502,321);assert(f.model.count==1&&f.binding_capture);
  char hint[128];f.model.selected=-1;f.binding_capture=0;
  assert(strstr(keymap_editor_hint(&f,hint,sizeof(hint)),"Double-click"));
  free(f.history);
}
/* A second joystick takes spare keys, so each of its keys can be rebound. */
static void test_second_joystick(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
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
  field(&pointer,&f,KP_CLONE,0);q=&f.model.points[2];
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
  struct keymap_bar l=keymap_bar_layout(&f,1000);char text[128];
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
  assert(!strcmp(keymap_popup_value(&f,&f.model.points[2],KP_DURATION,text,sizeof(text)),"250_"));
  press(&owner,28);assert(!f.numeric_capture&&f.model.points[2].duration==250);
  field(&pointer,&f,KP_DURATION,0);press(&owner,4);press(&owner,8);press(&owner,6);press(&owner,28);
  assert(!f.numeric_capture&&f.model.points[2].duration==375);
  field(&pointer,&f,KP_DURATION,0);press(&owner,14);assert(f.numeric_value==37);press(&owner,11);press(&owner,28);
  assert(f.model.points[2].duration==370);
  field(&pointer,&f,KP_DURATION,0);press(&owner,10);press(&owner,28); /* 9 ms is below the minimum */
  assert(f.numeric_capture&&f.model.points[2].duration==370&&strstr(f.status,"out of range for Duration"));
  press(&owner,1);assert(!f.numeric_capture&&!f.close_pending&&!f.confirm_discard);
  /* Switching controls off inside the editor says what it did. */
  f.popup_open=0;click(&pointer,l.help);assert(f.help_open);
  struct keymap_help sheet=keymap_help_layout(1000,700);
  click(&pointer,sheet.playback);assert(owner.keymap_disabled&&f.disabled&&strstr(f.status,"Controls off")&&f.help_open);
  click(&pointer,sheet.playback);assert(!f.disabled&&strstr(f.status,"Controls on"));
  click(&pointer,sheet.visibility);assert(f.hints_hidden&&strstr(f.status,"Markers hidden"));
  click(&pointer,sheet.visibility);assert(!f.hints_hidden);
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
  struct keymap_bar l=keymap_bar_layout(&f,1000);
  int cx=(int)((int64_t)q->nx*999/65535),cy=(int)((int64_t)q->ny*699/65535);
  pointer.csd_x=cx-20;pointer.csd_y=cy+18;keymap_overlay_button(&pointer,272,1);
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
static void right(struct object *p,int x,int y) {
  p->csd_x=x;p->csd_y=y;keymap_overlay_button(p,273,1);keymap_overlay_button(p,273,0);
}
static int centre_x(const struct keymap_point *q,int w) {return (int)(((int64_t)q->nx*(w-1)+32767)/65535);}
static int centre_y(const struct keymap_point *q,int h) {return (int)(((int64_t)q->ny*(h-1)+32767)/65535);}
static int overlap(struct keymap_rect a,struct keymap_rect b) {
  return a.x<b.x+b.w&&b.x<a.x+a.w&&a.y<b.y+b.h&&b.y<a.y+a.h;
}
/* The redesign at one window size: every hit target is inside the window,
 * reachable, and every state it can draw stays inside the buffer. */
static void test_modern_ui(int w,int h) {
  struct keymap_overlay f={.piece={.width=w,.height=h},.baseline_valid=1};f.model.selected=-1;f.baseline=f.model;
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  assert(keymap_modern(w,h)&&keymap_canvas_mode(&f)==2);
  snprintf(f.scheme,sizeof(f.scheme),"Ranked matches");
  size_t n=(size_t)w*h;uint32_t *pixels=calloc(n+2,4);assert(pixels);
  pixels[0]=0x12345678;pixels[n+1]=0x87654321;
  /* Top bar: six buttons in reading order, each a real target. */
  struct keymap_bar b=keymap_bar_layout(&f,w);
  struct keymap_rect buttons[]={b.undo,b.redo,b.test,b.help,b.cancel,b.save};int ids[]={11,12,14,36,5,2};
  assert(b.bar.h==28&&b.bar.w==w);
  for(int i=0;i<6;++i){
    assert(inside(buttons[i],w,28)&&buttons[i].h>=22&&buttons[i].w>=24);
    assert(keymap_canvas_hit_at(&f,w,h,buttons[i].x+2,buttons[i].y+2)==ids[i]);
    assert(keymap_canvas_hit_at(&f,w,h,buttons[i].x+buttons[i].w-1,buttons[i].y+buttons[i].h-1)==ids[i]);
    if(i)assert(buttons[i-1].x+buttons[i-1].w<=buttons[i].x);
  }
  assert(!b.reason.w&&keymap_canvas_hit_at(&f,w,h,3,3)==-1); /* the bar itself is not the game */
  if(w>=600)assert(b.title.w>=120&&b.title.x+b.title.w<=b.undo.x);
  /* Empty profile: three centred lines, no status pill, palette collapsed. */
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  int lit=0;for(int x=w/2-60;x<w/2+60;++x)if(pixels[1+(size_t)(h/2)*w+x])++lit;
  assert(lit>100&&!keymap_status_rect(&f,w,h).w);
  struct keymap_strip s=keymap_strip_layout(&f,w,h);
  assert(!s.open&&!s.box.w&&inside(s.tab,w,h)&&s.tab.y>=28&&s.tab.h>=24&&keymap_canvas_hit_at(&f,w,h,s.tab.x+2,s.tab.y+2)==38);
  for(int y=s.tab.y+s.tab.h+4;y<h-4;y+=7)assert(!keymap_canvas_hit_at(&f,w,h,w-10,y)); /* the game's own buttons stay clickable */
  click(&pointer,s.tab);assert(f.strip_open);
  s=keymap_strip_layout(&f,w,h);
  assert(s.open&&inside(s.box,w,h)&&s.box.y>=28&&s.cols==(w>=700?2:1)&&s.rows>=1&&inside(s.detach,w,h)&&inside(s.tab,w,h));
  assert((s.rows<s.total)==(s.up.w>0)&&(s.rows<s.total)==(s.down.w>0));
  int seen=0;
  for(int scroll=0;scroll<=s.total-s.rows;++scroll){
    f.palette_scroll=scroll;struct keymap_strip at_scroll=keymap_strip_layout(&f,w,h);
    for(int i=0;i<KEYMAP_PALETTE_ALL;++i){
      struct keymap_rect r=keymap_strip_cell(&at_scroll,i);if(!r.w)continue;
      assert(inside(r,w,h)&&r.x>=at_scroll.box.x&&r.x+r.w<=at_scroll.box.x+at_scroll.box.w&&r.y+r.h<=at_scroll.detach.y&&r.h>=40);
      assert(keymap_canvas_hit_at(&f,w,h,r.x+2,r.y+2)==40+i);seen|=1<<i;
    }
    keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  }
  assert(seen==(1<<KEYMAP_PALETTE_ALL)-1); /* every tool can be reached */
  f.palette_scroll=0;
  /* Pick Tap from the strip, place it, bind it. */
  choose_type(&pointer,&f,KEYMAP_BASIC);
  f.pointer_valid=1;f.pointer_x=w/3;f.pointer_y=h/2;keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  at(&pointer,w/3,h/2);assert(f.model.count==1&&f.binding_capture&&!f.model.points[0].key);
  b=keymap_bar_layout(&f,w);
  assert(b.reason.w>0&&b.reason.x>=8&&b.reason.x+b.reason.w<=b.undo.x&&keymap_canvas_hit_at(&f,w,h,b.reason.x+2,b.reason.y+2)==37);
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  press(&owner,57);assert(f.model.points[0].key==57&&!f.binding_capture);
  struct keymap_rect status=keymap_status_rect(&f,w,h);
  assert(inside(status,w,h)&&status.y>=h-44&&!overlap(status,keymap_strip_layout(&f,w,h).box));
  /* The selected control carries its delete box and gear. */
  const struct keymap_point *q=&f.model.points[0];int cx=centre_x(q,w),cy=centre_y(q,h);
  struct keymap_rect cross=keymap_affordance(w,h,cx,cy,0),gear=keymap_affordance(w,h,cx,cy,1);
  assert(inside(cross,w,h)&&inside(gear,w,h)&&!overlap(cross,gear));
  click(&pointer,keymap_strip_layout(&f,w,h).tab);assert(!f.strip_open);
  click(&pointer,gear);assert(f.popup_open&&f.model.selected==0);
  for(int more=0;more<2;++more){
    f.popup_more=more;struct keymap_popup u=keymap_popup_layout(&f,w,h);
    assert(inside(u.box,w,h)&&u.box.y>=32&&u.rows>=1&&u.rows<=u.count&&inside(u.close,w,h));
    for(int i=0;i<u.rows;++i){
      assert(u.row[i].x>=u.box.x&&u.row[i].x+u.row[i].w<=u.box.x+u.box.w&&u.row[i].y+u.row[i].h<=u.box.y+u.box.h&&u.row[i].h>=22);
      assert(keymap_canvas_hit_at(&f,w,h,u.row[i].x+3,u.row[i].y+3)==61+i);
    }
    assert(keymap_canvas_hit_at(&f,w,h,u.close.x+3,u.close.y+3)==60);
    keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  }
  f.numeric_capture=1;f.numeric_field=KP_DURATION;f.numeric_value=125;f.popup_more=0;
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);f.numeric_capture=0;
  click(&pointer,keymap_popup_layout(&f,w,h).close);assert(!f.popup_open);
  /* Right-click palette at a few spots, including against the edges. */
  int spots[][2]={{w/2,h/2},{6,40},{w-3,h-3},{w-3,40},{6,h-3}};
  for(int i=0;i<5;++i){
    f.menu_open=1;f.menu_x=spots[i][0];f.menu_y=spots[i][1];
    struct keymap_menu g=keymap_menu_layout(w,h,f.menu_x,f.menu_y);
    assert(inside(g.box,w,h)&&g.box.y>=32);
    for(int t=0;t<KEYMAP_PALETTE_ALL;++t){
      struct keymap_rect r=keymap_menu_cell(&g,t);
      assert(r.x>=g.box.x&&r.y>=g.box.y&&r.x+r.w<=g.box.x+g.box.w&&r.y+r.h<=g.box.y+g.box.h);
      assert(keymap_canvas_hit_at(&f,w,h,r.x+2,r.y+2)==80+t);
    }
    keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  }
  f.menu_open=0;
  /* Help sheet, discard question, a drag in progress, Try. */
  click(&pointer,keymap_bar_layout(&f,w).help);assert(f.help_open);
  struct keymap_help sheet=keymap_help_layout(w,h);
  assert(inside(sheet.box,w,h)&&inside(sheet.playback,w,h)&&inside(sheet.visibility,w,h)&&!overlap(sheet.playback,sheet.visibility));
  assert(keymap_canvas_hit_at(&f,w,h,sheet.playback.x+2,sheet.playback.y+2)==9&&keymap_canvas_hit_at(&f,w,h,sheet.visibility.x+2,sheet.visibility.y+2)==10);
  keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);
  at(&pointer,2,h-2);assert(!f.help_open&&f.model.count==1&&f.model.selected==0); /* a click only closes it */
  f.confirm_discard=1;keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);f.confirm_discard=0;
  f.dragging=1;f.drag_moved=1;keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);f.dragging=0;f.drag_moved=0;
  f.testing=1;f.lock_hint=1;keymap_editor_paint(pixels+1,w,h,&f);premultiplied(pixels+1,n);f.testing=0;f.lock_hint=0;
  click(&pointer,keymap_bar_layout(&f,w).save);assert(f.save_pending);
  assert(pixels[0]==0x12345678&&pixels[n+1]==0x87654321);
  free(pixels);free(f.history);
}
/* Save is greyed out while the draft cannot be saved, and says why. */
static void test_top_bar(void) {
  struct keymap_overlay f=fresh();char text[64];
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  snprintf(f.scheme,sizeof(f.scheme),"Ranked");
  struct keymap_bar b=keymap_bar_layout(&f,1000);
  assert(b.title.w&&!b.reason.w&&!keymap_save_problem(&f.model,text,sizeof(text))&&!text[0]);
  uint32_t *pixels=calloc(1000*700,4);assert(pixels);
  keymap_editor_paint(pixels,1000,700,&f);
  uint32_t enabled=pixels[(b.save.y+11)*1000+b.save.x+3];
  assert(keymap_add(&f.model,300,300,1000,700));keymap_set_kind(&f.model.points[0],KEYMAP_BASIC);f.model.selected=-1;
  assert(keymap_save_problem(&f.model,text,sizeof(text))==1&&!strcmp(text,"1 control has no key"));
  b=keymap_bar_layout(&f,1000);
  assert(b.reason.w==keymap_text_width(text,1)+16&&b.reason.x+b.reason.w<=b.undo.x&&b.reason.x+b.reason.w>=b.undo.x-12); /* right beside the buttons */
  keymap_editor_paint(pixels,1000,700,&f);
  assert(pixels[(b.save.y+11)*1000+b.save.x+3]!=enabled); /* greyed */
  assert(pixels[(b.reason.y+11)*1000+b.reason.x+3]==0xff603443);
  click(&pointer,b.save);assert(!f.save_pending&&f.model.selected==0&&f.binding_capture&&strstr(f.status,"Tap has no key yet"));
  f.model.selected=-1;f.binding_capture=0;keymap_status_clear(&f);f.model.error=0;
  click(&pointer,b.reason);assert(f.model.selected==0&&f.binding_capture&&f.capture_field==KP_BIND&&!f.save_pending);
  press(&owner,17);assert(f.model.points[0].key==17&&!keymap_save_problem(&f.model,text,sizeof(text)));
  assert(keymap_add(&f.model,500,300,1000,700));keymap_set_kind(&f.model.points[1],KEYMAP_BASIC);
  assert(keymap_add(&f.model,600,300,1000,700));keymap_set_kind(&f.model.points[2],KEYMAP_BASIC);f.model.selected=-1;
  assert(keymap_save_problem(&f.model,text,sizeof(text))==2&&!strcmp(text,"2 controls have no key"));
  f.model.points[1].key=18;f.model.points[2].key=17; /* E, and W a second time */
  assert(keymap_save_problem(&f.model,text,sizeof(text))==1&&!strcmp(text,"W is used twice"));
  b=keymap_bar_layout(&f,1000);
  click(&pointer,b.save);assert(!f.save_pending);
  f.model.selected=-1;keymap_status_clear(&f);f.model.error=0;
  click(&pointer,b.reason);
  assert(f.model.selected==0&&f.problem==3&&!strcmp(f.status,"Tap and Tap both use W. Change one of them.")&&!f.binding_capture);
  /* The clashing controls are drawn red, an unbound one amber and dashed. */
  keymap_editor_paint(pixels,1000,700,&f);
  assert(pixels[300*1000+300+27]==0xffff5a5a&&pixels[300*1000+600+27]==0xffff5a5a&&pixels[300*1000+500+27]!=0xffff5a5a);
  f.model.points[2].key=0;f.model.selected=-1;keymap_status_clear(&f);f.model.error=0;
  keymap_editor_paint(pixels,1000,700,&f);
  assert(pixels[300*1000+600+27]==0xffffc266&&pixels[300*1000+600+22]!=0xffffc266&&pixels[(300-21)*1000+600+21]!=0xffffc266); /* dashes */
  f.model.points[2].source=KEYMAP_SOURCE_MOUSE;f.model.points[2].key=273;
  f.model.points[1].source=KEYMAP_SOURCE_MOUSE;f.model.points[1].key=273;
  assert(keymap_save_problem(&f.model,text,sizeof(text))==2&&!strcmp(text,"Right mouse is used twice"));
  f.model.points[2].source=KEYMAP_SOURCE_KEY;f.model.points[2].key=19;
  keymap_set_kind(&f.model.points[2],KEYMAP_SWIPE);f.model.points[2].duration=10;
  assert(keymap_save_problem(&f.model,text,sizeof(text))==3&&!strcmp(text,"Swipe has a bad value"));
  f.model.points[2].duration=250;
  assert(!keymap_save_problem(&f.model,text,sizeof(text))&&keymap_valid(&f.model,1));
  b=keymap_bar_layout(&f,1000);assert(!b.reason.w);
  click(&pointer,b.save);assert(f.save_pending);f.save_pending=0;
  /* A narrow window drops the title before it clips the reason. */
  f.model.points[1].key=0;f.model.points[1].source=KEYMAP_SOURCE_KEY;
  struct keymap_bar narrow=keymap_bar_layout(&f,448);
  assert(keymap_save_problem(&f.model,text,sizeof(text))&&narrow.reason.w==keymap_text_width(text,1)+16&&narrow.reason.x>=8&&!narrow.title.w);
  /* Undo / Redo: top bar buttons, Backspace, Ctrl+Z and Ctrl+Y. */
  f.model.points[1].key=18;f.model.selected=1;
  pointer.csd_x=500;pointer.csd_y=300;keymap_overlay_button(&pointer,272,1);
  pointer.csd_x=540;pointer.csd_y=340;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(f.model.points[1].nx==keymap_normalize(540,1000));
  struct object keyboard={.keyboard_focus=&owner,.listener=key_sink,.keyboard_mods=4};
  keymap_key(&keyboard,0,1,1,44,1);keymap_key(&keyboard,0,1,1,44,0);assert(f.model.points[1].nx==keymap_normalize(500,1000));
  keymap_key(&keyboard,0,1,1,21,1);keymap_key(&keyboard,0,1,1,21,0);assert(f.model.points[1].nx==keymap_normalize(540,1000));
  click(&pointer,b.undo);assert(f.model.points[1].nx==keymap_normalize(500,1000));
  click(&pointer,b.redo);assert(f.model.points[1].nx==keymap_normalize(540,1000));
  press(&owner,14);assert(f.model.points[1].nx==keymap_normalize(500,1000));
  free(pixels);free(f.history);
}
/* Delete box, gear and square handles belong to the selected control. */
static void test_affordances(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  assert(keymap_add(&f.model,400,300,1000,700));keymap_set_kind(&f.model.points[0],KEYMAP_BASIC);assert(keymap_assign(&f.model,44));
  struct keymap_point *q=&f.model.points[0];int cx=centre_x(q,1000),cy=centre_y(q,700);
  struct keymap_rect cross=keymap_affordance(1000,700,cx,cy,0),gear=keymap_affordance(1000,700,cx,cy,1);
  assert(cross.x>cx&&cross.y+cross.h<cy&&gear.x>cx&&gear.y>cy&&cross.w==24&&gear.h==24); /* top right, lower right */
  assert(keymap_point_hit(&f.model,1000,700,cross.x+12,cross.y+12)==100&&keymap_point_hit(&f.model,1000,700,gear.x+12,gear.y+12)==800);
  uint32_t *on=calloc(1000*700,4),*off=calloc(1000*700,4);assert(on&&off);
  keymap_editor_paint(on,1000,700,&f);
  f.model.selected=-1;keymap_editor_paint(off,1000,700,&f);
  assert(!keymap_point_hit(&f.model,1000,700,cross.x+12,cross.y+12)&&!keymap_point_hit(&f.model,1000,700,gear.x+20,gear.y+20));
  assert(on[cy*1000+cx+29]==0xffa8edff&&!off[cy*1000+cx+29]); /* thicker ring */
  assert(on[(cross.y+4)*1000+cross.x+12]==0xff8d3349&&!off[(cross.y+4)*1000+cross.x+12]);
  assert(on[(gear.y+12)*1000+gear.x+8]==0xffeaf6ff&&!off[(gear.y+20)*1000+gear.x+20]);
  /* Gear opens the popup and closes it again; the x box deletes. */
  f.model.selected=0;
  click(&pointer,gear);assert(f.popup_open&&keymap_popup_layout(&f,1000,700).box.w);
  click(&pointer,gear);assert(!f.popup_open);
  click(&pointer,gear);click(&pointer,cross);assert(!f.model.count&&!f.popup_open&&f.model.selected==-1);
  /* Against any edge both boxes stay inside the window, apart, below the bar. */
  int sizes[][2]={{1200,700},{800,500},{448,704},{420,300}};
  for(int k=0;k<4;++k){
    int w=sizes[k][0],h=sizes[k][1],xs[]={0,20,w/2,w-25,w-1},ys[]={0,35,h/2,h-25,h-1};
    for(int a=0;a<5;++a)for(int b=0;b<5;++b){
      struct keymap_rect x_box=keymap_affordance(w,h,xs[a],ys[b],0),gear_box=keymap_affordance(w,h,xs[a],ys[b],1);
      assert(inside(x_box,w,h)&&inside(gear_box,w,h)&&!overlap(x_box,gear_box)&&x_box.y>=30&&x_box.y<gear_box.y);
    }
  }
  /* Joystick: four squares on its ring; dragging any of them resizes it. */
  assert(keymap_add(&f.model,500,350,1000,700));q=&f.model.points[0];keymap_set_kind(q,KEYMAP_DPAD);
  cx=centre_x(q,1000);cy=centre_y(q,700);int r=keymap_radius_pixels(q,1000,700),xs[4],ys[4];
  assert(keymap_handles(q,1000,700,xs,ys)==400&&r>60);
  int east=0,north=0;for(int k=0;k<4;++k){
    assert(keymap_point_hit(&f.model,1000,700,xs[k],ys[k])==400);
    if(xs[k]>cx+r-3)east=1;
    if(ys[k]<cy-r+3)north=1;
  }
  assert(east&&north);
  keymap_editor_paint(on,1000,700,&f);assert(on[(cy-r)*1000+cx]==0xffeaf6ff&&on[cy*1000+cx-r]==0xffeaf6ff);
  pointer.csd_x=cx;pointer.csd_y=cy-r;keymap_overlay_button(&pointer,272,1);assert(f.dragging==3);
  pointer.csd_x=cx;pointer.csd_y=cy-150;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(keymap_radius_pixels(q,1000,700)>=148&&keymap_radius_pixels(q,1000,700)<=151&&keymap_valid(&f.model,1));
  f.model.selected=-1;assert(!keymap_point_hit(&f.model,1000,700,cx,cy-150)); /* handles only while selected */
  keymap_editor_paint(off,1000,700,&f);assert(off[(cy-150-4)*1000+cx-4]!=0xffeaf6ff);
  /* Mouse camera: a square on each corner of its area. */
  assert(keymap_add(&f.model,300,300,1000,700));q=&f.model.points[1];keymap_set_kind(q,KEYMAP_LOOK);q->key=63;q->activation=KEYMAP_CAMERA_AUTO;
  assert(keymap_handles(q,1000,700,xs,ys)==500);
  for(int k=0;k<4;++k)assert(keymap_point_hit(&f.model,1000,700,xs[k],ys[k])==501);
  int width=q->look_width;
  pointer.csd_x=xs[3];pointer.csd_y=ys[3];keymap_overlay_button(&pointer,272,1);assert(f.dragging==4); /* top left corner */
  pointer.csd_x=xs[3]-60;pointer.csd_y=ys[3]-40;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(q->look_width>width&&keymap_valid(&f.model,1));
  /* Skill: the aim range has handles too. */
  assert(keymap_add(&f.model,700,500,1000,700));q=&f.model.points[2];keymap_set_kind(q,KEYMAP_SKILL);q->key=18;
  assert(keymap_handles(q,1000,700,xs,ys)==400&&keymap_point_hit(&f.model,1000,700,xs[1],ys[1])==402);
  keymap_editor_paint(on,1000,700,&f);
  /* Ctrl + drag carries a copy away; the original stays where it was. */
  f.model=(struct keymap_model){.selected=-1};
  assert(keymap_add(&f.model,300,300,1000,700));keymap_set_kind(&f.model.points[0],KEYMAP_BASIC);assert(keymap_assign(&f.model,44));
  struct object keyboard={.keyboard_focus=&owner,.keyboard_mods=4};owner.next=&keyboard;objects=&owner;
  pointer.csd_x=300;pointer.csd_y=318;keymap_overlay_button(&pointer,272,1);
  assert(f.model.count==2&&f.clone_drag&&f.model.selected==1);
  pointer.csd_x=520;pointer.csd_y=420;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(f.model.points[0].nx==keymap_normalize(300,1000)&&f.model.points[0].key==44);
  assert(f.model.points[1].nx==keymap_normalize(520,1000)&&f.model.points[1].ny==keymap_normalize(420,700)&&!f.model.points[1].key&&f.binding_capture);
  keyboard.keyboard_mods=0;press(&owner,45);assert(f.model.points[1].key==45&&keymap_valid(&f.model,1));
  pointer.csd_x=300;pointer.csd_y=318;keymap_overlay_button(&pointer,272,1);keymap_overlay_button(&pointer,272,0);
  assert(f.model.count==2); /* without Ctrl a press copies nothing */
  objects=0;free(on);free(off);free(f.history);
}
static void one_control(struct keymap_overlay *f,int kind,int x,int y) {
  f->model=(struct keymap_model){.selected=-1};
  assert(keymap_add(&f->model,x,y,f->piece.width,f->piece.height));
  struct keymap_point *q=&f->model.points[0];keymap_set_kind(q,kind==KT_HOLD?KEYMAP_BASIC:kind);
  if(kind==KT_HOLD)keymap_editor_set_end(q,1);
  if(q->source==KEYMAP_SOURCE_KEY&&q->kind!=KEYMAP_DPAD)q->key=kind==KEYMAP_LOOK?63:44;
  if(kind==KEYMAP_LOOK)q->activation=KEYMAP_CAMERA_AUTO;
  f->popup_open=1;f->popup_more=0;f->popup_scroll=0;
  assert(keymap_valid(&f->model,1));
}
/* Settings popup: three rows per control type, "More..." for the rest. */
static void test_popup(void) {
  struct keymap_overlay f=fresh();f.capture_status=1;char text[64];
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  static const struct {int kind,rows[3];const char *names[3];} expect[]={
    {KEYMAP_BASIC,{KP_BIND,KP_END,KP_DURATION},{"Key","Type","Duration"}},
    {KT_HOLD,{KP_BIND,KP_END,0},{"Key","Type",0}},
    {KEYMAP_DPAD,{KP_DIRECTIONS,KP_RADIUS,KP_WALK_KEY},{"Keys","Radius","Walk key"}},
    {KEYMAP_LOOK,{KP_BIND,KP_SENSX,KP_INVERT},{"Lock key","Sensitivity","Invert"}},
    {KEYMAP_SKILL,{KP_SKILL_MODE,KP_CANCEL_KEY,KP_SKILL_RADIUS},{"Cast mode","Cancel key","Radius"}},
    {KEYMAP_SWIPE,{KP_BIND,KP_DURATION,KP_END},{"Key","Duration","End"}},
    {KEYMAP_REPEAT,{KP_BIND,KP_DURATION,0},{"Key","Tap every",0}},
    {KEYMAP_ZOOM,{KP_ZOOM_TRIGGER,KP_ZOOM_CENTRE,KP_SENSX},{"Zoom with","Centre","Speed"}},
    {KEYMAP_MACRO,{KP_BIND,KP_REPEATS,KP_DURATION},{"Key","Repeats","Duration"}}};
  uint32_t *pixels=calloc(1000*700,4);assert(pixels);
  for(unsigned k=0;k<sizeof(expect)/sizeof(expect[0]);++k){
    one_control(&f,expect[k].kind,500,350);
    int fields[40],all[32],count=keymap_popup_fields(&f,fields),n=0,total=keymap_inspector_fields(&f,all);
    const struct keymap_point *q=&f.model.points[0];
    for(int i=0;i<3;++i)if(expect[k].rows[i]){
      assert(fields[n]==expect[k].rows[i]&&!strcmp(keymap_popup_name(&f,q,fields[n]),expect[k].names[i]));++n;
    }
    assert(count==n+1&&count<=4&&fields[n]==KP_MORE&&!strcmp(keymap_popup_name(&f,q,KP_MORE),"More..."));
    for(int i=0;i<count;++i)for(const char *c=keymap_popup_value(&f,q,fields[i],text,sizeof(text));*c;++c)assert(*c>=32&&*c<=126);
    keymap_editor_paint(pixels,1000,700,&f);premultiplied(pixels,1000*700);
    /* More: every setting of the control exactly once, then Copy, then Less. */
    f.popup_more=1;count=keymap_popup_fields(&f,fields);
    assert(count==total+2&&fields[count-2]==KP_CLONE&&fields[count-1]==KP_MORE&&!strcmp(keymap_popup_name(&f,q,KP_MORE),"Less"));
    for(int i=0;i<total;++i){int found=0;for(int j=0;j<count;++j)if(fields[j]==all[i])++found;assert(found==1);}
    for(int i=0;i<n;++i)assert(fields[i]==expect[k].rows[i]); /* the first rows do not move */
    keymap_editor_paint(pixels,1000,700,&f);premultiplied(pixels,1000*700);
  }
  /* Placement: beside the control, flipping near an edge, never off-window. */
  one_control(&f,KEYMAP_BASIC,500,350);
  struct keymap_popup u=keymap_popup_layout(&f,1000,700);assert(u.box.x>500+31&&u.box.y<350&&u.box.y+u.box.h>350); /* right of it */
  one_control(&f,KEYMAP_BASIC,960,350);u=keymap_popup_layout(&f,1000,700);assert(u.box.x+u.box.w<960-31); /* flips left */
  one_control(&f,KEYMAP_BASIC,30,350);u=keymap_popup_layout(&f,1000,700);assert(u.box.x>30+31);
  one_control(&f,KEYMAP_BASIC,500,10);u=keymap_popup_layout(&f,1000,700);assert(u.box.y==32&&u.box.x>500+31); /* clear of the top bar */
  one_control(&f,KEYMAP_BASIC,500,695);u=keymap_popup_layout(&f,1000,700);assert(u.box.y+u.box.h==696&&u.box.x>500+31);
  one_control(&f,KEYMAP_BASIC,990,690);u=keymap_popup_layout(&f,1000,700);assert(u.box.x+u.box.w<990-31&&u.box.y+u.box.h<=696);
  /* Portrait phone window: no room on either side, so below - or above. */
  f.piece.width=448;f.piece.height=704;
  one_control(&f,KEYMAP_BASIC,224,300);u=keymap_popup_layout(&f,448,704);assert(u.box.y>300+31&&u.box.x>=4&&u.box.x+u.box.w<=444);
  one_control(&f,KEYMAP_BASIC,224,680);u=keymap_popup_layout(&f,448,704);assert(u.box.y+u.box.h<680-31);
  one_control(&f,KEYMAP_BASIC,60,300);u=keymap_popup_layout(&f,448,704);assert(u.box.x>60+31); /* still fits on the right */
  int sizes[][2]={{1200,700},{800,500},{448,704},{600,420},{420,300}};
  int kinds[]={KEYMAP_BASIC,KEYMAP_DPAD,KEYMAP_LOOK,KEYMAP_SKILL};
  for(int k=0;k<5;++k)for(int kind=0;kind<4;++kind)for(int more=0;more<2;++more){
    int w=sizes[k][0],h=sizes[k][1];f.piece.width=w;f.piece.height=h;
    for(int x=0;x<w;x+=w/9)for(int y=0;y<h;y+=h/7){
      one_control(&f,kinds[kind],x,y);f.popup_more=more;
      u=keymap_popup_layout(&f,w,h);
      assert(inside(u.box,w,h)&&u.box.y>=32&&u.box.w==236&&u.rows>=1&&inside(u.close,w,h));
      for(int i=0;i<u.rows;++i)assert(u.row[i].y+u.row[i].h<=u.box.y+u.box.h&&u.row[i].x>=u.box.x);
      const struct keymap_point *q=&f.model.points[0];
      /* With room to spare it never hides the control it belongs to. */
      if(w>=800&&!more)assert(!keymap_contains(u.box,centre_x(q,w),centre_y(q,h)));
    }
  }
  /* An open palette strip is never covered: the popup keeps left of it. */
  for(int k=0;k<5;++k){int w=sizes[k][0],h=sizes[k][1];f.piece.width=w;f.piece.height=h;f.strip_open=1;
    struct keymap_strip strip=keymap_strip_layout(&f,w,h);
    for(int x=0;x<w;x+=w/9){one_control(&f,KEYMAP_DPAD,x,h/2);u=keymap_popup_layout(&f,w,h);assert(inside(u.box,w,h)&&!overlap(u.box,strip.box));}
    f.strip_open=0;}
  /* Too small for a popup: the classic panel serves, and nothing opens. */
  f.piece.width=300;f.piece.height=120;one_control(&f,KEYMAP_BASIC,150,60);
  assert(!keymap_popup_layout(&f,300,120).box.w&&!keymap_popup_layout(&f,419,700).box.w&&!keymap_popup_layout(&f,1000,299).box.w);
  f.piece.width=1000;f.piece.height=700;
  /* Widgets. Stepper: both arrows. */
  one_control(&f,KEYMAP_BASIC,400,300);struct keymap_point *q=&f.model.points[0];
  assert(!strcmp(keymap_popup_value(&f,q,KP_END,text,sizeof(text)),"Tap")&&keymap_field_widget(KP_END)==KW_STEPPER);
  field(&pointer,&f,KP_END,1);assert(keymap_effective_hold(q)&&!strcmp(keymap_popup_value(&f,q,KP_END,text,sizeof(text)),"Hold"));
  field(&pointer,&f,KP_END,-1);assert(!keymap_effective_hold(q));
  /* Number: minus, plus, and typing in the middle. */
  assert(keymap_field_widget(KP_DURATION)==KW_NUMBER&&!strcmp(keymap_popup_value(&f,q,KP_DURATION,text,sizeof(text)),"50 ms"));
  field(&pointer,&f,KP_DURATION,1);field(&pointer,&f,KP_DURATION,1);assert(q->duration==150);
  field(&pointer,&f,KP_DURATION,-1);assert(q->duration==100);
  field(&pointer,&f,KP_DURATION,0);assert(f.numeric_capture&&f.numeric_field==KP_DURATION);
  press(&owner,3);press(&owner,6);press(&owner,11);assert(!strcmp(keymap_popup_value(&f,q,KP_DURATION,text,sizeof(text)),"250_"));
  keymap_editor_paint(pixels,1000,700,&f);premultiplied(pixels,1000*700);
  press(&owner,28);assert(!f.numeric_capture&&q->duration==250&&f.popup_open);
  /* Key row: waits for a key, shows it. */
  assert(keymap_field_widget(KP_BIND)==KW_KEY);
  field(&pointer,&f,KP_BIND,0);assert(f.binding_capture&&f.capture_field==KP_BIND&&!strcmp(keymap_popup_value(&f,q,KP_BIND,text,sizeof(text)),"press a key"));
  press(&owner,57);assert(q->key==57&&!f.binding_capture&&!strcmp(keymap_popup_value(&f,q,KP_BIND,text,sizeof(text)),"SPACE"));
  /* "More..." opens and closes the long list from the popup itself. */
  f.popup_more=0;u=keymap_popup_layout(&f,1000,700);assert(u.fields[u.count-1]==KP_MORE);
  click(&pointer,u.row[u.count-1]);assert(f.popup_more&&f.popup_open);
  u=keymap_popup_layout(&f,1000,700);click(&pointer,u.row[u.count-1]);assert(!f.popup_more);
  /* Esc closes the popup only; a second Esc is the usual leave. */
  press(&owner,1);assert(!f.popup_open&&!f.close_pending&&!f.confirm_discard&&f.model.selected==0);
  /* Right-click on a control opens its settings; an empty click closes them. */
  right(&pointer,400,318);assert(f.popup_open&&f.model.selected==0&&!f.menu_open);
  at(&pointer,800,600);assert(!f.popup_open&&f.model.selected==-1);
  /* Toggle. */
  one_control(&f,KEYMAP_LOOK,500,350);q=&f.model.points[0];
  assert(keymap_field_widget(KP_INVERT)==KW_TOGGLE&&!strcmp(keymap_popup_value(&f,q,KP_INVERT,text,sizeof(text)),"Off"));
  field(&pointer,&f,KP_INVERT,0);assert(q->invert_y==1&&!strcmp(keymap_popup_value(&f,q,KP_INVERT,text,sizeof(text)),"On"));
  keymap_editor_paint(pixels,1000,700,&f);premultiplied(pixels,1000*700);
  field(&pointer,&f,KP_SENSX,1);assert(q->sensitivity_x==110&&!strcmp(keymap_popup_value(&f,q,KP_SENSX,text,sizeof(text)),"110%"));
  field(&pointer,&f,KP_CAPTURE,-1);assert(q->activation==KEYMAP_CAMERA_TOGGLE);
  field(&pointer,&f,KP_CAPTURE,1);assert(q->activation==KEYMAP_CAMERA_AUTO&&!strcmp(keymap_popup_value(&f,q,KP_CAPTURE,text,sizeof(text)),"Always on"));
  assert(!keymap_field_enabled(&f,KP_CLONE)); /* one camera per game */
  field(&pointer,&f,KP_CLONE,0);assert(f.model.count==1);
  /* Three-way stepper goes both ways. */
  one_control(&f,KEYMAP_SKILL,500,350);q=&f.model.points[0];
  field(&pointer,&f,KP_SKILL_MODE,-1);assert(q->skill_mode==KEYMAP_SKILL_TOGGLE&&!strcmp(keymap_popup_value(&f,q,KP_SKILL_MODE,text,sizeof(text)),"Press again"));
  field(&pointer,&f,KP_SKILL_MODE,1);assert(q->skill_mode==KEYMAP_SKILL_RELEASE);
  field(&pointer,&f,KP_CANCEL_KEY,0);press(&owner,19);assert(q->cancel_key==19&&q->cancel_x);
  field(&pointer,&f,KP_CANCEL_KEY,0);press(&owner,111);assert(!q->cancel_key); /* Del clears it */
  /* A list longer than the window scrolls with the wheel and PgDn. */
  f.piece.width=420;f.piece.height=300;one_control(&f,KEYMAP_DPAD,60,150);f.popup_more=1;f.model.points[0].walk_key=42;
  u=keymap_popup_layout(&f,420,300);assert(u.count>=u.rows+2&&u.scroll==0);
  assert(keymap_overlay_axis(&pointer,0,256)&&f.popup_scroll==1);
  press(&owner,109);assert(f.popup_scroll==2);
  for(int i=0;i<40;++i)keymap_overlay_axis(&pointer,0,256);
  u=keymap_popup_layout(&f,420,300);assert(u.scroll==u.count-u.rows&&u.fields[u.scroll+u.rows-1]==KP_MORE);
  uint32_t *small=calloc(420*300,4);assert(small);keymap_editor_paint(small,420,300,&f);premultiplied(small,420*300);free(small);
  press(&owner,104);assert(f.popup_scroll==u.count-u.rows-1);
  free(pixels);free(f.history);
}
/* Right-click on an empty spot: the palette opens there, and the chosen
 * control lands exactly on that spot, waiting for its key. */
static void test_right_click_palette(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  right(&pointer,400,300);assert(f.menu_open&&f.menu_x==400&&f.menu_y==300&&!f.model.count&&!f.model.placing);
  struct keymap_menu g=keymap_menu_layout(1000,700,400,300);
  assert(g.box.x==410&&g.box.y==310); /* at the cursor */
  click(&pointer,keymap_menu_cell(&g,tool_index(KEYMAP_BASIC)));
  assert(!f.menu_open&&f.model.count==1&&f.model.selected==0&&f.binding_capture&&f.capture_field==KP_BIND&&!f.model.placing);
  assert(f.model.points[0].nx==keymap_normalize(400,1000)&&f.model.points[0].ny==keymap_normalize(300,700)&&!f.model.points[0].key);
  press(&owner,57);assert(f.model.points[0].key==57&&keymap_valid(&f.model,1));
  /* In the far corner it opens up and to the left, and still places exactly. */
  right(&pointer,990,690);g=keymap_menu_layout(1000,700,990,690);
  assert(f.menu_open&&inside(g.box,1000,700)&&g.box.x+g.box.w<990&&g.box.y+g.box.h<690);
  click(&pointer,keymap_menu_cell(&g,tool_index(KEYMAP_DPAD)));
  assert(f.model.count==2&&f.model.points[1].kind==KEYMAP_DPAD&&f.model.points[1].nx==keymap_normalize(990,1000)&&f.model.points[1].ny==keymap_normalize(690,700));
  assert(!f.binding_capture&&keymap_valid(&f.model,1));
  /* A click elsewhere only closes it: nothing placed, nothing selected. */
  right(&pointer,300,500);assert(f.menu_open&&f.model.selected==-1);
  at(&pointer,100,100);assert(!f.menu_open&&f.model.count==2);
  at(&pointer,100,100);assert(f.model.count==2); /* nor did it count as half a double-click */
  right(&pointer,300,500);press(&owner,1);assert(!f.menu_open&&!f.close_pending&&!f.confirm_discard);
  right(&pointer,300,500);press(&owner,30);assert(f.menu_open&&f.model.count==2); /* other keys wait */
  right(&pointer,600,200);assert(!f.menu_open); /* a second right-click puts it away */
  /* Hold and Shoot arrive ready; a singleton is refused by name. */
  right(&pointer,300,500);g=keymap_menu_layout(1000,700,300,500);click(&pointer,keymap_menu_cell(&g,tool_index(KT_SHOOT)));
  assert(f.model.count==3&&f.model.points[2].source==KEYMAP_SOURCE_MOUSE&&f.model.points[2].key==272&&!f.binding_capture);
  right(&pointer,600,200);g=keymap_menu_layout(1000,700,600,200);click(&pointer,keymap_menu_cell(&g,tool_index(KEYMAP_ZOOM)));
  assert(f.model.count==4&&f.model.points[3].kind==KEYMAP_ZOOM&&f.model.points[3].nx==keymap_normalize(600,1000)&&!f.binding_capture);
  right(&pointer,700,400);g=keymap_menu_layout(1000,700,700,400);click(&pointer,keymap_menu_cell(&g,tool_index(KEYMAP_ZOOM)));
  assert(f.model.count==4&&!f.menu_open&&f.status_error&&!strcmp(f.status,"Only one Zoom per game; the existing one is selected")&&f.model.selected==3);
  /* Mouse camera lands on the spot with its F5 key; no prompt. */
  right(&pointer,500,350);g=keymap_menu_layout(1000,700,500,350);click(&pointer,keymap_menu_cell(&g,tool_index(KEYMAP_LOOK)));
  assert(f.model.count==5&&f.model.points[4].kind==KEYMAP_LOOK&&f.model.points[4].key==63&&f.model.points[4].nx==keymap_normalize(500,1000)&&!f.binding_capture);
  /* Right-click on a control is its settings, not the palette. */
  right(&pointer,400,318);assert(!f.menu_open&&f.popup_open&&f.model.selected==0);
  /* Right-click on the chrome does nothing; while placing it cancels. */
  f.popup_open=0;right(&pointer,300,10);assert(!f.menu_open);
  choose_type(&pointer,&f,KEYMAP_SWIPE);right(&pointer,200,600);
  assert(!f.model.placing&&!f.menu_open&&f.model.count==5&&!strcmp(f.status,"Placement cancelled"));
  /* While a key is being asked for, the right button is still a binding. */
  f.model.selected=0;f.binding_capture=1;f.capture_field=KP_BIND;right(&pointer,200,600);
  assert(!f.menu_open&&f.model.points[0].source==KEYMAP_SOURCE_MOUSE&&f.model.points[0].key==273);
  /* The shooter starter from the palette puts the camera on the spot. */
  free(f.history);f=fresh();
  right(&pointer,450,330);g=keymap_menu_layout(1000,700,450,330);click(&pointer,keymap_menu_cell(&g,tool_index(KT_FPS)));
  assert(f.model.count==2&&f.model.points[0].kind==KEYMAP_LOOK&&f.model.points[0].nx==keymap_normalize(450,1000)&&keymap_valid(&f.model,1));
  /* Every window the redesign runs in has room for it at every spot. */
  int sizes[][2]={{1200,700},{800,500},{448,704},{600,420},{420,300}};
  for(int k=0;k<5;++k){int w=sizes[k][0],h=sizes[k][1];
    for(int x=0;x<w;x+=w/11)for(int y=30;y<h;y+=h/9){
      g=keymap_menu_layout(w,h,x,y);assert(inside(g.box,w,h)&&g.box.y>=32);
      if(w>=800&&h>=600)assert(!keymap_contains(g.box,x,y)); /* never over the spot itself */
    }}
  free(f.history);
}
/* Docked palette: an "Add" tab by default, a narrow strip when opened. */
static void test_strip(void) {
  struct keymap_overlay f=fresh();f.piece.width=1200;
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  static const int order[]={KEYMAP_BASIC,KEYMAP_REPEAT,KEYMAP_DPAD,KEYMAP_LOOK,KT_SHOOT,KEYMAP_SKILL,KEYMAP_SWIPE,KEYMAP_ZOOM,KEYMAP_MACRO,
    KT_HOLD,KEYMAP_AIM,KEYMAP_MOUSE_TOUCH,KEYMAP_WALK,KT_FPS,KT_WASD_TAP};
  static const char *names[]={"Tap","Repeat tap","Joystick","Mouse camera","Shoot","Skill","Swipe","Zoom","Macro",
    "Hold","Aim point","Mouse touch","Right-click move","Starter: shooter","Starter: WASD + tap"};
  assert(KEYMAP_PALETTE_ALL==15);
  for(int i=0;i<15;++i)assert(keymap_palette_all[i]==order[i]&&!strcmp(keymap_tool_short(order[i]),names[i]));
  struct keymap_strip s=keymap_strip_layout(&f,1200,700);
  assert(!f.strip_open&&!s.open&&!s.box.w&&s.tab.w<=60&&s.tab.x+s.tab.w<=1200); /* collapsed: only the tab */
  /* Double-click still adds a Tap where the old panel used to sit. */
  at(&pointer,1100,400);at(&pointer,1101,401);assert(f.model.count==1&&f.model.points[0].nx==keymap_normalize(1101,1200)&&f.binding_capture);
  press(&owner,57);
  click(&pointer,s.tab);s=keymap_strip_layout(&f,1200,700);
  assert(f.strip_open&&s.cols==2&&s.rows==s.total&&!s.up.w&&s.box.w*100<=1200*14&&s.box.x+s.box.w<=1200); /* about 12% of the width */
  assert(keymap_strip_layout(&f,448,704).cols==1&&keymap_strip_layout(&f,448,704).box.w<=448/5);
  /* Dragging a cell onto the game places the control where it is dropped. */
  struct keymap_rect cell=strip_cell(&f,KEYMAP_SKILL);
  pointer.csd_x=cell.x+20;pointer.csd_y=cell.y+20;keymap_overlay_button(&pointer,272,1);assert(!f.model.placing);
  pointer.csd_x=cell.x+16;pointer.csd_y=cell.y+20;keymap_overlay_motion(&pointer);assert(!f.model.placing&&!f.palette_drag); /* within click slop */
  pointer.csd_x=cell.x-40;pointer.csd_y=cell.y+30;keymap_overlay_motion(&pointer);
  assert(f.model.placing&&f.palette_drag&&f.placement_kind==KEYMAP_SKILL&&f.pointer_valid);
  pointer.csd_x=500;pointer.csd_y=420;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(f.model.count==2&&f.model.points[1].kind==KEYMAP_SKILL&&f.model.points[1].nx==keymap_normalize(500,1200)&&f.model.points[1].ny==keymap_normalize(420,700));
  assert(!f.model.placing&&!f.palette_drag&&f.binding_capture&&f.model.selected==1);
  press(&owner,18);assert(keymap_valid(&f.model,1));
  /* Dropped on the top bar it is not placed; the tool stays armed for a click. */
  cell=strip_cell(&f,KEYMAP_SWIPE);
  pointer.csd_x=cell.x+20;pointer.csd_y=cell.y+20;keymap_overlay_button(&pointer,272,1);
  pointer.csd_x=cell.x-60;pointer.csd_y=cell.y;keymap_overlay_motion(&pointer);
  pointer.csd_x=300;pointer.csd_y=10;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(f.model.count==2&&f.model.placing&&!f.palette_drag&&!f.save_pending&&!f.confirm_discard);
  at(&pointer,300,200);assert(f.model.count==3&&f.model.points[2].kind==KEYMAP_SWIPE&&f.binding_capture);
  press(&owner,19);
  /* A plain click on a cell arms it; the next click places (click-then-place). */
  click(&pointer,strip_cell(&f,KEYMAP_REPEAT));assert(f.model.placing&&f.placement_kind==KEYMAP_REPEAT&&f.model.count==3);
  at(&pointer,700,300);assert(f.model.count==4&&f.model.points[3].kind==KEYMAP_REPEAT);press(&owner,20);
  /* Starters are not dragged: they add at once on a click. */
  cell=strip_cell(&f,KT_WASD_TAP);
  pointer.csd_x=cell.x+20;pointer.csd_y=cell.y+20;keymap_overlay_button(&pointer,272,1);
  pointer.csd_x=400;pointer.csd_y=500;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(f.model.count==4&&!f.model.placing&&!f.palette_drag);
  /* Collapsing it frees the game again and drops an armed tool. */
  click(&pointer,strip_cell(&f,KEYMAP_MACRO));assert(f.model.placing);
  s=keymap_strip_layout(&f,1200,700);int inside_x=s.box.x+40,inside_y=s.box.y+s.box.h-60;
  assert(keymap_canvas_hit_at(&f,1200,700,inside_x,inside_y));
  click(&pointer,s.tab);assert(!f.strip_open&&!f.model.placing&&!keymap_canvas_hit_at(&f,1200,700,inside_x,inside_y));
  /* A short window scrolls the strip: wheel, PgDn and its own buttons. */
  f.piece.width=448;f.piece.height=400;f.strip_open=1;f.palette_scroll=0;f.model.selected=-1;f.popup_open=0;
  s=keymap_strip_layout(&f,448,400);assert(s.rows<s.total&&s.up.w&&s.down.w&&!strip_cell(&f,KT_WASD_TAP).w);
  assert(keymap_overlay_axis(&pointer,0,256)&&f.palette_scroll==1);
  press(&owner,109);assert(f.palette_scroll==2);
  click(&pointer,s.down);assert(f.palette_scroll==3);click(&pointer,s.up);assert(f.palette_scroll==2);
  for(int i=0;i<30;++i)click(&pointer,s.down);
  assert(f.palette_scroll==s.total-s.rows&&strip_cell(&f,KT_WASD_TAP).w&&!strip_cell(&f,KEYMAP_BASIC).w);
  pick(&pointer,&f,KT_HOLD);assert(f.model.placing&&f.placement_kind==KT_HOLD);press(&owner,1);
  /* Detach from the strip's foot opens the tools window (none here: says so). */
  click(&pointer,keymap_strip_layout(&f,448,400).detach);assert(!f.detached&&f.status_error&&strstr(f.status,"separate tools window"));
  free(f.history);
}
/* "Mouse locked - press <key> to release", with the profile's own key. */
static void test_lock_hint(void) {
  static struct keymap_overlay h;h=(struct keymap_overlay){.passive=1};h.model.selected=-1;char text[72];
  assert(!keymap_lock_text(&h,text,sizeof(text))); /* no camera, nothing to say */
  assert(keymap_add(&h.model,200,120,400,240));struct keymap_point *q=&h.model.points[0];
  keymap_set_kind(q,KEYMAP_LOOK);q->key=63;q->activation=KEYMAP_CAMERA_AUTO;q->suspend_key=56;assert(keymap_valid(&h.model,1));
  assert(keymap_lock_text(&h,text,sizeof(text))&&!strcmp(text,"Mouse locked - press F5 to release"));
  q->key=19;assert(keymap_lock_text(&h,text,sizeof(text))&&!strcmp(text,"Mouse locked - press R to release"));
  q->activation=KEYMAP_CAMERA_TOGGLE;q->suspend_key=0;q->source=KEYMAP_SOURCE_MOUSE;q->key=274;
  assert(keymap_lock_text(&h,text,sizeof(text))&&!strcmp(text,"Mouse locked - press Middle mouse to release"));
  q->activation=KEYMAP_CAMERA_HOLD;q->source=KEYMAP_SOURCE_KEY;q->key=56;
  assert(keymap_lock_text(&h,text,sizeof(text))&&!strcmp(text,"Mouse locked - let go of ALT to release"));
  for(const char *c=text;*c;++c)assert(*c>=32&&*c<=126);
  /* Drawn only while locked; it moves down rather than cover a notice. */
  uint32_t *pixels=calloc(400*240,4);assert(pixels);
  h.hints_hidden=1;keymap_hints_paint(pixels,400,240,&h);
  for(int i=0;i<400*240;++i)assert(!pixels[i]);
  h.lock_hint=1;keymap_hints_paint(pixels,400,240,&h);premultiplied(pixels,400*240);
  int top=0,low=0;for(int x=0;x<400;++x){if(pixels[18*400+x])++top;if(pixels[46*400+x])++low;}
  assert(top>150&&!low&&!pixels[18*400+5]&&!pixels[18*400+394]); /* a centred pill, even with markers hidden */
  h.notice_ticks=20;snprintf(h.notice,sizeof(h.notice),"Markers hidden - F4 shows them");
  keymap_hints_paint(pixels,400,240,&h);premultiplied(pixels,400*240);
  top=low=0;for(int x=0;x<400;++x){if(pixels[18*400+x])++top;if(pixels[46*400+x])++low;}
  assert(top>100&&low>150);
  /* The poll follows the compositor's lock: on with the grant, off after it. */
  static const struct interface locked_interface={.name="zwp_locked_pointer_v1"};
  static struct proxy locked={&locked_interface};
  struct object owner={.app=1,.app_id="org.test",.hints=&h};objects=&owner;
  h.lock_hint=0;h.notice_ticks=0;h.dirty=0;h.hints_hidden=0;
  assert(!keymap_capture_locked(&owner));
  keymap_capture.owner=&owner;keymap_capture.locked=&locked;
  assert(!keymap_capture_locked(&owner)); /* requested is not granted */
  keymap_capture.active=1;assert(keymap_capture_locked(&owner)&&!keymap_capture_locked(0));
  keymap_hints_poll("r-test");assert(h.lock_hint&&h.dirty);
  h.dirty=0;keymap_hints_poll("r-test");assert(h.lock_hint&&!h.dirty); /* no repaint while nothing changes */
  memset(&keymap_capture,0,sizeof(keymap_capture));
  keymap_hints_poll("r-test");assert(!h.lock_hint&&h.dirty);
  /* Try mode shows the same hint from the editor's own layer. */
  static struct keymap_overlay edit;edit=(struct keymap_overlay){.piece={.width=448,.height=704},.testing=1};
  edit.model=h.model;owner.hints=0;owner.overlay=&edit;
  keymap_capture.owner=&owner;keymap_capture.locked=&locked;keymap_capture.active=1;
  keymap_hints_poll("r-test");assert(edit.lock_hint&&edit.dirty);
  uint32_t *tall=calloc(448*704,4);assert(tall);keymap_editor_paint(tall,448,704,&edit);premultiplied(tall,448*704);
  int pill=0;for(int x=0;x<448;++x)if(tall[58*448+x])++pill;
  assert(pill>150); /* below the "Back to editing" button, not under it */
  memset(&keymap_capture,0,sizeof(keymap_capture));objects=0;free(pixels);free(tall);
}
/* An empty profile explains itself; Help lists the shortcuts. */
static void test_first_run_and_help(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  uint32_t *empty=calloc(1000*700,4),*used=calloc(1000*700,4);assert(empty&&used);
  keymap_editor_paint(empty,1000,700,&f);
  int rows=0;for(int y=300;y<400;++y){int ink=0;for(int x=350;x<650;++x)if((empty[y*1000+x]&0xffffff)>0x808080)++ink;if(ink)++rows;}
  assert(rows>=24&&empty[350*1000+500]&&!empty[200*1000+500]&&!empty[500*1000+500]); /* three lines of text in a centred box */
  assert(!keymap_status_rect(&f,1000,700).w);
  /* The box is words, not a control: clicks pass, double-click still adds a Tap. */
  assert(!keymap_canvas_hit_at(&f,1000,700,500,350));
  at(&pointer,500,350);at(&pointer,500,350);assert(f.model.count==1&&f.binding_capture);
  press(&owner,57);
  keymap_editor_paint(used,1000,700,&f);
  assert(!used[330*1000+420]&&keymap_status_rect(&f,1000,700).w); /* gone once there is a control */
  /* While something else is going on it does not fight for the middle. */
  f.model=(struct keymap_model){.selected=-1};f.model.placing=1;f.placement_kind=KEYMAP_BASIC;
  memset(used,0,1000*700*4);keymap_editor_paint(used,1000,700,&f);assert(!used[330*1000+420]);
  f.model.placing=0;
  /* Help: opens from the top bar, modal, closes on any key or click. */
  struct keymap_bar b=keymap_bar_layout(&f,1000);
  click(&pointer,b.help);assert(f.help_open);
  memset(used,0,1000*700*4);keymap_editor_paint(used,1000,700,&f);premultiplied(used,1000*700);
  struct keymap_help sheet=keymap_help_layout(1000,700);
  int text_rows=0;for(int y=sheet.box.y+30;y<sheet.playback.y-2;++y){int ink=0;for(int x=sheet.box.x+10;x<sheet.box.x+sheet.box.w-10;++x)if((used[y*1000+x]&0xff)>0xb0)++ink;if(ink)++text_rows;}
  assert(text_rows>=14*7); /* all fourteen shortcut lines are drawn */
  click(&pointer,b.save);assert(f.help_open==0&&!f.save_pending); /* the click only closed Help */
  click(&pointer,b.help);press(&owner,30);assert(!f.help_open&&!f.model.count&&!f.close_pending);
  click(&pointer,b.help);press(&owner,1);assert(!f.help_open&&!f.close_pending);
  click(&pointer,b.help);click(&pointer,b.help);assert(!f.help_open);
  click(&pointer,b.help);right(&pointer,300,300);assert(!f.help_open&&!f.menu_open);
  char hint[128];f.help_open=1;assert(strstr(keymap_editor_hint(&f,hint,sizeof(hint)),"close Help"));
  free(empty);free(used);free(f.history);
}
/* Detached tools keep the classic panel; the canvas keeps popup and palette. */
static void test_detached_canvas(void) {
  struct keymap_overlay f=fresh();f.detached=1;f.panel.width=300;f.panel.height=737;
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  assert(keymap_canvas_mode(&f)==0&&keymap_canvas_hit_at(&f,1000,700,20,20)==17&&!keymap_canvas_hit_at(&f,1000,700,500,10));
  right(&pointer,400,300);assert(f.menu_open);
  struct keymap_menu g=keymap_menu_layout(1000,700,400,300);click(&pointer,keymap_menu_cell(&g,0));
  assert(f.model.count==1&&f.binding_capture);press(&owner,44);
  const struct keymap_point *q=&f.model.points[0];
  click(&pointer,keymap_affordance(1000,700,centre_x(q,1000),centre_y(q,700),1));assert(f.popup_open);
  uint32_t *pixels=calloc(1000*700,4);assert(pixels);
  keymap_editor_paint(pixels,1000,700,&f);premultiplied(pixels,1000*700);
  for(int x=200;x<1000;++x)assert(!pixels[10*1000+x]); /* no top bar on this canvas */
  f.panel_paint=1;keymap_panel_paint(pixels,300,737,&f);premultiplied(pixels,300*737);f.panel_paint=0;
  free(pixels);free(f.history);
}
/* A key with modifiers held, as the keyboard reports them. */
static void typed(struct object *owner,unsigned code,unsigned mods) {
  struct object keyboard={.keyboard_focus=owner,.listener=key_sink,.keyboard_mods=mods};
  keymap_key(&keyboard,0,1,1,code,1);keymap_key(&keyboard,0,1,1,code,0);
}
static int version_of(const struct keymap_model *m,const char *needle) {
  static char data[KEYMAP_PROFILE_LIMIT+1];
  int n=keymap_profile_format(data,sizeof(data),"org.test.app","r-test",m);
  assert(n>0&&!strncmp(data,"ANVIL_KEYMAP ",13));
  assert(!needle||strstr(data,needle));
  return data[13]-'0';
}
/* Every pixel the play-time layer draws for one control lies inside its ring. */
static void ring_holds(struct keymap_overlay *h,uint32_t *pixels) {
  memset(pixels,0,200*200*4);keymap_hints_paint(pixels,200,200,h);
  int ink=0;
  for(int y=0;y<200;++y)for(int x=0;x<200;++x)if(pixels[y*200+x]){
    int dx=x-100,dy=y-100;assert(dx*dx+dy*dy<=28*28);
    if(dx*dx+dy*dy<24*24&&pixels[y*200+x]!=0x1806080c)++ink;
  }
  assert(ink>0); /* and there is text in it, however narrow the glyph */
}
/* A control's own label: typed in its popup, drawn under its key. */
static void test_labels(void) {
  struct keymap_overlay f=fresh();char text[64];
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  one_control(&f,KEYMAP_BASIC,500,350);f.baseline=f.model;
  struct keymap_point *q=&f.model.points[0];
  assert(!keymap_editor_dirty(&f)&&version_of(&f.model,0)==4);
  /* Label is the first row under More, for every kind of control. */
  int fields[40],count;f.popup_more=1;count=keymap_popup_fields(&f,fields);
  assert(count>4&&fields[3]==KP_LABEL&&!strcmp(keymap_popup_name(&f,q,KP_LABEL),"Label")&&keymap_field_widget(KP_LABEL)==KW_KEY);
  assert(!strcmp(keymap_popup_value(&f,q,KP_LABEL,text,sizeof(text)),"none"));
  f.popup_more=0;count=keymap_popup_fields(&f,fields);
  for(int i=0;i<count;++i)assert(fields[i]!=KP_LABEL);
  assert(keymap_label_char(30,0)=='a'&&keymap_label_char(30,1)=='A'&&keymap_label_char(2,1)=='!'&&keymap_label_char(57,0)==' ');
  assert(keymap_label_char(12,1)=='_'&&keymap_label_char(53,1)=='?'&&keymap_label_char(82,0)=='0');
  assert(!keymap_label_char(60,0)&&!keymap_label_char(28,0)&&!keymap_label_char(15,0)&&!keymap_label_char(42,1)&&!keymap_label_char(300,0));
  assert(!keymap_label_type(&f,'a')); /* not typing yet */
  field(&pointer,&f,KP_LABEL,0);
  assert(f.label_capture&&!f.label_length&&!f.binding_capture&&strstr(keymap_editor_hint(&f,text,sizeof(text)),"up to 12 characters"));
  typed(&owner,36,1);press(&owner,22);press(&owner,50);press(&owner,25);
  assert(!strcmp(f.label_text,"Jump")&&!strcmp(keymap_popup_value(&f,q,KP_LABEL,text,sizeof(text)),"Jump_"));
  assert(q->key==44&&!keymap_point_text(q)[0]&&!keymap_editor_dirty(&f)); /* nothing changes until Enter */
  /* While typing no key is a shortcut: not Del, not F6, not Backspace-undo. */
  press(&owner,111);press(&owner,64);assert(f.model.count==1&&q->kind==KEYMAP_BASIC&&f.label_capture&&!strcmp(f.label_text,"Jump"));
  press(&owner,14);assert(!strcmp(f.label_text,"Jum"));press(&owner,25);
  /* Rejected: keys with no character, Ctrl/Alt chords, anything not printable ASCII. */
  press(&owner,15);press(&owner,103);typed(&owner,30,4);typed(&owner,30,8);typed(&owner,47,4);
  assert(!strcmp(f.label_text,"Jump")&&f.label_capture);
  assert(!keymap_label_type(&f,31)&&!keymap_label_type(&f,127)&&!keymap_label_type(&f,0xe9)&&!keymap_label_type(&f,'\n')&&!strcmp(f.label_text,"Jump"));
  /* Twelve characters, never a thirteenth. */
  press(&owner,57);for(int i=0;i<20;++i)press(&owner,45);
  assert(f.label_length==KEYMAP_LABEL_MAX&&!strcmp(f.label_text,"Jump xxxxxxx"));
  press(&owner,28);
  assert(!f.label_capture&&!strcmp(keymap_point_text(q),"Jump xxxxxxx")&&keymap_editor_dirty(&f)&&f.popup_open);
  assert(version_of(&f.model,"label 0 ")==5);
  /* One undo step; redo brings it back; without a label the profile is V4 again. */
  press(&owner,14);assert(!keymap_point_text(q)[0]&&!keymap_editor_dirty(&f)&&version_of(&f.model,0)==4);
  typed(&owner,21,4);assert(!strcmp(keymap_point_text(q),"Jump xxxxxxx")&&version_of(&f.model,0)==5);
  /* Esc keeps the old label and does not leave the editor. */
  f.model.selected=0;field(&pointer,&f,KP_LABEL,0);assert(f.label_capture&&f.label_length==12);
  for(int i=0;i<12;++i)press(&owner,14);
  press(&owner,30);press(&owner,1);
  assert(!f.label_capture&&!strcmp(keymap_point_text(q),"Jump xxxxxxx")&&!f.confirm_discard&&!f.close_pending);
  /* Spaces around it are dropped; an emptied label is removed. */
  field(&pointer,&f,KP_LABEL,0);for(int i=0;i<12;++i)press(&owner,14);
  press(&owner,57);press(&owner,57);press(&owner,30);press(&owner,57);press(&owner,48);press(&owner,57);press(&owner,96);
  assert(!strcmp(keymap_point_text(q),"a b"));
  field(&pointer,&f,KP_LABEL,0);for(int i=0;i<3;++i)press(&owner,14);
  press(&owner,57);press(&owner,28);
  assert(!keymap_point_text(q)[0]&&!keymap_editor_dirty(&f)&&version_of(&f.model,0)==4);
  /* A click elsewhere keeps what was typed. */
  field(&pointer,&f,KP_LABEL,0);press(&owner,36);press(&owner,24);at(&pointer,120,600);
  assert(!f.label_capture&&!strcmp(keymap_point_text(q),"jo")&&f.model.count==1);
  /* Ctrl+Shift+Q is text input's business here, not a scheme switch. */
  f.model.selected=0;field(&pointer,&f,KP_LABEL,0);typed(&owner,16,5);assert(f.label_capture&&!f.status_error&&!keymap_switch_task);
  press(&owner,1);
  /* Drawn under the key in the editor; without one the type caption is back. */
  uint32_t *plain=calloc(1000*700,4),*named=calloc(1000*700,4),*again=calloc(1000*700,4);assert(plain&&named&&again);
  f.popup_open=0;f.model.selected=-1;keymap_status_clear(&f);
  assert(keymap_model_set_label(&f.model,0,""));keymap_editor_paint(plain,1000,700,&f);
  assert(keymap_model_set_label(&f.model,0,"Zz"));keymap_editor_paint(named,1000,700,&f);premultiplied(named,1000*700);
  assert(keymap_model_set_label(&f.model,0,""));keymap_editor_paint(again,1000,700,&f);
  int changed=0,outside=0;
  for(int y=40;y<700;++y)for(int x=0;x<1000;++x)if(plain[y*1000+x]!=named[y*1000+x]){ /* below the bar, whose Save lights up */
    ++changed;if(x<500-22||x>500+22||y<350+3||y>350+18)++outside;
  }
  assert(changed>8&&!outside&&!memcmp(plain,again,1000*700*4));
  /* Text that is too wide is cut, with two dots, to the room it has. */
  char cut[24];
  assert(!strcmp(keymap_fit_text("Jump",1,40,cut,sizeof(cut)),"Jump"));
  const char *wide=keymap_fit_text("WWWWWWWWWWWW",1,40,cut,sizeof(cut));
  assert(keymap_text_width(wide,1)<=40&&strlen(wide)>=3&&!strcmp(wide+strlen(wide)-2,"..")&&wide[0]=='W');
  assert(keymap_text_width(keymap_fit_text("Middle mouse",1,48,cut,sizeof(cut)),1)<=48);
  /* While playing: every key name and the widest label stay inside the ring. */
  static struct keymap_overlay h;h=(struct keymap_overlay){.passive=1};h.model.selected=-1;
  uint32_t *pixels=calloc(200*200,4);assert(pixels);
  assert(keymap_add(&h.model,100,100,200,200));struct keymap_point *k=&h.model.points[0];
  for(int pass=0;pass<2;++pass){
    assert(keymap_model_set_label(&h.model,0,pass?"WWWWWWWWWWWW":""));
    k->source=KEYMAP_SOURCE_KEY;
    for(int code=1;code<249;++code){k->key=code;ring_holds(&h,pixels);}
    k->source=KEYMAP_SOURCE_MOUSE;
    for(int code=272;code<=276;++code){k->key=code;ring_holds(&h,pixels);}
    k->source=KEYMAP_SOURCE_KEY;k->key=30;
  }
  keymap_set_kind(k,KEYMAP_ZOOM);k->activation=KEYMAP_ZOOM_CTRL;assert(keymap_model_set_label(&h.model,0,""));ring_holds(&h,pixels);
  assert(keymap_model_set_label(&h.model,0,"Zoom in/out!"));ring_holds(&h,pixels);
  /* The label is the second line; without one a plain key has none. */
  keymap_set_kind(k,KEYMAP_BASIC);k->source=KEYMAP_SOURCE_KEY;k->key=30;
  assert(keymap_model_set_label(&h.model,0,""));memset(pixels,0,200*200*4);keymap_hints_paint(pixels,200,200,&h);
  for(int y=107;y<116;++y)for(int x=85;x<116;++x)assert(pixels[y*200+x]==0x1806080c);
  assert(keymap_model_set_label(&h.model,0,"Left"));memset(pixels,0,200*200*4);keymap_hints_paint(pixels,200,200,&h);
  int ink=0;for(int y=105;y<118;++y)for(int x=80;x<121;++x)if(pixels[y*200+x]!=0x1806080c)++ink;
  assert(ink>20);
  free(plain);free(named);free(again);free(pixels);free(f.history);
}
/* Strength of the play-time hints: a stepper in Help, saved with the profile. */
static void test_hint_opacity(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  one_control(&f,KEYMAP_BASIC,500,350);f.popup_open=0;f.baseline=f.model;
  struct keymap_bar b=keymap_bar_layout(&f,1000);struct keymap_help sheet=keymap_help_layout(1000,700);
  assert(inside(sheet.less,1000,700)&&inside(sheet.more,1000,700)&&inside(sheet.sample,1000,700));
  assert(sheet.less.x+sheet.less.w<=sheet.value.x&&sheet.value.x+sheet.value.w<=sheet.more.x&&sheet.more.x+sheet.more.w<=sheet.sample.x);
  assert(sheet.less.y+sheet.less.h<=sheet.playback.y&&sheet.sample.x+sheet.sample.w<=sheet.box.x+sheet.box.w);
  click(&pointer,b.help);assert(f.help_open);
  assert(keymap_canvas_hit_at(&f,1000,700,sheet.less.x+3,sheet.less.y+3)==58&&keymap_canvas_hit_at(&f,1000,700,sheet.more.x+3,sheet.more.y+3)==59);
  uint32_t *full=calloc(1000*700,4),*dim=calloc(1000*700,4);assert(full&&dim);
  keymap_editor_paint(full,1000,700,&f);
  /* Already at 100%: + does nothing, and nothing is undoable. */
  click(&pointer,sheet.more);assert(f.help_open&&keymap_model_hint_opacity(&f.model)==100&&!keymap_editor_dirty(&f)&&f.history_index<=1);
  click(&pointer,sheet.less);
  assert(f.help_open&&keymap_model_hint_opacity(&f.model)==90&&keymap_editor_dirty(&f)); /* the sheet stays; Save lights up */
  assert(version_of(&f.model,"hints 90\n")==5);
  click(&pointer,sheet.more);assert(keymap_model_hint_opacity(&f.model)==100&&!keymap_editor_dirty(&f)&&version_of(&f.model,0)==4);
  for(int i=0;i<6;++i)click(&pointer,sheet.less);
  assert(keymap_model_hint_opacity(&f.model)==40);
  /* The sample in the sheet follows at once. */
  keymap_editor_paint(dim,1000,700,&f);premultiplied(dim,1000*700);
  int differs=0,elsewhere=0;
  for(int y=0;y<700;++y)for(int x=0;x<1000;++x)if(full[y*1000+x]!=dim[y*1000+x]){
    if(keymap_contains(sheet.sample,x,y))++differs;
    else if(!keymap_contains(sheet.value,x,y)&&!keymap_contains(sheet.less,x,y)&&!keymap_contains(sheet.more,x,y)&&y<b.bar.y+b.bar.h+4)continue; /* Undo/Save in the bar */
    else if(!keymap_contains(sheet.value,x,y)&&!keymap_contains(sheet.less,x,y)&&!keymap_contains(sheet.more,x,y))++elsewhere;
  }
  assert(differs>40&&!elsewhere);
  for(int i=0;i<6;++i)click(&pointer,sheet.less);
  assert(keymap_model_hint_opacity(&f.model)==KEYMAP_HINT_OPACITY_MIN&&version_of(&f.model,"hints 10\n")==5); /* floor */
  /* Each step is one undo. */
  press(&owner,57);assert(!f.help_open);
  press(&owner,14);assert(keymap_model_hint_opacity(&f.model)==20);
  typed(&owner,21,4);assert(keymap_model_hint_opacity(&f.model)==10);
  /* The editor's own controls stay at full strength whatever the setting. */
  memset(full,0,1000*700*4);memset(dim,0,1000*700*4);
  keymap_editor_paint(dim,1000,700,&f);assert(keymap_model_set_hint_opacity(&f.model,100));keymap_editor_paint(full,1000,700,&f);
  for(int y=40;y<660;++y)for(int x=0;x<1000;++x)assert(full[y*1000+x]==dim[y*1000+x]);
  /* While playing every marker pixel, lit or idle or switched off, is the
   * full-strength pixel scaled; a notice is not scaled at all. */
  static struct keymap_overlay h;uint32_t *a=calloc(400*300,4),*c=calloc(400*300,4);assert(a&&c);
  static const int steps[]={90,50,30,10};
  for(int state=0;state<3;++state)for(unsigned s=0;s<sizeof(steps)/sizeof(steps[0]);++s){
    h=(struct keymap_overlay){.passive=1,.disabled=state==2};h.model.selected=-1;
    assert(keymap_add(&h.model,100,200,400,300));h.model.points[0].key=30;
    assert(keymap_add(&h.model,250,200,400,300));h.model.points[1].key=57;assert(keymap_model_set_label(&h.model,1,"Jump"));
    if(state==1)h.active_keys[0]|=1u<<30;
    memset(a,0,400*300*4);memset(c,0,400*300*4);
    keymap_hints_paint(a,400,300,&h);
    assert(keymap_model_set_hint_opacity(&h.model,steps[s]));keymap_hints_paint(c,400,300,&h);premultiplied(c,400*300);
    /* Rings and fills scale exactly. Glyphs are blended over the scaled fill,
     * so they sit between the scaled and the full-strength pixel. */
    int marks=0,exact=0;
    for(int i=0;i<400*300;++i){
      uint32_t want=keymap_hint_pixel(a[i],steps[s]);
      assert(!a[i]==!c[i]);
      if(!a[i])continue;
      ++marks;if(c[i]==want)++exact;
      for(int shift=0;shift<32;shift+=8){
        int got=(int)((c[i]>>shift)&255),full=(int)((a[i]>>shift)&255),scaled=(int)((want>>shift)&255);
        assert(got<=full+1&&got>=scaled-6);
      }
    }
    assert(marks>2*2000&&exact*100>=marks*90);
    h.notice_ticks=40;snprintf(h.notice,sizeof(h.notice),"Controls: Ranked matches");
    memset(a,0,400*300*4);memset(c,0,400*300*4);
    keymap_hints_paint(c,400,300,&h);assert(keymap_model_set_hint_opacity(&h.model,100));keymap_hints_paint(a,400,300,&h);
    int notice=0;
    for(int y=0;y<150;++y)for(int x=0;x<400;++x){assert(a[y*400+x]==c[y*400+x]);if(a[y*400+x])++notice;}
    assert(notice>500);
  }
  assert(keymap_hint_pixel(0xff8de8ff,100)==0xff8de8ff&&keymap_hint_pixel(0xff8de8ff,50)==0x80477480&&keymap_hint_pixel(0x70355c70,5)==keymap_hint_pixel(0x70355c70,10));
  /* "Mouse locked" has to stay readable: it fades, but never below half. */
  memset(a,0,400*300*4);memset(c,0,400*300*4);
  keymap_lock_paint(a,400,300,8,"Mouse locked - press F5 to release",100);keymap_lock_paint(c,400,300,8,"Mouse locked - press F5 to release",70);
  int edge=0;while(edge<400&&!a[18*400+edge])++edge;
  assert(edge<200&&a[18*400+edge+4]==0xc0101820&&c[18*400+edge+4]==keymap_hint_pixel(0xc0101820,70));
  for(int i=0;i<400*300;++i)assert(!a[i]==!c[i]&&(c[i]>>24)<=(a[i]>>24));
  memset(a,0,400*300*4);keymap_lock_paint(a,400,300,8,"Mouse locked - press F5 to release",10);
  memset(c,0,400*300*4);keymap_lock_paint(c,400,300,8,"Mouse locked - press F5 to release",50);
  assert(!memcmp(a,c,400*300*4)&&a[18*400+200]);
  free(full);free(dim);free(a);free(c);free(f.history);
}
/* Controls under the top bar or the "+ Add" tab can still be seen and taken. */
static void test_covered_controls(void) {
  struct keymap_overlay f=fresh();
  struct object owner={.overlay=&f},pointer={.overlay_focus=&owner};
  one_control(&f,KEYMAP_BASIC,400,10);f.popup_open=0;f.model.selected=-1;f.baseline=f.model;
  struct keymap_point *q=&f.model.points[0];
  struct keymap_bar b=keymap_bar_layout(&f,1000);
  assert(keymap_contains(b.bar,400,10)&&keymap_canvas_hit_at(&f,1000,700,400,10)==-1);
  uint32_t *pixels=calloc(1000*700,4);assert(pixels);
  keymap_editor_paint(pixels,1000,700,&f);
  assert(pixels[10*1000+400]!=pixels[10*1000+300]); /* drawn over the bar, not under it */
  at(&pointer,400,20);assert(f.model.selected==0&&!f.save_pending&&!f.close_pending); /* its body, through the bar */
  pointer.csd_x=400;pointer.csd_y=20;keymap_overlay_button(&pointer,272,1);assert(f.dragging);
  pointer.csd_x=420;pointer.csd_y=220;keymap_overlay_motion(&pointer);keymap_overlay_button(&pointer,272,0);
  assert(q->ny>keymap_normalize(150,700)&&keymap_editor_dirty(&f));
  /* The bar's buttons keep working with a control behind them. */
  q->nx=keymap_normalize(b.help.x+b.help.w/2,1000);q->ny=keymap_normalize(12,700);f.model.selected=-1;
  click(&pointer,b.help);assert(f.help_open&&f.model.selected==-1);press(&owner,57);
  /* The collapsed "+ Add" tab steps down past a control in its corner. */
  struct keymap_strip rest=keymap_strip_layout(&f,1000,700);
  q->nx=keymap_normalize(970,1000);q->ny=keymap_normalize(46,700);
  struct keymap_strip moved=keymap_strip_layout(&f,1000,700);
  assert(rest.tab.y==34&&moved.tab.x==rest.tab.x&&moved.tab.y>=46+28&&inside(moved.tab,1000,700));
  assert(keymap_canvas_hit_at(&f,1000,700,970,46)!=38&&keymap_canvas_hit_at(&f,1000,700,moved.tab.x+5,moved.tab.y+5)==38);
  f.model.selected=-1;at(&pointer,970,56);assert(f.model.selected==0&&!f.strip_open);
  click(&pointer,moved.tab);assert(f.strip_open);f.strip_open=0;
  /* With no room below, it stays where it was rather than leave the window. */
  f.piece.height=300;q->ny=keymap_normalize(46,300);
  for(int y=40;y<300;y+=30){q->ny=keymap_normalize(y,300);assert(inside(keymap_strip_layout(&f,1000,300).tab,1000,300));}
  free(pixels);free(f.history);
}
int main(int argc, char **argv) {
  test_labels();
  test_hint_opacity();
  test_covered_controls();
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
  test_top_bar();
  test_affordances();
  test_popup();
  test_right_click_palette();
  test_strip();
  test_lock_hint();
  test_first_run_and_help();
  test_detached_canvas();
  test_modern_ui(1200, 700);
  test_modern_ui(800, 500);
  test_modern_ui(448, 704);
  test_modern_ui(600, 420);
  test_modern_ui(420, 300);
  test_classic_ui(419, 700);
  test_classic_ui(500, 299);
  test_classic_ui(300, 120);
  static const char *modes[]={"--render","--hints","--hints-off","--lock","--palette","--strip","--more","--fps","--skill","--movement","--placing","--waiting",
    "--confirm","--hidden","--panel","--conflict","--popup","--popup-more","--menu","--help","--empty","--camera","--edge",
    "--labels","--label-entry","--hints-labels","--hints-dim","--hints-switched","--help-dim","--schemes","--switch-confirm","--covered","--zoom-ctrl"};
  int known=0;
  for(unsigned i=0;argc>1&&i<sizeof(modes)/sizeof(modes[0]);++i)if(!strcmp(argv[1],modes[i]))known=1;
  if (known) {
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
        p[(size_t)y * w + x] = getenv("KEYMAP_RENDER_LIGHT") ?
            /* A bright, busy stand-in for daylight game scenes. */
            0xff000000u | ((unsigned)(150 + ((x / 40 + y / 40) % 2) * 40 + y * 40 / h) << 16) |
            ((unsigned)(190 + x * 30 / w) << 8) | (unsigned)(120 + ((x / 40 + y / 40) % 2) * 60) :
            0xff000000u | ((unsigned)(18 + y * 14 / h) << 16) |
            ((unsigned)(27 + x * 12 / w) << 8) | (unsigned)(38 + y * 15 / h);
    struct keymap_overlay f = {0};
    f.model.selected = -1;
    f.piece.width=w;f.piece.height=h;
    snprintf(f.package, sizeof(f.package), "com.shg.sg432");
    snprintf(f.scheme, sizeof(f.scheme), "Default");
    int modern=keymap_modern(w,h);
    int keys[] = {17, 30, 31, 32, 57, 19};
    int xs[] = {180, 120, 180, 240, 650, 770};
    int ys[] = {410, 470, 470, 470, 480, 360};
    for (int i = 0; i < 6; ++i) {
      keymap_add(&f.model, xs[i] * w / 1200, ys[i] * h / 700, w, h);
      keymap_assign(&f.model, keys[i]);
    }
    f.model.selected = 4;
    f.model.points[4].hold = 1;
    if(!strcmp(argv[1],"--palette")||!strcmp(argv[1],"--more")||!strcmp(argv[1],"--strip")){f.type_open=!modern;f.strip_open=1;f.palette_more=argv[1][2]=='m';f.model.selected=-1;}
    if(!strcmp(argv[1],"--popup")||!strcmp(argv[1],"--popup-more")){f.popup_open=1;f.popup_more=argv[1][7]=='-';}
    if(!strcmp(argv[1],"--menu")){f.model.selected=-1;f.menu_open=1;f.menu_x=w*2/5;f.menu_y=h/4;}
    if(!strcmp(argv[1],"--help"))f.help_open=1;
    if(!strcmp(argv[1],"--empty"))f.model=(struct keymap_model){.selected=-1};
    if(!strcmp(argv[1],"--edge")){f.model.points[4].nx=65000;f.model.points[4].ny=3000;f.popup_open=1;}
    if(!strcmp(argv[1],"--camera")){f.model=(struct keymap_model){.selected=-1};keymap_editor_fps(&f,w/2,h/2);f.model.selected=0;f.capture_status=1;f.popup_open=1;f.status[0]=0;}
    if(!strcmp(argv[1],"--placing")){f.model.selected=-1;f.model.placing=1;f.placement_kind=KEYMAP_SKILL;f.pointer_valid=1;f.pointer_x=w*2/5;f.pointer_y=h/3;}
    if(!strcmp(argv[1],"--waiting")){keymap_add(&f.model,w*2/5,h/3,w,h);keymap_set_kind(&f.model.points[6],KEYMAP_BASIC);f.binding_capture=1;f.capture_field=KP_BIND;}
    if(!strcmp(argv[1],"--confirm"))f.confirm_discard=1;
    if(!strcmp(argv[1],"--hidden"))f.panel_hidden=1;
    if(!strcmp(argv[1],"--conflict")){keymap_add(&f.model,w*2/5,h/3,w,h);keymap_set_kind(&f.model.points[6],KEYMAP_BASIC);
      f.model.points[5].key=57;f.model.selected=4;keymap_status_clear(&f);}
    if(!strcmp(argv[1],"--fps")){f.model=(struct keymap_model){.selected=-1};keymap_editor_fps(&f,w/2,h/2);}
    if(!strcmp(argv[1],"--skill")||!strcmp(argv[1],"--movement")){
      f.model=(struct keymap_model){.selected=-1};keymap_add(&f.model,w/2,h/2,w,h);
      struct keymap_point *q=&f.model.points[0];keymap_set_kind(q,!strcmp(argv[1],"--skill")?KEYMAP_SKILL:KEYMAP_DPAD);
      if(q->kind==KEYMAP_SKILL){q->key=16;q->cancel_key=19;q->cancel_x=50000;q->cancel_y=12000;}
    }
    if(!strcmp(argv[1],"--lock")){f.model=(struct keymap_model){.selected=-1};keymap_editor_fps(&f,w/2,h/2);f.status[0]=0;f.lock_hint=1;}
    /* Labels, hint opacity, schemes and controls under the chrome. */
    static const char *labels[]={"","Left","Reload 12345","","Jump","Inventory"};
    if(strstr(argv[1],"label")||!strcmp(argv[1],"--hints-dim"))for(int i=0;i<6;++i)assert(keymap_model_set_label(&f.model,i,labels[i]));
    if(!strcmp(argv[1],"--label-entry")){f.popup_open=1;f.popup_more=1;keymap_label_begin(&f);f.label_length=0;f.label_text[0]=0;
      for(const char *c="Double jump";*c;++c)assert(keymap_label_type(&f,*c));}
    if(!strcmp(argv[1],"--hints-labels"))assert(keymap_model_set_hint_opacity(&f.model,60));
    if(!strcmp(argv[1],"--hints-dim")){assert(keymap_model_set_hint_opacity(&f.model,20));f.lock_hint=1;
      keymap_add(&f.model,w/2,h/5,w,h);keymap_set_kind(&f.model.points[6],KEYMAP_LOOK);f.model.points[6].key=63;f.model.points[6].activation=KEYMAP_CAMERA_AUTO;}
    if(!strcmp(argv[1],"--hints-switched")){f.notice_ticks=60;snprintf(f.notice,sizeof(f.notice),"Controls: Ranked matches");}
    if(!strcmp(argv[1],"--help-dim")){f.help_open=1;assert(keymap_model_set_hint_opacity(&f.model,40));}
    if(!strcmp(argv[1],"--schemes")||!strcmp(argv[1],"--switch-confirm")){
      static const char *names[]={"Default","Ranked matches","Left-handed","A name as long as a scheme name is allowed to be"};
      f.schemes.count=4;f.schemes.selected=1;
      for(int i=0;i<4;++i){snprintf(f.schemes.name[i],sizeof(f.schemes.name[i]),"%s",names[i]);snprintf(f.schemes.id[i],sizeof(f.schemes.id[i]),i?"s-%032d":"default",i);}
      snprintf(f.scheme,sizeof(f.scheme),"%s",names[1]);f.model.selected=-1;
      f.scheme_open=argv[1][3]=='c';f.confirm_switch=!f.scheme_open;}
    if(!strcmp(argv[1],"--covered")){f.model.points[4].nx=keymap_normalize(w/3,w);f.model.points[4].ny=keymap_normalize(9,h);
      f.model.points[5].nx=keymap_normalize(w-30,w);f.model.points[5].ny=keymap_normalize(46,h);f.model.selected=4;}
    if(!strcmp(argv[1],"--zoom-ctrl")){keymap_add(&f.model,w/2,h/4,w,h);keymap_set_kind(&f.model.points[6],KEYMAP_ZOOM);f.model.points[6].activation=KEYMAP_ZOOM_CTRL;
      keymap_add(&f.model,w/2+90,h/4,w,h);f.model.points[7].source=KEYMAP_SOURCE_MOUSE;f.model.points[7].key=274;f.model.selected=6;}
    if(!strcmp(argv[1],"--hints-off")){f.disabled=1;f.notice_ticks=60;snprintf(f.notice,sizeof(f.notice),"Controls off - F3 turns them on");}
    if(!strncmp(argv[1],"--hints",7)||!strcmp(argv[1],"--lock")) {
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
