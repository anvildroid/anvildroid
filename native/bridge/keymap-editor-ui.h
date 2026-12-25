/* Original editor chrome. All positions are logical content coordinates;
 * the panel overlays the canvas, never changes the saved mapping space. */
struct keymap_rect { int x,y,w,h; };
static int keymap_contains(struct keymap_rect r,int x,int y) {
  return r.w>0&&r.h>0&&x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;
}
static void keymap_box(uint32_t *p, int w, int h, struct keymap_rect r,
                       int radius, uint32_t color) {
  for (int y = 0; y < r.h; ++y)
    for (int x = 0; x < r.w; ++x) {
      int dx = x < radius          ? radius - x
               : x >= r.w - radius ? x - (r.w - radius - 1)
                                   : 0;
      int dy = y < radius          ? radius - y
               : y >= r.h - radius ? y - (r.h - radius - 1)
                                   : 0;
      if (dx * dx + dy * dy > radius * radius)
        continue;
      int px = r.x + x, py = r.y + y;
      if (px >= 0 && px < w && py >= 0 && py < h)
        p[(size_t)py * w + px] = color;
    }
}
static void keymap_ui_button(uint32_t *p, int w, int h, struct keymap_rect r,
                             const char *label, int active, int enabled) {
  if (r.w <= 0 || r.h <= 0)
    return;
  keymap_box(p, w, h, r, 6, active ? 0xff167cbb : 0xff293748);
  int scale=keymap_text_width(label,2)+12<=r.w?2:1;
  int size=keymap_text_size(scale);
  keymap_text_scaled_clipped(p,w,h,r.x+r.w-6,
                     r.x+(r.w-keymap_text_width(label,scale))/2,
                     r.y+(r.h-(size==11?8:11))/2,label,
                     enabled?0xffedf6ff:0xff8191a4,scale);
}
static void keymap_control_ring(uint32_t *p,int w,int h,int cx,int cy,int r,uint32_t color) {
  int x=r,y=0,error=1-r;
  while(x>=y){
    int xs[]={x,y,-y,-x,-x,-y,y,x},ys[]={y,x,x,y,-y,-x,-x,-y};
    for(int i=0;i<8;++i){int px=cx+xs[i],py=cy+ys[i];if(px>=0&&px<w&&py>=0&&py<h)p[(size_t)py*w+px]=color;}
    ++y;if(error<0)error+=2*y+1;else{--x;error+=2*(y-x)+1;}
  }
}
static int keymap_effective_hold(const struct keymap_point *q) {
  return q->end_mode==KEYMAP_END_HOLD||(q->end_mode==KEYMAP_END_LEGACY&&q->kind==KEYMAP_BASIC);
}
/* One name per control, shared by the palette, canvas caption and inspector. */
static const char *keymap_control_name(const struct keymap_point *q) {
  static const char *names[]={"Tap","Joystick","Swipe","Repeat tap","Skill","Macro","Aim point","Mouse touch","Mouse camera","Right-click move","Zoom"};
  if(q->kind==KEYMAP_BASIC)return keymap_effective_hold(q)?"Hold":"Tap";
  return q->kind>0&&q->kind<=KEYMAP_ZOOM?names[q->kind]:"Control";
}
static const char *keymap_binding_name(int source,int key,char *b,size_t n) {
  static const char *buttons[]={"Left mouse","Right mouse","Middle mouse","Mouse 4","Mouse 5"};
  if(source==KEYMAP_SOURCE_POINTER)return "Mouse";
  if(source==KEYMAP_SOURCE_MOUSE)return key>=272&&key<=276?buttons[key-272]:"Mouse";
  return key?keymap_label(key,b,n):"not set";
}
/* Which other control already owns this key or mouse button; -1 when free. */
static int keymap_key_owner(const struct keymap_model *m,int source,int key,int skip) {
  for(int i=0;i<m->count;++i)if(i!=skip) {
    const struct keymap_point *p=&m->points[i];
    if(source==KEYMAP_SOURCE_MOUSE) {
      if((p->source==KEYMAP_SOURCE_MOUSE&&p->key==key)||(key==272&&p->kind==KEYMAP_AIM))return i;
      continue;
    }
    int keys[8],n=keymap_key_reservations(p,keys);
    for(int a=0;a<n;++a)if(keys[a]==key)return i;
  }
  return -1;
}
static int keymap_hint_active(const struct keymap_overlay *f,const struct keymap_point *q) {
  int keys[4],n=0;
  if(f->disabled)return 0;
  if(q->kind==KEYMAP_DPAD)for(int d=0;d<4;++d)keys[n++]=keymap_dpad_key(q,d);
  else keys[n++]=q->kind==KEYMAP_MOUSE_TOUCH?272:q->key;
  for(int i=0;i<n;++i)if(keys[i]>0&&keys[i]<768&&
     ((f->active_keys[keys[i]/32]&(1u<<(keys[i]%32)))||f->flash_ticks[keys[i]]))return 1;
  return 0;
}
/* The status line wraps once instead of cutting a sentence short. */
static void keymap_status_paint(uint32_t *p,int w,int h,struct keymap_rect r,const char *text,uint32_t ink) {
  int room=r.w-10,cut=0;char first[128];
  if(r.h>=28&&keymap_text_width(text,1)>room)
    for(int i=0;text[i]&&i<(int)sizeof(first)-1;++i) {
      first[i]=text[i];first[i+1]=0;
      if(text[i+1]!=' '&&text[i+1])continue;
      if(keymap_text_width(first,1)>room)break;
      cut=i+1;
    }
  if(!cut||!text[cut]){keymap_text_scaled_clipped(p,w,h,r.x+r.w-4,r.x+5,r.y+(r.h-10)/2,text,ink,1);return;}
  first[cut]=0;
  keymap_text_scaled_clipped(p,w,h,r.x+r.w-4,r.x+5,r.y+3,first,ink,1);
  keymap_text_scaled_clipped(p,w,h,r.x+r.w-4,r.x+5,r.y+16,text+cut+1,ink,1);
}
static void keymap_notice_paint(uint32_t *p,int w,int h,const char *text) {
  int tw=keymap_text_width(text,1)+20;if(tw>w-8)tw=w-8;
  if(tw<24||h<40)return;
  struct keymap_rect r={(w-tw)/2,8,tw,24};
  keymap_box(p,w,h,r,6,0xf0172331);
  keymap_text_scaled_clipped(p,w,h,r.x+r.w-6,r.x+10,r.y+8,text,0xffeaf6ff,1);
}
static void keymap_hints_paint(uint32_t *p,int w,int h,
                                const struct keymap_overlay *f) {
  for(size_t i=0;i<(size_t)w*h;++i)p[i]=0;
  for(int i=0;!f->hints_hidden&&i<f->model.count;++i) {
    const struct keymap_point *q=&f->model.points[i];
    int cx=(int)(((int64_t)q->nx*(w-1)+32767)/65535);
    int cy=(int)(((int64_t)q->ny*(h-1)+32767)/65535);
    int active=keymap_hint_active(f,q),off=f->disabled;
    for(int y=-28;y<=28;++y)for(int x=-28;x<=28;++x) {
      int px=cx+x,py=cy+y,d=x*x+y*y;
      if(px<0||px>=w||py<0||py>=h||d>28*28)continue;
      /* Mapping switched off: grey and struck through, never a live colour. */
      if(off)p[(size_t)py*w+px]=(x+y>=-1&&x+y<=1)||d>=25*25?0x80585858:0x14080808;
      else p[(size_t)py*w+px]=d>=25*25?
        (active?0xff8de8ff:0x70355c70):(active?0xb018628a:0x1806080c);
    }
    char key[20];const char *label=keymap_point_label(q,key,sizeof(key));
    int scale=keymap_text_width(label,2)>44?1:2;
    keymap_text_scaled(p,w,h,cx-keymap_text_width(label,scale)/2,cy-7,
                       label,active?0xfff2fbff:off?0x70707070:0x90909090,scale);
  }
  if(f->notice_ticks>0&&f->notice[0])keymap_notice_paint(p,w,h,f->notice);
}
struct keymap_layout {
  int compact, rows;
  struct keymap_rect panel,add,save,remove,tap,hold,cancel,toggle,status;
  struct keymap_rect playback,visibility,undo,redo,clone,test,up,down,detach;
  struct keymap_rect properties[16];
};
static struct keymap_layout keymap_layout(int w,int h,int hidden) {
  struct keymap_layout l={0};l.compact=w<600||h<420;
  l.toggle=(struct keymap_rect){12,12,60,26};
  if(hidden) {
    /* A hidden panel still has to leave a way to finish the edit. */
    l.save=(struct keymap_rect){76,12,60,26};l.cancel=(struct keymap_rect){140,12,64,26};
    l.status=(struct keymap_rect){12,h-42,w-24,30};
    return l;
  }
  int pw=w-16;if(pw>276)pw=276;
  int x=w-pw-8,y=h<200?12:14,rh=h<200?22:26,step=rh+4,nav_h=h<200?22:24;
  l.panel=(struct keymap_rect){x,8,pw,h-16};
  int unit=(pw-12)/4;
  struct keymap_rect *tools[]={&l.add,&l.undo,&l.redo,&l.test,&l.clone,&l.remove,&l.save,&l.cancel};
  for(int i=0;i<8;++i)*tools[i]=(struct keymap_rect){x+6+(i%4)*unit,y+(i/4)*step,unit-3,rh};
  int top=y+2*step+(h<200?0:24),bottom=h-16-nav_h;
  /* No room beside the panel (narrow window, detached tools): the status
   * line moves inside it, above the scroll buttons. */
  if(x>32)l.status=(struct keymap_rect){12,h-42,x-24,30};
  else if(h>=200){l.status=(struct keymap_rect){x+6,h-48-nav_h,pw-12,30};bottom=l.status.y-2;}
  l.rows=(bottom-top)/28;if(l.rows<1)l.rows=1;if(l.rows>16)l.rows=16;
  int rowh=bottom-top<28?bottom-top:28;if(rowh<12)rowh=12;
  for(int i=0;i<l.rows;++i)l.properties[i]=(struct keymap_rect){x+6,top+i*28,pw-12,rowh-2};
  int nav=l.compact?(pw-68)/2:(pw-16)/2;
  l.up=(struct keymap_rect){x+6,h-14-nav_h,nav,nav_h};
  l.down=(struct keymap_rect){x+10+nav,h-14-nav_h,nav,nav_h};
  if(l.compact)l.toggle=(struct keymap_rect){x+pw-52,h-14-nav_h,46,nav_h};
  if(x>200){l.playback=(struct keymap_rect){12,48,132,26};l.visibility=(struct keymap_rect){12,78,132,26};}
  if(h>=200)l.detach=(struct keymap_rect){x+pw-66,72,60,24};
  return l;
}
static int keymap_ui_hit(struct keymap_layout l,int x,int y) {
  struct keymap_rect r[]={l.add,l.save,l.remove,l.tap,l.cancel,l.toggle,l.hold,l.playback,l.visibility,l.undo,l.redo,l.clone,l.test,l.up,l.down};
  int id[]={1,2,3,4,5,6,8,9,10,11,12,13,14,15,16};
  for(int i=0;i<15;++i)if(keymap_contains(r[i],x,y))return id[i];
  if(keymap_contains(l.detach,x,y))return 17;
  for(int i=0;i<l.rows;++i)if(keymap_contains(l.properties[i],x,y))return 20+i;
  if(keymap_contains(l.status,x,y))return -1;
  return keymap_contains(l.panel,x,y)?-1:0;
}
/* "Discard changes?" is modal and centred, so it fits every editor window
 * and the detached tools window alike. */
