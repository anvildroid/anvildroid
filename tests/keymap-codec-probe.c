/* Host-only stdin adapter for the production native profile parser. */
#include "../native/bridge/bridge.c"
extern int printf(const char *, ...);

int __android_log_print(int level, const char *tag, const char *format, ...) {
  (void)level; (void)tag; (void)format;
  return 0;
}

int main(void) {
  char bytes[KEYMAP_PROFILE_LIMIT + 2];
  long size = 0;
  while (size < KEYMAP_PROFILE_LIMIT + 1) {
    long count = read(0, bytes + size, KEYMAP_PROFILE_LIMIT + 1 - size);
    if (count < 0) return 2;
    if (!count) break;
    size += count;
  }
  if (size > KEYMAP_PROFILE_LIMIT) return 1;
  bytes[size] = 0;
  struct keymap_model model;
  if (!keymap_profile_parse(bytes, (int)size, "com.game.test", "r-one", &model)) return 1;
  /* What the parser understood, for comparison with the Python parser. */
  printf("hints %d\n", keymap_model_hint_opacity(&model));
  for (int i = 0; i < model.count; ++i)
    if (keymap_model_label(&model, i)[0]) printf("label %d %s\n", i, keymap_model_label(&model, i));
  return 0;
}
