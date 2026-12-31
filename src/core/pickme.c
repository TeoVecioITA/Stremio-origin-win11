#include "core/pickme.h"
#include "core/folders.h"
#include "core/json.h"
#include "core/kids.h"
#include "core/taste.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define NSRC 6
#define WAIT_S 7.0      /* the catalogs not here by then are done without */
#define META_S 5.0
typedef struct { Item it; int run, rated, mine, gone; float rating; } Cand; /* run: minutes, 0 not known; mine: a For you pick */
static struct { PickAsk a; int st, nsrc, back[NSRC], left, tries, cur, asked, again; unsigned gen, mgen; double t0, tm, now; Cand *c; int n, cap; } Q;
static char seen[200][SB_ID]; static int nseen; /* proposed already (since the app started, the last 200) */
static uint32_t rnd(void) { static uint32_t s; if (!s) { s = (uint32_t)time(NULL) * 2654435761u; if (!s) s = 1; } s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }

int pick_genres(const char **out, int max) { folds_refresh(); int n, k = 0; FoldSec *s = folds(&n); for (int i = 0; i < n; i++) if (s[i].kind == FS_GENRE) for (int j = 0; j < s[i].n && k < max; j++) out[k++] = s[i].f[j].name; return k; }
int pick_fits(int series, int run, int lim) { if (!lim) return 1; if (run <= 0) return 0; return run <= lim + 5 && (series || lim < 60 || run >= 40); } /* (five minutes over are the credits; a short is no film for an evening) */
int pick_state(void) { return Q.st; }
const Item *pick_item(int *m) { if (Q.st != PICK_FOUND) return NULL; if (m) *m = Q.c[Q.cur].run; return &Q.c[Q.cur].it; }
void pick_stop(void) { Q.gen++; Q.mgen++; free(Q.c); Q.c = NULL; Q.n = Q.cap = 0; Q.left = 0; Q.st = PICK_IDLE; }

static int started(const Item *it) { if (lib_item_watched(it)) return 1; const cJSON *s = js_obj(lib_get(it->id), "state"); return *js_str(s, "lastWatched", "") != 0; } /* (a series begun is in Continue Watching: not news) */
static void add(const Item *it, int mine) {
  if (!it->id[0] || !it->name[0]) return;
  int film = !strcmp(it->type, "movie"); if (!film && strcmp(it->type, "series")) return; if (Q.a.type == (film ? PICK_SERIES : PICK_FILM)) return;
  for (int i = 0; i < Q.n; i++) if (!strcmp(Q.c[i].it.id, it->id)) { Q.c[i].mine |= mine; return; }
  if (Q.n == Q.cap) { int k = Q.cap ? Q.cap * 2 : 64; Cand *g = k > 1024 ? NULL : realloc(Q.c, (size_t)k * sizeof *g); if (!g) return; Q.c = g; Q.cap = k; }
  Cand *c = &Q.c[Q.n]; memset(c, 0, sizeof *c); c->it = *it; c->it.cw = 0; c->it.videoId[0] = 0; c->mine = mine; if (started(it)) return;
  const char *r = strstr(it->metaLine, "IMDb "); if (r) { c->rating = (float)atof(r + 5); c->rated = c->rating > 0; } c->run = sb_runtime_min(it->metaLine); Q.n++; }
static void take(ItemList *l, int mine) { taste_hide_list(l); for (int i = 0; i < l->n; i++) add(&l->items[i], mine); }
static void on_cat(ItemList *l, int cached, void *ud) { (void)cached; uintptr_t u = (uintptr_t)ud; int i = (int)(u & 15);
  if ((u >> 4) != (Q.gen & 0xffffff) || i >= Q.nsrc || Q.back[i]) { itemlist_free(l); return; } /* (another search, or the fresh copy after the kept one) */
  Q.back[i] = 1; Q.left--; if (l) { take(l, 0); itemlist_free(l); } }

/* by the lot: the better rated, and what this person's taste already picked, come out more often */
static int was_seen(const char *id) { for (int i = 0; i < nseen && i < 200; i++) if (!strcmp(seen[i], id)) return 1; return 0; }
static float weight(const Cand *c, int low) {
  if (c->gone || was_seen(c->it.id)) return 0; if (c->run > 0 && !pick_fits(!strcmp(c->it.type, "series"), c->run, Q.a.minutes)) return 0; if (c->rated && c->rating < 6 && !low) return 0;
  float w = !c->rated ? 1 : c->rating < 6 ? 0.3f : 1 + (c->rating - 6) * 1.2f; return c->mine ? w * 3 : w; }
static int draw_lot(void) { for (int low = 0; low < 2; low++) { float all = 0; for (int i = 0; i < Q.n; i++) all += weight(&Q.c[i], low); if (all <= 0) continue;
    float at = (float)(rnd() >> 8) / 16777216.0f * all; int last = -1; for (int i = 0; i < Q.n; i++) { float w = weight(&Q.c[i], low); if (w <= 0) continue; last = i; if (at < w) return i; at -= w; } return last; } return -1; }