struct keymap_confirm { struct keymap_rect box,discard,keep; };
static struct keymap_confirm keymap_confirm_layout(int w,int h) {
  struct keymap_confirm c;int bw=w-16>300?300:w-16,bh=76,each=(bw-24)/2;
  c.box=(struct keymap_rect){(w-bw)/2,(h-bh)/2,bw,bh};
  c.discard=(struct keymap_rect){c.box.x+8,c.box.y+bh-36,each,28};
  c.keep=(struct keymap_rect){c.box.x+16+each,c.box.y+bh-36,each,28};
  return c;
}
/* Inspector rows are stable named fields, filtered for the selected control. */
enum { KP_BIND=1,KP_END,KP_DURATION,KP_REPEATS,KP_RADIUS,KP_RAMP,KP_WIDTH,KP_HEIGHT,
  KP_SENSX,KP_SENSY,KP_INVERT,KP_CAPTURE,KP_UP,KP_LEFT,KP_DOWN,KP_RIGHT,
  KP_DIRECTIONS,KP_WALK_KEY,KP_WALK_RADIUS,KP_SUSPEND,KP_DRAG,KP_SKILL_MODE,KP_CANCEL_KEY,
  KP_CANCEL_X,KP_CANCEL_Y,KP_SKILL_RADIUS,KP_ZOOM_TRIGGER,KP_ZOOM_CENTRE };
/* Palette tools: model kinds 0..10 plus shortcuts made of those same kinds. */
enum { KT_FPS=KEYMAP_ZOOM+1,KT_SHOOT,KT_WASD_TAP,KT_HOLD,KT_MORE,KT_BACK,KT_COUNT };
static const int keymap_palette_main[]={KEYMAP_BASIC,KEYMAP_DPAD,KEYMAP_LOOK,KT_SHOOT,KEYMAP_SKILL,KT_FPS,KT_WASD_TAP,KT_MORE};
static const int keymap_palette_rest[]={KT_BACK,KT_HOLD,KEYMAP_SWIPE,KEYMAP_REPEAT,KEYMAP_MACRO,KEYMAP_AIM,KEYMAP_MOUSE_TOUCH,KEYMAP_WALK,KEYMAP_ZOOM};
static int keymap_palette_count(const struct keymap_overlay *f) {
  return f->palette_more?(int)(sizeof(keymap_palette_rest)/sizeof(keymap_palette_rest[0])):
    (int)(sizeof(keymap_palette_main)/sizeof(keymap_palette_main[0]));
}
static int keymap_palette_tool(const struct keymap_overlay *f,int row) {
  if(row<0||row>=keymap_palette_count(f))return -1;
  return f->palette_more?keymap_palette_rest[row]:keymap_palette_main[row];
}
static const char *keymap_tool_label(int tool) {
  static const char *names[]={"Tap","Joystick (WASD)","Swipe","Repeat tap","Skill","Macro","Aim point","Mouse touch","Mouse camera","Right-click move","Zoom",
    "Starter: shooter","Shoot (left mouse)","Starter: WASD + tap","Hold","More controls...","< Back"};
  return tool>=0&&tool<KT_COUNT?names[tool]:"Unknown";
}
static const char *keymap_tool_description(int tool) {
  static const char *help[]={"A key taps one spot on the screen","W A S D move the on-screen stick","A key drags from start to end point","Taps again and again while held",
    "Hold the key, aim with the mouse, release","Repeats a tap pattern (advanced)","Older mouse aim with a fire point","Left click touches where it points",
    "Aim by moving the mouse (shooters)","Right mouse button steers a stick","Mouse wheel pinches with two fingers","Adds Mouse camera + Shoot in one click","Left click holds the fire button",
    "Adds a Joystick and one Tap in one click","Finger stays down while the key is held","Hold, Swipe, Repeat tap, Zoom, ...","Tap, Joystick, Mouse camera, ..."};
  return tool>=0&&tool<KT_COUNT?help[tool]:"";
}
static struct keymap_layout keymap_controls_layout(const struct keymap_overlay *f) {
  return keymap_layout(f->detached?f->panel.width:f->piece.width,
    f->detached?f->panel.height-keymap_panel_header(f):f->piece.height,0);
}
static struct keymap_rect keymap_type_rect(const struct keymap_overlay *f,int row) {
  struct keymap_layout l=keymap_controls_layout(f);
  int i=row-f->palette_scroll;
  return i>=0&&i<l.rows?l.properties[i]:(struct keymap_rect){0};
}
static int keymap_type_hit(const struct keymap_overlay *f,int x,int y) {
  struct keymap_layout l=keymap_controls_layout(f);
  if(keymap_contains(l.detach,x,y))return 17;
  if(keymap_contains(l.up,x,y))return 15;
  if(keymap_contains(l.down,x,y))return 16;
  for(int i=0;i<keymap_palette_count(f);++i)if(keymap_contains(keymap_type_rect(f,i),x,y))return 40+i;
  return -2;
}
static void keymap_status(struct keymap_overlay *f,int error,const char *text) {
  snprintf(f->status,sizeof(f->status),"%s",text);f->status_error=error;
}
/* Every press and key starts with a clean line; errors last until then. */
static void keymap_status_clear(struct keymap_overlay *f) {
  f->status[0]=0;f->status_error=0;f->problem=0;
}
static void keymap_status_taken(struct keymap_overlay *f,int source,int key,int skip) {
  char k[20],text[96];const char *name=keymap_binding_name(source,key,k,sizeof(k));
  int owner=keymap_key_owner(&f->model,source,key,skip);
  if(owner>=0){snprintf(text,sizeof(text),"%s is already used by %s (marked red)",name,keymap_control_name(&f->model.points[owner]));f->problem=owner+1;}
  else if(source==KEYMAP_SOURCE_KEY&&(key==1||(key>=60&&key<=62)))snprintf(text,sizeof(text),"%s is reserved by AnvilDroid; pick another key",key==1?"ESC":name);
  else snprintf(text,sizeof(text),"%s cannot be used for this control",name);
  keymap_status(f,1,text);
}
/* A second joystick gets the first direction set nothing else is using, so
 * the draft stays valid and each key can then be rebound on its own. */
