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
/* Chrome of the redesign uses one text size, so a row of buttons reads as one. */
static void keymap_small_button(uint32_t *p, int w, int h, struct keymap_rect r,
                                const char *label, int active, int enabled) {
  if (r.w <= 0 || r.h <= 0)
    return;
  keymap_box(p, w, h, r, 5, active ? 0xff167cbb : 0xff293748);
  keymap_text_scaled_clipped(p,w,h,r.x+r.w-3,r.x+(r.w-keymap_text_width(label,1))/2,
                     r.y+(r.h-8)/2-1,label,enabled?0xffedf6ff:0xff8191a4,1);
}
static void keymap_control_ring(uint32_t *p,int w,int h,int cx,int cy,int r,uint32_t color) {
  int x=r,y=0,error=1-r;
  while(x>=y){
    int xs[]={x,y,-y,-x,-x,-y,y,x},ys[]={y,x,x,y,-y,-x,-x,-y};
    for(int i=0;i<8;++i){int px=cx+xs[i],py=cy+ys[i];if(px>=0&&px<w&&py>=0&&py<h)p[(size_t)py*w+px]=color;}
    ++y;if(error<0)error+=2*y+1;else{--x;error+=2*(y-x)+1;}
  }
}
static void keymap_dot(uint32_t *p,int w,int h,int x,int y,uint32_t color) {
  if(x>=0&&x<w&&y>=0&&y<h)p[(size_t)y*w+x]=color;
}
static void keymap_line(uint32_t *p,int w,int h,int x0,int y0,int x1,int y1,int thick,uint32_t color) {
  int dx=x1-x0,dy=y1-y0,ax=dx<0?-dx:dx,ay=dy<0?-dy:dy,steps=ax>ay?ax:ay;
  for(int k=0;k<=steps;++k) {
    int x=steps?x0+dx*k/steps:x0,y=steps?y0+dy*k/steps:y0;
    for(int a=0;a<thick;++a)for(int b=0;b<thick;++b)keymap_dot(p,w,h,x+a,y+b,color);
  }
}
static void keymap_disc(uint32_t *p,int w,int h,int cx,int cy,int r,uint32_t color) {
  for(int y=-r;y<=r;++y)for(int x=-r;x<=r;++x)if(x*x+y*y<=r*r)keymap_dot(p,w,h,cx+x,cy+y,color);
}
static void keymap_frame(uint32_t *p,int w,int h,struct keymap_rect r,int thick,uint32_t color) {
  keymap_box(p,w,h,(struct keymap_rect){r.x,r.y,r.w,thick},0,color);
  keymap_box(p,w,h,(struct keymap_rect){r.x,r.y+r.h-thick,r.w,thick},0,color);
  keymap_box(p,w,h,(struct keymap_rect){r.x,r.y,thick,r.h},0,color);
  keymap_box(p,w,h,(struct keymap_rect){r.x+r.w-thick,r.y,thick,r.h},0,color);
}
static void keymap_text_centre(uint32_t *p,int w,int h,int clip,int cx,int y,const char *text,uint32_t color,int scale) {
  keymap_text_scaled_clipped(p,w,h,clip,cx-keymap_text_width(text,scale)/2,y,text,color,scale);
}
/* Text that must stay inside a ring: cut short with ".." when it is too wide. */
static const char *keymap_fit_text(const char *text,int scale,int room,char *out,int size) {
  if(keymap_text_width(text,scale)<=room)return text;
  int n=0;
  for(;text[n]&&n<size-3;++n) {
    out[n]=text[n];out[n+1]='.';out[n+2]='.';out[n+3]=0;
    if(keymap_text_width(out,scale)>room)break;
  }
  while(n>0&&out[n-1]==' ')--n;
  out[n]='.';out[n+1]='.';out[n+2]=0;
  return out;
}
/* The key as a ring shows it. The one name too long for a ring is split in
 * two lines; `second` then takes the place of the caption. */
static const char *keymap_ring_key(const struct keymap_point *q,char *buf,size_t size,const char **second) {
  *second=0;
  if(q->kind==KEYMAP_ZOOM&&q->activation==KEYMAP_ZOOM_CTRL){*second="+scroll";return "CTRL";}
  return keymap_point_label(q,buf,size);
}
/* Premultiplied source over an opaque or premultiplied destination. */
static uint32_t keymap_over(uint32_t bg,uint32_t src) {
  unsigned keep=255-(src>>24);uint32_t out=0;
  for(int shift=0;shift<32;shift+=8) {
    unsigned v=((src>>shift)&255u)+(((bg>>shift)&255u)*keep+127u)/255u;
    out|=(v>255u?255u:v)<<shift;
  }
  return out;
}
/* The redesigned chrome (top bar, palette strip, settings popup, right-click
 * palette) needs this much room; smaller windows keep the classic side panel. */
static int keymap_modern(int w,int h) { return w>=420&&h>=300; }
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
/* While Mouse camera holds the pointer, say which key gives it back. The key
 * comes from the profile, so a rebound camera names its own key. */
static int keymap_lock_text(const struct keymap_overlay *f,char *b,int n) {
  for(int i=0;i<f->model.count;++i) {
    const struct keymap_point *q=&f->model.points[i];char k[20];
    if(q->kind!=KEYMAP_LOOK||!q->key)continue;
    const char *key=keymap_binding_name(q->source,q->key,k,sizeof(k));
    if(q->activation==KEYMAP_CAMERA_HOLD)snprintf(b,n,"Mouse locked - let go of %s to release",key);
    else snprintf(b,n,"Mouse locked - press %s to release",key);
    return 1;
  }
  return 0;
}
/* The profile's hint opacity dims this pill with the markers, but never
 * below half: it is the only place that says how to get the mouse back. */
static void keymap_lock_paint(uint32_t *p,int w,int h,int y,const char *text,int percent) {
  int tw=keymap_text_width(text,1)+20;if(tw>w-8)tw=w-8;
  if(tw<24||h<y+26)return;
  if(percent<50)percent=50;
  struct keymap_rect r={(w-tw)/2,y,tw,22};
  keymap_box(p,w,h,r,6,keymap_hint_pixel(0xc0101820,percent));
  keymap_text_scaled_clipped(p,w,h,r.x+r.w-6,r.x+10,r.y+7,text,keymap_hint_pixel(0xffeaf6ff,percent),1);
}
static void keymap_hints_paint(uint32_t *p,int w,int h,
                                const struct keymap_overlay *f) {
  /* Markers, their keys and labels take the profile's opacity. A notice is
   * a few seconds of feedback and always keeps its full strength. */
  int percent=keymap_model_hint_opacity(&f->model);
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
      if(off)p[(size_t)py*w+px]=keymap_hint_pixel((x+y>=-1&&x+y<=1)||d>=25*25?0x80585858:0x14080808,percent);
      else p[(size_t)py*w+px]=keymap_hint_pixel(d>=25*25?
        (active?0xff8de8ff:0x70355c70):(active?0xb018628a:0x1806080c),percent);
    }
    char key[20],cut[24],shown[24];const char *second,*label=keymap_ring_key(q,key,sizeof(key),&second);
    /* The control's own label sits under its key. */
    if(keymap_point_text(q)[0])second=keymap_point_text(q);
    int scale=keymap_text_width(label,2)>44?1:2;
    if(scale==1)label=keymap_fit_text(label,1,50,cut,sizeof(cut));
    keymap_text_scaled(p,w,h,cx-keymap_text_width(label,scale)/2,cy-(!second?7:scale==2?13:10),
                       label,keymap_hint_pixel(active?0xfff2fbff:off?0x70707070:0x90909090,percent),scale);
    if(second) {
      second=keymap_fit_text(second,1,40,shown,sizeof(shown));
      keymap_text_scaled(p,w,h,cx-keymap_text_width(second,1)/2,cy+5,second,
                         keymap_hint_pixel(active?0xffd6f1ff:off?0x60606060:0x80808080,percent),1);
    }
  }
  int noticed=f->notice_ticks>0&&f->notice[0];
  if(noticed)keymap_notice_paint(p,w,h,f->notice);
  char lock[72];
  if(f->lock_hint&&keymap_lock_text(f,lock,sizeof(lock)))keymap_lock_paint(p,w,h,f->testing?48:noticed?36:8,lock,percent);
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
  KP_CANCEL_X,KP_CANCEL_Y,KP_SKILL_RADIUS,KP_ZOOM_TRIGGER,KP_ZOOM_CENTRE,
  KP_MORE,KP_CLONE, /* popup-only rows: expand the list, copy the control */
  KP_LABEL /* the control's own name, typed into the editor */ };
/* Palette tools: model kinds 0..10 plus shortcuts made of those same kinds. */
enum { KT_FPS=KEYMAP_ZOOM+1,KT_SHOOT,KT_WASD_TAP,KT_HOLD,KT_MORE,KT_BACK,KT_COUNT };
static const int keymap_palette_main[]={KEYMAP_BASIC,KEYMAP_DPAD,KEYMAP_LOOK,KT_SHOOT,KEYMAP_SKILL,KT_FPS,KT_WASD_TAP,KT_MORE};
static const int keymap_palette_rest[]={KT_BACK,KT_HOLD,KEYMAP_SWIPE,KEYMAP_REPEAT,KEYMAP_MACRO,KEYMAP_AIM,KEYMAP_MOUSE_TOUCH,KEYMAP_WALK,KEYMAP_ZOOM};
/* The redesigned palette is one list in the order people reach for them. */
static const int keymap_palette_all[]={KEYMAP_BASIC,KEYMAP_REPEAT,KEYMAP_DPAD,KEYMAP_LOOK,KT_SHOOT,KEYMAP_SKILL,KEYMAP_SWIPE,KEYMAP_ZOOM,KEYMAP_MACRO,
  KT_HOLD,KEYMAP_AIM,KEYMAP_MOUSE_TOUCH,KEYMAP_WALK,KT_FPS,KT_WASD_TAP};
