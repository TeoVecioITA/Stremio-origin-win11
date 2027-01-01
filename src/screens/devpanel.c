#ifdef SB_WIN
#include "screens/devpanel.h"
#include "core/app.h"
#include "core/json.h"
#include "core/keys.h"
#include "core/newsince.h"
#include "core/store.h"
#include "core/stremio.h"
#include "core/watchfor.h"
#include "screens/limitcard.h"
#include "screens/waitcard.h"
#include "screens/player.h"
#include "screens/saver.h"
#include "screens/tasteoffer.h"
#include "screens/welcome.h"
#include "ui/gfx.h"
#include "ui/sound.h"
#include "ui/text.h"
#include "cJSON.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define W 700.0f
#define X (SB_W - W - 24)
#define Y 24.0f
#define H (SB_H - 48)
#define TOP 116.0f
#define FOOT 86.0f
#define RH 82.0f
#define SH 54.0f
typedef struct { const char *id, *en, *it, *den, *dit; int film; } Ev; /* id NULL: a heading */
static const Ev EV[] = {
  { NULL, "WITH A FILM PLAYING", "CON UN FILM APERTO", NULL, NULL, 1 },
  { "credits", "Jump to the credits", "Salta ai titoli di coda", "5 seconds before they begin. Counts as watched", "5 secondi prima che inizino. Conta come visto", 1 },
  { "nextcard", "Jump to the \xe2\x80\x9cNext episode\xe2\x80\x9d card", "Salta alla scheda \xc2\xabProssimo episodio\xc2\xbb", "5 seconds before it comes up. Counts as watched", "5 secondi prima che compaia. Conta come visto", 1 },
  { "end", "Jump to the end", "Salta alla fine", "The last 12 seconds. Counts as watched", "Gli ultimi 12 secondi. Conta come visto", 1 },
  { "sting", "\xe2\x80\x9c" "Don't switch off yet\xe2\x80\x9d", "\xc2\xabNon spegnere ancora\xc2\xbb", "The notice of a scene after the credits, without the TMDB key", "L'avviso della scena dopo i titoli, anche senza chiave TMDB", 1 },
  { "still", "\xe2\x80\x9c" "Are you still watching?\xe2\x80\x9d", "\xc2\xabStai ancora guardando?\xc2\xbb", "The question that comes after 3 episodes", "La domanda che arriva dopo 3 episodi", 1 },
  { "recap", "\xe2\x80\x9cWhere were we?\xe2\x80\x9d", "\xc2\xab" "Dove eravamo rimasti\xc2\xbb", "As after two weeks away from the series", "Come dopo due settimane senza guardare la serie", 1 },
  { "slow", "Offer another source", "Proponi un'altra fonte", "As when this one keeps stopping", "Come quando questa si blocca spesso", 1 },
  { "intro", "\xe2\x80\x9cSkip intro\xe2\x80\x9d", "\xc2\xabSalta intro\xc2\xbb", "An intro of 25 seconds from here", "Un'intro di 25 secondi da questo punto", 1 },
  { "fail", "The source breaks", "La fonte si rompe", "The film stops, as when its server doesn't answer", "Il film si ferma, come quando il server non risponde", 1 },
  { "limit", "The child's time is over", "Tempo del bambino finito", "The film closes and the card says so", "Il film si chiude e compare l'avviso", 1 },
  { NULL, "HOME", "HOME", NULL, NULL, 0 },
  { "since", "Away for 30 days", "Assente da 30 giorni", "\xe2\x80\x9cNew while you were away\xe2\x80\x9d with a month of episodes. Again: off", "\xc2\xabUsciti da quando manchi\xc2\xbb con un mese di episodi. Di nuovo: spento", 0 },
  { "waitmsg", "\xe2\x80\x9cNow you can watch it\xe2\x80\x9d", "\xc2\xabOra puoi vederlo\xc2\xbb", "The card with Watch now and Later", "Il riquadro con Guarda ora e Pi\xc3\xb9 tardi", 0 },
  { "waitnow", "Look now for the films waited for", "Cerca subito i film che aspetto", "The real check, for the one looked for longest ago", "Il controllo vero, per quello cercato da pi\xc3\xb9 tempo", 0 },
  { "taste", "Rate it at the end", "Voto a fine film", "For the first of Continue Watching. A mark given is kept", "Per il primo di Continua a guardare. Il voto che dai resta", 0 },
  { "limitcard", "\xe2\x80\x9cThat's all for today\xe2\x80\x9d", "\xc2\xabPer oggi basta\xc2\xbb", "The card of a child's time, over Home", "L'avviso del tempo del bambino, sopra la Home", 0 },
  { NULL, "THE APP", "L'APP", NULL, NULL, 0 },
  { "guide", "The first start's guide", "Guida del primo avvio", "", "", 0 },
  { "news", "What's new in this version", "Novit\xc3\xa0 della versione", "", "", 0 },
  { "support", "The support card", "Scheda del sostegno", "From Home; its count of starts isn't touched", "Dalla Home; il conteggio degli avvii non cambia", 0 },
  { "crash", "The card after a crash", "Scheda dopo un blocco", "From Home; the answer sends nothing and changes nothing", "Dalla Home; la risposta non invia e non cambia nulla", 0 },
  { "saver", "The screensaver", "Salvaschermo", "Any key ends it", "Un tasto qualsiasi lo chiude", 0 },
  { "stats", "Stats for nerds", "Statistiche tecniche", "On or off", "Accese o spente", 0 },
};
#define NEV ((int)(sizeof EV / sizeof *EV))
static struct { int on, sel, n, ord[NEV], hover, eat; Tween in, y; float want, px, py; int ptr; } D; /* ord: the order shown (without a film its part comes last); eat: the key whose release is ours too */

