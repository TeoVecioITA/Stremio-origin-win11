#include "core/backup.h"
#include "core/json.h"
#include "core/store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define APP "origin-stremio-profile"
int backup_key_ok(const char *k, int main) {
  static const char *const NO[] = { "streams", "notifs", "visit", "wlDay", "prevReadySeen", "twHide", "twPbDrop", "tasteCalls", "tasteListed", "adOnFrom", NULL }; /* (what is asked again by itself; "streams" holds the sources' addresses, with their keys) */
  if (!store_is_person_key(k) || (main && !strcmp(k, "lib"))) return 0; for (int i = 0; NO[i]; i++) if (!strcmp(k, NO[i])) return 0; return 1; }
static unsigned long long sum(const char *s) { unsigned long long h = 1469598103934665603ull; for (; *s; s++) h = (h ^ (unsigned char)*s) * 1099511628211ull; return h; }
char *backup_make(const char *profile, const char *date, int main) {
  cJSON *d = cJSON_CreateObject(); const cJSON *e; cJSON_ArrayForEach(e, store_tree(0)) if (e->string && backup_key_ok(e->string, main)) cJSON_AddItemToObject(d, e->string, cJSON_Duplicate(e, 1));
  char *t = cJSON_PrintUnformatted(d), h[24]; if (!t) { cJSON_Delete(d); return NULL; } snprintf(h, sizeof h, "%016llx", sum(t)); cJSON_free(t);
  cJSON *j = cJSON_CreateObject(); cJSON_AddStringToObject(j, "app", APP); cJSON_AddNumberToObject(j, "v", 1); cJSON_AddStringToObject(j, "profile", profile); cJSON_AddStringToObject(j, "date", date); cJSON_AddStringToObject(j, "sum", h); cJSON_AddItemToObject(j, "data", d);
  char *r = cJSON_PrintUnformatted(j); cJSON_Delete(j); return r; }
int backup_take(const char *text, int main, int *n) {
  if (n) *n = 0; cJSON *j = text ? cJSON_Parse(text) : NULL; if (!j) return text && strstr(text, "\"" APP "\"") ? BACKUP_BROKEN : BACKUP_OTHER; const cJSON *d = js_obj(j, "data"); if (strcmp(js_str(j, "app", ""), APP) || js_num(j, "v", 0) != 1 || !d) { cJSON_Delete(j); return BACKUP_OTHER; }
  char *t = cJSON_PrintUnformatted(d), h[24]; snprintf(h, sizeof h, "%016llx", t ? sum(t) : 0); if (t) cJSON_free(t); if (strcmp(h, js_str(j, "sum", ""))) { cJSON_Delete(j); return BACKUP_BROKEN; }
  int k = 0; const cJSON *e; cJSON_ArrayForEach(e, d) { if (!e->string || !backup_key_ok(e->string, main)) continue; if (cJSON_IsString(e)) store_set(e->string, e->valuestring); else if (cJSON_IsObject(e) || cJSON_IsArray(e)) store_set_node(e->string, cJSON_Duplicate(e, 1)); else continue; k++; }
  cJSON_Delete(j); if (n) *n = k; fprintf(stderr, "[backup] %d things put back\n", k); return BACKUP_OK; }