static int keymap_editor_free_directions(struct keymap_model *m,int index) {
  static const int sets[][4]={{17,30,31,32},{103,105,108,106},{23,36,37,38},{20,33,34,35},{72,75,80,77}};
  struct keymap_point *q=&m->points[index];
  for(unsigned s=0;s<sizeof(sets)/sizeof(sets[0]);++s) {
    int taken=0;
    for(int d=0;d<4;++d)if(keymap_key_owner(m,KEYMAP_SOURCE_KEY,sets[s][d],index)>=0)taken=1;
    if(taken)continue;
    q->up_key=s?sets[s][0]:0;q->left_key=s?sets[s][1]:0;q->down_key=s?sets[s][2]:0;q->right_key=s?sets[s][3]:0;
    q->key=sets[s][0];return 1;
  }
  return 0;
}
static int keymap_kind_index(const struct keymap_model *m,int kind) {
  for(int i=0;i<m->count;++i)if(m->points[i].kind==kind)return i;
  return -1;
}
static void keymap_editor_set_end(struct keymap_point *q,int hold) {
  q->hold=hold;q->end_mode=hold?KEYMAP_END_HOLD:KEYMAP_END_RELEASE;
  if(!hold&&q->kind==KEYMAP_BASIC&&q->duration<50)q->duration=50;
}
static int keymap_same_controls(const struct keymap_model *a,const struct keymap_model *b) {
  return a->count==b->count&&!memcmp(a->points,b->points,(size_t)a->count*sizeof(a->points[0]));
}
static int keymap_editor_dirty(const struct keymap_overlay *f) {
  return f->baseline_valid?!keymap_same_controls(&f->baseline,&f->model):f->model.dirty;
}
/* Presets land where the docked panel does not cover them. */
static int keymap_editor_right_x(const struct keymap_overlay *f) {
  int w=f->piece.width,x=w*4/5;
  if(!f->detached&&!f->panel_hidden){int limit=keymap_layout(w,f->piece.height,0).panel.x-40;if(x>limit)x=limit;}
  return x<40?40:x;
}
static void keymap_editor_fps(struct keymap_overlay *f,int x,int y) {
  struct keymap_model *m=&f->model;
  int camera=keymap_kind_index(m,KEYMAP_LOOK);
  if(camera>=0){m->selected=camera;m->placing=0;keymap_status(f,1,"This game already has a Mouse camera");return;}
  if(m->count>KEYMAP_POINTS-2){keymap_status(f,1,"Limit of 64 controls reached");return;}
  struct keymap_model old=*m;
  if(!keymap_add(m,x,y,f->piece.width,f->piece.height))return;
  struct keymap_point *q=&m->points[m->selected];keymap_set_kind(q,KEYMAP_LOOK);
  q->key=63;q->source=KEYMAP_SOURCE_KEY;q->activation=KEYMAP_CAMERA_AUTO;
  q->suspend_key=56;
  keymap_add(m,keymap_editor_right_x(f),f->piece.height*3/4,f->piece.width,f->piece.height);
  q=&m->points[m->selected];keymap_set_kind(q,KEYMAP_BASIC);
  q->key=272;q->source=KEYMAP_SOURCE_MOUSE;keymap_editor_set_end(q,1);
  if(!keymap_valid(m,1)){
    *m=old;m->error=1;m->placing=0;
    if(keymap_key_owner(m,KEYMAP_SOURCE_MOUSE,272,-1)>=0)keymap_status_taken(f,KEYMAP_SOURCE_MOUSE,272,-1);
    else keymap_status(f,1,"F5 or Alt is already in use; starter not added");
    return;
  }
  m->selected=m->count-2;m->dirty=1;f->binding_capture=0;m->placing=0;
  keymap_status(f,0,"Added Mouse camera + Shoot. Drag them where the game needs them.");
}
static void keymap_editor_wasd_tap(struct keymap_overlay *f) {
  struct keymap_model *m=&f->model;int w=f->piece.width,h=f->piece.height;
  if(m->count>KEYMAP_POINTS-2){keymap_status(f,1,"Limit of 64 controls reached");return;}
  struct keymap_model old=*m;
  keymap_add(m,w/5,h*3/4,w,h);keymap_set_kind(&m->points[m->selected],KEYMAP_DPAD);
  if(!keymap_editor_free_directions(m,m->selected)){*m=old;m->error=1;keymap_status(f,1,"No free direction keys left for a Joystick");return;}
  keymap_add(m,keymap_editor_right_x(f),h*3/4,w,h);
  struct keymap_point *q=&m->points[m->selected];keymap_set_kind(q,KEYMAP_BASIC);
  int free_space=keymap_key_owner(m,KEYMAP_SOURCE_KEY,57,m->selected)<0;
  if(free_space)q->key=57;
  m->dirty=1;m->placing=0;m->error=0;
  f->binding_capture=!free_space;f->capture_field=KP_BIND;
  keymap_status(f,0,free_space?"Added Joystick + Tap (SPACE). Drag them onto the game's buttons.":"Added Joystick + Tap. Press a key for the Tap.");
}
/* Selecting a tool always starts a new placement, never silently converts the
 * currently selected control. Legacy imported types keep their semantics. */
static void keymap_editor_choose_kind(struct keymap_overlay *f,int tool) {
  struct keymap_model *m=&f->model;char text[96];
  if(tool==KT_MORE||tool==KT_BACK){f->palette_more=tool==KT_MORE;f->palette_scroll=0;return;}
  f->type_open=0;f->property_page=0;f->binding_capture=0;f->inspector_scroll=0;m->placing=0;m->error=0;
  if(tool==KT_FPS){keymap_editor_fps(f,f->piece.width/2,f->piece.height/2);return;}
  if(tool==KT_WASD_TAP){keymap_editor_wasd_tap(f);return;}
  int kind=tool==KT_SHOOT||tool==KT_HOLD?KEYMAP_BASIC:tool;
  /* The profile allows one of each of these; show it instead of adding a
   * second one that would make the whole draft unsaveable. */
  int existing=kind==KEYMAP_LOOK||kind==KEYMAP_MOUSE_TOUCH||kind==KEYMAP_WALK||kind==KEYMAP_ZOOM?keymap_kind_index(m,kind):-1;
  if(existing>=0){
    m->selected=existing;
    snprintf(text,sizeof(text),"Only one %s per game; the existing one is selected",keymap_control_name(&m->points[existing]));
    keymap_status(f,1,text);return;
  }
  int button=kind==KEYMAP_WALK?273:kind==KEYMAP_AIM?272:0;
  int owner=button?keymap_key_owner(m,KEYMAP_SOURCE_MOUSE,button,-1):-1;
  if(owner>=0){
    m->selected=owner;
    snprintf(text,sizeof(text),"%s needs the %s button, now used by %s",keymap_tool_label(tool),button==273?"right mouse":"left mouse",keymap_control_name(&m->points[owner]));
    keymap_status(f,1,text);return;
  }
  if(m->count>=KEYMAP_POINTS){keymap_status(f,1,"Limit of 64 controls reached");return;}
  f->placement_kind=tool;m->placing=1;m->selected=-1;
}
/* The click that ends a placement. Returns 1 when a control was added. */
static int keymap_editor_place(struct keymap_overlay *f,int x,int y) {
  struct keymap_model *m=&f->model,old=*m;int tool=f->placement_kind;
  int kind=tool==KT_SHOOT||tool==KT_HOLD?KEYMAP_BASIC:tool,was_valid=keymap_valid(m,0);
  if(kind<0||kind>KEYMAP_ZOOM||!keymap_add(m,x,y,f->piece.width,f->piece.height)){m->placing=0;return 0;}
  struct keymap_point *q=&m->points[m->selected];keymap_set_kind(q,kind);
  if(kind==KEYMAP_LOOK){
    q->key=63;q->source=KEYMAP_SOURCE_KEY;q->activation=KEYMAP_CAMERA_AUTO;
    q->suspend_key=56;
    if(!keymap_valid(m,0))q->suspend_key=0;
    keymap_status(f,0,"Mouse camera added. F5 locks or frees the mouse.");
  }
  if(kind==KEYMAP_DPAD){
    if(!keymap_editor_free_directions(m,m->selected)){*m=old;m->placing=0;m->error=1;keymap_status(f,1,"No free direction keys left for a Joystick");return 0;}
    keymap_status(f,0,q->up_key?"Joystick added with spare keys; change them in the panel.":"Joystick added on W A S D. Drag R to resize it.");
  }
  if(kind==KEYMAP_ZOOM)keymap_status(f,0,"Zoom added. Scroll the mouse wheel over the game to zoom.");
  if(tool==KT_HOLD||tool==KT_SHOOT||(f->placement_hold&&(kind==KEYMAP_BASIC||kind==KEYMAP_SWIPE)))keymap_editor_set_end(q,1);
  if(tool==KT_SHOOT){
    q->key=272;q->source=KEYMAP_SOURCE_MOUSE;
    if(keymap_valid(m,0))keymap_status(f,0,"Shoot added on the left mouse button.");
    else{q->key=0;q->source=KEYMAP_SOURCE_KEY;keymap_status(f,1,"Left mouse is taken; press another key for Shoot");}
  }
  if(was_valid&&!keymap_valid(m,0)){*m=old;m->placing=0;m->error=1;keymap_status(f,1,"That control conflicts with an existing one");return 0;}
  return 1;
}
static int keymap_radius_pixels(const struct keymap_point *q,int w,int h) {
  if(q->radius)return (int)((int64_t)q->radius*(w<h?w:h)/65535);
  int dx=q->ex-q->nx,dy=q->ey-q->ny;if(dx<0)dx=-dx;if(dy<0)dy=-dy;
  int radius=dx>dy?dx:dy;if(radius<1024)radius=1024;if(radius>16384)radius=16384;
  return (int)((int64_t)radius*(w-1)/65535);
}
/* 100 delete badge, 200 body, 300 end point, 400 size, 500 camera corner,
 * 600 key label, 700 skill cancel point; each plus the control index. */
