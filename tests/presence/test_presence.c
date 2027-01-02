/* What Discord is told (src/core/presence.c), and the talk with it over a pipe made of memory. */
#include "core/presence.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int nf, nc;
#define CHECK(c) do { nc++; if (!(c)) { nf++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static void is_(int ln, const char *got, const char *want) { nc++; if (strcmp(got, want)) { nf++; printf("FAIL line %d: \"%s\", not \"%s\"\n", ln, got, want); } }
#define IS(g, w) is_(__LINE__, g, w)
#define ELL "\xe2\x80\xa6"
#define DOT " \xc2\xb7 "
static const PresWords W = { "Watching something", "Playing", "Paused", "Live", "Choosing something to watch", "View on IMDb" };
static const PresOpts ON = { 1, 0, 1, 1, 1, 0, 1 };
#define T0 1800000000000LL
static PresNow film(void) { PresNow n; memset(&n, 0, sizeof n); n.st = PRES_PLAY; n.known = 1; n.season = n.episode = -1; n.pos = 600; n.dur = 7200; n.rate = 1;
  strcpy(n.name, "Dune"); strcpy(n.imdb, "tt1160419"); strcpy(n.poster, "https://image.tmdb.org/t/p/w500/abc.jpg"); return n; }
static PresAct act_of(const PresNow *n, const PresOpts *o) { static PresView v; memset(&v, 0, sizeof v); presence_next(&v, n, o, &W, T0); return v.act; }
static int units(const char *s) { int u = 0; for (; *s; s++) if (((unsigned char)*s & 0xc0) != 0x80) u += (unsigned char)*s >= 0xf0 ? 2 : 1; return u; }
static int whole(const char *s) { const unsigned char *p = (const unsigned char *)s; while (*p) { int k = *p < 0x80 ? 1 : (*p & 0xe0) == 0xc0 ? 2 : (*p & 0xf0) == 0xe0 ? 3 : (*p & 0xf8) == 0xf0 ? 4 : 0; if (!k) return 0; for (int i = 1; i < k; i++) if ((p[i] & 0xc0) != 0x80) return 0; p += k; } return 1; }
static const cJSON *at(const cJSON *j, const char *path) { char b[100]; snprintf(b, sizeof b, "%s", path); for (char *t = strtok(b, "."); t && j; t = strtok(NULL, ".")) j = cJSON_GetObjectItemCaseSensitive(j, t); return j; }
static const char *str(const cJSON *j, const char *path) { const cJSON *v = at(j, path); return cJSON_IsString(v) ? v->valuestring : ""; }
static double num(const cJSON *j, const char *path) { const cJSON *v = at(j, path); return cJSON_IsNumber(v) ? v->valuedouble : -1; }

