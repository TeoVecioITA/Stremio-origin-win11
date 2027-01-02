/* What is playing, for Discord (see presence.h). */
#include "core/presence.h"
#include "cJSON.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- words ---- */
/* one character of UTF-8 at s: its bytes, its code; 0 at a byte that is none */
static int u8_one(const unsigned char *s, unsigned *cp) {
  if (s[0] < 0x80) { *cp = s[0]; return 1; }
  int n = s[0] >= 0xc2 && s[0] <= 0xdf ? 2 : (s[0] & 0xf0) == 0xe0 ? 3 : s[0] >= 0xf0 && s[0] <= 0xf4 ? 4 : 0; if (!n) return 0;
  unsigned c = s[0] & (0xffu >> (n + 1)); for (int i = 1; i < n; i++) { if ((s[i] & 0xc0) != 0x80) return 0; c = c << 6 | (s[i] & 0x3fu); }
  if ((n == 3 && (c < 0x800 || (c >= 0xd800 && c <= 0xdfff))) || (n == 4 && (c < 0x10000 || c > 0x10ffff))) return 0;
  *cp = c; return n; }
/* a line as Discord takes it: whole characters only, on one line, no longer than max UTF-16 units ("…" where it was cut) */
static void line_put(char *out, size_t cap, const char *in, int max) {
  const unsigned char *s = (const unsigned char *)in; size_t o = 0, cut = 0; int u = 0, sp = 0, over = 0; out[0] = 0;
  while (*s) { unsigned c = 0; int n = u8_one(s, &c); if (!n) { s++; continue; }
    if (c <= ' ' || (c >= 0x7f && c <= 0xa0) || c == 0x2028 || c == 0x2029) { sp = o > 0; s += n; continue; }
    int w = (c > 0xffff ? 2 : 1) + sp; if (u + w > max || o + (size_t)(n + sp) + 4 > cap) { over = 1; break; }
    if (sp) { out[o++] = ' '; sp = 0; }
    memcpy(out + o, s, (size_t)n); o += (size_t)n; s += n; u += w; if (u <= max - 1) cut = o; }
  if (over) { o = cut; while (o && out[o - 1] == ' ') o--; memcpy(out + o, "\xe2\x80\xa6", 3); o += 3; }
  else if (u == 1) { memcpy(out + o, "\xe2\x80\x8b", 3); o += 3; } /* (one character alone, a film called "M": Discord wants two; this one is not seen) */
  out[o] = 0; }
static int ends_in(const char *s, const char *e) { size_t a = strlen(s), b = strlen(e); if (a < b) return 0; for (size_t i = 0; i < b; i++) { char c = s[a - b + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != e[i]) return 0; } return 1; }
/* a name that is no name: an address, or a file's */
static int not_a_name(const char *s) {
  static const char *const EXT[] = { ".mkv", ".mp4", ".avi", ".m3u8", ".m3u", ".mpd", ".mov", ".webm", ".wmv", ".m2ts", ".iso", ".torrent", NULL };
  if (!s[0] || strstr(s, "://") || strstr(s, "magnet:") || strstr(s, "www.") || (strchr(s, '/') && strchr(s, '.') && !strchr(s, ' '))) return 1;
  for (int i = 0; EXT[i]; i++) if (ends_in(s, EXT[i])) return 1;
  return 0; }