static int keymap_point_hit(const struct keymap_model *m, int w, int h, int x,
                            int y) {
  for (int i = m->count - 1; i >= 0; --i) {
    const struct keymap_point *q=&m->points[i];
    int hx=-100,hy=-100,code=0;
    if(q->kind==KEYMAP_SWIPE||q->kind==KEYMAP_SKILL||q->kind==KEYMAP_AIM||q->kind==KEYMAP_MACRO){hx=(int)((int64_t)q->ex*(w-1)/65535);hy=(int)((int64_t)q->ey*(h-1)/65535);code=300;}
    if(q->kind==KEYMAP_DPAD){hx=(int)((int64_t)q->nx*(w-1)/65535)+keymap_radius_pixels(q,w,h);hy=(int)((int64_t)q->ny*(h-1)/65535);code=400;}
    if(q->kind==KEYMAP_LOOK){hx=(int)((int64_t)(q->nx+q->look_width)*(w-1)/65535);hy=(int)((int64_t)(q->ny+q->look_height)*(h-1)/65535);code=500;}
    if(code&&keymap_contains((struct keymap_rect){hx-12,hy-12,24,24},x,y))return code+i;
    if(q->kind==KEYMAP_SKILL&&q->cancel_key&&keymap_contains((struct keymap_rect){
       (int)((int64_t)q->cancel_x*(w-1)/65535)-12,(int)((int64_t)q->cancel_y*(h-1)/65535)-12,24,24},x,y))return 700+i;
    int cx = (int)(((int64_t)m->points[i].nx * (w - 1) + 32767) / 65535);
    int cy = (int)(((int64_t)m->points[i].ny * (h - 1) + 32767) / 65535);
    if (keymap_contains((struct keymap_rect){cx + 14, cy - 36, 24, 24}, x, y))
      return 100 + i;
    if(q->kind!=KEYMAP_DPAD&&q->kind!=KEYMAP_WALK&&q->source!=KEYMAP_SOURCE_POINTER&&
       keymap_contains((struct keymap_rect){cx-24,cy-11,48,22},x,y))return 600+i;
    int dx = x - cx, dy = y - cy;
    if (dx < -28 || dx > 28 || dy < -28 || dy > 28)
      continue;
    if (dx * dx + dy * dy <= 28 * 28)
      return 200 + i;
  }
  return 0;
}