/* ---- the lines ---- */
static void lines(void) {
  PresNow n = film(); PresAct a = act_of(&n, &ON); CHECK(a.kind == PRES_A_TITLE && a.named); IS(a.top, "Dune"); IS(a.sub, ""); IS(a.mark, "playing"); IS(a.markTip, "Playing");
  n.season = 2; n.episode = 5; strcpy(n.ep, "The \"Gift\" \\ part"); a = act_of(&n, &ON); IS(a.sub, "S2" DOT "E5" DOT "The \"Gift\" \\ part");
  n.season = -1; a = act_of(&n, &ON); IS(a.sub, "E5" DOT "The \"Gift\" \\ part");
  n.season = 0; n.ep[0] = 0; a = act_of(&n, &ON); IS(a.sub, "S0" DOT "E5"); n.st = PRES_PAUSE; a = act_of(&n, &ON); IS(a.sub, "Paused" DOT "S0" DOT "E5"); IS(a.mark, "paused");
  n = film(); memset(n.name, 'a', 255); n.name[255] = 0; a = act_of(&n, &ON); CHECK(units(a.top) == PRES_TXT && !strcmp(a.top + 127, ELL));
  n.name[128] = 0; a = act_of(&n, &ON); CHECK(strlen(a.top) == 128); /* (just fits: not cut) */
  n.name[0] = 0; for (int i = 0; i < 10; i++) strcat(n.name, "a"); for (int i = 0; i < 122; i++) strcat(n.name, "\xc3\xa9"); a = act_of(&n, &ON); CHECK(whole(a.top) && units(a.top) == PRES_TXT);
  n.name[0] = 0; for (int i = 0; i < 100; i++) strcat(n.name, "b"); for (int i = 0; i < 38; i++) strcat(n.name, "\xf0\x9f\x8e\xac"); a = act_of(&n, &ON); CHECK(whole(a.top) && units(a.top) == 127); /* (a character of two units is never halved) */
  strcpy(n.name, "Am\xc3\xa9lie \xc3"); a = act_of(&n, &ON); IS(a.top, "Am\xc3\xa9lie"); strcpy(n.name, "a\xff\xc0\x80" "b\xed\xa0\x80" "c"); a = act_of(&n, &ON); IS(a.top, "abc");
  strcpy(n.name, "  Two\r\n\tlines \x01 here  "); a = act_of(&n, &ON); IS(a.top, "Two lines here");
  strcpy(n.name, "M"); a = act_of(&n, &ON); CHECK(units(a.top) == 2 && a.top[0] == 'M' && whole(a.top));
  /* names that are none */
  static const char *const NO[] = { "", "Dune.2021.2160p.mkv", "FILM.MP4", "https://h.example/KEY/f", "magnet:?xt=urn:btih:abc", "www.h.example", "h.example/a/b.ts" };
  for (size_t i = 0; i < sizeof NO / sizeof *NO; i++) { n = film(); strcpy(n.name, NO[i]); a = act_of(&n, &ON); IS(a.top, "Watching something"); CHECK(!a.named && !a.page[0] && !a.start); IS(a.pic, "logo"); }
  n = film(); strcpy(n.name, "Fahrenheit 9/11"); a = act_of(&n, &ON); IS(a.top, "Fahrenheit 9/11"); strcpy(n.name, "Mr. Right / Mr. Wrong"); a = act_of(&n, &ON); CHECK(a.named);
  n = film(); n.known = 0; a = act_of(&n, &ON); IS(a.top, "Watching something"); CHECK(!a.named);
  n = film(); n.episode = 1; n.season = 1; strcpy(n.ep, "show.s01e01.mkv"); a = act_of(&n, &ON); IS(a.sub, "S1" DOT "E1"); }

/* ---- the JSON ---- */
static void json(void) {
  PresNow n = film(); strcpy(n.name, "\"Q\" \\ \xc3\xa9"); PresAct a = act_of(&n, &ON); char *s = presence_json(&a, 4242, 7, 0); cJSON *j = cJSON_Parse(s); CHECK(j != NULL);
  IS(str(j, "cmd"), "SET_ACTIVITY"); IS(str(j, "nonce"), "7"); CHECK(num(j, "args.pid") == 4242); CHECK(num(j, "args.activity.type") == 3); CHECK(num(j, "args.activity.status_display_type") == 2);
  IS(str(j, "args.activity.details"), "\"Q\" \\ \xc3\xa9"); CHECK(!at(j, "args.activity.state")); IS(str(j, "args.activity.assets.large_image"), "https://image.tmdb.org/t/p/w500/abc.jpg"); IS(str(j, "args.activity.assets.small_image"), "playing");
  CHECK(num(j, "args.activity.timestamps.start") == (double)(T0 / 1000 - 600)); CHECK(num(j, "args.activity.timestamps.end") == (double)(T0 / 1000 + 6600));
  const cJSON *b = at(j, "args.activity.buttons"); CHECK(cJSON_GetArraySize(b) == 1); IS(str(cJSON_GetArrayItem(b, 0), "url"), "https://www.imdb.com/title/tt1160419/"); IS(str(cJSON_GetArrayItem(b, 0), "label"), "View on IMDb"); cJSON_Delete(j); cJSON_free(s);
  s = presence_json(&a, 1, 8, 1); CHECK(!strstr(s, "status_display_type") && !strstr(s, "large_url") && strstr(s, "buttons")); cJSON_free(s);
  s = presence_json(NULL, 1, 9, 0); j = cJSON_Parse(s); CHECK(cJSON_IsNull(at(j, "args.activity"))); cJSON_Delete(j); cJSON_free(s);
  PresWords w = W; w.page = "The button whose words go on for much too long"; static PresView v; memset(&v, 0, sizeof v); presence_next(&v, &n, &ON, &w, T0); CHECK(units(v.act.pageLb) == PRES_LABEL);
  CHECK(presence_id_ok("12345678901234567") && presence_id_ok("12345678901234567890")); CHECK(!presence_id_ok("") && !presence_id_ok(NULL) && !presence_id_ok("1234567890123456") && !presence_id_ok("123456789012345678901") && !presence_id_ok("1234567890123456x")); }

