/* Android 13 / x86_64 HIDL name adapter. Only changes layer metadata; buffers,
 * fences, viewport geometry and rendering remain owned by the original HWC.
 * No HWC or libc++ object layouts are inspected. HIDL strings are accessed and
 * constructed through libhidlbase's exported methods, in overallocated storage.
 * Return<Error> is nontrivial: the x86_64 ABI passes its result storage first.
 * The original method constructs that result directly; we never inspect it.
 */
#define MEDIA_LAYER_METHOD "_ZN6vendor8waydroid7display4V1_214implementation15WaydroidDisplay12setLayerNameEjRKN7android8hardware11hidl_stringE"
/* Newer vendor images implement display@1.3; the method is otherwise the same. */
#define MEDIA_LAYER_METHOD_1_3 "_ZN6vendor8waydroid7display4V1_314implementation15WaydroidDisplay12setLayerNameEjRKN7android8hardware11hidl_stringE"
static void *(*media_layer_original)(void *,void *,uint32_t,const void *);
static void *(*media_layer_original_1_3)(void *,void *,uint32_t,const void *);
static const char *(*media_string_data)(const void *);
static unsigned long (*media_string_size)(const void *);
static void (*media_string_create)(void *,const char *);
static void (*media_string_destroy)(void *);
static int media_layer_symbols_checked;
static int media_layer_reported_tasks[128],media_layer_reported_next;
static int profile_name(const char *name,int package);
static int media_layer_first_report(int task) {
  for(unsigned i=0;i<sizeof(media_layer_reported_tasks)/sizeof(media_layer_reported_tasks[0]);++i)
    if(media_layer_reported_tasks[i]==task)return 0;
  /* Bound diagnostics to the task snapshot's maximum working set. A single
   * last-task marker would spam logs as different apps alternate frames. */
  media_layer_reported_tasks[media_layer_reported_next]=task;
  media_layer_reported_next=(media_layer_reported_next+1)%128;
  return 1;
}

static int media_layer_name(const char *name,unsigned long length,char *out,size_t capacity) {
  /* Raw package/component BLAST layers need a task identity regardless of
   * app. Bound the HIDL bytes before string operations; never guess between
   * multiple visible tasks or rewrite already tagged/system layers. */
  if(!name||!out||!capacity||!length||length>1024)return 0;
  char raw[1025],package[241];
  for(unsigned long i=0;i<length;++i) {
    if(!name[i])return 0;
    raw[i]=name[i];
  }
  raw[length]=0;
  /* Android 17 apps create their own window surface, named "VRI-<title>#id".
   * It never passes the window manager code that tags a surface with its
   * task, so the HWC would not treat it as an app window. */
  int client_surface=!strncmp(raw,"VRI-",4);
  if(client_surface)for(unsigned long i=4;i<=length;++i)raw[i-4]=raw[i];
  char *slash=strchr(raw,'/');
  if(!slash||slash==raw||(size_t)(slash-raw)>=sizeof(package))return 0;
  if(client_surface) {
    const char *hash=strrchr(slash+1,'#');
    if(!hash||hash==slash+1||hash[1]<'0'||hash[1]>'9')return 0;
  } else {
    const char *blast=strstr(slash+1,"(BLAST)#");
    if(!blast||blast==slash+1||blast[8]<'0'||blast[8]>'9')return 0;
  }
  for(size_t i=0;i<(size_t)(slash-raw);++i)package[i]=raw[i];
  package[slash-raw]=0;
  if(!profile_name(package,1)||!strcmp(package,"android")||
     !strcmp(package,"com.android.systemui")||!strcmp(package,"com.android.launcher3"))return 0;
  int id=0;
  for(int i=0;i<task_count;++i)if(!strcmp(tasks[i].package,package)) {
    if(tasks[i].id<=0||id)return 0;
    id=tasks[i].id;
  }
  if(!id)return 0;
  int n=snprintf(out,capacity,"TID:%d#%s",id,raw);
  return n>0&&(size_t)n<capacity?id:0;
}

/* SurfaceFlinger sends each name with its Z index and only when the name at
 * that index changes. A task's own layer ("Task=<id>#n") sits directly below
 * its windows, so the nearest one underneath names the task exactly. The task
 * snapshot cannot: it lags behind launches and trampoline activities. */
enum { MEDIA_Z_OTHER, MEDIA_Z_TASK, MEDIA_Z_CLIENT };
static struct { unsigned char kind; int id; } media_z[256];
/* Set once this image names app windows the Android 17 way. Such images keep
 * a one-pixel task caption (see native/window-caption-overlay). */
static int media_client_windows;
static int media_z_task_id(const char *name,unsigned long length) {
  if(length<7||strncmp(name,"Task=",5))return 0;
  int id=0;unsigned long i=5;
  for(;i<length&&name[i]>='0'&&name[i]<='9'&&id<100000000;++i)id=id*10+(name[i]-'0');
  return i>5&&i<length&&name[i]=='#'?id:0;
}
/* Windows an app owns: its activities and dialogs ("package/class") and the
 * popups it opens. System windows (status bar, taskbar, overlays) follow the
 * tasks in Z order under plain names and must not join the task below them:
 * the task's caption layer is not always there to separate the two. */
