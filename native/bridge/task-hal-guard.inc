/* Waydroid's task HAL service calls ActivityTaskManager with binder
 * transaction numbers compiled into the vendor image. On Android 17 images
 * built with the older numbers they name other methods: the HWC's "focus this
 * task" (sent when keyboard focus enters a window) removes that task, so
 * giving a window focus closes its app.
 *
 * On those images the HWC's task requests are sent on with a task ID that
 * cannot exist, which Android refuses. Closing a window does not depend on
 * them: the task helper removes the task through the framework's own API.
 * Results are constructed by the original method; none is inspected here. */
#define TASK_HAL_FOCUS "_ZN6vendor8waydroid4task4V1_016BpHwWaydroidTask14setFocusedTaskEj"
#define TASK_HAL_REMOVE "_ZN6vendor8waydroid4task4V1_016BpHwWaydroidTask10removeTaskEj"
#define TASK_HAL_NO_TASK 0x7fffffffu
typedef void *(*task_hal_fn)(void *, void *, uint32_t);
static task_hal_fn task_hal_focus_original, task_hal_remove_original;
static int task_hal_checked, task_hal_unsafe, task_hal_reported;

void *anvil_task_hal_focus(void *, void *, uint32_t) __asm__(TASK_HAL_FOCUS);
void *anvil_task_hal_remove(void *, void *, uint32_t) __asm__(TASK_HAL_REMOVE);

/* Android 17 is SDK 37. A vendor image with matching numbers would lose only
 * the HWC's keyboard-focus hint, never a task. */
static int task_hal_sdk_unsafe(const char *sdk) {
  int value = 0;
  if (!sdk || !*sdk) return 0;
  for (const char *c = sdk; *c; ++c) {
    if (*c < '0' || *c > '9' || value > 100000) return 0;
    value = value * 10 + (*c - '0');
  }
  return value >= 37;
}
static task_hal_fn task_hal_resolve(int remove) {
  pthread_mutex_lock(mutex);
  if (!task_hal_checked) {
    void *hal = dlopen("vendor.waydroid.task@1.0.so", 2);
    task_hal_focus_original = hal ? (task_hal_fn)dlsym(hal, TASK_HAL_FOCUS) : 0;
    task_hal_remove_original = hal ? (task_hal_fn)dlsym(hal, TASK_HAL_REMOVE) : 0;
    int (*get)(const char *, char *) = dlsym((void *)0, "__system_property_get");
    char sdk[92] = "";
    if (get) get("ro.build.version.sdk", sdk);
    task_hal_unsafe = task_hal_sdk_unsafe(sdk);
    task_hal_checked = 1;
  }
  task_hal_fn original = remove ? task_hal_remove_original : task_hal_focus_original;
  int report = task_hal_unsafe && !task_hal_reported;
  if (report) task_hal_reported = 1;
  pthread_mutex_unlock(mutex);
  if (report)
    __android_log_print(5, "AnvilDroid",
                        "task HAL requests are not forwarded on this Android release");
  return original;
}
void *anvil_task_hal_focus(void *result, void *self, uint32_t task) {
  task_hal_fn original = task_hal_resolve(0);
  if (!original || original == anvil_task_hal_focus) abort();
  return original(result, self, task_hal_unsafe ? TASK_HAL_NO_TASK : task);
}
void *anvil_task_hal_remove(void *result, void *self, uint32_t task) {
  task_hal_fn original = task_hal_resolve(1);
  if (!original || original == anvil_task_hal_remove) abort();
  return original(result, self, task_hal_unsafe ? TASK_HAL_NO_TASK : task);
}