/* ---- the bar ---- */
static void bar(void) {
  static PresView v; memset(&v, 0, sizeof v); PresNow n = film(); presence_next(&v, &n, &ON, &W, T0); PresAct a = v.act; CHECK(a.start == T0 - 600000 && a.end == a.start + 7200000);
  n.pos = 610.4; presence_next(&v, &n, &ON, &W, T0 + 10000); CHECK(presence_same(&v.act, &a)); /* (it only went on) */
  n.pos = 1200; presence_next(&v, &n, &ON, &W, T0 + 11000); CHECK(!presence_same(&v.act, &a)); CHECK(v.act.start == T0 + 11000 - 1200000); /* a seek */
  n.st = PRES_PAUSE; presence_next(&v, &n, &ON, &W, T0 + 12000); a = v.act; CHECK(!a.start && !a.end); IS(a.sub, "Paused"); presence_next(&v, &n, &ON, &W, T0 + 90000); CHECK(presence_same(&v.act, &a)); /* (paused: nothing moves) */
  n.pos = 300; presence_next(&v, &n, &ON, &W, T0 + 91000); CHECK(presence_same(&v.act, &a)); /* (nor with a seek) */
  n.st = PRES_PLAY; presence_next(&v, &n, &ON, &W, T0 + 100000); CHECK(v.act.start == T0 - 200000 && v.act.end == T0 + 7000000); /* on again, from there */
  n.rate = 2; presence_next(&v, &n, &ON, &W, T0 + 100000); CHECK(v.act.start == T0 - 50000 && v.act.end == v.act.start + 3600000); a = v.act; n.pos = 320; presence_next(&v, &n, &ON, &W, T0 + 110000); CHECK(presence_same(&v.act, &a)); /* (at 2x it keeps step) */
  n = film(); n.rate = 0; a = act_of(&n, &ON); CHECK(a.start == T0 - 600000); n.dur = 0; a = act_of(&n, &ON); CHECK(a.start && !a.end); n.dur = 100; a = act_of(&n, &ON); CHECK(a.end == T0); /* (past the end: full) */
  n.pos = -5; n.dur = -1; n.rate = -1; a = act_of(&n, &ON); CHECK(a.start == T0 && !a.end);
  /* a wait keeps what was shown for a minute; the next title, or a choice changed, does not wait for it */
  memset(&v, 0, sizeof v); n = film(); presence_next(&v, &n, &ON, &W, T0); a = v.act; n.st = PRES_WAIT; presence_next(&v, &n, &ON, &W, T0 + 1000); CHECK(presence_same(&v.act, &a)); presence_next(&v, &n, &ON, &W, T0 + 59000); CHECK(presence_same(&v.act, &a)); presence_next(&v, &n, &ON, &W, T0 + 62000); CHECK(v.act.kind == PRES_A_NONE);
  n.st = PRES_PLAY; presence_next(&v, &n, &ON, &W, T0 + 70000); CHECK(v.act.kind == PRES_A_TITLE); n.st = PRES_WAIT; PresOpts o = ON; o.title = 0; presence_next(&v, &n, &o, &W, T0 + 71000); CHECK(v.act.kind == PRES_A_NONE);
  /* a channel: since when it is watched, no end */
  memset(&v, 0, sizeof v); n = film(); n.live = 1; n.imdb[0] = n.poster[0] = 0; strcpy(n.name, "Channel 5"); presence_next(&v, &n, &ON, &W, T0); a = v.act; IS(a.sub, "Live"); IS(a.mark, "live"); IS(a.pic, "logo"); CHECK(a.start == T0 && !a.end && !a.page[0]);
  n.pos = 900; presence_next(&v, &n, &ON, &W, T0 + 300000); CHECK(presence_same(&v.act, &a)); strcpy(n.name, "Channel 6"); presence_next(&v, &n, &ON, &W, T0 + 310000); CHECK(v.act.start == T0 + 310000); }