/* Numeric rows decrement on the left and increment on the right. */
static int keymap_inspector_fields(const struct keymap_overlay *f,int *out) {
  const struct keymap_model *m=&f->model;
  if(m->selected<0||m->selected>=m->count)return 0;
  const struct keymap_point *q=&m->points[m->selected];int n=0;
  if(q->kind!=KEYMAP_DPAD&&q->kind!=KEYMAP_WALK&&q->source!=KEYMAP_SOURCE_POINTER&&q->kind!=KEYMAP_WALK)out[n++]=KP_BIND;
  if(q->kind==KEYMAP_BASIC||q->kind==KEYMAP_SWIPE)out[n++]=KP_END;
  if((q->kind==KEYMAP_BASIC&&!keymap_effective_hold(q))||q->kind==KEYMAP_SWIPE||q->kind==KEYMAP_REPEAT||q->kind==KEYMAP_MACRO)out[n++]=KP_DURATION;
  if(q->kind==KEYMAP_MACRO)out[n++]=KP_REPEATS;
  if(q->kind==KEYMAP_DPAD||q->kind==KEYMAP_WALK)out[n++]=KP_RADIUS;
  if(q->kind==KEYMAP_DPAD)out[n++]=KP_RAMP;
  if(q->kind==KEYMAP_DPAD){out[n++]=KP_DIRECTIONS;out[n++]=KP_UP;out[n++]=KP_LEFT;out[n++]=KP_DOWN;out[n++]=KP_RIGHT;out[n++]=KP_WALK_KEY;if(q->walk_key)out[n++]=KP_WALK_RADIUS;}
  if(q->kind==KEYMAP_LOOK){out[n++]=KP_CAPTURE;if(q->activation)out[n++]=KP_SUSPEND;out[n++]=KP_WIDTH;out[n++]=KP_HEIGHT;out[n++]=KP_SENSX;out[n++]=KP_SENSY;out[n++]=KP_INVERT;}
  if(q->kind==KEYMAP_BASIC&&q->source==KEYMAP_SOURCE_MOUSE&&keymap_effective_hold(q))out[n++]=KP_DRAG;
  if(q->kind==KEYMAP_SKILL){out[n++]=KP_SKILL_MODE;out[n++]=KP_SKILL_RADIUS;out[n++]=KP_CANCEL_KEY;if(q->cancel_key){out[n++]=KP_CANCEL_X;out[n++]=KP_CANCEL_Y;}}
  if(q->kind==KEYMAP_ZOOM){out[n++]=KP_ZOOM_TRIGGER;out[n++]=KP_ZOOM_CENTRE;out[n++]=KP_SENSX;}
  return n;
}
static const char *keymap_field_name(const struct keymap_point *q,int field) {
  switch(field) {
    case KP_BIND:return q->kind==KEYMAP_LOOK&&q->activation==KEYMAP_CAMERA_AUTO?"Lock/unlock key":"Key";
    case KP_DURATION:return "Duration";case KP_REPEATS:return "Repeat count";
    case KP_RADIUS:return "Stick size";case KP_RAMP:return "Smooth start";
    case KP_UP:return "Up key";case KP_LEFT:return "Left key";case KP_DOWN:return "Down key";case KP_RIGHT:return "Right key";
    case KP_WALK_KEY:return "Slow-walk key";case KP_WALK_RADIUS:return "Slow-walk reach";
    case KP_SUSPEND:return "Show cursor key";
    case KP_WIDTH:return "Camera area width";case KP_HEIGHT:return "Camera area height";
    case KP_SENSX:return q->kind==KEYMAP_ZOOM?"Zoom speed":"Speed left/right";case KP_SENSY:return "Speed up/down";
    case KP_SKILL_RADIUS:return "Aim range";case KP_CANCEL_KEY:return "Cancel key";
    case KP_CANCEL_X:return "Cancel point X";case KP_CANCEL_Y:return "Cancel point Y";
  }
  return "Value";
}
/* The number a numeric row shows, in the unit the user types. */
static int keymap_field_value(const struct keymap_point *q,int field) {
  switch(field) {
    case KP_DURATION:return q->duration;case KP_REPEATS:return q->repeats;
    case KP_RADIUS:case KP_SKILL_RADIUS:return q->radius*100/65535;
    case KP_RAMP:return q->ramp_ms;case KP_WALK_RADIUS:return q->walk_radius?q->walk_radius:40;
    case KP_WIDTH:return q->look_width*200/65535;case KP_HEIGHT:return q->look_height*200/65535;
    case KP_SENSX:return q->sensitivity_x;case KP_SENSY:return q->sensitivity_y;
    case KP_CANCEL_X:return q->cancel_x*100/65535;case KP_CANCEL_Y:return q->cancel_y*100/65535;
  }
  return 0;
}
static const char *keymap_property_label(const struct keymap_overlay *f,int i,char *b,int n) {
  int fields[32],count=keymap_inspector_fields(f,fields),row=i+f->inspector_scroll;
  if(row>=count||row<0)return "";
  const struct keymap_point *q=&f->model.points[f->model.selected];char k[20];
  int field=fields[row];const char *name=keymap_field_name(q,field);
  if(f->binding_capture&&field==f->capture_field){
    snprintf(b,n,"%s: press a key%s...",name,field==KP_BIND?" or mouse button":"");return b;
  }
  if(f->numeric_capture&&field==f->numeric_field){snprintf(b,n,"%s: %d_  [Enter]",name,f->numeric_value);return b;}
  const char *unit=field==KP_DURATION||field==KP_RAMP?" ms":field==KP_REPEATS?"":"%";
  switch(field) {
    case KP_BIND:
      if(!q->key)snprintf(b,n,"%s: not set  [click to set]",name);
      else snprintf(b,n,"%s: %s  [change]",name,keymap_binding_name(q->source,q->key,k,sizeof(k)));
      break;
    case KP_END:return keymap_effective_hold(q)?"Type: Hold (stays down)":"Type: Tap (quick touch)";
    /* F8/F9 still step these two rows; name the shortcut where it applies. */
    case KP_DURATION:snprintf(b,n,"- %s: %d ms +%s",name,q->duration,q->kind==KEYMAP_BASIC?"":"  [F8]");break;
    case KP_REPEATS:snprintf(b,n,"- %s: %d +  [F9]",name,q->repeats);break;
    case KP_DIRECTIONS:return !q->up_key||q->up_key==17?"Keys: W A S D  [use arrows]":q->up_key==103?"Keys: arrows  [use W A S D]":"Keys: custom  [use arrows]";
    case KP_UP:case KP_LEFT:case KP_DOWN:case KP_RIGHT:snprintf(b,n,"%s: %s  [change]",name,keymap_label(keymap_dpad_key(q,field-KP_UP),k,sizeof(k)));break;
    case KP_WALK_KEY:snprintf(b,n,"%s: %s",name,q->walk_key?keymap_label(q->walk_key,k,sizeof(k)):"none  [set]");break;
    case KP_CAPTURE:{const char *modes[]={"while key is held","key switches on/off","always on"};
      const char *status[]={" (unavailable)",""," (starting)"," (active)"};
      int state=f->capture_status>=0&&f->capture_status<=3?f->capture_status:0;
      snprintf(b,n,"Camera: %s%s",modes[q->activation],status[state]);break;}
    case KP_SUSPEND:snprintf(b,n,"%s: %s",name,q->suspend_key?keymap_label(q->suspend_key,k,sizeof(k)):"none  [set]");break;
    case KP_INVERT:return q->invert_y?"Invert up/down: on":"Invert up/down: off";
    case KP_DRAG:return q->drag_shot?"Aim by dragging: on":"Aim by dragging: off";
    case KP_ZOOM_TRIGGER:return q->activation==KEYMAP_ZOOM_CTRL?"Zoom with: Ctrl + scroll":"Zoom with: Scroll";
    case KP_ZOOM_CENTRE:return q->invert_y==KEYMAP_ZOOM_AT_SPOT?"Centre: this spot":"Centre: mouse pointer";
    case KP_SKILL_MODE:{const char *modes[]={"release key to cast","cast at once","press again to cast"};snprintf(b,n,"Skill: %s",modes[q->skill_mode%3]);break;}
    case KP_CANCEL_KEY:snprintf(b,n,"%s: %s",name,q->cancel_key?keymap_label(q->cancel_key,k,sizeof(k)):"none  [set]");break;
    default:snprintf(b,n,"- %s: %d%s +",name,keymap_field_value(q,field),unit);
  }
  return b;
}
static int keymap_property_enabled(const struct keymap_overlay *f,int row) {
  int fields[32],count=keymap_inspector_fields(f,fields);row+=f->inspector_scroll;
  if(row<0||row>=count)return 0;
  if(fields[row]==KP_CAPTURE)return f->model.points[f->model.selected].activation||f->capture_status>0;
  return 1;
}
static int keymap_editor_can_clone(const struct keymap_overlay *f) {
  const struct keymap_model *m=&f->model;
  if(m->selected<0||m->selected>=m->count||m->count>=KEYMAP_POINTS)return 0;
  int kind=m->points[m->selected].kind;
  return kind!=KEYMAP_LOOK&&kind!=KEYMAP_MOUSE_TOUCH&&kind!=KEYMAP_WALK&&kind!=KEYMAP_ZOOM;
}
static void keymap_history_init(struct keymap_overlay *f) {
  if(f->history)return;
  f->history=calloc(32,sizeof(*f->history));
  if(f->history){f->history[0]=f->model;f->history_count=1;f->history_index=0;}
}
static void keymap_history_commit(struct keymap_overlay *f) {
  if(!f->history)return;
  if(keymap_same_controls(&f->history[f->history_index],&f->model))return;
  if(f->history_index==31){for(int j=0;j<31;++j)f->history[j]=f->history[j+1];f->history_index=30;}
  f->history[++f->history_index]=f->model;f->history_count=f->history_index+1;
  if(f->baseline_valid)f->model.dirty=!keymap_same_controls(&f->baseline,&f->model);
}
static void keymap_history_step(struct keymap_overlay *f,int delta) {
  int i=f->history_index+delta;if(!f->history||i<0||i>=f->history_count)return;
  f->history_index=i;f->model=f->history[i];f->model.placing=0;
  f->model.error=0;f->binding_capture=0;f->dragging=0;f->inspector_scroll=0;
  if(f->baseline_valid)f->model.dirty=!keymap_same_controls(&f->baseline,&f->model);
}
/* Says which control keeps the draft from being saved and selects it. */
static void keymap_editor_explain(struct keymap_overlay *f) {
  struct keymap_model *m=&f->model;char text[96],k[20];
  for(int i=0;i<m->count;++i) {
    const struct keymap_point *q=&m->points[i];
    if(!q->key&&q->source!=KEYMAP_SOURCE_POINTER) {
      m->selected=i;f->inspector_scroll=0;f->binding_capture=1;f->capture_field=KP_BIND;
      snprintf(text,sizeof(text),"%s has no key yet. Press a key for it now.",keymap_control_name(q));
      keymap_status(f,1,text);return;
    }
  }
  for(int i=0;i<m->count;++i) {
    const struct keymap_point *q=&m->points[i];
    int keys[8],n=keymap_key_reservations(q,keys),owner=-1,key=0,source=KEYMAP_SOURCE_KEY;
    for(int a=0;a<n&&owner<0;++a){owner=keymap_key_owner(m,KEYMAP_SOURCE_KEY,keys[a],i);key=keys[a];}
    if(owner<0&&q->source==KEYMAP_SOURCE_MOUSE){owner=keymap_key_owner(m,KEYMAP_SOURCE_MOUSE,q->key,i);key=q->key;source=KEYMAP_SOURCE_MOUSE;}
    if(owner>=0) {
      m->selected=i;f->inspector_scroll=0;f->problem=owner+1;
      snprintf(text,sizeof(text),"%s and %s both use %s. Change one of them.",keymap_control_name(q),
               keymap_control_name(&m->points[owner]),keymap_binding_name(source,key,k,sizeof(k)));
      keymap_status(f,1,text);return;
    }
  }
  for(int i=0;i<m->count;++i) {
    /* Whatever is left is a value of this one control. */
    static struct keymap_model one;one.count=1;one.points[0]=m->points[i];
    if(keymap_valid(&one,1))continue;
    m->selected=i;f->inspector_scroll=0;
    snprintf(text,sizeof(text),"%s has a value out of range. Check its settings.",keymap_control_name(&m->points[i]));
    keymap_status(f,1,text);return;
  }
  keymap_status(f,1,"Two controls cannot be used together. Delete one of them.");
}
static void keymap_property_action(struct keymap_overlay *f,int i,int delta) {
  int fields[32],n=keymap_inspector_fields(f,fields),row=i+f->inspector_scroll;
  if(row<0||row>=n)return;
  struct keymap_point *q=&f->model.points[f->model.selected],old=*q;int field=fields[row];
  int was_valid=keymap_valid(&f->model,0);
  keymap_history_init(f);f->numeric_capture=0;
  if(field==KP_BIND||field==KP_UP||field==KP_LEFT||field==KP_DOWN||field==KP_RIGHT||field==KP_WALK_KEY||field==KP_SUSPEND||field==KP_CANCEL_KEY){f->binding_capture=1;f->capture_field=field;return;}
  int *v=0,step=1,min=0,max=65535;
  switch(field) {
    case KP_END:keymap_editor_set_end(q,!keymap_effective_hold(q));if(!keymap_effective_hold(q))q->drag_shot=0;break;
    case KP_DURATION:v=&q->duration;step=50;min=50;max=5000;break;
    case KP_REPEATS:v=&q->repeats;min=1;max=20;break;
    case KP_RADIUS:case KP_SKILL_RADIUS:v=&q->radius;step=1024;min=256;max=32767;break;
    case KP_RAMP:v=&q->ramp_ms;step=20;max=1000;break;
    case KP_DIRECTIONS:if(q->up_key==103){q->up_key=17;q->left_key=30;q->down_key=31;q->right_key=32;}else{q->up_key=103;q->left_key=105;q->down_key=108;q->right_key=106;}q->key=q->up_key;break;
    case KP_WALK_RADIUS:v=&q->walk_radius;step=10;min=10;max=100;if(!*v)*v=40;break;
    case KP_CAPTURE:if(q->activation||f->capture_status){
      q->activation=(q->activation+1)%3;
      if(!q->activation)q->suspend_key=0;
      if(q->activation!=KEYMAP_CAMERA_AUTO&&!q->key){f->binding_capture=1;f->capture_field=KP_BIND;}
    }break;
    case KP_WIDTH:case KP_HEIGHT:{int c=field==KP_WIDTH?q->nx:q->ny;v=field==KP_WIDTH?&q->look_width:&q->look_height;min=256;max=c<32768?c:65535-c;step=1024;break;}
    case KP_SENSX:case KP_SENSY:v=field==KP_SENSX?&q->sensitivity_x:&q->sensitivity_y;min=10;max=1000;step=10;break;
    case KP_INVERT:q->invert_y=!q->invert_y;break;
    case KP_DRAG:q->drag_shot=!q->drag_shot;break;
    case KP_ZOOM_TRIGGER:q->activation=q->activation==KEYMAP_ZOOM_CTRL?KEYMAP_ZOOM_SCROLL:KEYMAP_ZOOM_CTRL;break;
    case KP_ZOOM_CENTRE:q->invert_y=q->invert_y==KEYMAP_ZOOM_AT_SPOT?KEYMAP_ZOOM_AT_POINTER:KEYMAP_ZOOM_AT_SPOT;break;
    case KP_SKILL_MODE:q->skill_mode=(q->skill_mode+1)%3;break;
    case KP_CANCEL_X:case KP_CANCEL_Y:v=field==KP_CANCEL_X?&q->cancel_x:&q->cancel_y;step=1024;break;
  }
  /* Typing starts from the shown value; the first digit replaces it. */
  if(v&&!delta){f->numeric_capture=1;f->numeric_field=field;f->numeric_value=f->numeric_initial=keymap_field_value(q,field);f->numeric_digits=0;return;}
  if(v){*v+=step*delta;if(*v<min)*v=min;if(*v>max)*v=max;}
  while(q->kind==KEYMAP_MACRO&&q->duration*q->repeats*2>10000&&q->duration>50)q->duration-=50;
  if(was_valid&&!keymap_valid(&f->model,0)) {
    /* A switch that collides with another control is refused, with a name. */
    int keys[8],count=keymap_key_reservations(q,keys),key=0;
    for(int a=0;a<count&&!key;++a)if(keymap_key_owner(&f->model,KEYMAP_SOURCE_KEY,keys[a],f->model.selected)>=0)key=keys[a];
    if(key)keymap_status_taken(f,KEYMAP_SOURCE_KEY,key,f->model.selected);else keymap_status(f,1,"That setting conflicts with another control");
    *q=old;f->model.error=1;return;
  }
  f->model.dirty=1;f->model.error=keymap_valid(&f->model,0)?0:1;keymap_history_commit(f);
}
static void keymap_numeric_apply(struct keymap_overlay *f) {
  if(f->model.selected<0||f->model.selected>=f->model.count){f->numeric_capture=0;return;}
  struct keymap_point *q=&f->model.points[f->model.selected],old=*q;
  int v=f->numeric_value,field=f->numeric_field;
  /* Enter on an untouched value must not round a percentage. */
  if(!f->numeric_digits&&v==f->numeric_initial&&v==keymap_field_value(q,field)){f->numeric_capture=0;return;}
  if(field==KP_DURATION)q->duration=v;
  if(field==KP_REPEATS)q->repeats=v;
  if(field==KP_RADIUS||field==KP_SKILL_RADIUS)q->radius=(int)((int64_t)v*65535/100);
  if(field==KP_RAMP)q->ramp_ms=v;
  if(field==KP_WALK_RADIUS)q->walk_radius=v;
  if(field==KP_WIDTH)q->look_width=(int)((int64_t)v*65535/200);
  if(field==KP_HEIGHT)q->look_height=(int)((int64_t)v*65535/200);
  if(field==KP_SENSX)q->sensitivity_x=v;
  if(field==KP_SENSY)q->sensitivity_y=v;
  if(field==KP_CANCEL_X)q->cancel_x=(int)((int64_t)v*65535/100);
  if(field==KP_CANCEL_Y)q->cancel_y=(int)((int64_t)v*65535/100);
  if(!keymap_valid(&f->model,0)){
    char text[96];snprintf(text,sizeof(text),"%d is out of range for %s",v,keymap_field_name(&old,field));
    *q=old;f->model.error=2;keymap_status(f,1,text);return;
  }
  f->numeric_capture=0;f->model.error=0;f->model.dirty=1;keymap_history_commit(f);
}
static void keymap_editor_clear_optional(struct keymap_overlay *f) {
  if(f->model.selected<0||f->model.selected>=f->model.count)return;
  struct keymap_point *q=&f->model.points[f->model.selected];int field=f->capture_field;
  if(field==KP_WALK_KEY){q->walk_key=0;q->walk_radius=0;}
  else if(field==KP_SUSPEND)q->suspend_key=0;
  else if(field==KP_CANCEL_KEY){q->cancel_key=0;q->cancel_x=0;q->cancel_y=0;}
  else return;
  f->binding_capture=0;f->model.dirty=1;keymap_history_commit(f);
}
static int keymap_editor_assign(struct keymap_overlay *f,int source,int key) {
  if(f->model.selected<0||f->model.selected>=f->model.count)return 0;
  keymap_history_init(f);
  if(f->capture_field==KP_BIND||!f->capture_field){
    struct keymap_point *q=&f->model.points[f->model.selected];int drag=q->drag_shot;
    if(source!=KEYMAP_SOURCE_MOUSE)q->drag_shot=0;
    int ok=keymap_assign_source(&f->model,source,key);
    if(ok)keymap_history_commit(f);else{q->drag_shot=drag;keymap_status_taken(f,source,key,f->model.selected);}
    return ok;
  }
  if(source!=KEYMAP_SOURCE_KEY){keymap_status(f,1,"This setting needs a keyboard key");return 0;}
  if(key<2||key>767||(key>=60&&key<=62)){f->model.error=2;keymap_status_taken(f,source,key,f->model.selected);return 0;}
  struct keymap_point *q=&f->model.points[f->model.selected],old=*q;int field=f->capture_field;
  int was_valid=keymap_valid(&f->model,0),keys[8],count=keymap_key_reservations(q,keys);
  int *slot=field==KP_WALK_KEY?&q->walk_key:field==KP_SUSPEND?&q->suspend_key:field==KP_CANCEL_KEY?&q->cancel_key:0;
  if(field>=KP_UP&&field<=KP_RIGHT){
    if(!q->up_key){q->up_key=17;q->left_key=30;q->down_key=31;q->right_key=32;}
    int *directions[]={&q->up_key,&q->left_key,&q->down_key,&q->right_key};slot=directions[field-KP_UP];
  }
  if(!slot)return 0;
  /* Judge this one key on its own. Revalidating the whole draft would also
   * reject it for a conflict some other key of the control still has. */
  int taken=keymap_key_owner(&f->model,KEYMAP_SOURCE_KEY,key,f->model.selected)>=0;
  for(int a=0;a<count;++a)if(keys[a]==key&&*slot!=key)taken=1;
  if(taken){
    *q=old;f->model.error=1;
    if(keymap_key_owner(&f->model,KEYMAP_SOURCE_KEY,key,f->model.selected)>=0)keymap_status_taken(f,source,key,f->model.selected);
    else{char k[20],text[96];snprintf(text,sizeof(text),"%s is already used by this %s",keymap_label(key,k,sizeof(k)),keymap_control_name(q));keymap_status(f,1,text);}
    return 0;
  }
  *slot=key;
  if(q->kind==KEYMAP_DPAD)q->key=q->up_key;
  if(field==KP_CANCEL_KEY&&!q->cancel_x&&!q->cancel_y){
    /* Start the cancel point next to the skill, not in the screen corner. */
    q->cancel_x=q->nx>52000?q->nx-12000:q->nx+12000;q->cancel_y=q->ny>14000?q->ny-12000:q->ny+12000;
  }
  if(was_valid&&!keymap_valid(&f->model,0)){*q=old;f->model.error=1;keymap_status(f,1,"That key cannot be used for this setting");return 0;}
  f->model.dirty=1;f->model.error=keymap_valid(&f->model,0)?0:1;keymap_history_commit(f);return 1;
}
static void keymap_editor_scroll(struct keymap_overlay *f,int delta) {
  struct keymap_layout l=keymap_controls_layout(f);
  int fields[32],count=f->type_open?keymap_palette_count(f):keymap_inspector_fields(f,fields);
  int *offset=f->type_open?&f->palette_scroll:&f->inspector_scroll;
  int limit=count-l.rows;if(limit<0)limit=0;*offset+=delta;if(*offset<0)*offset=0;if(*offset>limit)*offset=limit;
}

