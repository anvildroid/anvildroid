#include "bridge.c"
#include <assert.h>
#include <string.h>
static int reports;
int __android_log_print(int a,const char*b,const char*c,...){(void)a;(void)c;if(!strcmp(b,"AnvilMediaLayer"))++reports;return 0;}
static const char *video="com.google.android.youtube/com.google.android.youtube.app.honeycomb.Shell$HomeActivity(BLAST)#190";
static char captured[1200];static int constructed,destroyed;
static const char *data(const void*p){return *(const char*const*)p;}
static unsigned long size(const void*p){return strlen(data(p));}
static void create(void*p,const char*s){*(char**)p=strdup(s);++constructed;}
static void destroy(void*p){free(*(char**)p);++destroyed;}
static void *original(void*r,void*self,uint32_t layer,const void*n){assert(self==(void*)123&&layer==7);snprintf(captured,sizeof(captured),"%s",data(n));return r;}
int main(void){
 char out[1100];
 assert(!media_layer_name(video,strlen(video),out,sizeof(out)));
 task_count=1;tasks[0].id=10;strcpy(tasks[0].package,"com.google.android.youtube");
 assert(media_layer_name(video,strlen(video),out,sizeof(out))==10);
 assert(strstr(out,"TID:10#com.google.android.youtube/")==out);
 assert(!media_layer_name(video,strlen(video),out,8));
 assert(!media_layer_name(out,strlen(out),out,sizeof(out)));
 assert(!media_layer_name("com.google.android.youtube.evil/x(BLAST)#1",40,out,sizeof(out)));
 const char *game="com.example.game/x(BLAST)#1";
 assert(!media_layer_name(game,strlen(game),out,sizeof(out)));
 tasks[0].id=12;strcpy(tasks[0].package,"com.example.game");
 assert(media_layer_name(game,strlen(game),out,sizeof(out))==12);
 assert(strstr(out,"TID:12#com.example.game/")==out);
 assert(!media_layer_name(game,strlen(game)-1,out,sizeof(out)));
 assert(!media_layer_name(game,strlen(game)+1,out,sizeof(out))); /* embedded NUL */
 char bounded[sizeof("com.example.game/x(BLAST)#1")-1];memcpy(bounded,game,sizeof(bounded));
 assert(media_layer_name(bounded,sizeof(bounded),out,sizeof(out))==12);
 assert(!media_layer_name(game,1025,out,sizeof(out)));
 assert(!media_layer_name(game,strlen(game),NULL,sizeof(out)));
 assert(!media_layer_name("com.example.game/x#1",20,out,sizeof(out)));
 strcpy(tasks[0].package,"com.android.systemui");
 const char *system="com.android.systemui/x(BLAST)#1";
 assert(!media_layer_name(system,strlen(system),out,sizeof(out)));
 tasks[0].id=10;strcpy(tasks[0].package,"com.google.android.youtube");
 tasks[1]=tasks[0];tasks[1].id=11;task_count=2;
 assert(!media_layer_name(video,strlen(video),out,sizeof(out)));
 media_layer_symbols_checked=1;media_layer_original=original;media_string_data=data;media_string_size=size;media_string_create=create;media_string_destroy=destroy;
 void *result=(void*)456;
 assert(anvil_media_set_layer_name(result,(void*)123,7,&video)==result);
 assert(!strcmp(captured,video)&&constructed==0);
 task_count=1;
 assert(anvil_media_set_layer_name(result,(void*)123,7,&video)==result);
 assert(strstr(captured,"TID:10#")==captured&&constructed==1&&destroyed==1);
 tasks[1].id=12;strcpy(tasks[1].package,"com.example.game");task_count=2;
 for(int i=0;i<300;++i) {
   assert(anvil_media_set_layer_name(result,(void*)123,7,&video)==result);
   assert(strstr(captured,"TID:10#")==captured);
   assert(anvil_media_set_layer_name(result,(void*)123,7,&game)==result);
   assert(strstr(captured,"TID:12#")==captured);
 }
 assert(reports==2&&constructed==601&&destroyed==601);
 /* Android 17: the app's own window surface, on the display@1.3 method. */
 static const char *client="VRI-com.example.game/com.example.game.Main#211";
 static const char *status="VRI-StatusBar#173";
 assert(media_layer_name(client,strlen(client),out,sizeof(out))==12);
 assert(!strcmp(out,"TID:12#com.example.game/com.example.game.Main#211"));
 assert(!media_layer_name(status,strlen(status),out,sizeof(out)));
 assert(!media_layer_name("VRI-com.example.game/Main#",26,out,sizeof(out)));
 assert(!media_layer_name("VRI-com.example.game/#1",23,out,sizeof(out)));
 assert(!media_layer_name("VRI-",4,out,sizeof(out)));
 assert(!media_layer_name("VRI-com.android.systemui/x#1",28,out,sizeof(out)));
 media_layer_original_1_3=original;
 assert(anvil_media_set_layer_name_1_3(result,(void*)123,7,&client)==result);
 assert(!strcmp(captured,"TID:12#com.example.game/com.example.game.Main#211"));
 assert(anvil_media_set_layer_name_1_3(result,(void*)123,7,&status)==result);
 assert(!strcmp(captured,status));
 /* The task layer below a window names its task, whatever the snapshot says:
  * a second task of the same package, a stale snapshot, a popup without a
  * package in its name. System layers above the caption stay untouched. */
 static const char *task16="Task=16#287",*files="VRI-com.android.documentsui/com.android.documentsui.files.FilesActivity#404";
 static const char *popup="VRI-PopupWindow:5ee1#410",*caption="Caption of Task=16#409",*wallpaper="Wallpaper BBQ wrapper#330";
 task_count=1;tasks[0].id=18;strcpy(tasks[0].package,"com.android.documentsui");
 assert(anvil_media_set_layer_name_1_3(result,(void*)123,7,&wallpaper)==result&&!strcmp(captured,wallpaper));
 assert(media_layer_client(2,task16,strlen(task16),out,sizeof(out))==0);
 assert(media_layer_client(3,files,strlen(files),out,sizeof(out))==16);
 assert(!strcmp(out,"TID:16#com.android.documentsui/com.android.documentsui.files.FilesActivity#404"));
 assert(media_layer_client(4,popup,strlen(popup),out,sizeof(out))==16);
 assert(!strcmp(out,"TID:16#PopupWindow:5ee1#410"));
 assert(media_layer_client(5,caption,strlen(caption),out,sizeof(out))==0);
 assert(media_layer_client(6,status,strlen(status),out,sizeof(out))==0);
 assert(media_layer_client(0,files,strlen(files),out,sizeof(out))==0);   /* nothing below */
 assert(media_layer_client(300,files,strlen(files),out,sizeof(out))==0); /* out of range */
 /* Without a caption layer the status bar follows the app directly. */
 static const char *taskbar="VRI-Taskbar#150",*tooltip="VRI-Tooltip#210",*dialog="VRI-com.android.permissioncontroller/x.GrantPermissionsActivity#9";
 assert(media_layer_client(2,task16,strlen(task16),out,sizeof(out))==0);
 assert(media_layer_client(3,files,strlen(files),out,sizeof(out))==16);
 assert(media_layer_client(4,tooltip,strlen(tooltip),out,sizeof(out))==16);
 assert(media_layer_client(5,dialog,strlen(dialog),out,sizeof(out))==16);
 assert(media_layer_client(6,status,strlen(status),out,sizeof(out))==0);
 assert(media_layer_client(7,taskbar,strlen(taskbar),out,sizeof(out))==0);
 assert(media_layer_client(7,files,strlen(files),out,sizeof(out))==0); /* nothing joins across a system window */
 assert(media_layer_client(3,"VRI-/x#1",8,out,sizeof(out))==0);
 assert(media_layer_client(1,"Task=#1",7,out,sizeof(out))==0&&media_z[1].kind==MEDIA_Z_OTHER);
 assert(media_layer_client(1,"Task=12",7,out,sizeof(out))==0&&media_z[1].kind==MEDIA_Z_OTHER);
 /* Android 16: activity windows are untagged "package/class#n" layers above their task. */
 static const char *task12="Task=12#176",*settings="com.android.settings/com.android.settings.Settings#191";
 static const char *pane="com.android.settings/com.android.settings.Settings$NetworkDashboardActivity#195";
 static const char *shade="NotificationShade#169",*record="83b4034 com.android.settings/com.android.settings.Settings#183";
 assert(media_layer_client(6,task12,strlen(task12),out,sizeof(out))==0);
 assert(media_layer_client(7,settings,strlen(settings),out,sizeof(out))==12);
 assert(!strcmp(out,"TID:12#com.android.settings/com.android.settings.Settings#191"));
 assert(media_layer_client(8,pane,strlen(pane),out,sizeof(out))==12);
 assert(media_layer_client(9,"Caption of Task=12#201",22,out,sizeof(out))==0);
 assert(media_layer_client(10,shade,strlen(shade),out,sizeof(out))==0);
 assert(media_layer_client(7,record,strlen(record),out,sizeof(out))==0);
 assert(media_layer_client(7,"TID:12#com.android.settings/x#1",31,out,sizeof(out))==0); /* already tagged */
 assert(media_layer_client(7,"/x#1",4,out,sizeof(out))==0);
 /* A closed task's leftover window is recognised until Android lists a
  * different task of that package (a relaunch) or about two seconds pass. */
 task_count=0;profile_tick=100;
 assert(!close_leftover("org.test.app"));
 close_remember("org.test.app",7);
 assert(close_leftover("org.test.app")&&!close_leftover("org.test.other"));
 task_count=1;tasks[0].id=7;strcpy(tasks[0].package,"org.test.app");
 assert(close_leftover("org.test.app"));            /* stale snapshot still lists it */
 tasks[0].id=9;
 assert(!close_leftover("org.test.app"));           /* relaunched as a new task */
 task_count=0;profile_tick=100+CLOSE_RECENT_TICKS;
 assert(!close_leftover("org.test.app"));           /* expired */
 return 0;
}