/* ---- what is never said ---- */
static int says(const PresNow *n, const PresOpts *o, const char *what) { PresAct a = act_of(n, o); char *s = presence_json(&a, 1, 1, 0); int r = strstr(s, what) != NULL; cJSON_free(s); return r; }
static void privacy(void) {
  PresNow n = film(); n.season = 3; n.episode = 7; strcpy(n.ep, "Spoiler"); PresOpts o = ON; PresAct a;
  o.on = 0; a = act_of(&n, &o); CHECK(a.kind == PRES_A_NONE); o = ON; o.kids = 1; o.browse = 1; a = act_of(&n, &o); CHECK(a.kind == PRES_A_NONE); PresNow idle; memset(&idle, 0, sizeof idle); a = act_of(&idle, &o); CHECK(a.kind == PRES_A_NONE); /* a Kids profile: never */
  o = ON; a = act_of(&idle, &o); CHECK(a.kind == PRES_A_NONE); o.browse = 1; a = act_of(&idle, &o); CHECK(a.kind == PRES_A_BROWSE && !a.named && !a.start); IS(a.top, "Choosing something to watch");
  o = ON; o.title = 0; CHECK(says(&n, &o, "Watching something")); static const char *const HID[] = { "Dune", "Spoiler", "tt1160419", "tmdb", "S3", "E7", "timestamps", "imdb", "buttons" };
  for (size_t i = 0; i < sizeof HID / sizeof *HID; i++) CHECK(!says(&n, &o, HID[i])); n.live = 1; CHECK(!says(&n, &o, "\"live\"")); n.live = 0;
  o = ON; o.poster = 0; CHECK(!says(&n, &o, "tmdb") && !says(&n, &o, "metahub") && says(&n, &o, "\"logo\"")); o = ON; o.link = 0; CHECK(!says(&n, &o, "imdb.com"));
  o = ON; o.paused = 0; n.st = PRES_PAUSE; a = act_of(&n, &o); CHECK(a.kind == PRES_A_NONE); o.browse = 1; a = act_of(&n, &o); CHECK(a.kind == PRES_A_NONE); n.st = PRES_PLAY;
  static const char *const PRIV[] = { "https://addon.example/SECRET/poster.jpg", "http://image.tmdb.org/SECRET.jpg", "https://image.tmdb.org/a.jpg?api_key=SECRET", "https://image.tmdb.org@h.example/SECRET", "https://image.tmdb.org.h.example/SECRET", "https://image.tmdb.org:81/SECRET",
    "https://image.tmdb.org/a/../SECRET", "https://image.tmdb.org/a%2fSECRET", "https://image.tmdb.org/a#SECRET", "http://127.0.0.1:11470/SECRET", "file:///C:/Users/SECRET.jpg", "C:\\SECRET.jpg", "https://api.ratingposterdb.com/SECRET/imdb/poster-default/tt1160419.jpg", "https://image.tmdb.org" };
  for (size_t i = 0; i < sizeof PRIV / sizeof *PRIV; i++) { strcpy(n.poster, PRIV[i]); CHECK(!says(&n, &ON, "SECRET")); a = act_of(&n, &ON); IS(a.pic, "https://images.metahub.space/poster/medium/tt1160419/img"); n.imdb[0] = 0; a = act_of(&n, &ON); IS(a.pic, "logo"); CHECK(!a.page[0]); strcpy(n.imdb, "tt1160419"); }
  n.poster[0] = 0; static const char *const IDS[] = { "tt12", "tt1160419/SECRET", "tt1160419?x", "nm1160419", "ttSECRET", "tt123456789012" }; for (size_t i = 0; i < sizeof IDS / sizeof *IDS; i++) { strcpy(n.imdb, IDS[i]); a = act_of(&n, &ON); CHECK(!a.page[0]); IS(a.pic, "logo"); }
  strcpy(n.poster, "https://image.tmdb.org/"); for (int i = 0; i < 300; i++) strcat(n.poster, "x"); a = act_of(&n, &ON); IS(a.pic, "logo"); /* (too long for Discord) */ }