static int filming(void) { return player_open(); }
static const char *home_only(void) { return SCR == SCR_HOME && !player_open() && !app_overlay ? NULL : DL("Go to Home first, with nothing open over it", "Vai prima alla Home, senza niente aperto sopra"); }
static const char *no_film(void) { return player_open() ? DL("Close the film first", "Chiudi prima il film") : NULL; }
/* run 0: can it start? NULL yes, else why not */
static const char *ev_do(const Ev *e, int run) {
  const char *id = e->id, *why; if (e->film) return player_dev(id, run);
  if (!strcmp(id, "stats")) { if (run) { app_key(K_INFO, 1, 0); app_key(K_INFO, 0, 0); } return NULL; }
  if ((why = no_film())) return why;
  if (!strcmp(id, "since")) {
    if (!sb_signed_in()) return DL("Sign in first", "Serve l'accesso a Stremio"); if (!run) return NULL;
    if (since_dev(-1)) { since_dev(0); app_refresh_boards(); toast(DL("The row is back as it was", "La riga \xc3\xa8 tornata com'era"), 3000, NULL); return NULL; }
    since_dev(30); ItemList l; int n = since_items(&l); itemlist_clear(&l); app_refresh_boards(); char m[160];
    if (n) snprintf(m, sizeof m, DL("Series with new episodes: %d. The row is on Home", "Serie con episodi nuovi: %d. La riga \xc3\xa8 nella Home"), n); else { since_dev(0); snprintf(m, sizeof m, "%s", DL("No unwatched episode of your series came out in the last 30 days", "Nessun episodio non visto delle tue serie \xc3\xa8 uscito negli ultimi 30 giorni")); }
    if (n) toast(m, 5000, NULL); else toast_warn(m, 5000); return NULL; }
  if (!strcmp(id, "waitmsg")) { if (run) { Item f; if (!watchfor_first(&f)) { memset(&f, 0, sizeof f); snprintf(f.id, sizeof f.id, "tt1375666"); snprintf(f.type, sizeof f.type, "movie"); snprintf(f.name, sizeof f.name, "Inception"); snprintf(f.metaLine, sizeof f.metaLine, "2010"); snprintf(f.poster, sizeof f.poster, "https://images.metahub.space/poster/medium/tt1375666/img"); } waitcard_open(&f); } return NULL; }
  if (!strcmp(id, "waitnow")) { if (!watchfor_now(0)) return DL("No film is waited for: hold Enter on a new one", "Non aspetti nessun film: tieni premuto Invio su uno appena uscito"); if (run) { watchfor_now(1); toast(DL("Looking. The card comes if there are good sources", "Cerco. Il riquadro arriva solo se ci sono fonti buone"), 4000, NULL); } return NULL; }
  if ((why = home_only()) && strcmp(id, "saver") && strcmp(id, "guide") && strcmp(id, "news")) return why;
  if (!strcmp(id, "taste")) { if (!run) return NULL; ItemList l; memset(&l, 0, sizeof l); int n = lib_cw_items(&l); if (n > 0) tasteoffer_show(&l.items[0]); itemlist_clear(&l); if (n <= 0) toast_warn(DL("Continue Watching is empty", "Continua a guardare \xc3\xa8 vuoto"), 3000); return NULL; }
  if (!run) return NULL;
  if (!strcmp(id, "limitcard")) limitcard_open(30);
  else if (!strcmp(id, "guide")) welcome_show_guide();
  else if (!strcmp(id, "news")) welcome_show_whatsnew();
  else if (!strcmp(id, "support")) { extern void supportcard_dev(void); supportcard_dev(); }
  else if (!strcmp(id, "crash")) { extern void crashcard_dev(void); crashcard_dev(); }
  else if (!strcmp(id, "saver")) saver_preview();
  return NULL; }