static int keymap_control_problem(const struct keymap_model *m,int index) {
  const struct keymap_point *q=&m->points[index];
  if(!q->key&&q->source!=KEYMAP_SOURCE_POINTER)return 1;
  int keys[8],n=keymap_key_reservations(q,keys);
  for(int i=0;i<m->count;++i)if(i!=index){
    const struct keymap_point *p=&m->points[i];
    if(q->key&&q->key==p->key&&q->source==p->source)return 1;
    int other[8],count=keymap_key_reservations(p,other);
    for(int a=0;a<n;++a)for(int b=0;b<count;++b)if(keys[a]==other[b])return 1;
  }
  return 0;
}
static int keymap_capture_row(const struct keymap_overlay *f,int row) {
  int fields[32],n=keymap_inspector_fields(f,fields);row+=f->inspector_scroll;
  return f->binding_capture&&row>=0&&row<n&&fields[row]==f->capture_field;
}
/* While a marker is being dragged the docked panel steps aside, so a control
 * can be dropped on the game buttons the panel normally covers. */
static int keymap_panel_lifted(const struct keymap_overlay *f) {
  return f->dragging&&f->drag_moved&&!f->detached&&!f->panel_hidden;
}
/* One line that always says what the next click or key will do. */
static const char *keymap_editor_hint(const struct keymap_overlay *f,char *b,int n) {
  const struct keymap_model *m=&f->model;
  const struct keymap_point *q=m->selected>=0&&m->selected<m->count?&m->points[m->selected]:0;
  if(f->save_pending)return "Saving...";
  if(f->confirm_discard)return "Unsaved changes: choose Discard or Keep editing";
  if(f->status[0]&&f->status_error)return f->status;
  if(m->error==1)return "That key is already used by another control";
  if(m->error==2)return "A control has no key or a value out of range";
  if(m->error==3)return "Could not save the controls. Try Save again.";
  if(f->numeric_capture)return "Type a number. Enter applies, Esc cancels.";
  if(f->binding_capture&&q){
    if(f->capture_field==KP_BIND||!f->capture_field)snprintf(b,n,"Press a key or mouse button for this %s. Esc cancels.",keymap_control_name(q));
    else snprintf(b,n,"Press a key for %s. %sEsc cancels.",keymap_field_name(q,f->capture_field),
      f->capture_field==KP_WALK_KEY||f->capture_field==KP_SUSPEND||f->capture_field==KP_CANCEL_KEY?"Del clears it. ":"");
    return b;
  }
  if(m->placing){snprintf(b,n,"%s: click the game where the button is. Esc cancels.",keymap_tool_label(f->placement_kind));return b;}
  if(f->type_open)return "Pick a control, then click the game where its button is";
  if(f->status[0])return f->status;
  if(f->disabled)return "Controls are off while you play. F3 turns them back on.";
  if(q&&(q->kind==KEYMAP_SWIPE||q->kind==KEYMAP_SKILL||q->kind==KEYMAP_AIM||q->kind==KEYMAP_MACRO))
    return "Drag to move; drag E to set the end point (F7: at the pointer). Del deletes.";
  if(q&&q->kind==KEYMAP_ZOOM)return q->invert_y==KEYMAP_ZOOM_AT_SPOT?"Drag it to the spot the zoom should centre on. Del deletes.":
    "The wheel zooms where the mouse points. Del deletes, Backspace undoes.";
  if(q)return "Drag to move. Click its key to change it. Del deletes, Backspace undoes.";
  if(!m->count)return "Click Add and pick a control, or double-click the game to add a Tap";
  return "Click a control to edit it. Double-click the game to add a Tap.";
}
static void keymap_editor_paint(uint32_t *p,int w,int h,const struct keymap_overlay *f) {
  (void)keymap_text;
  const struct keymap_model *m=&f->model;
  struct keymap_layout l=keymap_layout(w,h,f->panel_hidden);
  if(f->testing){
    if(!f->panel_paint)keymap_hints_paint(p,w,h,f);
    keymap_ui_button(p,w,h,(struct keymap_rect){12,12,184,30},"Back to editing (Esc)",1,1);
    if(f->panel_paint)keymap_text_scaled(p,w,h,12,62,"Click the game window to try your controls",0xffa8bed4,1);
    return;
  }
  for (int i = 0; !f->panel_paint&&i < m->count; ++i) {
    const struct keymap_point *q = &m->points[i];
    int cx = (int)(((int64_t)q->nx * (w - 1) + 32767) / 65535);
    int cy = (int)(((int64_t)q->ny * (h - 1) + 32767) / 65535);
    int chosen = i == m->selected;
    int problem=keymap_control_problem(m,i)||(chosen&&m->error==1)||f->problem==i+1;
    int hx=-100,hy=-100;
    if(q->kind==KEYMAP_SWIPE||q->kind==KEYMAP_SKILL||q->kind==KEYMAP_AIM||q->kind==KEYMAP_MACRO){hx=(int)((int64_t)q->ex*(w-1)/65535);hy=(int)((int64_t)q->ey*(h-1)/65535);}
    if(q->kind==KEYMAP_DPAD){hx=cx+keymap_radius_pixels(q,w,h);hy=cy;}
    if(q->kind==KEYMAP_LOOK){hx=(int)((int64_t)(q->nx+q->look_width)*(w-1)/65535);hy=(int)((int64_t)(q->ny+q->look_height)*(h-1)/65535);
      int left=(int)((int64_t)(q->nx-q->look_width)*(w-1)/65535),top=(int)((int64_t)(q->ny-q->look_height)*(h-1)/65535);
      keymap_box(p,w,h,(struct keymap_rect){left,top,hx-left,2},0,0xff32b8f5);keymap_box(p,w,h,(struct keymap_rect){left,hy,hx-left,2},0,0xff32b8f5);
      keymap_box(p,w,h,(struct keymap_rect){left,top,2,hy-top},0,0xff32b8f5);keymap_box(p,w,h,(struct keymap_rect){hx,top,2,hy-top},0,0xff32b8f5);}
    if(q->kind==KEYMAP_SKILL&&q->radius)keymap_control_ring(p,w,h,cx,cy,keymap_radius_pixels(q,w,h),0xff7ad2c6);
    if(q->kind==KEYMAP_WALK)keymap_control_ring(p,w,h,cx,cy,keymap_radius_pixels(q,w,h),0xff32b8f5);
    if(q->kind==KEYMAP_SKILL&&q->cancel_key){
      int xx=(int)((int64_t)q->cancel_x*(w-1)/65535),yy=(int)((int64_t)q->cancel_y*(h-1)/65535);
      keymap_box(p,w,h,(struct keymap_rect){xx-11,yy-11,22,22},5,0xff8d3349);
      keymap_text_scaled(p,w,h,xx-keymap_text_width("C",1)/2,yy-4,"C",0xfff6dce2,1);
      keymap_text_scaled(p,w,h,xx-keymap_text_width("Cancel",1)/2,yy+13,"Cancel",0xfff0a8b6,1);
    }
    if(q->kind==KEYMAP_DPAD){
      int r=keymap_radius_pixels(q,w,h),dx[]={0,-r,0,r},dy[]={-r,0,r,0};
      for(int d=0;d<4;++d){char b[20];const char *text=keymap_label(keymap_dpad_key(q,d),b,sizeof(b));keymap_text_scaled(p,w,h,cx+dx[d]-keymap_text_width(text,1)/2,cy+dy[d]-4,text,0xffc4e9ff,1);}
    }
    if(hx>=0){
      if(q->kind==KEYMAP_DPAD){int r=hx-cx;
        for(int yy=-r;yy<=r;++yy)for(int xx=-r;xx<=r;++xx){int d=xx*xx+yy*yy;
          if(d<r*r&&(r<2||d>(r-2)*(r-2))&&cx+xx>=0&&cx+xx<w&&cy+yy>=0&&cy+yy<h)p[(size_t)(cy+yy)*w+cx+xx]=0xff32b8f5;}}
      else if(q->kind!=KEYMAP_LOOK){int dx=hx-cx,dy=hy-cy,steps=(dx<0?-dx:dx)+(dy<0?-dy:dy);
        for(int k=0;k<=steps&&steps;++k){int xx=cx+dx*k/steps,yy=cy+dy*k/steps;if(xx>=0&&xx<w&&yy>=0&&yy<h)p[(size_t)yy*w+xx]=0xff32b8f5;}}
      keymap_box(p,w,h,(struct keymap_rect){hx-10,hy-10,20,20},4,0xffa8edff);
      const char *mark=q->kind==KEYMAP_DPAD?"R":q->kind==KEYMAP_LOOK?"+":q->kind==KEYMAP_SWIPE?">":"E";
      keymap_text_scaled(p,w,h,hx-keymap_text_width(mark,1)/2,hy-4,mark,0xff172331,1);}
    for (int y = -31; y <= 31; ++y)
      for (int x = -31; x <= 31; ++x) {
        int d = x * x + y * y, px = cx + x, py = cy + y;
        if (d > 31 * 31 || px < 0 || px >= w || py < 0 || py >= h)
          continue;
        uint32_t color = 0;
        if (d <= 25 * 25)
          color = chosen ? 0xdd163751 : 0xc0142233;
        else if (d <= 28 * 28)
          color = problem?0xffffad99:chosen?0xffa8edff:0xff32b8f5;
        else if (chosen)
          color = 0x60305a60;
        if (color)
          p[(size_t)py * w + px] = color;
      }
    char key[20];
    int waiting=f->binding_capture&&chosen;
    const char *label = !q->key&&q->source==KEYMAP_SOURCE_KEY?"No key":keymap_point_label(q, key, sizeof(key));
    int scale = keymap_text_width(label,2)>44?1:2;
    if(!waiting)keymap_text_scaled(p, w, h, cx-keymap_text_width(label,scale)/2, cy - 7,
                       label, 0xfff3faff, scale);
    const char *caption=keymap_control_name(q);
    keymap_text_scaled(p,w,h,cx-keymap_text_width(caption,1)/2,cy+12,caption,0xff8cdbff,1);
    keymap_box(p, w, h, (struct keymap_rect){cx + 14, cy - 36, 24, 24}, 6,
               0xff5a2a3a);
    keymap_text_scaled(p, w, h, cx+26-keymap_text_width("X",1)/2, cy-28, "X", 0xffffd9e0, 1);
    if(waiting){
      /* The prompt sits on the control that is waiting, not only in a corner. */
      char prompt[48];
      if(f->capture_field==KP_BIND||!f->capture_field)snprintf(prompt,sizeof(prompt),"Press a key");
      else snprintf(prompt,sizeof(prompt),"Press %s",keymap_field_name(q,f->capture_field));
      int pw=keymap_text_width(prompt,1)+16;
      struct keymap_rect r={cx-pw/2,cy-11,pw,22};
      if(r.x<2)r.x=2;
      if(r.x+pw>w-2)r.x=w-2-pw;
      keymap_box(p,w,h,r,6,0xff167cbb);
      keymap_text_scaled(p,w,h,r.x+8,r.y+7,prompt,0xffffffff,1);
    }
  }
  /* Ghost of the control about to be placed, under the pointer. */
  if(!f->panel_paint&&m->placing&&f->pointer_valid&&(f->detached||!keymap_ui_hit(l,f->pointer_x,f->pointer_y))) {
    int cx=f->pointer_x,cy=f->pointer_y;
    for(int y=-28;y<=28;++y)for(int x=-28;x<=28;++x) {
      int d=x*x+y*y,px=cx+x,py=cy+y;
      if(d>28*28||px<0||px>=w||py<0||py>=h)continue;
      if(d>=25*25){if(((x<0?-x:x)+(y<0?-y:y))/6%2)p[(size_t)py*w+px]=0xffa8edff;}
      else if(!x||!y)p[(size_t)py*w+px]=0xffa8edff;
      else p[(size_t)py*w+px]=0x70142233;
    }
    const char *name=keymap_tool_label(f->placement_kind);
    keymap_text_scaled(p,w,h,cx-keymap_text_width(name,1)/2,cy+32,name,0xffeaf6ff,1);
  }

  char hint_text[128];const char *hint=keymap_editor_hint(f,hint_text,sizeof(hint_text));
  int alert=m->error||(f->status[0]&&f->status_error),prompt=f->binding_capture||f->numeric_capture||m->placing;
  uint32_t bar=alert?0xff603443:prompt?0xff174f78:0xee172331,ink=alert?0xffffad99:prompt?0xfff3faff:0xff89d5ff;
  struct keymap_rect wide={8,h-34,w-16,26};
  if(f->detached&&!f->panel_paint){
    keymap_ui_button(p,w,h,(struct keymap_rect){12,12,60,26},"Dock",0,1);
    if(prompt||alert||f->status[0]){keymap_box(p,w,h,wide,5,bar);keymap_text_scaled_clipped(p,w,h,w-16,16,h-26,hint,ink,1);}
  } else if(keymap_panel_lifted(f)) {
    keymap_box(p,w,h,wide,5,0xff174f78);
    keymap_text_scaled_clipped(p,w,h,w-16,16,h-26,"Drop the control where the game's button is",0xfff3faff,1);
    return;
  } else {
    if(!f->panel_hidden){
      keymap_box(p,w,h,l.panel,8,0xfa19232f);
      keymap_ui_button(p,w,h,l.add,"Add",f->type_open||m->placing,1);
      keymap_ui_button(p,w,h,l.undo,"Undo",0,f->history_index>0);
      keymap_ui_button(p,w,h,l.redo,"Redo",0,f->history_index+1<f->history_count);
      keymap_ui_button(p,w,h,l.test,"Try",0,keymap_valid(m,1));
      keymap_ui_button(p,w,h,l.clone,"Clone",0,keymap_editor_can_clone(f));
      keymap_ui_button(p,w,h,l.remove,"Delete",0,m->selected>=0);
      if(h>=200){char title[72];
        if(f->type_open)snprintf(title,sizeof(title),"%s",f->palette_more?"More controls":"Add a control");
        else if(m->placing)snprintf(title,sizeof(title),"Click the game to place it");
        else if(m->selected>=0)snprintf(title,sizeof(title),"%s  (F6: next type)",keymap_control_name(&m->points[m->selected]));
        else snprintf(title,sizeof(title),"No control selected");
        keymap_text_scaled_clipped(p,w,h,l.detach.x-4,l.panel.x+8,80,title,0xff93d9ff,1);
        keymap_ui_button(p,w,h,l.detach,f->detached?"Dock":"Detach",0,1);}
      int fields[32],total=f->type_open?keymap_palette_count(f):keymap_inspector_fields(f,fields);
      for(int i=0;i<l.rows;++i){char label[100];
        if(f->type_open){int tool=keymap_palette_tool(f,i+f->palette_scroll);if(tool<0)break;
          struct keymap_rect r=l.properties[i];keymap_box(p,w,h,r,4,tool==KT_MORE||tool==KT_BACK?0xff223040:0xff293748);
          keymap_text_scaled_clipped(p,w,h,r.x+r.w-4,r.x+6,r.y+2,keymap_tool_label(tool),0xffedf6ff,1);
          if(r.h>=24)keymap_text_scaled_clipped(p,w,h,r.x+r.w-4,r.x+6,r.y+14,keymap_tool_description(tool),0xffa8bed4,1);
        }else{const char *text=keymap_property_label(f,i,label,sizeof(label));if(*text)keymap_ui_button(p,w,h,l.properties[i],text,keymap_capture_row(f,i),keymap_property_enabled(f,i));}
      }
      keymap_ui_button(p,w,h,l.up,"Up (PgUp)",0,total>l.rows);keymap_ui_button(p,w,h,l.down,"Down (PgDn)",0,total>l.rows);
      keymap_ui_button(p,w,h,l.playback,f->disabled?"Controls: off (F3)":"Controls: on (F3)",!f->disabled,1);
      keymap_ui_button(p,w,h,l.visibility,f->hints_hidden?"Markers: off (F4)":"Markers: on (F4)",!f->hints_hidden,1);
    }
    keymap_ui_button(p,w,h,l.save,keymap_editor_dirty(f)?"Save*":"Save",1,!f->save_pending);
    keymap_ui_button(p,w,h,l.cancel,"Cancel",0,!f->save_pending);
    if(l.status.w){keymap_box(p,w,h,l.status,5,bar);keymap_status_paint(p,w,h,l.status,hint,ink);}
    keymap_ui_button(p,w,h,l.toggle,f->panel_hidden?"Show":"Hide",0,1);
    /* Too small for any status line: keep prompts and errors readable. */
    if(!l.status.w&&(prompt||alert)){keymap_box(p,w,h,wide,5,bar);keymap_text_scaled_clipped(p,w,h,w-16,16,h-26,hint,ink,1);}
  }
  if(f->confirm_discard){
    struct keymap_confirm c=keymap_confirm_layout(w,h);
    keymap_box(p,w,h,(struct keymap_rect){c.box.x-1,c.box.y-1,c.box.w+2,c.box.h+2},9,0xff4b6076);
    keymap_box(p,w,h,c.box,8,0xff1c2835);
    const char *question="Discard unsaved changes?";
    keymap_text_scaled_clipped(p,w,h,c.box.x+c.box.w-6,c.box.x+(c.box.w-keymap_text_width(question,2))/2,c.box.y+11,question,0xffedf6ff,2);
    keymap_box(p,w,h,c.discard,6,0xff8d3349);
    keymap_text_scaled_clipped(p,w,h,c.discard.x+c.discard.w-4,c.discard.x+(c.discard.w-keymap_text_width("Discard",2))/2,c.discard.y+8,"Discard",0xffffffff,2);
    keymap_ui_button(p,w,h,c.keep,"Keep editing",1,1);
  }
}