/* ---- the talk: Discord's end, in memory ---- */
#define GMAX 600
static struct { int up, open, dials, hangs, mute, gone, bad, chunk; unsigned char in[1 << 17]; int nin; int n, op[GMAX]; long long at[GMAX]; char *s[GMAX]; const char *reply; } F;
static long long now_ = 5000000; static PresLink L;
static void say_raw(int op, const char *s, int n) { unsigned char *b = F.in + F.nin; for (int i = 0; i < 4; i++) { b[i] = (unsigned char)((unsigned)op >> (8 * i)); b[4 + i] = (unsigned char)((unsigned)n >> (8 * i)); } memcpy(b + 8, s, (size_t)n); F.nin += n + 8; }
static void say(int op, const char *s) { say_raw(op, s, (int)strlen(s)); }
static int f_dial(void *ud) { (void)ud; F.dials++; if (!F.up) return 0; F.open = 1; F.nin = 0; F.gone = 0; return 1; }
static int f_put(void *ud, const void *p, int n) { (void)ud; const unsigned char *b = p; if (!F.open || F.gone) return 0; unsigned op = b[0] | (unsigned)b[1] << 8, len = b[4] | (unsigned)b[5] << 8 | (unsigned)b[6] << 16;
  if (n < 8 || b[2] || b[3] || b[7] || (int)len + 8 != n || F.n >= GMAX) { F.bad++; return 1; } /* (one write, one whole frame) */
  char *s = malloc(len + 1u); memcpy(s, b + 8, len); s[len] = 0; F.op[F.n] = (int)op; F.at[F.n] = now_; F.s[F.n++] = s;
  if (op == PRES_OP_HELLO && !F.mute) { static char r[30000]; int k = snprintf(r, sizeof r, "{\"cmd\":\"DISPATCH\",\"evt\":\"READY\",\"data\":{\"v\":1,\"user\":{\"username\":\"x\",\"avatar_decoration_data\":{\"asset\":[1,{\"a\":null}],\"pad\":\""); memset(r + k, 'z', 20000); strcpy(r + k + 20000, "\"}}},\"nonce\":null}"); say(PRES_OP_FRAME, F.reply ? F.reply : r); }
  return 1; }