static void order(void) { D.n = 0; for (int pass = 0; pass < 2; pass++) for (int i = 0; i < NEV; i++) if (EV[i].film == (pass ? !filming() : filming())) D.ord[D.n++] = i; }
static int step(int i, int dir) { for (i += dir; i >= 0 && i < D.n; i += dir) if (EV[D.ord[i]].id) return i; return -1; }
static float row_y(int i) { float y = 0; for (int k = 0; k < i; k++) y += EV[D.ord[k]].id ? RH : SH; return y; }
static float view_h(void) { return H - TOP - FOOT; }
static void scroll_to(float y, float d) { float max = row_y(D.n) - view_h(); if (y > max) y = max; if (y < 0) y = 0; D.want = y; tween_to(&D.y, y, d, EASE_OUT); }
static void reveal(void) { float t = row_y(D.sel), v = view_h(); if (D.sel <= 1) t = 0; else if (t - SH < D.want) t -= SH; else if (t + RH > D.want + v) t += RH - v; else return; scroll_to(t, 0.22f); }
int devpanel_on(void) { return D.on; }
static void close_(void) { D.on = 0; tween_to(&D.in, 0, 0.16f, EASE_CSS_EASE); }
void devpanel_toggle(void) {
  if (D.on) { close_(); return; } const Ev *was = D.n ? &EV[D.ord[D.sel]] : NULL; order(); D.sel = step(-1, 1); for (int i = 0; was && was->film == filming() && i < D.n; i++) if (&EV[D.ord[i]] == was) D.sel = i;
  D.on = 1; D.ptr = 0; tween_to(&D.in, 1, 0.24f, EASE_OUT); D.want = 0; tween_set(&D.y, 0); reveal(); tween_set(&D.y, D.want); fprintf(stderr, "[dev] the test panel\n"); }
static void go(int i) {
  const Ev *e = &EV[D.ord[i]]; if (!e->id) return; D.sel = i; const char *why = ev_do(e, 0); if (why) { fprintf(stderr, "[dev] %s: not now\n", e->id); sound_play(SND_TOGGLE); return; } /* (its line says why) */
  close_(); fprintf(stderr, "[dev] %s\n", e->id); ev_do(e, 1); }
void devpanel_run(const char *id) { for (int i = 0; i < NEV; i++) if (EV[i].id && !strcmp(EV[i].id, id)) { const char *why = ev_do(&EV[i], 0); fprintf(stderr, "[dev] %s%s%s\n", id, why ? ": not now, " : "", why ? why : ""); if (!why) { close_(); ev_do(&EV[i], 1); } return; } }
int devpanel_key(int sym, int down) {
  if (!down) { if (sym == D.eat) { D.eat = 0; return 1; } return D.on; } if (!D.on) return 0; D.eat = sym; D.ptr = 0; int to = -1;
  if (sym == SDLK_ESCAPE || sym == SDLK_BACKSPACE) { close_(); return 1; } if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER) { go(D.sel); return 1; }
  if (sym == SDLK_DOWN) to = step(D.sel, 1); else if (sym == SDLK_UP) to = step(D.sel, -1); else if (sym == SDLK_HOME) to = step(-1, 1); else if (sym == SDLK_END) to = D.n - 1;
  else if (sym == SDLK_PAGEDOWN || sym == SDLK_PAGEUP) { to = D.sel; for (int k = 0, t; k < 6 && (t = step(to, sym == SDLK_PAGEDOWN ? 1 : -1)) >= 0; k++) to = t; }
  if (to >= 0 && to != D.sel) { D.sel = to; sound_focus(); reveal(); } return 1; }
