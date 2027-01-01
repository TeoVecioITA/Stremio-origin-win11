/* tests/eight: what the new functions decide, without a screen: "What did they say?", the slow source, who is talking,
   the last searches, the person's own lists and their rows on Home, what has been watched left out */
#include "core/said.h"
#include "core/slowsrc.h"
#include "core/speakers.h"
#include "core/recentq.h"
#include "core/lists.h"
#include "core/homeslots.h"
#include "core/hidewatched.h"
#include "core/store.h"
#include "cJSON.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
Uint32 SDL_GetTicks(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (Uint32)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
void plat_thread_background(int n) { (void)n; }
int live_type(const char *t) { return t && !strcmp(t, "tv"); }
static const char *seen = "", *no = ""; int lib_item_watched(const Item *it) { return *seen && strstr(seen, it->id) != NULL; }
/* the pages of series, for what hides the ones seen to the end: `begun` have marks, `ended` every episode of theirs */
static const char *begun = "", *ended = ""; static int asks; static cJSON *aPage; static void (*late)(cJSON *, void *); static void *lateUd; static char lateId[SB_ID]; static int hold;
cJSON *lib_get(const char *id) { static cJSON *l; cJSON_Delete(l); l = NULL; if (*begun && strstr(begun, id)) { l = cJSON_CreateObject(); cJSON *s = cJSON_AddObjectToObject(l, "state"); cJSON_AddStringToObject(l, "_id", id); cJSON_AddStringToObject(s, "watched", begun); } return l; }
int lib_series_watched(const cJSON *l, const cJSON *v) { (void)v; const cJSON *i = cJSON_GetObjectItem(l, "_id"); return i && *ended && strstr(ended, i->valuestring) != NULL; }
cJSON *sb_meta_cached(const char *t, const char *id) { (void)t; (void)id; return NULL; }
void sb_meta(const char *t, const char *id, void (*cb)(cJSON *, void *), void *ud) { (void)t; asks++; if (!aPage) aPage = cJSON_CreateObject(); if (hold) { late = cb; lateUd = ud; snprintf(lateId, sizeof lateId, "%s", id); return; } cb(aPage, ud); }
int tw_show_known(const char *id) { (void)id; return 0; } unsigned tw_ver(void) { return 1; }
static int redone; static void redo(void) { redone++; }
int taste_hide_list(ItemList *l) { int k = 0, n = l->n; for (int i = 0; i < n; i++) if (strcmp(l->items[i].id, no)) l->items[k++] = l->items[i]; l->n = k; return n - k; }
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static int same(const char *a, const char *b) { return !strncasecmp(a, b, 2); }

static void t_said(void) {
  const char *w[3] = { "ita", "eng", "jpn" };
  SaidSub l[] = { { 0, "eng", 0, 0, 0, 0, 0 }, { 1, "ita", 1, 0, 0, 0, 0 }, { 2, "ita", 0, 0, 1, 0, 0 }, { 100000, "ita", 0, 0, 0, 1, 0 }, { 4, "ita", 0, 0, 0, 0, 1 }, { 5, "ita", 0, 0, 0, 0, 0 } };
  CHECK(said_pick(l, 6, w, 3, same) == 5, "the plain one of the file"); CHECK(said_pick(l, 5, w, 3, same) == 4, "for the hard of hearing before a download"); CHECK(said_pick(l, 4, w, 3, same) == 100000, "words before pictures"); CHECK(said_pick(l, 3, w, 3, same) == 2, "pictures before a forced one");
  CHECK(said_pick(l, 2, w, 3, same) == 0, "only a forced one in Italian: the next language"); CHECK(said_pick(l + 1, 1, w, 3, same) == -1, "never a forced one alone"); CHECK(said_pick(l, 0, w, 3, same) == -1, "none"); SaidSub c = { 9, "ita", 0, 1, 0, 0, 0 }; CHECK(said_pick(&c, 1, w, 3, same) == -1, "nor the commentary's");
  const char *e[2] = { "", NULL }; CHECK(said_pick(l, 6, e, 2, same) == -1, "no language known");
  CHECK(!said_on() && !said_over(5) && !said_again(9, 1), "off"); said_begin(100, 90); CHECK(said_on() && !said_over(90) && !said_over(100.3), "until the place it was asked at"); CHECK(said_over(100.7) && !said_on() && !said_over(200), "then over, once");
  said_begin(100, 90); CHECK(said_again(95, 85) && !said_over(99) && said_over(101), "asked again: further back, the same end"); said_begin(100, 90); CHECK(said_over(20), "gone far back"); said_begin(100, 90); CHECK(!said_over(80), "a little back: still"); said_drop(); CHECK(!said_on() && !said_over(300), "dropped"); }

/* a film played for secs, stopping every `every` s for `d` s; what it answers, and when */
static double T0 = 1000; static int play(double secs, double every, double d, double *when) { double next = T0 + every; for (double t = T0; t < T0 + secs; t += 0.1) { int load = t >= next && t < next + d; if (t >= next + d) next = t + every; int r = slow_tick(load, t); if (r) { *when = t - T0; T0 = t; return r; } } T0 += secs; return 0; }
static void t_slow(void) {
  double w = 0; slow_film(); CHECK(!play(3600, 600, 6, &w), "a stop now and then: nothing"); slow_film(); CHECK(!play(3600, 30, 0.6, &w), "blinks: nothing");
  slow_film(); CHECK(play(600, 40, 4, &w) == SLOW_LINE && w < 200, "three stops in a few minutes: the line first (%.0f s)", w); CHECK(!slow_tick(0, T0 + 1), "nothing more until it answers"); slow_line(0, T0 + 2); T0 += 2; CHECK(!play(55, 10, 4, &w), "the line slow: quiet for a minute"); CHECK(play(120, 10, 4, &w) == SLOW_LINE, "then it is tried again");
  slow_line(1, T0); CHECK(slow_tick(0, T0) == SLOW_FIND, "the line fine: another source"); CHECK(!play(300, 10, 4, &w), "once"); slow_quiet(600, T0); CHECK(!play(590, 10, 4, &w), "no answer: ten minutes"); CHECK(play(300, 10, 4, &w) == SLOW_LINE, "and then again");
  slow_line(1, T0); slow_tick(0, T0); slow_quiet(0, T0); CHECK(!play(7200, 10, 4, &w), "no thanks: never again for this film");
  slow_film(); T0 += 100; CHECK(play(100, 5, 60, &w) == SLOW_LINE && w > 20 && w < 30, "one long stop (%.0f s)", w);
  slow_film(); T0 += 100; int any = 0; for (int i = 0; i < 20; i++) { slow_seek(T0); for (double t = 0; t < 30; t += 0.1) any |= slow_tick(t < 6, T0 + t); T0 += 30; } CHECK(!any && !slow_count(), "the loading after a jump is not the source's");
  slow_film(); T0 += 100; play(130, 40, 4, &w); slow_source(T0); CHECK(!slow_count(), "another source: from zero"); for (int i = 0; i < SLOW_MAX; i++) { CHECK(play(900, 10, 4, &w) == SLOW_LINE, "offer %d", i); slow_line(1, T0); CHECK(slow_tick(0, T0) == SLOW_FIND, "offer %d", i); if (i < SLOW_MAX - 1) slow_source(T0); } slow_quiet(1, T0); CHECK(!play(3600, 10, 4, &w), "three offers for a film at most");
  double G = 1e9; CHECK(slow_fits(10 * G, 10.2 * G, 7200, 0) && !slow_fits(10 * G, 20 * G, 7200, 0), "never a heavier one"); CHECK(slow_fits(10 * G, 9 * G, 7200, 100), "a fast line: as heavy will do"); CHECK(!slow_fits(20 * G, 19 * G, 7200, 25) && slow_fits(20 * G, 8 * G, 7200, 25), "a line just enough for it: a lighter one"); CHECK(slow_fits(0, 5 * G, 7200, 10) && slow_fits(5 * G, 0, 7200, 10), "sizes not known"); }

static const char *who(const char *l) { static char b[40]; b[0] = 0; return speaker_of(l, b, sizeof b) ? b : ""; }
static void t_speak(void) {
  static const char *const P[][2] = { { "MARIO: Where were you?", "MARIO" }, { "- DR. ROSSI: No.", "DR. ROSSI" }, { "[Mario] Here I am.", "Mario" }, { "<i>ANNA:</i> Hello", "" }, { "<i>ANNA: Hello</i>", "ANNA" }, { "MARIO (whispering): Quiet", "MARIO" }, { "{\\an8}MAN 2: Hey", "MAN 2" }, { "He said: no", "" }, { "[door slams]", "" }, { "(MUSIC)", "" },
    { "At 10:30 we go", "" }, { "Plain words", "" }, { "", "" }, { ":", "" }, { "A: x", "" }, { "NOTE:nothing", "" }, { "JOSÉ: ¡Hola!", "JOSÉ" }, { "\xe2\x80\x94 LUCY: Hi", "LUCY" }, { "(Lucy) Hi", "Lucy" } };
  for (size_t i = 0; i < sizeof P / sizeof *P; i++) CHECK(!strcmp(who(P[i][0]), P[i][1]), "\"%s\" gives \"%s\"", P[i][0], who(P[i][0]));
  CHECK(speaker_is("MARIO", "Mario Rossi") && speaker_is("DR. ROSSI", "Doctor Mario Rossi") && speaker_is("Mario Rossi", "Mario Rossi"), "a part's name"); CHECK(!speaker_is("MARIO", "Maria Rossi") && !speaker_is("MAN", "Man in Bar") && !speaker_is("MARIO BIANCHI", "Mario Rossi") && !speaker_is("", "X") && !speaker_is("X", ""), "someone else"); CHECK(speaker_is("Guard", "Guard"), "the very same words");
  Speakers s; memset(&s, 0, sizeof s); speakers_add(&s, "MARIO: Hi\nANNA: Hi yourself", 50); speakers_add(&s, "MARIO: Bye", 70); speakers_add(&s, "MARIO: before", 20); CHECK(s.n == 2 && speakers_last(&s, "Mario Rossi") == 70 && speakers_last(&s, "Anna") == 50 && speakers_last(&s, "Luca") == -1, "when each was last heard");
  for (int i = 0; i < 60; i++) { char b[40]; snprintf(b, sizeof b, "WHO%c%c: x", 'A' + i / 26, 'A' + i % 26); speakers_add(&s, b, 100 + i); } CHECK(s.n == SPK_MAX && speakers_last(&s, "WHOCH") == 159 && speakers_last(&s, "Mario Rossi") == -1, "a crowd: the latest kept"); }

static void t_recent(void) {
  char l[RECENTQ_MAX][128], b[128]; CHECK(!recentq_list(l, RECENTQ_MAX), "none yet"); static const char *const W[][3] = { { "harry pot", "Harry Potter and the Goblet of Fire", "Harry Potter" }, { "dun", "Dune: Part Two", "Dune" }, { " dune ", "Dune", "Dune" }, { "office", "The Office", "Office" }, { "une", "Dune", "une" }, { "perche", "Perch\xc3\xa9 s\xc3\xac", "Perch\xc3\xa9" }, { "abc", "", "abc" }, { "", "Dune", "" } };
  for (size_t i = 0; i < sizeof W / sizeof *W; i++) { recentq_words(W[i][0], W[i][1], b, sizeof b); if (i != 5) CHECK(!strcmp(b, W[i][2]), "\"%s\" kept as \"%s\"", W[i][0], b); }
  recentq_add("dun", "Dune"); recentq_add("harry pot", "Harry Potter"); recentq_add("DUNE", "Dune"); recentq_add("x", ""); CHECK(recentq_list(l, RECENTQ_MAX) == 2 && !strcmp(l[0], "Dune") && !strcmp(l[1], "Harry Potter"), "each once, the latest first");
  for (int i = 0; i < 20; i++) { snprintf(b, sizeof b, "title %d", i); recentq_add(b, ""); } CHECK(recentq_list(l, RECENTQ_MAX) == RECENTQ_MAX && !strcmp(l[0], "title 19") && !strcmp(l[7], "title 12"), "eight at most"); CHECK(recentq_list(l, 3) == 3, "as many as asked"); recentq_clear(); CHECK(!recentq_list(l, RECENTQ_MAX), "cleared"); }

static Item film(const char *id, const char *name) { Item it; memset(&it, 0, sizeof it); snprintf(it.id, sizeof it.id, "%s", id); snprintf(it.type, sizeof it.type, "movie"); snprintf(it.name, sizeof it.name, "%s", name); snprintf(it.poster, sizeof it.poster, "p/%s", id); it.cw = 1; it.progress = 0.5f; return it; }
void itemlist_clear(ItemList *l) { free(l->items); memset(l, 0, sizeof *l); }
static const char *order(const HomeSlot *s, int n) { static char b[600]; b[0] = 0; for (int i = 0; i < n; i++) { strcat(b, s[i].key); if (s[i].hidden) strcat(b, "*"); if (i < n - 1) strcat(b, ","); } return b; }
static void t_lists(void) {
  Item a = film("tt1", "Uno"), c = film("tt2", "Due"); ItemList o; CHECK(!lists_n() && !lists_name(0)[0] && !lists_items(0, &o) && !lists_has(0, "tt1"), "none"); CHECK(lists_new("  ") == -1, "no name");
  CHECK(lists_new(" Natale ") == 0 && lists_new("Da vedere insieme") == 1 && lists_new("NATALE") == 0 && lists_n() == 2 && !strcmp(lists_name(0), "Natale"), "two, a name once"); lists_toggle(0, &a); lists_toggle(0, &c); lists_toggle(1, &a);
  CHECK(lists_count(0) == 2 && lists_has(0, "tt1") && !lists_has(1, "tt2"), "in"); CHECK(lists_items(0, &o) == 2 && !strcmp(o.items[0].id, "tt2") && !strcmp(o.items[1].name, "Uno") && !strcmp(o.items[1].poster, "p/tt1") && !o.items[0].cw && o.items[0].progress == 0, "the latest first, nothing of Continue Watching with them"); itemlist_clear(&o);
  lists_toggle(0, &c); CHECK(lists_count(0) == 1 && !lists_has(0, "tt2"), "out");
  static CatalogDef D[2]; snprintf(D[0].key, sizeof D[0].key, "hA"); snprintf(D[0].type, sizeof D[0].type, "movie"); snprintf(D[1].key, sizeof D[1].key, "hB"); snprintf(D[1].type, sizeof D[1].type, "series"); HomeSlot s[20]; char id0[16], id1[16], want[200]; snprintf(id0, 16, "%s", lists_id(0)); snprintf(id1, 16, "%s", lists_id(1));
  int n = home_slots(s, 20, D, 2, 0); snprintf(want, sizeof want, "cw,night,can,new,up,fy*,l:%s,l:%s,c:hA,c:hB", id0, id1); CHECK(!strcmp(order(s, n), want), "their rows before the catalogs: %s", order(s, n)); CHECK(s[6].kind == 6 && s[6].d == 0 && !strcmp(s[7].title, "Da vedere insieme"), "by their names");
  char lay[200]; snprintf(lay, sizeof lay, "{\"o\":[\"l:%s\",\"cw\",\"c:hA\"],\"h\":[\"l:%s\"]}", id1, id0); store_set("homeLayout", lay); n = home_slots(s, 20, D, 2, 0); CHECK(!strcmp(s[0].key + 2, id1) && s[0].d == 1, "moved: %s", order(s, n)); int h = 0; for (int i = 0; i < n; i++) if (!strcmp(s[i].key + 2, id0)) h = s[i].hidden; CHECK(h, "hidden");
  lists_delete(1); CHECK(lists_n() == 1 && !strcmp(lists_name(0), "Natale"), "deleted"); int k = lists_new("Altra"); CHECK(k == 1 && strcmp(lists_id(1), id1), "a new one never takes a deleted one's place"); n = home_slots(s, 20, D, 2, 0); CHECK(strcmp(s[0].key, "l:"), "%s", order(s, n)); store_set("homeLayout", "");
  for (int i = 0; i < 12; i++) { char b[20]; snprintf(b, sizeof b, "L%d", i); lists_new(b); } CHECK(lists_n() == LISTS_MAX && lists_new("one more") == -1, "eight lists"); for (int i = 0; i < LIST_ITEMS + 20; i++) { char b[20]; snprintf(b, sizeof b, "tx%d", i); Item x = film(b, b); lists_toggle(2, &x); } CHECK(lists_count(2) == LIST_ITEMS && lists_has(2, "tx119") && !lists_has(2, "tx0"), "a hundred titles in each");
  lists_new("Perch\xc3\xa9 no Perch\xc3\xa9 no Perch\xc3\xa9 no Perch\xc3\xa9 no Perch\xc3\xa9"); lists_delete(99); lists_toggle(99, &a); lists_delete(-1); CHECK(lists_n() == LISTS_MAX, "places that are not there"); }

static ItemList three(void) { ItemList l; memset(&l, 0, sizeof l); l.items = calloc(4, sizeof(Item)); for (int i = 0; i < 4; i++) { char b[8]; snprintf(b, sizeof b, "tt%d", i + 1); l.items[i] = film(b, b); } snprintf(l.items[2].type, 16, "series"); snprintf(l.items[3].type, 16, "tv"); l.n = 4; return l; }
static void t_hide(void) {
  seen = "tt1 tt3 tt4"; ItemList l = three(); CHECK(!hide_watched_on() && !hide_row(&l) && l.n == 4, "off until turned on"); store_set("hideWatched", "true"); CHECK(hide_row(&l) == 2 && l.n == 2 && !strcmp(l.items[0].id, "tt2") && !strcmp(l.items[1].id, "tt4"), "a film and a series gone, a channel stays"); itemlist_clear(&l);
  l = three(); no = "tt2"; CHECK(hide_row(&l) == 3 && l.n == 1, "with Not for me's"); itemlist_clear(&l); seen = ""; no = ""; l = three(); CHECK(!hide_row(&l) && l.n == 4, "nothing seen"); itemlist_clear(&l); memset(&l, 0, sizeof l); CHECK(!hide_watched(&l) && !hide_watched(NULL), "an empty row");
  /* a series seen to the end whose page comes after the row */
  begun = "tt3"; ended = "tt3"; asks = redone = 0; l = three(); CHECK(!hide_watched(&l) && l.n == 4, "its page not here: it stays for now"); hide_tick(1, redo); CHECK(asks == 1 && redone == 1, "its page asked for, the rows again (%d %d)", asks, redone);
  CHECK(hide_watched(&l) == 1 && l.n == 3 && !strcmp(l.items[2].id, "tt4"), "and it goes"); itemlist_clear(&l); hide_tick(2, redo); l = three(); CHECK(hide_watched(&l) == 1, "at once the next time"); itemlist_clear(&l); hide_tick(3, redo); CHECK(asks == 1 && redone == 1, "nothing asked twice");
  begun = "tt3 more"; ended = ""; l = three(); CHECK(!hide_watched(&l), "its marks changed: it is back until its page says"); hide_tick(4, redo); CHECK(asks == 2 && redone == 1 && !hide_watched(&l), "not all seen: it stays, the rows left alone"); itemlist_clear(&l);
  begun = "tt3 again"; ended = "tt3"; hold = 1; l = three(); hide_watched(&l); hide_tick(5, redo); CHECK(asks == 3 && redone == 1, "waiting"); begun = "tt3 other"; hide_watched(&l); late(aPage, lateUd); CHECK(!hide_watched(&l), "an answer for marks of before says nothing"); hold = 0; hide_tick(6, redo); CHECK(redone == 2 && hide_watched(&l) == 1, "asked again"); itemlist_clear(&l);
  begun = ended = ""; l = three(); CHECK(!hide_watched(&l) && asks == 4, "never begun: never asked"); itemlist_clear(&l);
  { static char all[4096]; all[0] = 0; ItemList b; for (int i = 0; i < 130; i++) snprintf(all + strlen(all), sizeof all - strlen(all), "s%03d ", i); begun = ended = all; asks = redone = 0; double t = 10; /* more of them than are kept: it comes to rest */
    for (int turn = 0; turn < 4; turn++) { memset(&b, 0, sizeof b); b.items = calloc(130, sizeof(Item)); for (int i = 0; i < 130; i++) { char id[8]; snprintf(id, sizeof id, "s%03d", i); b.items[i] = film(id, id); snprintf(b.items[i].type, 16, "series"); } b.n = 130; hide_watched(&b); for (int q = 0; q < 80; q++) hide_tick(t += 1, redo); if (turn < 3) itemlist_clear(&b); }
    CHECK(redone == 1 && asks > 50 && asks <= 96 && b.n == 130 - asks, "many: %d asked, %d left, the rows again %d time(s)", asks, b.n, redone); itemlist_clear(&b); begun = ended = ""; } store_set("hideWatched", "false"); }
int main(void) {
  const char *dir = "/tmp/sb_eight_test"; char cmd[200]; snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s", dir, dir); if (system(cmd)) {} store_init(dir);
  t_said(); t_slow(); t_speak(); t_recent(); t_lists(); t_hide(); printf("%d checks, %d failed\n", checks, fails); return fails != 0; }