static int media_z_app_window(const char *name,unsigned long length) {
  /* Android 16 names an activity window "package/class#n", untagged and
   * without the Android 17 prefix. Returns the prefix length plus one. */
  unsigned long skip=length>4&&!strncmp(name,"VRI-",4)?4:0;
  for(unsigned long i=skip;i<length&&name[i]!='#';++i) {
    if(name[i]==' ')break;
    if(name[i]=='/')return i>skip?(int)skip+1:0;
  }
  if(!skip)return 0;
  return (length>16&&!strncmp(name+4,"PopupWindow:",12))||(length>11&&!strncmp(name+4,"Tooltip#",8))?5:0;
}
static int media_layer_client(uint32_t z,const char *name,unsigned long length,char *out,size_t capacity) {
  if(!name||!length||length>1024)return 0;
  for(unsigned long i=0;i<length;++i)if(!name[i])return 0;
  int task=media_z_task_id(name,length),client=media_z_app_window(name,length);
  if(z<256){media_z[z].kind=task?MEDIA_Z_TASK:client?MEDIA_Z_CLIENT:MEDIA_Z_OTHER;media_z[z].id=task;}
  if(!client||!out||z<1||z>=256)return 0;
  int id=0;
  for(uint32_t below=z;below-->0;) {
    if(media_z[below].kind==MEDIA_Z_CLIENT)continue;
    if(media_z[below].kind==MEDIA_Z_TASK)id=media_z[below].id;
    break;
  }
  if(id<=0)return 0;
  media_client_windows=1;
  int n=snprintf(out,capacity,"TID:%d#%.*s",id,(int)(length-(client-1)),name+(client-1));
  return n>0&&(size_t)n<capacity?id:0;
}

void *anvil_media_set_layer_name(void *result,void *self,uint32_t layer,const void *name)
  __asm__(MEDIA_LAYER_METHOD);
void *anvil_media_set_layer_name_1_3(void *result,void *self,uint32_t layer,const void *name)
  __asm__(MEDIA_LAYER_METHOD_1_3);
static void *media_set_layer_name(void *result,void *self,uint32_t layer,const void *name,int version) {
  char rewritten[1100];int id=0;
  pthread_mutex_lock(mutex);
  if(!media_layer_symbols_checked) {
    void *hwc=dlopen("/vendor/lib64/hw/hwcomposer.waydroid.so",2|4);
    void *hidl=dlopen("libhidlbase.so",2);
    media_layer_original=hwc?(void *(*)(void *,void *,uint32_t,const void *))dlsym(hwc,MEDIA_LAYER_METHOD):0;
    media_layer_original_1_3=hwc?(void *(*)(void *,void *,uint32_t,const void *))dlsym(hwc,MEDIA_LAYER_METHOD_1_3):0;
    if(hidl) {
      media_string_data=(const char *(*)(const void *))dlsym(hidl,"_ZNK7android8hardware11hidl_string5c_strEv");
      media_string_size=(unsigned long (*)(const void *))dlsym(hidl,"_ZNK7android8hardware11hidl_string4sizeEv");
      media_string_create=(void (*)(void *,const char *))dlsym(hidl,"_ZN7android8hardware11hidl_stringC1EPKc");
      media_string_destroy=(void (*)(void *))dlsym(hidl,"_ZN7android8hardware11hidl_stringD1Ev");
    }
    media_layer_symbols_checked=1;
  }
  if(media_string_data&&media_string_size&&media_string_create&&media_string_destroy&&name) {
    id=media_layer_client(layer,media_string_data(name),media_string_size(name),rewritten,sizeof(rewritten));
    if(!id)id=media_layer_name(media_string_data(name),media_string_size(name),rewritten,sizeof(rewritten));
  }
  if(id&&media_layer_first_report(id)) {
    __android_log_print(4,"AnvilMediaLayer","BLAST layer assigned to task %d (metadata only)",id);
  }
  void *(*original)(void *,void *,uint32_t,const void *)=version==3?media_layer_original_1_3:media_layer_original;
  pthread_mutex_unlock(mutex);
  if(!original||original==anvil_media_set_layer_name||original==anvil_media_set_layer_name_1_3)abort();
  if(!id)return original(result,self,layer,name);
  _Alignas(16) unsigned char replacement[64];
  media_string_create(replacement,rewritten);
  void *returned=original(result,self,layer,replacement);
  media_string_destroy(replacement);
  return returned;
}

void *anvil_media_set_layer_name(void *result,void *self,uint32_t layer,const void *name) {
  return media_set_layer_name(result,self,layer,name,2);
}
void *anvil_media_set_layer_name_1_3(void *result,void *self,uint32_t layer,const void *name) {
  return media_set_layer_name(result,self,layer,name,3);
}