#define KEYMAP_PALETTE_ALL ((int)(sizeof(keymap_palette_all)/sizeof(keymap_palette_all[0])))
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
/* Names short enough for a palette cell; the same words as everywhere else. */
static const char *keymap_tool_short(int tool) {
  return tool==KEYMAP_DPAD?"Joystick":tool==KT_SHOOT?"Shoot":keymap_tool_label(tool);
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
/* Everything a profile stores, labels and hint opacity included. */
static int keymap_same_controls(const struct keymap_model *a,const struct keymap_model *b) {
  return keymap_model_same(a,b);
}
static int keymap_editor_dirty(const struct keymap_overlay *f) {
  return f->baseline_valid?!keymap_same_controls(&f->baseline,&f->model):f->model.dirty;
}
/* ---- Redesigned chrome: top bar, palette strip, right-click palette ---- */
/* Why Save is greyed out, in a few words, and the control to blame (index+1). */
static int keymap_save_problem(const struct keymap_model *m,char *b,int n) {
  int unbound=0,first=0;char k[20];
  b[0]=0;
  for(int i=0;i<m->count;++i)if(!m->points[i].key&&m->points[i].source!=KEYMAP_SOURCE_POINTER){if(!unbound)first=i+1;++unbound;}
  if(unbound==1){snprintf(b,n,"1 control has no key");return first;}
  if(unbound){snprintf(b,n,"%d controls have no key",unbound);return first;}
  for(int i=0;i<m->count;++i) {
    const struct keymap_point *q=&m->points[i];
    int keys[8],count=keymap_key_reservations(q,keys);
    for(int a=0;a<count;++a)if(keymap_key_owner(m,KEYMAP_SOURCE_KEY,keys[a],i)>=0) {
      snprintf(b,n,"%s is used twice",keymap_label(keys[a],k,sizeof(k)));return i+1;
    }
    if(q->source==KEYMAP_SOURCE_MOUSE&&keymap_key_owner(m,KEYMAP_SOURCE_MOUSE,q->key,i)>=0) {
      snprintf(b,n,"%s is used twice",keymap_binding_name(q->source,q->key,k,sizeof(k)));return i+1;
    }
  }
  for(int i=0;i<m->count;++i) {
    static struct keymap_model one;one.count=1;one.points[0]=m->points[i];
    if(keymap_valid(&one,1))continue;
    snprintf(b,n,"%s has a bad value",keymap_control_name(&m->points[i]));return i+1;
  }
  if(!keymap_valid(m,1)){snprintf(b,n,"Two controls clash");return 1;}
  return 0;
}
struct keymap_bar { struct keymap_rect bar,title,scheme,reason,undo,redo,test,help,cancel,save; };
static const char *keymap_bar_title(const struct keymap_overlay *f,char *b,int n) {
  if(f->scheme[0])snprintf(b,n,"Editing: %s",f->scheme);else snprintf(b,n,"Editing controls");
  return b;
}
static struct keymap_bar keymap_bar_layout(const struct keymap_overlay *f,int w) {
  struct keymap_bar b={0};char reason[64];
  const char *names[]={"Save*","Cancel","Help","Try","Redo","Undo"};
  struct keymap_rect *slots[]={&b.save,&b.cancel,&b.help,&b.test,&b.redo,&b.undo};
  b.bar=(struct keymap_rect){0,0,w,28};
  int x=w-6;
  for(int i=0;i<6;++i){int bw=keymap_text_width(names[i],1)+16;x-=bw;*slots[i]=(struct keymap_rect){x,3,bw,22};x-=4;}
  int left=8,right=x-4;
  if(keymap_save_problem(&f->model,reason,sizeof(reason))) {
    int rw=keymap_text_width(reason,1)+16;if(rw>right-left)rw=right-left;
    b.reason=(struct keymap_rect){right-rw,3,rw,22};right=b.reason.x-8;
  }
  if(right-left>=70)b.title=(struct keymap_rect){left,3,right-left,22};
  /* With the app's scheme list at hand the title is a button that opens it. */
  if(b.title.w&&f->schemes.count>0) {
    char text[72];int sw=keymap_text_width(keymap_bar_title(f,text,sizeof(text)),1)+30;
    b.scheme=(struct keymap_rect){left,3,sw>b.title.w?b.title.w:sw,22};
  }
  return b;
}
/* Docked palette: an "Add" tab until asked for, then a narrow strip of cells. */
struct keymap_strip { int open,cols,rows,total,scroll; struct keymap_rect box,tab,up,down,detach; };
static struct keymap_strip keymap_strip_layout(const struct keymap_overlay *f,int w,int h) {
  struct keymap_strip s={0};
  s.open=f->strip_open;s.cols=w>=700?2:1;
  if(!s.open) {
    /* The tab steps down past a control it would cover. */
    s.tab=(struct keymap_rect){w-58,34,52,26};
    for(int pass=0;pass<4;++pass) {
      int moved=0;
      for(int i=0;i<f->model.count;++i) {
        int cx=(int)(((int64_t)f->model.points[i].nx*(w-1)+32767)/65535),cy=(int)(((int64_t)f->model.points[i].ny*(h-1)+32767)/65535);
        if(cx>=s.tab.x-30&&cy>=s.tab.y-30&&cy<=s.tab.y+s.tab.h+30){s.tab.y=cy+34;moved=1;}
      }
      if(!moved)break;
    }
    if(s.tab.y+s.tab.h>h-40)s.tab.y=34;
    return s;
  }
  int sw=s.cols*76+8,room=h-36-28-30;
  s.total=(KEYMAP_PALETTE_ALL+s.cols-1)/s.cols;s.rows=room/48;
  if(s.rows<s.total){room-=26;s.rows=room/48;}
  if(s.rows<1)s.rows=1;
  if(s.rows>s.total)s.rows=s.total;
  int overflow=s.rows<s.total,bh=28+s.rows*48+(overflow?26:0)+30;
  s.scroll=f->palette_scroll<0?0:f->palette_scroll>s.total-s.rows?s.total-s.rows:f->palette_scroll;
  s.box=(struct keymap_rect){w-sw-4,32,sw,bh};
  s.tab=(struct keymap_rect){s.box.x+sw-28,s.box.y+3,24,22};
  int y=s.box.y+28+s.rows*48,half=(sw-12)/2;
  if(overflow){s.up=(struct keymap_rect){s.box.x+4,y,half,22};s.down=(struct keymap_rect){s.box.x+8+half,y,half,22};y+=26;}
  s.detach=(struct keymap_rect){s.box.x+4,y,sw-8,24};
  return s;
}
static struct keymap_rect keymap_strip_cell(const struct keymap_strip *s,int index) {
  int row=index/s->cols-s->scroll,col=index%s->cols;
  if(!s->open||index<0||index>=KEYMAP_PALETTE_ALL||row<0||row>=s->rows)return (struct keymap_rect){0};
  return (struct keymap_rect){s->box.x+4+col*76,s->box.y+28+row*48,74,46};
}
/* Right-click palette: the same cells as a floating grid beside the click. It
 * flips to the other side of the pointer near an edge and never leaves the window. */
struct keymap_menu { struct keymap_rect box; };
static struct keymap_menu keymap_menu_layout(int w,int h,int ax,int ay) {
  struct keymap_menu g;int bw=3*76+8,bh=5*48+8;
  int x=ax+10,y=ay+10;
  if(x+bw>w-4)x=ax-10-bw;
  if(x<4)x=4;
  if(x+bw>w-4)x=w-4-bw;
  if(y+bh>h-4)y=ay-10-bh;
  if(y<32)y=32;
  if(y+bh>h-4)y=h-4-bh;
  g.box=(struct keymap_rect){x,y,bw,bh};
  return g;
}
static struct keymap_rect keymap_menu_cell(const struct keymap_menu *g,int index) {
  if(index<0||index>=KEYMAP_PALETTE_ALL)return (struct keymap_rect){0};
  return (struct keymap_rect){g->box.x+4+index%3*76,g->box.y+4+index/3*48,74,46};
}
/* Help: the shortcuts, then what applies while playing - the strength of the
 * key hints (with a sample on a light and a dark background) and F3 / F4. */
struct keymap_help { struct keymap_rect box,playback,visibility,less,value,more,sample; };
static struct keymap_help keymap_help_layout(int w,int h) {
  struct keymap_help s;int bw=w-16>400?400:w-16,bh=h-8>336?336:h-8,each=(bw-24)/2;
  s.box=(struct keymap_rect){(w-bw)/2,(h-bh)/2,bw,bh};
  s.playback=(struct keymap_rect){s.box.x+8,s.box.y+bh-34,each,26};
  s.visibility=(struct keymap_rect){s.box.x+16+each,s.box.y+bh-34,each,26};
  int y=s.playback.y-32,x=s.box.x+bw-8;
  s.sample=(struct keymap_rect){x-52,y,52,26};x-=58;
  s.more=(struct keymap_rect){x-24,y,24,26};x-=26;
  s.value=(struct keymap_rect){x-46,y,46,26};x-=48;
  s.less=(struct keymap_rect){x-24,y,24,26};
  return s;
}
/* The app's schemes, listed under the title that opens them. */
struct keymap_scheme_menu { int rows,scroll; struct keymap_rect box,note,row[KEYMAP_SCHEME_LIMIT]; };
static struct keymap_scheme_menu keymap_scheme_menu_layout(const struct keymap_overlay *f,int w,int h) {
  struct keymap_scheme_menu g={0};
  if(!f->scheme_open||f->schemes.count<1||!keymap_modern(w,h))return g;
  int bw=w-8>248?248:w-8,fit=(h-34-8-24)/24;
  g.rows=f->schemes.count>KEYMAP_SCHEME_LIMIT?KEYMAP_SCHEME_LIMIT:f->schemes.count;
  if(g.rows>fit)g.rows=fit;
  if(g.rows<1)g.rows=1;
  int limit=f->schemes.count-g.rows;
  g.scroll=f->scheme_scroll<0?0:f->scheme_scroll>limit?limit:f->scheme_scroll;
  g.box=(struct keymap_rect){4,30,bw,6+g.rows*24+22};
  for(int i=0;i<g.rows;++i)g.row[i]=(struct keymap_rect){8,34+i*24,bw-8,22};
  g.note=(struct keymap_rect){8,34+g.rows*24,bw-8,18};
  return g;
}
/* "Save changes before switching?" - modal, like the discard question. */
struct keymap_switch_confirm { struct keymap_rect box,save,discard,keep; };
static struct keymap_switch_confirm keymap_switch_confirm_layout(int w,int h) {
  struct keymap_switch_confirm c;int bw=w-16>340?340:w-16,bh=76,each=(bw-32)/3;
  c.box=(struct keymap_rect){(w-bw)/2,(h-bh)/2,bw,bh};
  c.save=(struct keymap_rect){c.box.x+8,c.box.y+bh-36,each,28};
  c.discard=(struct keymap_rect){c.box.x+16+each,c.box.y+bh-36,each,28};
  c.keep=(struct keymap_rect){c.box.x+24+2*each,c.box.y+bh-36,each,28};
  return c;
}
/* Presets land where the docked panel does not cover them. */
static int keymap_editor_right_x(const struct keymap_overlay *f) {
  int w=f->piece.width,x=w*4/5;
  if(!f->detached&&keymap_modern(w,f->piece.height)){int limit=keymap_strip_layout(f,w,f->piece.height).box.x-40;if(f->strip_open&&x>limit)x=limit;}
  else if(!f->detached&&!f->panel_hidden){int limit=keymap_layout(w,f->piece.height,0).panel.x-40;if(x>limit)x=limit;}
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
    keymap_status(f,0,q->up_key?"Joystick added with spare keys; change them in its settings.":"Joystick added on W A S D. Drag a square handle to resize it.");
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
/* Affordances of the selected control: a delete box at its top right and a
 * settings (gear) box at its lower right. Both move to the other side or
 * inward when the control sits against a window edge or under the top bar. */
static struct keymap_rect keymap_affordance(int w,int h,int cx,int cy,int gear) {
  int x=cx+43<=w?cx+19:cx-43,top=cy-41,low=cy+17;
  if(x<0)x=0;
  if(top<30){top=h>=80?30:0;if(low<top+26)low=top+26;}
  if(low>h-26){low=h-26;if(top>low-26)top=low-26;}
  if(top<0)top=0;
  return (struct keymap_rect){x,gear?low:top,24,24};
}
/* Square resize handles: four on a radius ring, four on a camera area. */
static int keymap_handles(const struct keymap_point *q,int w,int h,int xs[4],int ys[4]) {
  int cx=(int)((int64_t)q->nx*(w-1)/65535),cy=(int)((int64_t)q->ny*(h-1)/65535);
  if(q->kind==KEYMAP_DPAD||q->kind==KEYMAP_WALK||(q->kind==KEYMAP_SKILL&&q->radius)) {
    int r=keymap_radius_pixels(q,w,h);
    xs[0]=cx+r;ys[0]=cy;xs[1]=cx-r;ys[1]=cy;xs[2]=cx;ys[2]=cy-r;xs[3]=cx;ys[3]=cy+r;
    return 400;
  }
  if(q->kind==KEYMAP_LOOK) {
    int left=(int)((int64_t)(q->nx-q->look_width)*(w-1)/65535),right=(int)((int64_t)(q->nx+q->look_width)*(w-1)/65535);
    int top=(int)((int64_t)(q->ny-q->look_height)*(h-1)/65535),bottom=(int)((int64_t)(q->ny+q->look_height)*(h-1)/65535);
    xs[0]=right;ys[0]=bottom;xs[1]=left;ys[1]=bottom;xs[2]=right;ys[2]=top;xs[3]=left;ys[3]=top;
    return 500;
  }
  return 0;
}
/* 100 delete box, 200 body, 300 end point, 400 radius handle, 500 camera
 * corner, 600 key label, 700 skill cancel point, 800 settings gear; each plus
 * the control index. Delete, gear and resize handles belong to the selected
 * control only, and win over whatever lies beneath them. */
static int keymap_point_hit_ex(const struct keymap_model *m,int w,int h,int x,int y,int gear) {
  if(m->selected>=0&&m->selected<m->count) {
    const struct keymap_point *q=&m->points[m->selected];
    int cx=(int)(((int64_t)q->nx*(w-1)+32767)/65535),cy=(int)(((int64_t)q->ny*(h-1)+32767)/65535);
    if(keymap_contains(keymap_affordance(w,h,cx,cy,0),x,y))return 100+m->selected;
    if(gear&&keymap_contains(keymap_affordance(w,h,cx,cy,1),x,y))return 800+m->selected;
    int xs[4],ys[4],code=keymap_handles(q,w,h,xs,ys);
    for(int k=0;code&&k<4;++k)if(keymap_contains((struct keymap_rect){xs[k]-12,ys[k]-12,24,24},x,y))return code+m->selected;
  }
  for (int i = m->count - 1; i >= 0; --i) {
    const struct keymap_point *q=&m->points[i];
    if(q->kind==KEYMAP_SWIPE||q->kind==KEYMAP_SKILL||q->kind==KEYMAP_AIM||q->kind==KEYMAP_MACRO) {
      int hx=(int)((int64_t)q->ex*(w-1)/65535),hy=(int)((int64_t)q->ey*(h-1)/65535);
      if(keymap_contains((struct keymap_rect){hx-12,hy-12,24,24},x,y))return 300+i;
    }
    if(q->kind==KEYMAP_SKILL&&q->cancel_key&&keymap_contains((struct keymap_rect){
       (int)((int64_t)q->cancel_x*(w-1)/65535)-12,(int)((int64_t)q->cancel_y*(h-1)/65535)-12,24,24},x,y))return 700+i;
    int cx = (int)(((int64_t)m->points[i].nx * (w - 1) + 32767) / 65535);
    int cy = (int)(((int64_t)m->points[i].ny * (h - 1) + 32767) / 65535);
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
static int keymap_point_hit(const struct keymap_model *m, int w, int h, int x,
                            int y) {
  return keymap_point_hit_ex(m,w,h,x,y,keymap_modern(w,h));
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
  out[n++]=KP_LABEL;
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
    case KP_LABEL:return "Label";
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
    case KP_LABEL:
      if(f->label_capture)snprintf(b,n,"Label: %s_  [Enter]",f->label_text);
      else if(keymap_point_text(q)[0])snprintf(b,n,"Label: %s  [change]",keymap_point_text(q));
      else return "Label: none  [set]";
      break;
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
  f->popup_open=0;f->menu_open=0;f->numeric_capture=0;f->label_capture=0;
  if(f->baseline_valid)f->model.dirty=!keymap_same_controls(&f->baseline,&f->model);
}
static void keymap_editor_explain(struct keymap_overlay *f);
/* ---- A control's own label: typed here, shown under its key ---- */
/* US layout, as far as the in-window font goes: a key and Shift to ASCII. */
static int keymap_label_char(int key,int shift) {
  static const char *rows[][2]={{"1234567890-=","!@#$%^&*()_+"},{"qwertyuiop[]","QWERTYUIOP{}"},
    {"asdfghjkl;'`","ASDFGHJKL:\"~"},{"\\zxcvbnm,./","|ZXCVBNM<>?"}};
  static const int first[]={2,16,30,43},count[]={12,12,12,11};
  static const char pad[]="789-456+1230.";
  for(int r=0;r<4;++r)if(key>=first[r]&&key<first[r]+count[r])return rows[r][shift?1:0][key-first[r]];
  if(key==57)return ' ';
  if(key>=71&&key<=83)return pad[key-71];
  return key==55?'*':key==98?'/':0;
}
static void keymap_label_begin(struct keymap_overlay *f) {
  const struct keymap_model *m=&f->model;
  if(m->selected<0||m->selected>=m->count)return;
  snprintf(f->label_text,sizeof(f->label_text),"%s",keymap_point_text(&m->points[m->selected]));
  f->label_length=(int)strlen(f->label_text);
  f->label_capture=1;f->binding_capture=0;f->numeric_capture=0;
}
/* One typed character. Refuses what a label cannot hold: anything outside
 * printable ASCII, and a thirteenth character. */
static int keymap_label_type(struct keymap_overlay *f,int c) {
  if(!f->label_capture||c<32||c>126||f->label_length>=KEYMAP_LABEL_MAX)return 0;
  f->label_text[f->label_length++]=(char)c;f->label_text[f->label_length]=0;
  return 1;
}
static void keymap_label_erase(struct keymap_overlay *f) {
  if(f->label_capture&&f->label_length>0)f->label_text[--f->label_length]=0;
}
/* Enter, or a click elsewhere. Spaces around the text are dropped; an empty
 * label removes it. One undo step. */
static void keymap_label_apply(struct keymap_overlay *f) {
  if(!f->label_capture)return;
  f->label_capture=0;
  if(f->model.selected<0||f->model.selected>=f->model.count)return;
  char text[KEYMAP_LABEL_MAX+1];int from=0,to=f->label_length,n=0;
  if(to>KEYMAP_LABEL_MAX)to=KEYMAP_LABEL_MAX;
  while(from<to&&f->label_text[from]==' ')++from;
  while(to>from&&f->label_text[to-1]==' ')--to;
  while(from<to)text[n++]=f->label_text[from++];
  text[n]=0;
  keymap_history_init(f);
  if(!keymap_model_set_label(&f->model,f->model.selected,text)){keymap_status(f,1,"That label cannot be used");return;}
  keymap_history_commit(f);
}
/* Strength of the play-time key hints, in steps of ten percent. */
static void keymap_editor_opacity(struct keymap_overlay *f,int delta) {
  int now=keymap_model_hint_opacity(&f->model),next=now+delta;
  if(next<KEYMAP_HINT_OPACITY_MIN)next=KEYMAP_HINT_OPACITY_MIN;
  if(next>KEYMAP_HINT_OPACITY_DEFAULT)next=KEYMAP_HINT_OPACITY_DEFAULT;
  if(next==now)return;
  keymap_history_init(f);
  keymap_model_set_hint_opacity(&f->model,next);
  keymap_history_commit(f);
}
/* A scheme picked from the title's list. A changed draft asks first. */
static void keymap_editor_scheme_pick(struct keymap_overlay *f,int index) {
  f->scheme_open=0;
  if(index<0||index>=f->schemes.count||index==f->schemes.selected||f->save_pending||f->scheme_switch)return;
  f->scheme_target=index;
  f->binding_capture=0;f->numeric_capture=0;f->label_capture=0;f->popup_open=0;f->menu_open=0;f->help_open=0;
  f->model.placing=0;f->dragging=0;
  if(keymap_editor_dirty(f)){f->confirm_switch=1;return;}
  f->scheme_save=0;f->scheme_switch=1;
}
/* 1 saves the draft first, 2 drops it, anything else stays in this scheme. */
static void keymap_editor_switch_answer(struct keymap_overlay *f,int answer) {
  f->confirm_switch=0;
  if(answer==1&&!keymap_valid(&f->model,1)){f->model.error=2;keymap_editor_explain(f);return;}
  if(answer==1||answer==2){f->scheme_save=answer==1;f->scheme_switch=1;}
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
/* One step of a setting: delta -1/+1 from a row's arrows, 0 from its middle
 * (toggle, next choice, or start typing a number). */
static void keymap_field_action(struct keymap_overlay *f,int field,int delta) {
  int fields[32],n=keymap_inspector_fields(f,fields),present=0;
  for(int i=0;i<n;++i)if(fields[i]==field)present=1;
  if(!present)return;
  struct keymap_point *q=&f->model.points[f->model.selected],old=*q;
  int was_valid=keymap_valid(&f->model,0);
  keymap_history_init(f);f->numeric_capture=0;f->label_capture=0;
  if(field==KP_LABEL){keymap_label_begin(f);return;}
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
      q->activation=(q->activation+(delta<0?2:1))%3;
      if(!q->activation)q->suspend_key=0;
      if(q->activation!=KEYMAP_CAMERA_AUTO&&!q->key){f->binding_capture=1;f->capture_field=KP_BIND;}
    }break;
    case KP_WIDTH:case KP_HEIGHT:{int c=field==KP_WIDTH?q->nx:q->ny;v=field==KP_WIDTH?&q->look_width:&q->look_height;min=256;max=c<32768?c:65535-c;step=1024;break;}
    case KP_SENSX:case KP_SENSY:v=field==KP_SENSX?&q->sensitivity_x:&q->sensitivity_y;min=10;max=1000;step=10;break;
    case KP_INVERT:q->invert_y=!q->invert_y;break;
    case KP_DRAG:q->drag_shot=!q->drag_shot;break;
    case KP_ZOOM_TRIGGER:q->activation=q->activation==KEYMAP_ZOOM_CTRL?KEYMAP_ZOOM_SCROLL:KEYMAP_ZOOM_CTRL;break;
    case KP_ZOOM_CENTRE:q->invert_y=q->invert_y==KEYMAP_ZOOM_AT_SPOT?KEYMAP_ZOOM_AT_POINTER:KEYMAP_ZOOM_AT_SPOT;break;
    case KP_SKILL_MODE:q->skill_mode=(q->skill_mode+(delta<0?2:1))%3;break;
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
static void keymap_property_action(struct keymap_overlay *f,int i,int delta) {
  int fields[32],n=keymap_inspector_fields(f,fields),row=i+f->inspector_scroll;
  if(row>=0&&row<n)keymap_field_action(f,fields[row],delta);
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
/* ---- Settings popup beside the selected control ---- */
enum { KW_KEY,KW_TOGGLE,KW_STEPPER,KW_NUMBER,KW_ACTION };
static int keymap_field_widget(int field) {
  switch(field) {
    case KP_BIND:case KP_UP:case KP_LEFT:case KP_DOWN:case KP_RIGHT:case KP_WALK_KEY:case KP_SUSPEND:case KP_CANCEL_KEY:case KP_LABEL:return KW_KEY;
    case KP_INVERT:case KP_DRAG:return KW_TOGGLE;
    case KP_END:case KP_DIRECTIONS:case KP_CAPTURE:case KP_SKILL_MODE:case KP_ZOOM_TRIGGER:case KP_ZOOM_CENTRE:return KW_STEPPER;
    case KP_MORE:case KP_CLONE:return KW_ACTION;
  }
  return KW_NUMBER;
}
static const char *keymap_popup_name(const struct keymap_overlay *f,const struct keymap_point *q,int field) {
  switch(field) {
    case KP_BIND:return q->kind==KEYMAP_LOOK?"Lock key":"Key";
    case KP_END:return q->kind==KEYMAP_SWIPE?"End":"Type";
    case KP_DURATION:return q->kind==KEYMAP_REPEAT?"Tap every":"Duration";
    case KP_REPEATS:return "Repeats";
    case KP_RADIUS:case KP_SKILL_RADIUS:return "Radius";
    case KP_RAMP:return "Smooth start";case KP_DIRECTIONS:return "Keys";
    case KP_WALK_KEY:return "Walk key";case KP_WALK_RADIUS:return "Walk reach";
    case KP_CAPTURE:return "Lock";case KP_SUSPEND:return "Cursor key";
    case KP_WIDTH:return "Area width";case KP_HEIGHT:return "Area height";
    case KP_SENSX:return q->kind==KEYMAP_ZOOM?"Speed":"Sensitivity";case KP_SENSY:return "Up/down";
    case KP_INVERT:return "Invert";case KP_DRAG:return "Drag to aim";
    case KP_SKILL_MODE:return "Cast mode";
    case KP_ZOOM_TRIGGER:return "Zoom with";case KP_ZOOM_CENTRE:return "Centre";
    case KP_MORE:return f->popup_more?"Less":"More...";case KP_CLONE:return "Copy this control";
    case KP_LABEL:return "Label";
  }
  return keymap_field_name(q,field);
}
static const char *keymap_popup_value(const struct keymap_overlay *f,const struct keymap_point *q,int field,char *b,int n) {
  if(f->binding_capture&&field==f->capture_field)return "press a key";
  if(f->numeric_capture&&field==f->numeric_field){snprintf(b,n,"%d_",f->numeric_value);return b;}
  if(field==KP_LABEL) {
    if(f->label_capture){snprintf(b,n,"%s_",f->label_text);return b;}
    return keymap_point_text(q)[0]?keymap_point_text(q):"none";
  }
  switch(field) {
    case KP_BIND:return keymap_binding_name(q->source,q->key,b,n);
    case KP_UP:case KP_LEFT:case KP_DOWN:case KP_RIGHT:return keymap_label(keymap_dpad_key(q,field-KP_UP),b,n);
    case KP_WALK_KEY:return q->walk_key?keymap_label(q->walk_key,b,n):"none";
    case KP_SUSPEND:return q->suspend_key?keymap_label(q->suspend_key,b,n):"none";
    case KP_CANCEL_KEY:return q->cancel_key?keymap_label(q->cancel_key,b,n):"none";
    case KP_END:return keymap_effective_hold(q)?"Hold":q->kind==KEYMAP_SWIPE?"Release":"Tap";
    case KP_DIRECTIONS:return !q->up_key||q->up_key==17?"W A S D":q->up_key==103?"Arrows":"Custom";
    case KP_CAPTURE:{const char *modes[]={"While held","Key toggles","Always on"};return modes[q->activation%3];}
    case KP_SKILL_MODE:{const char *modes[]={"On release","At once","Press again"};return modes[q->skill_mode%3];}
    case KP_ZOOM_TRIGGER:return q->activation==KEYMAP_ZOOM_CTRL?"Ctrl+scroll":"Scroll";
    case KP_ZOOM_CENTRE:return q->invert_y==KEYMAP_ZOOM_AT_SPOT?"This spot":"Pointer";
    case KP_INVERT:return q->invert_y?"On":"Off";case KP_DRAG:return q->drag_shot?"On":"Off";
    case KP_MORE:case KP_CLONE:return "";
  }
  snprintf(b,n,"%d%s",keymap_field_value(q,field),field==KP_DURATION||field==KP_RAMP?" ms":field==KP_REPEATS?"":"%");
  return b;
}
static int keymap_field_enabled(const struct keymap_overlay *f,int field) {
  if(field==KP_CAPTURE)return f->model.points[f->model.selected].activation||f->capture_status>0;
  if(field==KP_CLONE)return keymap_editor_can_clone(f);
  return 1;
}
/* The three settings people change most come first; "More..." lists the rest. */
static int keymap_popup_fields(const struct keymap_overlay *f,int *out) {
  static const int lead[][3]={
    {KP_BIND,KP_END,KP_DURATION},{KP_DIRECTIONS,KP_RADIUS,KP_WALK_KEY},{KP_BIND,KP_DURATION,KP_END},{KP_BIND,KP_DURATION,0},
    {KP_SKILL_MODE,KP_CANCEL_KEY,KP_SKILL_RADIUS},{KP_BIND,KP_REPEATS,KP_DURATION},{KP_BIND,0,0},{0,0,0},
    {KP_BIND,KP_SENSX,KP_INVERT},{KP_RADIUS,0,0},{KP_ZOOM_TRIGGER,KP_ZOOM_CENTRE,KP_SENSX}};
  int all[32],n=keymap_inspector_fields(f,all),count=0;
  if(f->model.selected<0||f->model.selected>=f->model.count)return 0;
  int kind=f->model.points[f->model.selected].kind;
  if(kind<0||kind>KEYMAP_ZOOM)return 0;
  for(int a=0;a<3;++a)for(int i=0;i<n;++i)if(all[i]==lead[kind][a])out[count++]=all[i];
  if(f->popup_more) {
    /* The label leads the long list: it is the one row every control has. */
    out[count++]=KP_LABEL;
    for(int i=0;i<n;++i){int first=all[i]==KP_LABEL;for(int a=0;a<3;++a)if(all[i]==lead[kind][a])first=1;if(!first)out[count++]=all[i];}
    out[count++]=KP_CLONE;
  }
  out[count++]=KP_MORE;
  return count;
}
struct keymap_popup { int rows,count,scroll,fields[40]; struct keymap_rect box,close,row[16]; };
/* Beside the control: right of it, else left, else below or above; always
 * inside the window and clear of the top bar. No popup in windows too small
 * for it - those keep the classic panel. */
static struct keymap_popup keymap_popup_layout(const struct keymap_overlay *f,int w,int h) {
  struct keymap_popup u={0};const struct keymap_model *m=&f->model;
  if(!f->popup_open||!keymap_modern(w,h)||m->selected<0||m->selected>=m->count)return u;
  u.count=keymap_popup_fields(f,u.fields);
  u.rows=(h-32-4-26-6)/24;
  if(u.rows>16)u.rows=16;
  if(u.rows>u.count)u.rows=u.count;
  u.scroll=f->popup_scroll<0?0:f->popup_scroll>u.count-u.rows?u.count-u.rows:f->popup_scroll;
  const struct keymap_point *q=&m->points[m->selected];
  int cx=(int)(((int64_t)q->nx*(w-1)+32767)/65535),cy=(int)(((int64_t)q->ny*(h-1)+32767)/65535);
  int pw=236,ph=26+u.rows*24+6,x=cx+48,y=cy-26,right=w;
  /* An open palette strip keeps its cells: the popup stays left of it. */
  if(!f->detached&&f->strip_open)right=keymap_strip_layout(f,w,h).box.x;
  if(x+pw>right-4)x=cx-48-pw;
  if(x<4) {
    /* No room on either side: centre it under the control, or above. */
    x=cx-pw/2;y=cy+46;
    if(y+ph>h-4)y=cy-46-ph;
  }
  if(x+pw>right-4)x=right-4-pw;
  if(x<4)x=4;
  if(y<32)y=32;
  if(y+ph>h-4)y=h-4-ph;
  u.box=(struct keymap_rect){x,y,pw,ph};
  u.close=(struct keymap_rect){x+pw-26,y+2,24,22};
  for(int i=0;i<u.rows;++i)u.row[i]=(struct keymap_rect){x+6,y+26+i*24,pw-12,22};
  return u;
}
/* Where in a row the click landed: its left arrow, its right arrow, or the middle. */
static int keymap_popup_delta(struct keymap_rect r,int field,int x) {
  int kind=keymap_field_widget(field);
  if(kind!=KW_STEPPER&&kind!=KW_NUMBER)return 0;
  return x>=r.x+r.w-110&&x<r.x+r.w-88?-1:x>=r.x+r.w-22?1:0;
}
static void keymap_editor_scroll_at(struct keymap_overlay *f,int delta,int on_panel) {
  int w=f->piece.width,h=f->piece.height,big=keymap_modern(w,h);
  if(big&&f->scheme_open&&!on_panel) {
    struct keymap_scheme_menu g=keymap_scheme_menu_layout(f,w,h);int limit=f->schemes.count-g.rows;
    f->scheme_scroll=g.scroll+delta;
    if(f->scheme_scroll>limit)f->scheme_scroll=limit;
    if(f->scheme_scroll<0)f->scheme_scroll=0;
    return;
  }
  if(big&&f->popup_open&&!on_panel) {
    struct keymap_popup u=keymap_popup_layout(f,w,h);
    if(u.box.w){int limit=u.count-u.rows;f->popup_scroll=u.scroll+delta;
      if(f->popup_scroll<0)f->popup_scroll=0;
      if(f->popup_scroll>limit)f->popup_scroll=limit;
      return;}
  }
  if(big&&!f->detached) {
    struct keymap_strip s=keymap_strip_layout(f,w,h);
    if(s.open){int limit=s.total-s.rows;f->palette_scroll=s.scroll+delta;
      if(f->palette_scroll<0)f->palette_scroll=0;
      if(f->palette_scroll>limit)f->palette_scroll=limit;}
    return;
  }
  struct keymap_layout l=keymap_controls_layout(f);
  int fields[32],count=f->type_open?keymap_palette_count(f):keymap_inspector_fields(f,fields);
  int *offset=f->type_open?&f->palette_scroll:&f->inspector_scroll;
  int limit=count-l.rows;if(limit<0)limit=0;*offset+=delta;if(*offset<0)*offset=0;if(*offset>limit)*offset=limit;
}
static void keymap_editor_scroll(struct keymap_overlay *f,int delta) {
  keymap_editor_scroll_at(f,delta,0);
}

/* 0 fine, 1 no key yet, 2 shares a key with another control. */
static int keymap_control_problem(const struct keymap_model *m,int index) {
  const struct keymap_point *q=&m->points[index];
  if(!q->key&&q->source!=KEYMAP_SOURCE_POINTER)return 1;
  int keys[8],n=keymap_key_reservations(q,keys);
  for(int i=0;i<m->count;++i)if(i!=index){
    const struct keymap_point *p=&m->points[i];
    if(q->key&&q->key==p->key&&q->source==p->source)return 2;
    int other[8],count=keymap_key_reservations(p,other);
    for(int a=0;a<n;++a)for(int b=0;b<count;++b)if(keys[a]==other[b])return 2;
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
  if(f->scheme_switch)return "Switching scheme...";
  if(f->confirm_discard)return "Unsaved changes: choose Discard or Keep editing";
  if(f->confirm_switch)return "Unsaved changes: Save them, Discard them, or Stay in this scheme";
  if(f->status[0]&&f->status_error)return f->status;
  if(m->error==1)return "That key is already used by another control";
  if(m->error==2)return "A control has no key or a value out of range";
  if(m->error==3)return "Could not save the controls. Try Save again.";
  if(f->numeric_capture)return "Type a number. Enter applies, Esc cancels.";
  if(f->label_capture)return "Type a name for this control (up to 12 characters). Enter applies, Esc cancels.";
  if(f->scheme_open)return "Pick the scheme to edit. Esc closes the list.";
  if(f->binding_capture&&q){
    if(f->capture_field==KP_BIND||!f->capture_field)snprintf(b,n,"Press a key or mouse button for this %s. Esc cancels.",keymap_control_name(q));
    else snprintf(b,n,"Press a key for %s. %sEsc cancels.",keymap_field_name(q,f->capture_field),
      f->capture_field==KP_WALK_KEY||f->capture_field==KP_SUSPEND||f->capture_field==KP_CANCEL_KEY?"Del clears it. ":"");
    return b;
  }
  if(f->help_open)return "Click anywhere or press a key to close Help";
  if(f->menu_open)return "Pick a control to add at this spot. Esc closes.";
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
/* Redesigned status line: a pill as wide as its text at the bottom left. An
 * empty profile shows the centred first-run lines instead. */
static struct keymap_rect keymap_status_rect(const struct keymap_overlay *f,int w,int h) {
  const struct keymap_model *m=&f->model;char b[128];
  if(!m->count&&!m->placing&&!m->error&&!f->status[0]&&!f->binding_capture&&!f->numeric_capture&&
     !f->save_pending&&!f->confirm_discard&&!f->menu_open&&!f->help_open&&
     !f->scheme_open&&!f->confirm_switch&&!f->scheme_switch)return (struct keymap_rect){0};
  const char *hint=keymap_editor_hint(f,b,sizeof(b));
  struct keymap_strip s=keymap_strip_layout(f,w,h);
  int room=(s.open&&s.box.y+s.box.h>h-44?s.box.x-4:w)-16,tw=keymap_text_width(hint,1)+14;
  if(tw<=room)return (struct keymap_rect){8,h-32,tw,24};
  return (struct keymap_rect){8,h-40,room,32};
}
/* Chrome under a canvas point outside the classic layout: 0 means the game.
 * Used for both the docked redesign and the canvas of detached tools. */
static int keymap_canvas_hit_at(const struct keymap_overlay *f,int w,int h,int x,int y) {
  int big=keymap_modern(w,h);
  if(!f->detached&&big&&f->help_open) {
    struct keymap_help s=keymap_help_layout(w,h);
    return keymap_contains(s.playback,x,y)?9:keymap_contains(s.visibility,x,y)?10:
      keymap_contains(s.less,x,y)?58:keymap_contains(s.more,x,y)?59:57;
  }
  if(!f->detached&&big&&f->scheme_open) {
    /* Modal like the palette: a row, the title that closes it, or away. */
    struct keymap_scheme_menu g=keymap_scheme_menu_layout(f,w,h);
    for(int i=0;i<g.rows;++i)if(keymap_contains(g.row[i],x,y))return 900+i+g.scroll;
    if(keymap_contains(keymap_bar_layout(f,w).scheme,x,y))return 39;
    return keymap_contains(g.box,x,y)?-1:921;
  }
  if(big&&f->menu_open) {
    struct keymap_menu g=keymap_menu_layout(w,h,f->menu_x,f->menu_y);
    for(int i=0;i<KEYMAP_PALETTE_ALL;++i)if(keymap_contains(keymap_menu_cell(&g,i),x,y))return 80+i;
    return keymap_contains(g.box,x,y)?-1:79;
  }
  if(f->detached){if(keymap_contains((struct keymap_rect){12,12,60,26},x,y))return 17;}
  else {
    struct keymap_bar b=keymap_bar_layout(f,w);
    struct keymap_rect r[]={b.save,b.cancel,b.help,b.test,b.redo,b.undo,b.reason};
    int id[]={2,5,36,14,12,11,37};
    for(int i=0;i<7;++i)if(keymap_contains(r[i],x,y))return id[i];
    if(big&&keymap_contains(b.scheme,x,y))return 39;
    if(keymap_contains(b.bar,x,y))return -1;
  }
  if(big) {
    struct keymap_popup u=keymap_popup_layout(f,w,h);
    if(keymap_contains(u.close,x,y))return 60;
    for(int i=0;i<u.rows;++i)if(keymap_contains(u.row[i],x,y))return 61+i;
    if(keymap_contains(u.box,x,y))return -1;
  }
  if(!f->detached) {
    struct keymap_strip s=keymap_strip_layout(f,w,h);
    if(keymap_contains(s.tab,x,y))return 38;
    for(int i=0;s.open&&i<KEYMAP_PALETTE_ALL;++i)if(keymap_contains(keymap_strip_cell(&s,i),x,y))return 40+i;
    if(keymap_contains(s.up,x,y))return 15;
    if(keymap_contains(s.down,x,y))return 16;
    if(keymap_contains(s.detach,x,y))return 17;
    if(keymap_contains(s.box,x,y))return -1;
    if(keymap_contains(keymap_status_rect(f,w,h),x,y))return -1;
  }
  return 0;
}
/* 1: the classic side panel (small windows), 2: the redesign, 0: the canvas
 * of detached tools, which keeps only Dock, the popup and the palette. */
static int keymap_canvas_mode(const struct keymap_overlay *f) {
  return f->detached?0:keymap_modern(f->piece.width,f->piece.height)?2:1;
}
static int keymap_chrome_hit(const struct keymap_overlay *f,int x,int y) {
  if(keymap_canvas_mode(f)==1)return keymap_ui_hit(keymap_layout(f->piece.width,f->piece.height,f->panel_hidden),x,y);
  return keymap_canvas_hit_at(f,f->piece.width,f->piece.height,x,y);
}

/* Palette glyphs, drawn from rings, lines and boxes in a 22 px cell. */
static void keymap_glyph(uint32_t *p,int w,int h,int cx,int cy,int tool,uint32_t c) {
  switch(tool) {
    case KEYMAP_BASIC:keymap_control_ring(p,w,h,cx,cy,9,c);keymap_control_ring(p,w,h,cx,cy,8,c);keymap_disc(p,w,h,cx,cy,3,c);break;
    case KT_HOLD:keymap_control_ring(p,w,h,cx,cy,9,c);keymap_control_ring(p,w,h,cx,cy,8,c);keymap_disc(p,w,h,cx,cy,6,c);break;
    case KEYMAP_REPEAT:keymap_control_ring(p,w,h,cx,cy,10,c);keymap_control_ring(p,w,h,cx,cy,6,c);keymap_control_ring(p,w,h,cx,cy,5,c);keymap_disc(p,w,h,cx,cy,2,c);break;
    case KEYMAP_DPAD:keymap_control_ring(p,w,h,cx,cy,10,c);
      keymap_box(p,w,h,(struct keymap_rect){cx-2,cy-7,4,5},0,c);keymap_box(p,w,h,(struct keymap_rect){cx-2,cy+3,4,5},0,c);
      keymap_box(p,w,h,(struct keymap_rect){cx-7,cy-2,5,4},0,c);keymap_box(p,w,h,(struct keymap_rect){cx+3,cy-2,5,4},0,c);break;
    case KEYMAP_LOOK:keymap_frame(p,w,h,(struct keymap_rect){cx-10,cy-7,21,15},2,c);keymap_disc(p,w,h,cx,cy,2,c);
      keymap_line(p,w,h,cx-6,cy,cx-4,cy,1,c);keymap_line(p,w,h,cx+4,cy,cx+6,cy,1,c);break;
    case KT_SHOOT:keymap_control_ring(p,w,h,cx,cy,6,c);keymap_control_ring(p,w,h,cx,cy,5,c);
      keymap_line(p,w,h,cx-10,cy,cx-3,cy,1,c);keymap_line(p,w,h,cx+3,cy,cx+10,cy,1,c);
      keymap_line(p,w,h,cx,cy-10,cx,cy-3,1,c);keymap_line(p,w,h,cx,cy+3,cx,cy+10,1,c);break;
    case KEYMAP_SKILL:keymap_control_ring(p,w,h,cx-4,cy+3,6,c);keymap_control_ring(p,w,h,cx-4,cy+3,5,c);
      keymap_line(p,w,h,cx,cy-1,cx+7,cy-8,2,c);keymap_box(p,w,h,(struct keymap_rect){cx+6,cy-10,5,5},0,c);break;
    case KEYMAP_SWIPE:keymap_disc(p,w,h,cx-8,cy,3,c);keymap_line(p,w,h,cx-5,cy-1,cx+8,cy-1,2,c);
      keymap_line(p,w,h,cx+4,cy-5,cx+8,cy-1,2,c);keymap_line(p,w,h,cx+4,cy+3,cx+8,cy-1,2,c);break;
    case KEYMAP_ZOOM:keymap_disc(p,w,h,cx-7,cy+6,3,c);keymap_disc(p,w,h,cx+7,cy-6,3,c);
      keymap_line(p,w,h,cx-3,cy+2,cx+3,cy-3,1,c);keymap_line(p,w,h,cx-9,cy-8,cx-3,cy-8,1,c);keymap_line(p,w,h,cx-6,cy-11,cx-6,cy-5,1,c);break;
    case KEYMAP_MACRO:keymap_box(p,w,h,(struct keymap_rect){cx-10,cy+3,6,6},1,c);keymap_box(p,w,h,(struct keymap_rect){cx-3,cy-3,6,6},1,c);
      keymap_box(p,w,h,(struct keymap_rect){cx+4,cy-9,6,6},1,c);break;
    case KEYMAP_AIM:keymap_control_ring(p,w,h,cx,cy,9,c);keymap_line(p,w,h,cx-9,cy,cx+9,cy,1,c);keymap_line(p,w,h,cx,cy-9,cx,cy+9,1,c);break;
    case KEYMAP_MOUSE_TOUCH:keymap_line(p,w,h,cx-5,cy-9,cx-5,cy+6,2,c);keymap_line(p,w,h,cx-5,cy-9,cx+6,cy+2,2,c);
      keymap_line(p,w,h,cx-5,cy+6,cx-1,cy+2,2,c);keymap_line(p,w,h,cx-1,cy+2,cx+6,cy+2,2,c);keymap_line(p,w,h,cx,cy+3,cx+3,cy+9,2,c);break;
    case KEYMAP_WALK:keymap_frame(p,w,h,(struct keymap_rect){cx-7,cy-10,14,20},2,c);keymap_box(p,w,h,(struct keymap_rect){cx,cy-10,7,9},0,c);
      keymap_line(p,w,h,cx-7,cy-2,cx+6,cy-2,1,c);break;
    default:keymap_control_ring(p,w,h,cx-5,cy+2,6,c);keymap_control_ring(p,w,h,cx+5,cy+2,6,c);
      keymap_line(p,w,h,cx-2,cy-9,cx+2,cy-9,2,c);keymap_line(p,w,h,cx,cy-11,cx,cy-7,2,c);
  }
}
/* A palette cell: glyph above, name below on one line or two. */
static void keymap_cell_paint(uint32_t *p,int w,int h,struct keymap_rect r,int tool,int active) {
  if(r.w<=0)return;
  const char *name=keymap_tool_short(tool);char first[32];int cut=0,room=r.w-4;
  keymap_box(p,w,h,r,5,active?0xff167cbb:0xff293748);
  keymap_glyph(p,w,h,r.x+r.w/2,r.y+13,tool,active?0xffffffff:0xff8cdbff);
  if(keymap_text_width(name,1)>room)
    for(int i=0;name[i]&&i<(int)sizeof(first)-1;++i) {
      first[i]=name[i];first[i+1]=0;
      if(name[i+1]!=' ')continue;
      if(keymap_text_width(first,1)>room)break;
      cut=i+1;
    }
  if(!cut){keymap_text_centre(p,w,h,r.x+r.w-1,r.x+r.w/2,r.y+29,name,0xffedf6ff,1);return;}
  first[cut]=0;
  keymap_text_centre(p,w,h,r.x+r.w-1,r.x+r.w/2,r.y+24,first,0xffedf6ff,1);
  keymap_text_centre(p,w,h,r.x+r.w-1,r.x+r.w/2,r.y+35,name+cut+1,0xffedf6ff,1);
}
static void keymap_square(uint32_t *p,int w,int h,int x,int y) {
  keymap_box(p,w,h,(struct keymap_rect){x-5,y-5,10,10},0,0xff0d1620);
  keymap_box(p,w,h,(struct keymap_rect){x-4,y-4,8,8},0,0xffeaf6ff);
}
static void keymap_cross(uint32_t *p,int w,int h,int cx,int cy,int r,uint32_t color) {
  keymap_line(p,w,h,cx-r,cy-r,cx+r-1,cy+r-1,2,color);keymap_line(p,w,h,cx-r,cy+r-1,cx+r-1,cy-r,2,color);
}
static void keymap_gear(uint32_t *p,int w,int h,int cx,int cy,uint32_t color,uint32_t hole) {
  static const int tx[]={0,5,7,5,0,-5,-7,-5},ty[]={-7,-5,0,5,7,5,0,-5};
  for(int k=0;k<8;++k)keymap_box(p,w,h,(struct keymap_rect){cx+tx[k]-1,cy+ty[k]-1,3,3},0,color);
  keymap_disc(p,w,h,cx,cy,5,color);keymap_disc(p,w,h,cx,cy,2,hole);
}
/* One control on the canvas. The selected one carries its own tools: a
 * thicker ring, a delete box, a settings gear and square resize handles. */
static void keymap_marker_paint(uint32_t *p,int w,int h,const struct keymap_overlay *f,int i,int gear) {
  const struct keymap_model *m=&f->model;const struct keymap_point *q=&m->points[i];
  int cx=(int)(((int64_t)q->nx*(w-1)+32767)/65535),cy=(int)(((int64_t)q->ny*(h-1)+32767)/65535);
  int chosen=i==m->selected,state=keymap_control_problem(m,i);
  if((chosen&&m->error==1)||f->problem==i+1)state=2;
  uint32_t line=0xff32b8f5;
  if(q->kind==KEYMAP_LOOK) {
    int left=(int)((int64_t)(q->nx-q->look_width)*(w-1)/65535),top=(int)((int64_t)(q->ny-q->look_height)*(h-1)/65535);
    int right=(int)((int64_t)(q->nx+q->look_width)*(w-1)/65535),bottom=(int)((int64_t)(q->ny+q->look_height)*(h-1)/65535);
    keymap_frame(p,w,h,(struct keymap_rect){left,top,right-left+2,bottom-top+2},2,line);
  }
  if(q->kind==KEYMAP_SKILL&&q->radius)keymap_control_ring(p,w,h,cx,cy,keymap_radius_pixels(q,w,h),0xff7ad2c6);
  if(q->kind==KEYMAP_WALK)keymap_control_ring(p,w,h,cx,cy,keymap_radius_pixels(q,w,h),line);
  if(q->kind==KEYMAP_SKILL&&q->cancel_key){
    int xx=(int)((int64_t)q->cancel_x*(w-1)/65535),yy=(int)((int64_t)q->cancel_y*(h-1)/65535);
    keymap_box(p,w,h,(struct keymap_rect){xx-11,yy-11,22,22},5,0xff8d3349);
    keymap_text_scaled(p,w,h,xx-keymap_text_width("C",1)/2,yy-4,"C",0xfff6dce2,1);
    keymap_text_scaled(p,w,h,xx-keymap_text_width("Cancel",1)/2,yy+13,"Cancel",0xfff0a8b6,1);
  }
  if(q->kind==KEYMAP_DPAD){
    int r=keymap_radius_pixels(q,w,h),inner=r*5/8<40&&r>52?40:r*5/8,dx[]={0,-inner,0,inner},dy[]={-inner,0,inner,0};
    for(int yy=-r;yy<=r;++yy)for(int xx=-r;xx<=r;++xx){int d=xx*xx+yy*yy;
      if(d<r*r&&(r<2||d>(r-2)*(r-2)))keymap_dot(p,w,h,cx+xx,cy+yy,line);}
    for(int d=0;d<4;++d){char b[20];const char *text=keymap_label(keymap_dpad_key(q,d),b,sizeof(b));keymap_text_scaled(p,w,h,cx+dx[d]-keymap_text_width(text,1)/2,cy+dy[d]-4,text,0xffc4e9ff,1);}
  }
  if(q->kind==KEYMAP_SWIPE||q->kind==KEYMAP_SKILL||q->kind==KEYMAP_AIM||q->kind==KEYMAP_MACRO){
    int hx=(int)((int64_t)q->ex*(w-1)/65535),hy=(int)((int64_t)q->ey*(h-1)/65535);
    keymap_line(p,w,h,cx,cy,hx,hy,1,line);
    keymap_box(p,w,h,(struct keymap_rect){hx-10,hy-10,20,20},4,0xffa8edff);
    const char *mark=q->kind==KEYMAP_SWIPE?">":"E";
    keymap_text_scaled(p,w,h,hx-keymap_text_width(mark,1)/2,hy-4,mark,0xff172331,1);
  }
  /* Ring: thicker when selected, dashed amber without a key, red on a clash. */
  int fill=chosen?24:25,outer=chosen?29:28;
  uint32_t ring=state==2?0xffff5a5a:state==1?0xffffc266:chosen?0xffa8edff:line;
  for (int y = -outer; y <= outer; ++y)
    for (int x = -outer; x <= outer; ++x) {
      int d = x * x + y * y;
      if (d > outer * outer) continue;
      if (d <= fill * fill) keymap_dot(p,w,h,cx+x,cy+y,chosen ? 0xdd163751 : 0xc0142233);
      else if (state!=1||((x<0?-x:x)+(y<0?-y:y))/5%2) keymap_dot(p,w,h,cx+x,cy+y,ring);
    }
  char key[20],cut[24],shown[24];
  int waiting=f->binding_capture&&chosen;
  const char *second=0,*label = state==1?"?":keymap_ring_key(q, key, sizeof(key), &second);
  int scale = keymap_text_width(label,2)>36?1:2;
  if(scale==1)label=keymap_fit_text(label,1,48,cut,sizeof(cut));
  /* Key above, caption below: both lines clear of the ring and the gear box. */
  if(!waiting)keymap_text_scaled(p, w, h, cx-keymap_text_width(label,scale)/2, cy - (scale==2?13:10),
                     label, state==1?0xffffc266:0xfff3faff, scale);
  /* Under the key: the control's own label when it has one, else what kind
   * of control it is. Either is cut to stay inside the ring; the popup title
   * carries the full name. */
  const char *own=keymap_point_text(q),*caption=own[0]?own:second?second:keymap_control_name(q);
  if(!own[0]&&keymap_text_width(caption,1)>40)
    caption=q->kind==KEYMAP_LOOK?"Camera":q->kind==KEYMAP_REPEAT?"Repeat":q->kind==KEYMAP_AIM?"Aim":
            q->kind==KEYMAP_MOUSE_TOUCH?"Mouse":q->kind==KEYMAP_WALK?"Move":caption;
  caption=keymap_fit_text(caption,1,40,shown,sizeof(shown));
  if(!waiting)keymap_text_scaled(p,w,h,cx-keymap_text_width(caption,1)/2,cy+5,caption,own[0]?0xffe4f5ff:0xff8cdbff,1);
  if(chosen) {
    int xs[4],ys[4];
    if(keymap_handles(q,w,h,xs,ys))for(int k=0;k<4;++k)keymap_square(p,w,h,xs[k],ys[k]);
    struct keymap_rect x_box=keymap_affordance(w,h,cx,cy,0),gear_box=keymap_affordance(w,h,cx,cy,1);
    keymap_box(p,w,h,(struct keymap_rect){x_box.x+1,x_box.y+1,22,22},5,0xff8d3349);
    keymap_cross(p,w,h,x_box.x+12,x_box.y+12,5,0xffffffff);
    if(gear) {
      keymap_box(p,w,h,(struct keymap_rect){gear_box.x+1,gear_box.y+1,22,22},5,f->popup_open?0xff167cbb:0xff2a4257);
      keymap_gear(p,w,h,gear_box.x+12,gear_box.y+12,0xffeaf6ff,f->popup_open?0xff167cbb:0xff2a4257);
    }
  }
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
static void keymap_popup_row_paint(uint32_t *p,int w,int h,struct keymap_rect r,const struct keymap_overlay *f,int field) {
  const struct keymap_point *q=&f->model.points[f->model.selected];char b[48];
  int kind=keymap_field_widget(field),enabled=keymap_field_enabled(f,field),ty=r.y+(r.h-10)/2;
  uint32_t ink=enabled?0xffedf6ff:0xff8191a4;
  const char *name=keymap_popup_name(f,q,field),*value=keymap_popup_value(f,q,field,b,sizeof(b));
  if(kind==KW_ACTION) {
    keymap_box(p,w,h,r,4,0xff223040);
    keymap_text_centre(p,w,h,r.x+r.w-4,r.x+r.w/2,ty,name,field==KP_MORE?0xff93d9ff:ink,1);
    return;
  }
  struct keymap_rect v={r.x+r.w-110,r.y+1,110,r.h-2};
  keymap_text_scaled_clipped(p,w,h,v.x-4,r.x+4,ty,name,0xffc9d6e2,1);
  if(kind==KW_KEY) {
    int typing=f->label_capture&&field==KP_LABEL,waiting=typing||(f->binding_capture&&field==f->capture_field);
    char fitted[48];
    /* Text wider than its box: while typing its end stays in view. */
    if(typing)while(*value&&keymap_text_width(value,1)>v.w-8)++value;
    else value=keymap_fit_text(value,1,v.w-8,fitted,sizeof(fitted));
    keymap_box(p,w,h,v,4,waiting?0xff167cbb:0xff293748);
    keymap_text_centre(p,w,h,v.x+v.w-3,v.x+v.w/2,ty,value,ink,1);
  } else if(kind==KW_TOGGLE) {
    int on=value[1]=='n';
    struct keymap_rect pill={r.x+r.w-36,r.y+4,34,r.h-8};
    keymap_box(p,w,h,pill,pill.h/2,on?0xff167cbb:0xff3a4656);
    keymap_disc(p,w,h,on?pill.x+pill.w-pill.h/2-1:pill.x+pill.h/2,pill.y+pill.h/2,pill.h/2-2,0xffedf6ff);
    keymap_text_scaled_clipped(p,w,h,pill.x-4,pill.x-28,ty,value,ink,1);
  } else {
    int typing=f->numeric_capture&&field==f->numeric_field;
    keymap_box(p,w,h,(struct keymap_rect){v.x,v.y,22,v.h},4,0xff293748);
    keymap_box(p,w,h,(struct keymap_rect){v.x+88,v.y,22,v.h},4,0xff293748);
    keymap_text_centre(p,w,h,w,v.x+11,ty,kind==KW_NUMBER?"-":"<",ink,1);
    keymap_text_centre(p,w,h,w,v.x+99,ty,kind==KW_NUMBER?"+":">",ink,1);
    if(kind==KW_NUMBER)keymap_box(p,w,h,(struct keymap_rect){v.x+24,v.y,62,v.h},4,typing?0xff167cbb:0xff141d28);
    keymap_text_centre(p,w,h,v.x+86,v.x+55,ty,value,ink,1);
  }
}
static void keymap_popup_paint(uint32_t *p,int w,int h,const struct keymap_overlay *f) {
  struct keymap_popup u=keymap_popup_layout(f,w,h);char title[72];
  if(!u.box.w||(f->dragging&&f->drag_moved))return;
  keymap_box(p,w,h,(struct keymap_rect){u.box.x-1,u.box.y-1,u.box.w+2,u.box.h+2},9,0xff4b6076);
  keymap_box(p,w,h,u.box,8,0xfa1c2835);
  if(u.count>u.rows)snprintf(title,sizeof(title),"%s settings  (%d-%d of %d, scroll)",keymap_control_name(&f->model.points[f->model.selected]),u.scroll+1,u.scroll+u.rows,u.count);
  else snprintf(title,sizeof(title),"%s settings",keymap_control_name(&f->model.points[f->model.selected]));
  keymap_text_scaled_clipped(p,w,h,u.close.x-4,u.box.x+10,u.box.y+8,title,0xff93d9ff,1);
  keymap_cross(p,w,h,u.close.x+12,u.close.y+11,4,0xffc9d6e2);
  for(int i=0;i<u.rows;++i)keymap_popup_row_paint(p,w,h,u.row[i],f,u.fields[i+u.scroll]);
}
static void keymap_menu_paint(uint32_t *p,int w,int h,const struct keymap_overlay *f) {
  struct keymap_menu g=keymap_menu_layout(w,h,f->menu_x,f->menu_y);
  /* A small cross marks the spot the new control will land on. */
  keymap_line(p,w,h,f->menu_x-6,f->menu_y,f->menu_x+6,f->menu_y,2,0xffa8edff);
  keymap_line(p,w,h,f->menu_x,f->menu_y-6,f->menu_x,f->menu_y+6,2,0xffa8edff);
  keymap_box(p,w,h,(struct keymap_rect){g.box.x-1,g.box.y-1,g.box.w+2,g.box.h+2},9,0xff4b6076);
  keymap_box(p,w,h,g.box,8,0xfa19232f);
  for(int i=0;i<KEYMAP_PALETTE_ALL;++i)keymap_cell_paint(p,w,h,keymap_menu_cell(&g,i),keymap_palette_all[i],0);
}
static void keymap_help_paint(uint32_t *p,int w,int h,const struct keymap_overlay *f) {
  static const char *rows[][2]={
    {"Double-click the game","Add a Tap there"},{"Right-click the game","Pick any control to add there"},
    {"Add (top right)","Open the list of controls"},{"Drag a control","Move it; its squares resize it"},
    {"Click its key","Change the key"},{"Gear or right-click","Open its settings"},
    {"x box or Del","Delete it"},{"Ctrl + drag","Copy it"},
    {"Backspace or Ctrl+Z","Undo"},{"Ctrl+Y","Redo"},
    {"F6","Change the control type"},{"F7","End point at the mouse pointer"},
    {"F3 / F4","Controls / markers on or off"},{"Esc or F2","Leave the editor"},
    {"Ctrl+Shift+Q","Next scheme, while playing"}};
  struct keymap_help s=keymap_help_layout(w,h);
  int split=s.box.w>=360?s.box.x+142:s.box.x+128,clip=s.box.x+s.box.w-8;
  keymap_box(p,w,h,(struct keymap_rect){s.box.x-1,s.box.y-1,s.box.w+2,s.box.h+2},9,0xff4b6076);
  keymap_box(p,w,h,s.box,8,0xfc19232f);
  keymap_text_scaled_clipped(p,w,h,clip,s.box.x+12,s.box.y+9,"Shortcuts",0xffedf6ff,2);
  for(int i=0;i<15;++i) {
    int y=s.box.y+34+i*15;
    if(y+12>s.less.y-4)break;
    keymap_text_scaled_clipped(p,w,h,split-6,s.box.x+12,y,rows[i][0],0xff93d9ff,1);
    keymap_text_scaled_clipped(p,w,h,clip,split,y,rows[i][1],0xffdce7f1,1);
  }
  /* Key hints: - 60% +, and what a marker then looks like over a game. */
  int percent=keymap_model_hint_opacity(&f->model);char value[8];
  snprintf(value,sizeof(value),"%d%%",percent);
  keymap_text_scaled_clipped(p,w,h,s.less.x-6,s.box.x+12,s.less.y+8,"Key hints while playing",0xffc9d6e2,1);
  keymap_small_button(p,w,h,s.less,"-",0,percent>KEYMAP_HINT_OPACITY_MIN);
  keymap_box(p,w,h,s.value,4,0xff141d28);
  keymap_text_centre(p,w,h,s.value.x+s.value.w,s.value.x+s.value.w/2,s.value.y+8,value,0xffedf6ff,1);
  keymap_small_button(p,w,h,s.more,"+",0,percent<KEYMAP_HINT_OPACITY_DEFAULT);
  for(int y=0;y<s.sample.h;++y)for(int x=0;x<s.sample.w;++x) {
    int dx=x-s.sample.w/2,dy=y-s.sample.h/2,d=dx*dx+dy*dy;
    uint32_t ground=x<s.sample.w/2?0xffa9c58d:0xff1b2733,hint=d>12*12?0:d>=10*10?0x70355c70:0x1806080c;
    keymap_dot(p,w,h,s.sample.x+x,s.sample.y+y,keymap_over(ground,keymap_hint_pixel(hint,percent)));
  }
  keymap_text_centre(p,w,h,w,s.sample.x+s.sample.w/2,s.sample.y+8,"W",keymap_hint_pixel(0x90909090,percent),1);
  keymap_ui_button(p,w,h,s.playback,f->disabled?"Controls: off (F3)":"Controls: on (F3)",!f->disabled,1);
  keymap_ui_button(p,w,h,s.visibility,f->hints_hidden?"Markers: off (F4)":"Markers: on (F4)",!f->hints_hidden,1);
}
static void keymap_scheme_menu_paint(uint32_t *p,int w,int h,const struct keymap_overlay *f) {
  struct keymap_scheme_menu g=keymap_scheme_menu_layout(f,w,h);
  if(!g.box.w)return;
  keymap_box(p,w,h,(struct keymap_rect){g.box.x-1,g.box.y-1,g.box.w+2,g.box.h+2},9,0xff4b6076);
  keymap_box(p,w,h,g.box,8,0xfa19232f);
  for(int i=0;i<g.rows;++i) {
    int index=i+g.scroll,current=index==f->schemes.selected;
    keymap_box(p,w,h,g.row[i],4,current?0xff167cbb:0xff293748);
    char fitted[KEYMAP_SCHEME_NAME_SIZE];
    keymap_text_scaled_clipped(p,w,h,g.row[i].x+g.row[i].w-4,g.row[i].x+8,g.row[i].y+6,
      keymap_fit_text(f->schemes.name[index],1,g.row[i].w-(current?64:16),fitted,sizeof(fitted)),0xffedf6ff,1);
    if(current)keymap_text_scaled_clipped(p,w,h,g.row[i].x+g.row[i].w-4,g.row[i].x+g.row[i].w-46,g.row[i].y+6,"editing",0xffcfeaff,1);
  }
  keymap_text_scaled_clipped(p,w,h,g.note.x+g.note.w-4,g.note.x+4,g.note.y+4,
    f->schemes.count>g.rows?"Scroll for more schemes":"Add or rename schemes in AnvilDroid",0xffa8bed4,1);
}
/* The redesigned docked chrome: top bar, palette strip, status pill. */
static void keymap_modern_paint(uint32_t *p,int w,int h,const struct keymap_overlay *f,const char *hint,uint32_t tone,uint32_t ink) {
  const struct keymap_model *m=&f->model;char text[96];
  if(!m->count&&!m->placing&&!f->menu_open&&!f->help_open&&!f->confirm_discard) {
    /* First run: three lines in the middle say how to begin. */
    static const char *lines[]={"Double-click a game button to add a key","Right-click for more controls","Click Save when done"};
    int bw=keymap_text_width(lines[0],2)+40;if(bw>w-24)bw=w-24;
    struct keymap_rect box={(w-bw)/2,(h-86)/2,bw,86};
    keymap_box(p,w,h,box,8,0xd0101820);
    for(int i=0;i<3;++i)keymap_text_centre(p,w,h,box.x+box.w-8,w/2,box.y+14+i*22,lines[i],i?0xffc9d6e2:0xffffffff,2);
  }
  struct keymap_bar b=keymap_bar_layout(f,w);
  int blame=keymap_save_problem(m,text,sizeof(text));
  keymap_box(p,w,h,b.bar,0,0xf2141d28);
  keymap_box(p,w,h,(struct keymap_rect){0,28,w,1},0,0xff2c3b4d);
  if(b.reason.w) {
    keymap_box(p,w,h,b.reason,5,0xff603443);
    keymap_text_scaled_clipped(p,w,h,b.reason.x+b.reason.w-6,b.reason.x+8,b.reason.y+6,text,0xffffc9bd,1);
  }
  if(b.scheme.w) {
    /* A button: the name, and a small arrow that says it opens a list. */
    int ax=b.scheme.x+b.scheme.w-14,ay=b.scheme.y+9;
    keymap_box(p,w,h,b.scheme,5,f->scheme_open?0xff167cbb:0xff223040);
    char fitted[64];
    keymap_text_scaled_clipped(p,w,h,ax-4,b.scheme.x+8,b.scheme.y+6,
      keymap_fit_text(keymap_bar_title(f,text,sizeof(text)),1,ax-4-b.scheme.x-8,fitted,sizeof(fitted)),0xffedf6ff,1);
    keymap_line(p,w,h,ax,ay,ax+3,ay+3,2,0xffc9d6e2);keymap_line(p,w,h,ax+3,ay+3,ax+6,ay,2,0xffc9d6e2);
  } else if(b.title.w) {
    keymap_text_scaled_clipped(p,w,h,b.title.x+b.title.w,b.title.x,b.title.y+6,keymap_bar_title(f,text,sizeof(text)),0xffc9d6e2,1);
  }
  keymap_small_button(p,w,h,b.undo,"Undo",0,f->history_index>0);
  keymap_small_button(p,w,h,b.redo,"Redo",0,f->history_index+1<f->history_count);
  keymap_small_button(p,w,h,b.test,"Try",0,keymap_valid(m,1));
  keymap_small_button(p,w,h,b.help,"Help",f->help_open,1);
  keymap_small_button(p,w,h,b.cancel,"Cancel",0,!f->save_pending);
  keymap_small_button(p,w,h,b.save,keymap_editor_dirty(f)?"Save*":"Save",!blame,!blame&&!f->save_pending);
  struct keymap_strip s=keymap_strip_layout(f,w,h);
  if(!s.open)keymap_ui_button(p,w,h,s.tab,"+ Add",1,1);
  else {
    keymap_box(p,w,h,s.box,8,0xf419232f);
    keymap_text_scaled_clipped(p,w,h,s.tab.x-4,s.box.x+8,s.box.y+9,s.cols>1?"Add a control":"Add",0xff93d9ff,1);
    keymap_small_button(p,w,h,s.tab,">",0,1);
    for(int i=0;i<KEYMAP_PALETTE_ALL;++i)
      keymap_cell_paint(p,w,h,keymap_strip_cell(&s,i),keymap_palette_all[i],m->placing&&f->placement_kind==keymap_palette_all[i]);
    keymap_small_button(p,w,h,s.up,"Up",0,s.scroll>0);
    keymap_small_button(p,w,h,s.down,"Down",0,s.scroll<s.total-s.rows);
    keymap_small_button(p,w,h,s.detach,"Detach",0,1);
  }
  struct keymap_rect status=keymap_status_rect(f,w,h);
  if(status.w){keymap_box(p,w,h,status,5,tone);keymap_status_paint(p,w,h,status,hint,ink);}
  /* A control that sits under the top bar is drawn over it, so it can be
   * seen and picked up again. */
  for(int i=0;i<m->count;++i)
    if((int)(((int64_t)m->points[i].ny*(h-1)+32767)/65535)<34)keymap_marker_paint(p,w,h,f,i,1);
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
  /* The tools window always keeps the classic panel; so do small windows. */
  int big=!f->panel_paint&&keymap_modern(w,h),mode=f->panel_paint?1:f->detached?0:big?2:1;
  if(!f->panel_paint) {
    for(int i=0;i<m->count;++i)if(i!=m->selected)keymap_marker_paint(p,w,h,f,i,big);
    if(m->selected>=0&&m->selected<m->count)keymap_marker_paint(p,w,h,f,m->selected,big);
  }
  /* Ghost of the control about to be placed, under the pointer. */
  int over_chrome=mode==1?keymap_ui_hit(l,f->pointer_x,f->pointer_y):keymap_canvas_hit_at(f,w,h,f->pointer_x,f->pointer_y);
  if(!f->panel_paint&&m->placing&&f->pointer_valid&&!over_chrome) {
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
  int alert=m->error||(f->status[0]&&f->status_error),prompt=f->binding_capture||f->numeric_capture||f->label_capture||m->placing;
  uint32_t bar=alert?0xff603443:prompt?0xff174f78:0xee172331,ink=alert?0xffffad99:prompt?0xfff3faff:0xff89d5ff;
  struct keymap_rect wide={8,h-34,w-16,26};
  if(mode==0){
    keymap_ui_button(p,w,h,(struct keymap_rect){12,12,60,26},"Dock",0,1);
    if(prompt||alert||f->status[0]){keymap_box(p,w,h,wide,5,bar);keymap_text_scaled_clipped(p,w,h,w-16,16,h-26,hint,ink,1);}
  } else if(keymap_panel_lifted(f)) {
    keymap_box(p,w,h,wide,5,0xff174f78);
    keymap_text_scaled_clipped(p,w,h,w-16,16,h-26,"Drop the control where the game's button is",0xfff3faff,1);
    return;
  } else if(mode==2) {
    keymap_modern_paint(p,w,h,f,hint,bar,ink);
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
  if(big) {
    keymap_popup_paint(p,w,h,f);
    if(f->menu_open)keymap_menu_paint(p,w,h,f);
    if(mode==2&&f->help_open)keymap_help_paint(p,w,h,f);
    if(mode==2&&f->scheme_open)keymap_scheme_menu_paint(p,w,h,f);
  }
  if(f->confirm_switch){
    struct keymap_switch_confirm c=keymap_switch_confirm_layout(w,h);
    keymap_box(p,w,h,(struct keymap_rect){c.box.x-1,c.box.y-1,c.box.w+2,c.box.h+2},9,0xff4b6076);
    keymap_box(p,w,h,c.box,8,0xff1c2835);
    const char *question="Save changes before switching?";
    int scale=keymap_text_width(question,2)+16<=c.box.w?2:1;
    keymap_text_scaled_clipped(p,w,h,c.box.x+c.box.w-6,c.box.x+(c.box.w-keymap_text_width(question,scale))/2,c.box.y+11,question,0xffedf6ff,scale);
    keymap_ui_button(p,w,h,c.save,"Save",1,1);
    int size=keymap_text_width("Discard",2)+12<=c.discard.w?2:1;
    keymap_box(p,w,h,c.discard,6,0xff8d3349);
    keymap_text_scaled_clipped(p,w,h,c.discard.x+c.discard.w-4,c.discard.x+(c.discard.w-keymap_text_width("Discard",size))/2,c.discard.y+(size==2?8:9),"Discard",0xffffffff,size);
    keymap_ui_button(p,w,h,c.keep,"Stay",0,1);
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