static int at(float x, float y) { if (x < X || x > X + W || y < Y + TOP || y > Y + H - FOOT) return -1; float v = y - Y - TOP + D.y.v; for (int i = 0; i < D.n; i++) { float t = row_y(i); if (v >= t && v < t + (EV[D.ord[i]].id ? RH : SH)) return EV[D.ord[i]].id ? i : -1; } return -1; }
void devpanel_ptr(float x, float y) { D.px = x; D.py = y; D.ptr = 1; int i = at(x, y); if (i >= 0) D.sel = i; }
void devpanel_click(float x, float y) { devpanel_ptr(x, y); if (x < X || x > X + W || y < Y || y > Y + H) { close_(); return; } int i = at(x, y); if (i >= 0) go(i); }
void devpanel_wheel(float dy) { scroll_to(D.want - dy * RH * 1.5f, 0.2f); }
void devpanel_draw(float dt) {
  tween_tick(&D.in, dt); tween_tick(&D.y, dt); float a = D.in.v; if (a <= 0.004f) return;
  gfx_opacity_push(a); gfx_offset_push((1 - a) * 60, 0); gfx_shadow(X, Y + 14, W, H, 30, 50, BLACK_A(140)); gfx_rrect(X, Y, W, H, 30, RGBA(15, 14, 22, 247)); gfx_ring(X, Y, W, H, 30, 1, WHITE_A(40));
  text_draw(DL("Test panel", "Pannello di prova"), X + 36, Y + 28, 36, 800, WHITE_A(255), -0.4f, 0, ALIGN_LEFT);
  text_draw(DL("Enter or a click starts it, F12 closes", "Invio o clic per far partire, F12 per chiudere"), X + 36, Y + 74, 21, 500, WHITE_A(150), 0, W - 72, ALIGN_LEFT);
  gfx_clip_push(X, Y + TOP, W, view_h());
  for (int i = 0; i < D.n; i++) { const Ev *e = &EV[D.ord[i]]; float y = Y + TOP + row_y(i) - D.y.v, h = e->id ? RH : SH; if (y + h < Y + TOP || y > Y + H - FOOT) continue;
    if (!e->id) { text_draw(DL(e->en, e->it), X + 36, y + 22, 18, 800, ACC3 | 0xff000000u, 1.4f, 0, ALIGN_LEFT); continue; }
    const char *why = ev_do(e, 0), *d = why ? why : DL(e->den, e->dit); int f = i == D.sel; if (f) gfx_rrect(X + 18, y + 3, W - 36, RH - 6, 18, why ? WHITE_A(24) : acc_a(0.92f));
    uint32_t c = f && !why ? ACC_FG : WHITE_A(why ? 110 : 240); float ty = *d ? y + 12 : y + (RH - text_line_height(27)) / 2; text_draw(DL(e->en, e->it), X + 36, ty, 27, 650, c, 0, W - 72, ALIGN_LEFT);
    if (*d) text_draw(d, X + 36, y + 46, 20, 500, why ? RGBA(255, 190, 110, f ? 255 : 170) : f ? col_alpha(ACC_FG | 0xff000000u, 0.8f) : WHITE_A(150), 0, W - 72, ALIGN_LEFT); }
  gfx_clip_pop();
  { float all = row_y(D.n), v = view_h(); if (all > v) { float bh = v * v / all; gfx_rrect(X + W - 10, Y + TOP + (v - bh) * (D.y.v / (all - v)), 4, bh, 2, WHITE_A(70)); } }
  char s[240]; if (!player_dev_info(s, sizeof s)) snprintf(s, sizeof s, "%s", DL("No film open", "Nessun film aperto")); gfx_rect(X + 36, Y + H - FOOT + 8, W - 72, 1, WHITE_A(30)); text_draw_wrapped(s, X + 36, Y + H - FOOT + 20, W - 72, 2, 20, 500, WHITE_A(190), 0, ALIGN_LEFT, 26);
  gfx_offset_pop(); gfx_opacity_pop();
  if (D.on && D.ptr) { gfx_circle(D.px, D.py + 1, 16, BLACK_A(115)); gfx_circle(D.px, D.py, 13, WHITE_A(245)); gfx_circle(D.px, D.py, 8, RGBA(26, 28, 33, 120)); } }
#endif