static int f_take(void *ud, void *b, int n) { (void)ud; if (F.gone || !F.open) return -1; int k = F.nin < n ? F.nin : n; if (F.chunk && k > F.chunk) k = F.chunk; memcpy(b, F.in, (size_t)k); memmove(F.in, F.in + k, (size_t)(F.nin - k)); F.nin -= k; return k; }
static void f_hang(void *ud) { (void)ud; F.open = 0; F.hangs++; }
static void fresh(const char *id) { for (int i = 0; i < F.n; i++) free(F.s[i]); memset(&F, 0, sizeof F); F.up = 1; PresPipe p = { f_dial, f_put, f_take, f_hang, NULL }; presence_link_init(&L, &p, id, 77); }
/* as the thread does: a step, then as long a wait as it asked for (a change wakes it: the next run's first step) */
static int run(const PresAct *a, int on, long long ms) { long long end = now_ + ms; int w = 0; while (now_ < end) { w = presence_step(&L, a, on, now_); if (w < 0) { now_ = end; break; } now_ += w < 20 ? 20 : w; if (now_ > end) now_ = end; } return w; }
static int acts(void) { int k = 0; for (int i = 0; i < F.n; i++) k += F.op[i] == PRES_OP_FRAME; return k; }
static int within(void) { int top = 0; for (int i = 0; i < F.n; i++) { int k = 0; for (int q = i; q < F.n && F.at[q] - F.at[i] < 20000; q++) k += F.op[q] == PRES_OP_FRAME; if (k > top) top = k; } return top; } /* the most in any 20 s */
static const char *lastf(void) { return F.n ? F.s[F.n - 1] : ""; }
#define ID "123456789012345678"
static void talk(void) {
  PresNow n = film(); PresAct a = act_of(&n, &ON), b, none; memset(&none, 0, sizeof none);
  fresh("12"); CHECK(run(&a, 1, 60000) == -1 && !F.dials); /* no id, no talk */
  fresh(ID); CHECK(run(&a, 0, 60000) == -1 && !F.dials); CHECK(run(&none, 1, 60000) == -1 && !F.dials); /* off, or nothing to show: not even looked for */
  F.up = 0; run(&a, 1, 600000); CHECK(F.dials >= 10 && F.dials <= 14); /* not there: fewer and fewer tries */
  F.up = 1; run(&a, 1, 62000); CHECK(F.n == 2 && F.op[0] == PRES_OP_HELLO); IS(F.s[0], "{\"v\":1,\"client_id\":\"" ID "\"}"); CHECK(strstr(lastf(), "Dune") != NULL); /* opened later: found */
  run(&a, 1, 3600000); CHECK(F.n == 2); /* an hour of nothing new: nothing said */
  n.st = PRES_PAUSE; b = act_of(&n, &ON); run(&b, 1, 100); n.st = PRES_PLAY; run(&a, 1, 5000); CHECK(F.n == 2); /* there and back: nothing */
  for (int i = 0; i < 20; i++) { n.pos = 1000 + i * 30; b = act_of(&n, &ON); run(&b, 1, 100); } run(&b, 1, 3000); CHECK(F.n == 3); { cJSON *j = cJSON_Parse(lastf()); CHECK(num(j, "args.activity.timestamps.start") == (double)(b.start / 1000)); cJSON_Delete(j); } /* twenty steps of a seek: one, the last */
  for (int i = 0; i < 300; i++) { n.pos = 100 + (i % 7) * 50; b = act_of(&n, &ON); run(&b, 1, 1000); } CHECK(within() == 4 && acts() > 40); /* changing all the time: four in 20 s at most */
  { int k = F.n; long long t = now_; run(&none, 1, 1000); CHECK(F.n == k + 1 && F.at[k] - t < 1000 && strstr(lastf(), "\"activity\":null")); } CHECK(within() <= 5); /* closed: taken away at once, with the fifth */
  CHECK(run(&none, 1, 40000) == -1); CHECK(F.op[F.n - 1] == PRES_OP_CLOSE && !F.open); CHECK(!F.bad);
  run(&a, 1, 5000); CHECK(F.open && strstr(lastf(), "Dune")); run(&a, 0, 1000); CHECK(!F.open && F.op[F.n - 1] == PRES_OP_CLOSE && strstr(F.s[F.n - 2], "\"activity\":null")); /* turned off: cleared, goodbye */
  /* Discord restarted */
  fresh(ID); run(&a, 1, 5000); CHECK(acts() == 1); F.gone = 1; run(&a, 1, 1500); CHECK(!F.open && F.hangs == 1); run(&a, 1, 8000); CHECK(F.open && acts() == 2 && F.dials == 2);
  /* frames in pieces, several at once, a ping */
  fresh(ID); F.chunk = 1000; run(&a, 1, 5000); CHECK(acts() == 1); say(PRES_OP_FRAME, "{\"cmd\":\"SET_ACTIVITY\",\"evt\":null,\"nonce\":\"1\"}"); say(PRES_OP_PING, "{\"p\":1}"); F.chunk = 5; run(&a, 1, 3000); CHECK(F.op[F.n - 1] == PRES_OP_PONG); IS(lastf(), "{\"p\":1}"); CHECK(F.open);
  /* an update refused: once more without the newer fields, then left */
  fresh(ID); run(&a, 1, 5000); CHECK(strstr(lastf(), "status_display_type") != NULL); say(PRES_OP_FRAME, "{\"cmd\":\"SET_ACTIVITY\",\"evt\":\"ERROR\",\"data\":{\"code\":4000},\"nonce\":\"1\"}"); run(&a, 1, 5000); CHECK(acts() == 2 && !strstr(lastf(), "status_display_type"));
  say(PRES_OP_FRAME, "{\"cmd\":\"SET_ACTIVITY\",\"evt\":\"ERROR\",\"data\":{\"code\":4000},\"nonce\":\"2\"}"); run(&a, 1, 60000); CHECK(acts() == 2 && F.open);
  /* an id Discord does not know: no more tries */
  fresh(ID); F.mute = 1; run(&a, 1, 500); say(PRES_OP_CLOSE, "{\"code\":4000,\"message\":\"Invalid Client ID\"}"); CHECK(run(&a, 1, 600000) == -1 && F.dials == 1 && !F.open);
  /* no answer, and what is not Discord's: let go, tried again later */
  fresh(ID); F.mute = 1; run(&a, 1, 12000); CHECK(!F.open && F.hangs == 1 && !acts()); fresh(ID); F.mute = 1; run(&a, 1, 200); memset(F.in, 0xee, 64); F.nin = 64; run(&a, 1, 400); CHECK(!F.open);
  fresh(ID); F.reply = "not json"; run(&a, 1, 5000); CHECK(!acts());
  /* the app closes */
  fresh(ID); run(&a, 1, 5000); presence_bye(&L, now_); CHECK(!F.open && F.op[F.n - 1] == PRES_OP_CLOSE && strstr(F.s[F.n - 2], "\"activity\":null")); CHECK(!F.bad); fresh(ID); presence_bye(&L, now_); CHECK(!F.n); }

int main(void) { lines(); json(); bar(); privacy(); talk(); fresh(ID); printf("%d checks, %d failed\n", nc, nf); return nf != 0; }
