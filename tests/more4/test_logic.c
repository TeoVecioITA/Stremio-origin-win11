/* tests/more4: what the functions decide, without a screen: a film's lines one by one, the list every profile shares, a
   series watched again with its marks kept (the library's own code, build/more4/library.h) */
#include "core/again.h"
#include "core/homeslots.h"
#include "core/json.h"
#include "core/linestep.h"
#include "core/lists.h"
#include "core/store.h"
#include "core/stremio.h"
#include "core/traktwatch.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <zlib.h>
Uint32 SDL_GetTicks(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (Uint32)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
void plat_thread_background(int n) { (void)n; }
int live_type(const char *t) { return t && !strcmp(t, "tv"); }
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
/* ---- the library's surroundings ---- */
static cJSON *LIB, *META; static unsigned libVer, metaVer, metaUse; static struct { cJSON *meta; unsigned use; } metaMem[1];
static void set_bool(cJSON *o, const char *k, int v) { cJSON_DeleteItemFromObjectCaseSensitive(o, k); cJSON_AddBoolToObject(o, k, v); }
cJSON *lib_get(const char *id) { return cJSON_GetObjectItemCaseSensitive(LIB, id); } static void lib_store(cJSON *l, int p) { (void)l; (void)p; libVer++; } void lib_save(cJSON *l) { lib_store(l, 1); }
cJSON *lib_new_item(const Item *it) { cJSON *o = cJSON_Parse("{\"state\":{}}"); cJSON_AddStringToObject(o, "_id", it->id); cJSON_AddItemToObject(LIB, it->id, o); return o; }
static int meta_slot(const char *t, const char *id) { (void)t; (void)id; return META ? 0 : -1; } cJSON *sb_meta_cached(const char *t, const char *id) { (void)t; (void)id; return META; }
static void meta_ck(char *o, size_t c, const char *k) { snprintf(o, c, "%s", k); }
static int trOn, trTold; int tw_on(void) { return trOn; } unsigned tw_ver(void) { return 1; } int tw_movie(const char *id) { (void)id; return 0; } int tw_show_known(const char *id) { (void)id; return trOn; } int tw_ep(const char *id, int s, int e) { (void)id; return s == 1 && e == 1; } void tw_mark_movie(const char *id, int on) { (void)id; (void)on; } void tw_mark_eps(const char *id, const int *se, int n, int on) { (void)id; (void)se; (void)n; (void)on; trTold++; }
#include "library.h"
static const cJSON *videos_cached(const char *id, cJSON **own) { (void)id; *own = NULL; return js_arr(META, "videos"); }

/* ---- line by line ---- */
static void t_lines(void) {
  static const Cue c[] = { { 10, 12, "<i>Chi \xc3\xa8 l\xc3\xa0?</i>" }, { 5, 7, "[una porta sbatte]" }, { 20, 22, "- Sono io.\n- Entra." }, { 20.1, 22, "Piano!" }, { 30, 31, "\xe2\x99\xaa la la \xe2\x99\xaa" }, { 40, 41, "{\\an8}Ferma{\\i1}ti\\Nl\xc3\xac" }, { 41.1, 43, "Fermati l\xc3\xac" }, { 50, 51, "..." }, { 60, 61, "(ride) Ma dai" }, { 70, 71, "\xe2\x80\xa6" }, { 80, 82, "\xe3\x81\x82\xe3\x81\xae" } };
  StepText x; memset(&x, 0, sizeof x); CHECK(step_at(&x, 5) == -1 && step_go(&x, 5, -1, 1) == -1, "nothing yet"); step_take(&x, c, sizeof c / sizeof *c); CHECK(x.n == 6, "%d lines", x.n); for (int i = 0; i < x.n && fails; i++) printf("  %.1f %s\n", x.l[i].s, x.l[i].t);
  CHECK(!strcmp(x.l[0].t, "Chi \xc3\xa8 l\xc3\xa0?") && !strcmp(x.l[1].t, "- Sono io. - Entra. Piano!") && !strcmp(x.l[2].t, "la la") && !strcmp(x.l[3].t, "Fermati l\xc3\xac") && !strcmp(x.l[4].t, "Ma dai"), "the words alone: %s | %s | %s | %s", x.l[0].t, x.l[1].t, x.l[2].t, x.l[3].t); CHECK(x.l[3].e == 43, "drawn twice: one, to its end");
  CHECK(step_at(&x, 3) == -1 && step_at(&x, 10 - STEP_LEAD) == 0 && step_at(&x, 15) == 0 && step_at(&x, 999) == 5, "the one begun");
  CHECK(step_go(&x, 3, -1, -1) == -1 && step_go(&x, 3, -1, 1) == 0, "before the first"); CHECK(step_go(&x, 21.8, -1, -1) == 1, "its beginning"); CHECK(step_go(&x, 20.5, -1, -1) == 0, "just begun: the one before"); CHECK(step_go(&x, 11, -1, -1) == 0, "the first: itself");
  CHECK(step_go(&x, 20 - STEP_LEAD, -1, 1) == 2, "landed on one, the next"); CHECK(step_go(&x, 90, 2, -1) == 1 && step_go(&x, 1, 2, 1) == 3, "pressed again at once: from the one chosen"); CHECK(step_go(&x, 90, 0, -1) == -1 && step_go(&x, 90, 5, 1) == -1 && step_go(&x, 90, -1, 1) == -1, "the ends");
  step_take(&x, NULL, 0); CHECK(!x.n, "let go"); Cue big[3]; static char l[3000]; memset(l, 'a', sizeof l - 1); for (int i = 0; i < 3; i++) big[i] = (Cue){ i * 0.1, 9, l }; step_take(&x, big, 3); CHECK(x.n == 1 && strlen(x.l[0].t) < 900, "very long ones"); step_drop(&x); }

/* ---- everyone's list ---- */
static Item film(const char *id, const char *n, int kg) { Item i; memset(&i, 0, sizeof i); snprintf(i.id, sizeof i.id, "%s", id); snprintf(i.type, sizeof i.type, "movie"); snprintf(i.name, sizeof i.name, "%s", n); i.kg = kg; return i; }
static void t_all(void) {
  Item a = film("tt1", "Uno", 1), b = film("tt2", "Due", 2); ItemList o; HomeSlot s[20]; char dir[600]; snprintf(dir, sizeof dir, "%s/p.json", store_data_dir());
  CHECK(!lists_count(LISTS_ALL) && !lists_has(LISTS_ALL, "tt1") && !lists_items(LISTS_ALL, &o), "empty"); int n0 = home_slots(s, 20, NULL, 0, 0);
  lists_toggle(LISTS_ALL, &a); lists_toggle(LISTS_ALL, &b); CHECK(lists_count(LISTS_ALL) == 2 && lists_has(LISTS_ALL, "tt1") && !lists_n(), "in it, no list of one's own made"); lists_new("Mia"); lists_toggle(0, &a);
  int n = home_slots(s, 20, NULL, 0, 0), k = -1; for (int i = 0; i < n; i++) if (!strcmp(s[i].key, "l:all")) k = i; CHECK(n == n0 + 2 && k >= 0 && s[k].d == LISTS_ALL && s[k].kind == 6 && !strcmp(s[k].title, LISTS_ALL_NAME) && !strcmp(s[k + 1].title, "Mia"), "its row on Home: %d of %d", k, n);
  store_person_attach(cJSON_CreateObject(), dir); CHECK(!lists_n() && lists_count(LISTS_ALL) == 2, "another profile: its own lists, the same shared one"); lists_toggle(LISTS_ALL, &a); CHECK(lists_items(LISTS_ALL, &o) == 1 && !strcmp(o.items[0].id, "tt2") && o.items[0].kg == 2, "taken out there; for children or not, kept"); itemlist_clear(&o);
  { Item u = film("tt8", "Otto", 0); lists_toggle(LISTS_ALL, &u); lists_learn("tt8", 0); lists_learn("zz", 1); lists_items(LISTS_ALL, &o); CHECK(o.n == 2 && !o.items[0].kg, "from a search: nobody knows"); itemlist_clear(&o); lists_learn("tt8", 1); lists_learn("tt8", 1); lists_items(LISTS_ALL, &o); CHECK(o.n == 2 && o.items[0].kg == 1 && !strcmp(o.items[0].name, "Otto") && o.items[1].kg == 2, "its details said it: kept"); itemlist_clear(&o); lists_toggle(LISTS_ALL, &u); }
  store_person_attach(NULL, NULL); CHECK(lists_count(LISTS_ALL) == 1 && lists_n() == 1 && lists_count(0) == 1, "and here, one's own untouched"); lists_delete(LISTS_ALL); CHECK(lists_count(LISTS_ALL) == 1 && lists_n() == 1, "never deleted"); CHECK(!strcmp(lists_id(LISTS_ALL), "all"), "its key"); }
void itemlist_clear(ItemList *l) { free(l->items); memset(l, 0, sizeof *l); }

/* ---- a series watched again ---- */
static const cJSON *vs(void) { return js_arr(META, "videos"); }
static const char *marks(void) { static char b[40]; static int f[WATCH_MAX]; lib_ep_watched_map(lib_get("tt9"), vs(), f); int n = cJSON_GetArraySize(vs()); for (int i = 0; i < n; i++) b[i] = f[i] ? '1' : '0'; b[n] = 0; return b; }
static const char *known(void) { static char b[40]; static int f[WATCH_MAX]; lib_ep_known_map(lib_get("tt9"), vs(), f); int n = cJSON_GetArraySize(vs()); for (int i = 0; i < n; i++) b[i] = f[i] ? '1' : '0'; b[n] = 0; return b; }
static const char *place(void) { const cJSON *s = js_obj(lib_get("tt9"), "state"); return js_num(s, "timeOffset", 0) > 0 ? js_str(s, "video_id", "") : "-"; }
static Item ser(const char *vid) { Item i; memset(&i, 0, sizeof i); snprintf(i.id, sizeof i.id, "tt9"); snprintf(i.type, sizeof i.type, "series"); snprintf(i.videoId, sizeof i.videoId, "%s", vid); return i; }
static int seen(const char *vid) { Item i = ser(vid); lib_episode_watched(&i, vs()); return lib_again_seen("tt9", vs(), vid); } /* (as the player does at the credits) */
static void t_again(void) {
  LIB = cJSON_CreateObject(); META = cJSON_Parse("{\"videos\":[{\"id\":\"tt9:0:1\",\"season\":0,\"episode\":1,\"released\":\"2010-01-01T00:00:00.000Z\"},{\"id\":\"tt9:1:1\",\"season\":1,\"episode\":1,\"released\":\"2010-01-01T00:00:00.000Z\"},{\"id\":\"tt9:1:2\",\"season\":1,\"episode\":2,\"released\":\"2010-01-02T00:00:00.000Z\"},{\"id\":\"tt9:2:1\",\"season\":2,\"episode\":1,\"released\":\"2011-01-01T00:00:00.000Z\"},{\"id\":\"tt9:2:2\",\"season\":2,\"episode\":2,\"released\":\"2011-01-02T00:00:00.000Z\"},{\"id\":\"tt9:3:1\",\"season\":3,\"episode\":1,\"released\":\"2999-01-01T00:00:00.000Z\"}]}"); metaMem[0].meta = META;
  Item show = ser(""); char vid[80]; CHECK(!lib_again_can(&show, vs()), "never seen"); seen("tt9:1:1"); CHECK(!lib_again_can(&show, vs()) && !strcmp(place(), "tt9:1:2"), "its first season not whole: %s", place()); seen("tt9:1:2"); CHECK(lib_again_can(&show, vs()) && !strcmp(place(), "tt9:2:1") && !strcmp(marks(), "011000"), "can: %s %s", place(), marks());
  lib_set_progress("tt9", NULL, "tt9:2:1", 600000, 3000000, 1); CHECK(lib_again_start(&show, vs(), vid, sizeof vid) && !strcmp(vid, "tt9:1:1") && again_on("tt9") && !lib_again_can(&show, vs()), "started at %s", vid); CHECK(!strcmp(marks(), "000000") && !strcmp(known(), "011000") && !strcmp(place(), "tt9:1:1"), "%s %s %s", marks(), known(), place());
  CHECK(!seen("tt9:1:1") && !strcmp(marks(), "010000") && !strcmp(known(), "011000") && !strcmp(place(), "tt9:1:2"), "one seen: %s %s %s", marks(), known(), place()); lib_again_stop("tt9"); CHECK(!again_on("tt9") && !strcmp(marks(), "011000") && !strcmp(place(), "tt9:2:1") && js_num(js_obj(lib_get("tt9"), "state"), "timeOffset", 0) == 600000, "stopped: where it was: %s %s", marks(), place());
  seen("tt9:2:1"); seen("tt9:2:2"); CHECK(lib_item_watched(&show) && !strcmp(place(), "-"), "all seen"); lib_again_start(&show, vs(), vid, sizeof vid); CHECK(lib_item_watched(&show) && !strcmp(place(), "tt9:1:1"), "its badge stays");
  Item e = ser("tt9:2:1"); trOn = 1; trTold = 0; CHECK(!strcmp(marks(), "000000"), "Trakt's marks are not this time's: %s", marks()); lib_toggle_watched(&e, vs()); CHECK(!strcmp(marks(), "011100") && !strcmp(known(), "011110") && !strcmp(place(), "tt9:2:2") && !trTold, "by hand: %s %s %s %d", marks(), known(), place(), trTold); CHECK(lib_is_marked_watched(&e), "it says so");
  e = ser("tt9:1:2"); lib_toggle_watched(&e, vs()); CHECK(!strcmp(marks(), "010000") && !strcmp(known(), "011110") && !strcmp(place(), "tt9:1:2") && !lib_is_marked_watched(&e), "and off: %s %s %s", marks(), known(), place()); trOn = 0;
  Item sp = ser("tt9:0:1"); lib_toggle_watched(&sp, vs()); CHECK(!strcmp(known(), "111110") && marks()[0] == '1' && !strcmp(place(), "tt9:1:2"), "a special: its own mark: %s", known()); again_mark("tt9", vs(), "nope", 1); CHECK(!strcmp(marks(), "110000"), "an episode nobody knows");
  CHECK(!seen("tt9:1:2") && !seen("tt9:2:1") && seen("tt9:2:2") && !again_on("tt9") && !strcmp(marks(), "111110") && !strcmp(place(), "-"), "to the last one out: over: %s %s", marks(), place()); CHECK(!store_node("again"), "nothing left of it");
  lib_again_start(&show, vs(), vid, sizeof vid); show = ser("tt9"); lib_set_watched(&show, vs(), 0); CHECK(!again_on("tt9") && !strcmp(known(), "000000") && !strcmp(place(), "-"), "the whole show by hand: over: %s", known());
  for (int i = 0; i < AGAIN_MAX + 5; i++) { char id[12]; snprintf(id, sizeof id, "tt%d", 100 + i); again_start(id, NULL); } CHECK(!again_on("tt100") && again_on("tt144") && cJSON_GetArraySize(store_node("again")) == AGAIN_MAX, "the oldest go"); CHECK(store_is_person_key("again") && !store_is_person_key("listAll"), "whose they are");
  cJSON *k = cJSON_Parse("[{\"id\":\"k:1\",\"number\":1},{\"id\":\"k:2\",\"number\":2},{\"id\":\"k:3\"}]"); int f[3] = { 1, 1, 1 }; again_start("k", NULL); again_mark("k", k, "k:2", 1); CHECK(again_map("k", k, f, 3) && f[0] && f[1] && !f[2], "without seasons"); CHECK(!strcmp(js_str(again_first(k, 1e12), "id", ""), "k:1") && again_last(k, "k:3", 1e12) && !again_last(k, "k:1", 1e12), "its ends"); again_mark("k", k, "k:1", 0); f[0] = 1; again_map("k", k, f, 3); CHECK(!f[0], "none"); CHECK(!again_first(NULL, 1) && !again_map("zz", k, f, 3) && !again_stop("zz", NULL), "nothing there"); cJSON_Delete(k); cJSON_Delete(LIB); cJSON_Delete(META); }
int main(void) { static char d[] = "/tmp/sb_more4_XXXXXX"; store_init(mkdtemp(d)); t_lines(); t_all(); t_again(); printf("%d checks, %d failed\n", checks, fails); return fails != 0; }