/* ---- pictures and pages ---- */
static int imdb_ok(const char *id) { if (strncmp(id, "tt", 2)) return 0; size_t n = strspn(id + 2, "0123456789"); return n >= 5 && n <= 10 && !id[2 + n]; }
/* the sites whose posters are anybody's: no key, no name in their addresses */
static const char *const HOSTS[] = { "images.metahub.space", "image.tmdb.org", "media.kitsu.app", "media.kitsu.io", "s4.anilist.co", "artworks.thetvdb.com", "static.tvmaze.com", NULL };
static int public_pic(const char *u) {
  if (strncmp(u, "https://", 8) || strlen(u) > PRES_URL) return 0; const char *h = u + 8, *p = strchr(h, '/'); if (!p || !p[1]) return 0;
  if (strspn(p, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789/._-") != strlen(p) || strstr(p, "..")) return 0; /* (a plain path: nothing asked with it) */
  for (int i = 0; HOSTS[i]; i++) if (strlen(HOSTS[i]) == (size_t)(p - h) && !strncmp(h, HOSTS[i], (size_t)(p - h))) return 1;
  return 0; }
int presence_poster(const char *url, const char *imdb, char *out, size_t cap) {
  int tt = imdb && imdb_ok(imdb), pub = url && public_pic(url); out[0] = 0;
  if (pub && !(tt && !strncmp(url, "https://images.metahub.space/", 29))) { if (strlen(url) >= cap) return 0; snprintf(out, cap, "%s", url); return 1; }
  if (tt) { snprintf(out, cap, "https://images.metahub.space/poster/medium/%s/img", imdb); return 1; } /* (any other address is left here: the same film's poster by its public id) */
  return 0; }

/* ---- the activity ---- */
static int num_ok(double v) { return isfinite(v) && v > 0 && v < 1e6; }
/* the bar: Discord fills it by the clock from start to end, so at another speed both are as far as they really are */
static void times_put(PresAct *a, const PresNow *n, long long now) {
  double r = num_ok(n->rate) && n->rate >= 0.1 && n->rate <= 10 ? n->rate : 1, p = num_ok(n->pos) ? n->pos : 0, d = num_ok(n->dur) ? n->dur : 0; if (d > 0 && p > d) p = d;
  a->start = now - (long long)(p * 1000 / r); if (d > 0) a->end = a->start + (long long)(d * 1000 / r); }
static void join(char *b, size_t cap, const char *s) { if (!s || !s[0]) return; size_t l = strlen(b); if (l + 1 < cap) snprintf(b + l, cap - l, "%s%s", l ? " \xc2\xb7 " : "", s); }
static void act_title(PresView *v, const PresNow *n, const PresOpts *o, const PresWords *w, long long now) {
  PresAct *a = &v->act; int pau = n->st == PRES_PAUSE; char s[640] = "", b[32]; a->kind = PRES_A_TITLE; a->named = o->title && n->known && !not_a_name(n->name);
  snprintf(a->mark, sizeof a->mark, "%s", pau ? "paused" : n->live && a->named ? "live" : "playing"); line_put(a->markTip, sizeof a->markTip, pau ? w->paused : n->live && a->named ? w->live : w->playing, 24);
  snprintf(a->pic, sizeof a->pic, "logo"); if (pau) join(s, sizeof s, w->paused);
  if (!a->named) { line_put(a->top, sizeof a->top, w->something, PRES_TXT); line_put(a->sub, sizeof a->sub, s, PRES_TXT); return; } /* (and no bar: a film's length can name it) */
  line_put(a->top, sizeof a->top, n->name, PRES_TXT);
  if (n->live) { if (!pau) join(s, sizeof s, w->live); }
  else if (n->episode > 0) { if (n->season >= 0) { snprintf(b, sizeof b, "S%d", n->season); join(s, sizeof s, b); } snprintf(b, sizeof b, "E%d", n->episode); join(s, sizeof s, b); }
  if (!n->live && !not_a_name(n->ep)) join(s, sizeof s, n->ep);
  line_put(a->sub, sizeof a->sub, s, PRES_TXT);
  if (o->poster) { char u[PRES_URL + 1]; if (presence_poster(n->poster, n->imdb, u, sizeof u)) memcpy(a->pic, u, sizeof u); }
  if (o->link && imdb_ok(n->imdb)) { snprintf(a->page, sizeof a->page, "https://www.imdb.com/title/%s/", n->imdb); line_put(a->pageLb, sizeof a->pageLb, w->page, PRES_LABEL); }
  if (pau) return; /* (paused: no times, or the bar would go on) */
  if (n->live) { if (!v->liveAt || strcmp(v->liveName, n->name)) { v->liveAt = now; snprintf(v->liveName, sizeof v->liveName, "%s", n->name); } a->start = v->liveAt; } /* (a channel: since when it is watched) */
  else times_put(a, n, now); }
#define WAIT_MAX 60000 /* a wait (buffering, the next episode loading) leaves what was shown for this long */
void presence_next(PresView *v, const PresNow *n, const PresOpts *o, const PresWords *w, long long now) {
  int keep = v->act.kind == PRES_A_TITLE && !memcmp(&v->o, o, sizeof *o); v->o = *o; /* (a choice changed: nothing of before it stays) */
  if (n->st == PRES_WAIT && keep && o->on && !o->kids) { if (!v->waitAt) v->waitAt = now; if (now >= v->waitAt && now - v->waitAt < WAIT_MAX) return; }
  else if (n->st != PRES_WAIT) v->waitAt = 0;
  memset(&v->act, 0, sizeof v->act); if (n->st < PRES_PLAY) v->liveAt = 0;
  if (!o->on || o->kids) return;
  if (n->st == PRES_PLAY || (n->st == PRES_PAUSE && o->paused)) act_title(v, n, o, w, now);
  else if (n->st != PRES_PAUSE && o->browse) { v->act.kind = PRES_A_BROWSE; line_put(v->act.top, sizeof v->act.top, w->browsing, PRES_TXT); snprintf(v->act.pic, sizeof v->act.pic, "logo"); } }
static int near_ms(long long a, long long b) { return (!a) == (!b) && (a > b ? a - b : b - a) <= 1500; }
int presence_same(const PresAct *a, const PresAct *b) {
  return a->kind == b->kind && a->named == b->named && near_ms(a->start, b->start) && near_ms(a->end, b->end) && !strcmp(a->top, b->top) && !strcmp(a->sub, b->sub) && !strcmp(a->pic, b->pic) &&
    !strcmp(a->mark, b->mark) && !strcmp(a->markTip, b->markTip) && !strcmp(a->page, b->page) && !strcmp(a->pageLb, b->pageLb); }
char *presence_json(const PresAct *a, long pid, unsigned nonce, int plain) {
  cJSON *j = cJSON_CreateObject(), *ar = cJSON_AddObjectToObject(j, "args"); char b[16]; cJSON_AddStringToObject(j, "cmd", "SET_ACTIVITY"); cJSON_AddNumberToObject(ar, "pid", (double)pid);
  if (!a || a->kind <= PRES_A_NONE) cJSON_AddNullToObject(ar, "activity"); /* (nothing: what was shown goes) */
  else { cJSON *c = cJSON_AddObjectToObject(ar, "activity"), *o; cJSON_AddNumberToObject(c, "type", 3); /* Watching */
    if (!plain) cJSON_AddNumberToObject(c, "status_display_type", a->named ? 2 : 0); /* (the friends' list: "Watching <title>", else the application's name) */
    if (a->top[0]) cJSON_AddStringToObject(c, "details", a->top);
    if (a->sub[0]) cJSON_AddStringToObject(c, "state", a->sub);
    if (a->start > 0) { o = cJSON_AddObjectToObject(c, "timestamps"); cJSON_AddNumberToObject(o, "start", (double)(a->start / 1000)); if (a->end > a->start) cJSON_AddNumberToObject(o, "end", (double)(a->end / 1000)); } /* (seconds, as this protocol's page has them) */
    o = cJSON_AddObjectToObject(c, "assets"); if (a->pic[0]) cJSON_AddStringToObject(o, "large_image", a->pic);
    if (a->page[0] && !plain) cJSON_AddStringToObject(o, "large_url", a->page); /* (the picture opens the same page as the button) */
    if (a->mark[0]) { cJSON_AddStringToObject(o, "small_image", a->mark); cJSON_AddStringToObject(o, "small_text", a->markTip); }
    if (a->page[0]) { cJSON *l = cJSON_AddArrayToObject(c, "buttons"); o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "label", a->pageLb); cJSON_AddStringToObject(o, "url", a->page); cJSON_AddItemToArray(l, o); }
    cJSON_AddBoolToObject(c, "instance", 0); }
  snprintf(b, sizeof b, "%u", nonce); cJSON_AddStringToObject(j, "nonce", b);
  char *s = cJSON_PrintUnformatted(j); cJSON_Delete(j); return s; }
int presence_id_ok(const char *id) { size_t n = id ? strspn(id, "0123456789") : 0; return n >= 17 && n <= 20 && !id[n]; }

/* ---- the talk ---- */
enum { L_AWAY, L_HELLO, L_READY };
#define SETTLE 800        /* a change is told once it has stood this long (a seek of many steps is one)... */
#define SETTLE_MAX 4000   /* ...or this long after the first of a run of them */
#define RATE_MS 20000     /* Discord takes 5 updates in 20 s: 4 are used, the fifth is kept for taking it away */
#define HELLO_MAX 10000
#define IDLE_MAX 30000    /* nothing shown for this long: the pipe is let go until there is something again */
#define PAUSE_MIN 5000
#define PAUSE_MAX 60000
static void say_once(PresLink *l, int what, const char *s) { if (l->told == what) return; l->told = what; fprintf(stderr, "[discord] %s\n", s); } /* (each state once, not at every try) */
static unsigned rd32(const unsigned char *b) { return (unsigned)b[0] | (unsigned)b[1] << 8 | (unsigned)b[2] << 16 | (unsigned)b[3] << 24; }
static void wr32(unsigned char *b, unsigned v) { for (int i = 0; i < 4; i++) b[i] = (unsigned char)(v >> (8 * i)); }
static int frame_put(PresLink *l, int op, const void *s, size_t n) { /* (one write: the two halves apart break the pipe) */
  unsigned char *b = malloc(n + 8); if (!b) return 0; wr32(b, (unsigned)op); wr32(b + 4, (unsigned)n); if (n) memcpy(b + 8, s, n);
  int ok = l->p.put(l->p.ud, b, (int)(n + 8)); free(b); return ok; }
static int act_put(PresLink *l, const PresAct *a) { char *s = presence_json(a, l->pid, ++l->nonce, l->plain); if (!s) return 0; l->actNonce = l->nonce; int ok = frame_put(l, PRES_OP_FRAME, s, strlen(s)); cJSON_free(s); return ok; }
void presence_link_init(PresLink *l, const PresPipe *p, const char *appId, long pid) { memset(l, 0, sizeof *l); l->p = *p; l->pid = pid; snprintf(l->app, sizeof l->app, "%s", appId ? appId : ""); l->refused = !presence_id_ok(l->app); }
static int later(PresLink *l, long long ms) { l->pause = l->pause ? l->pause * 2 : PAUSE_MIN; if (l->pause > PAUSE_MAX) l->pause = PAUSE_MAX; l->nextAt = ms + l->pause; return (int)l->pause; }
static void hang(PresLink *l) { l->p.hang(l->p.ud); l->st = L_AWAY; l->nin = 0; l->chgAt = l->idleAt = 0; memset(&l->cur, 0, sizeof l->cur); } /* (Discord takes an activity away with its pipe) */
static int lost(PresLink *l, long long ms) {
  if (l->st == L_READY && ms - l->readyAt > PAUSE_MAX) l->pause = 0; /* (it had gone well: soon again) */
  hang(l); if (l->refused) { say_once(l, 4, "the application id is not one Discord knows: off"); return -1; }
  say_once(l, 3, "gone; trying again now and then"); return later(l, ms); }
static const char *jstr(const cJSON *o, const char *k) { const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k); return cJSON_IsString(v) && v->valuestring ? v->valuestring : ""; }
/* a frame from Discord; 0: the talk is over. Only how things went is read: who the user is there is nobody's business here */
static int heard(PresLink *l, int op, const char *s, size_t n, long long ms) {
  if (op == PRES_OP_PING) return frame_put(l, PRES_OP_PONG, s, n);
  if (op != PRES_OP_CLOSE && op != PRES_OP_FRAME) return 1;
  cJSON *j = cJSON_ParseWithLength(s, n); int ok = 1; const cJSON *c = cJSON_GetObjectItemCaseSensitive(op == PRES_OP_CLOSE ? j : cJSON_GetObjectItemCaseSensitive(j, "data"), "code"); int code = cJSON_IsNumber(c) ? c->valueint : 0;
  if (op == PRES_OP_CLOSE) { ok = 0; fprintf(stderr, "[discord] closed by Discord (code %d)\n", code); if (code == 4000) l->refused = 1; }
  else if (!strcmp(jstr(j, "evt"), "READY")) { if (l->st == L_HELLO) { l->st = L_READY; l->readyAt = ms; l->plain = 0; memset(&l->cur, 0, sizeof l->cur); say_once(l, 1, "connected"); } }
  else if (!strcmp(jstr(j, "evt"), "ERROR")) { char b[16]; snprintf(b, sizeof b, "%u", l->actNonce);
    if (!strcmp(jstr(j, "nonce"), b)) { fprintf(stderr, "[discord] an update refused (code %d)\n", code); if (!l->plain) { l->plain = 1; l->cur.kind = -1; } } } /* (once more without the newer fields; refused again: left so) */
  cJSON_Delete(j); return ok; }