static void found(void) { snprintf(seen[nseen++ % 200], SB_ID, "%s", Q.c[Q.cur].it.id); Q.st = PICK_FOUND; fprintf(stderr, "[pick] one of %d after %d pages, in %.1f s\n", Q.n, Q.tries, Q.now - Q.t0); }
static void go(void);
static void judge(cJSON *m) { /* the title's page came (NULL: it did not) */
  Cand *c = &Q.c[Q.cur]; Q.asked = 0; Q.mgen++;
  if (m) { if (!c->run) c->run = sb_runtime_min(js_str(m, "runtime", "")); if (kids_on() && kids_class_meta(m) != KG_KIDS) c->gone = 1;
    if (!c->it.description[0]) snprintf(c->it.description, sizeof c->it.description, "%s", js_str(m, "description", "")); if (!c->it.background[0]) snprintf(c->it.background, sizeof c->it.background, "%s", js_str(m, "background", ""));
    if (!c->it.logo[0]) snprintf(c->it.logo, sizeof c->it.logo, "%s", js_str(m, "logo", "")); char ln[96]; sb_meta_line(m, ln, sizeof ln); if (strlen(ln) > strlen(c->it.metaLine)) snprintf(c->it.metaLine, sizeof c->it.metaLine, "%s", ln); }
  if (!c->gone && pick_fits(!strcmp(c->it.type, "series"), c->run, Q.a.minutes)) { found(); return; } c->gone = 1; go(); }
static void on_page(cJSON *m, void *ud) { if ((unsigned)(uintptr_t)ud != Q.mgen || !Q.asked) return; judge(m); }
static void go(void) { /* the next title drawn */
  Q.cur = Q.tries >= PICK_TRIES ? -1 : draw_lot(); if (Q.cur < 0 && nseen && !Q.again && Q.tries < PICK_TRIES) { Q.again = 1; nseen = 0; Q.cur = draw_lot(); } /* (all of them proposed: from the first again) */
  if (Q.cur < 0) { Q.st = PICK_NONE; fprintf(stderr, "[pick] nothing among %d, %d pages asked\n", Q.n, Q.tries); return; }
  Cand *c = &Q.c[Q.cur]; if (c->run > 0 && c->it.description[0]) { found(); return; }
  Q.tries++; Q.tm = Q.now; Q.asked = 1; Q.mgen++; sb_meta(c->it.type, c->it.id, on_page, (void *)(uintptr_t)Q.mgen); }

static void ask(const FoldSrc *s) { static CatalogDef d; if (Q.nsrc >= NSRC || !sb_disc_def_at(s->ai, s->ci, s->genre, &d)) return; int i = Q.nsrc++; Q.back[i] = 0; Q.left++; sb_catalog(&d, on_cat, (void *)(uintptr_t)(((uintptr_t)(Q.gen & 0xffffff) << 4) | (uintptr_t)i)); }
void pick_start(const PickAsk *a) {
  pick_stop(); Q.a = *a; Q.st = PICK_LOOKING; Q.nsrc = Q.tries = Q.asked = Q.again = 0; Q.cur = -1; Q.t0 = Q.now; folds_refresh(); int n; FoldSec *s = folds(&n), *g = NULL; for (int i = 0; i < n; i++) if (s[i].kind == FS_GENRE) g = &s[i];
  int any = !a->genre[0], from[4], nf = 0; if (g && any) { for (int t = 0; t < 40 && nf < 4 && nf < g->n; t++) { int k = (int)(rnd() % (unsigned)g->n), dup = 0; for (int q = 0; q < nf; q++) dup |= from[q] == k; if (!dup) from[nf++] = k; } }
  else if (g) for (int i = 0; i < g->n && !nf; i++) if (!strcmp(g->f[i].name, a->genre)) from[nf++] = i;
  for (int turn = 0; turn < NSRC; turn++) for (int k = 0; k < nf; k++) { const Fold *f = &g->f[from[k]]; int film = any ? (turn + k) & 1 : turn & 1; /* (films and series in turn, each genre's first lists first) */
      if (a->type) film = a->type == PICK_FILM; int want = a->type ? turn : turn / 2, at = 0; for (int i = 0; i < f->n; i++) if (!strcmp(f->src[i].type, film ? "movie" : "series") && at++ == want) { ask(&f->src[i]); break; } }
  if (any) { ItemList l = { 0 }; if (taste_row(&l, 40) > 0) take(&l, 1); itemlist_clear(&l); }
  fprintf(stderr, "[pick] asking %d catalogs\n", Q.nsrc); }
void pick_next(void) { if (Q.st != PICK_FOUND && Q.st != PICK_NONE) return; Q.st = PICK_LOOKING; Q.tries = Q.again = 0; Q.t0 = Q.now; Q.cur = -1; Q.left = 0; if (Q.n) go(); else Q.st = PICK_NONE; }
void pick_tick(double now) { Q.now = now; if (Q.st != PICK_LOOKING) return;
  if (Q.asked) { if (now - Q.tm > META_S) judge(NULL); return; }
  if (Q.cur < 0 && (Q.left <= 0 || now - Q.t0 > WAIT_S)) { Q.left = 0; for (int i = 0; i < Q.nsrc; i++) Q.back[i] = 1; go(); } }
