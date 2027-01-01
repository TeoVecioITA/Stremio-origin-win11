#include "core/hidewatched.h"
#include "core/store.h"
#include "core/taste.h"
#include <string.h>
int hide_watched_on(void) { return !strcmp(store_get("hideWatched", "false"), "true"); }
int hide_watched(ItemList *l) {
  if (!l || !l->n || !hide_watched_on()) return 0; int k = 0, out = 0;
  for (int i = 0; i < l->n; i++) { const Item *it = &l->items[i]; if ((!strcmp(it->type, "movie") || !strcmp(it->type, "series")) && lib_item_watched(it)) { out++; continue; } if (k != i) l->items[k] = l->items[i]; k++; }
  l->n = k; return out; }
int hide_row(ItemList *l) { int n = taste_hide_list(l); return n + hide_watched(l); }