static int listen_all(PresLink *l, long long ms) {
  for (int k = 0; k < 32; k++) { int r = l->p.take(l->p.ud, l->in + l->nin, PRES_IN - l->nin); if (r < 0) return 0;
    l->nin += r;
    while (l->nin >= 8) { unsigned op = rd32(l->in), n = rd32(l->in + 4); if (op > PRES_OP_PONG || n > PRES_IN - 8) return 0; /* (not Discord's) */
      if ((unsigned)l->nin < n + 8) break;
      if (!heard(l, (int)op, (const char *)l->in + 8, n, ms)) return 0;
      l->nin -= (int)n + 8; memmove(l->in, l->in + n + 8, (size_t)l->nin); }
    if (!r) return 1; }
  return 1; }
static long long room_in(const PresLink *l, int most, long long ms) { /* how long until another send is within the limit */
  if (l->nsent < most) return 0; long long t = l->sentAt[(l->nsent - most) % 5] + RATE_MS - ms; return t > 0 ? t : 0; }
static void sent(PresLink *l, long long ms) { l->sentAt[l->nsent++ % 5] = ms; if (l->nsent >= 1000) l->nsent -= 500; }
int presence_step(PresLink *l, const PresAct *want, int on, long long ms) {
  int some = on && want->kind > PRES_A_NONE; if (l->refused) { if (l->st != L_AWAY) hang(l); return -1; }
  if (l->st == L_AWAY) {
    if (!some) { l->pause = l->nextAt = 0; return -1; } /* (nothing to show: Discord is not even looked for; the next film asks at once) */
    if (ms < l->nextAt) return (int)(l->nextAt - ms);
    if (!l->p.dial(l->p.ud)) { say_once(l, 2, "not running; trying again now and then"); return later(l, ms); }
    char b[64]; snprintf(b, sizeof b, "{\"v\":1,\"client_id\":\"%s\"}", l->app); l->st = L_HELLO; l->hsAt = ms; l->nin = 0;
    return frame_put(l, PRES_OP_HELLO, b, strlen(b)) ? 50 : lost(l, ms); }
  if (!on) { presence_bye(l, ms); return -1; }
  if (!listen_all(l, ms)) return lost(l, ms);
  if (l->st == L_HELLO) return ms - l->hsAt > HELLO_MAX ? lost(l, ms) : 100;
  if (!some && l->cur.kind == PRES_A_NONE) { l->chgAt = 0; if (!l->idleAt) l->idleAt = ms; if (ms - l->idleAt < IDLE_MAX) return 1000; presence_bye(l, ms); return -1; }
  l->idleAt = 0; if (presence_same(want, &l->cur)) { l->chgAt = 0; return 1000; }
  if (!l->chgAt) { l->chgAt = l->seenAt = ms; l->seen = *want; } else if (!presence_same(want, &l->seen)) { l->seenAt = ms; l->seen = *want; }
  long long w = l->seenAt + SETTLE - ms, x = l->chgAt + SETTLE_MAX - ms, r = room_in(l, some ? 4 : 5, ms); if (x < w) w = x;
  if (!some) w = 0; /* (taken away: at once) */
  if (r > w) w = r;
  if (w > 0) return w < 1000 ? (int)w : 1000;
  if (!act_put(l, want)) return lost(l, ms);
  l->cur = *want; l->chgAt = 0; sent(l, ms); return 250; } /* (soon back for the answer) */
void presence_bye(PresLink *l, long long ms) {
  if (l->st == L_READY) { if (l->cur.kind != PRES_A_NONE && !room_in(l, 5, ms) && act_put(l, NULL)) sent(l, ms); /* (past the limit the pipe's end does it alone) */ frame_put(l, PRES_OP_CLOSE, "{}", 2); say_once(l, 5, "goodbye"); }
  if (l->st != L_AWAY) hang(l); l->pause = l->nextAt = 0; }
