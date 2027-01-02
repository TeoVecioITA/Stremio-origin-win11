/* What is playing, for the user's Discord friends ("Watching ..."), when this profile asked for it. This half knows
   nothing of Windows: it turns what plays and the profile's choices into the activity Discord shows (presence_next),
   writes it as Discord's local protocol wants it, and keeps the talk with Discord going over a pipe it is handed
   (presence_step). The Windows pipe and its thread: platform/win/discord_win.c.
   Rules (never broken):
   1. Off unless the profile turned it on; a Kids profile never shares, whatever its switch says.
   2. What leaves: the title, the episode, a poster from a short list of public picture sites, playing or paused, the
      bar's two times, the title's page on IMDb. Never a stream's or an addon's address (they can hold private keys),
      never a file's name; with the title not shown, nothing that gives it away either.
   3. It goes to the Discord on this computer and nowhere else. Logs say how the connection is, never what plays. */
#ifndef SB_PRESENCE_H
#define SB_PRESENCE_H
#include <stddef.h>

/* ---- what plays (the player's player_presence fills it) ---- */
enum { PRES_IDLE, PRES_WAIT, PRES_PLAY, PRES_PAUSE }; /* WAIT: loading, buffering or just ended: what was shown stays a while */
typedef struct PresNow {
  int st, live, known;            /* live: a channel; known: a title with a name of its own (0: a bare link, a file) */
  int season, episode;            /* under 1, under 0: none said */
  char name[256], ep[256], poster[512], imdb[24];
  double pos, dur, rate;          /* seconds; rate: the playback speed */
} PresNow;
typedef struct { int on, kids, title, poster, paused, browse, link; } PresOpts; /* the profile's choices */
typedef struct { const char *something, *playing, *paused, *live, *browsing, *page; } PresWords; /* in the app's language */

/* ---- what Discord shows ---- */
enum { PRES_A_NONE, PRES_A_TITLE, PRES_A_BROWSE };
#define PRES_TXT 128              /* Discord's limit for a line, in UTF-16 units; 2 at least */
#define PRES_LABEL 32             /* and for a button's words */
#define PRES_URL 256
typedef struct {
  int kind, named;                /* named: the title itself is in it (the friends' list says it) */
  char top[400], sub[400];        /* the two lines */
  char pic[PRES_URL + 1];         /* the large picture: an https address, or the key of one kept with the application */
  char mark[16], markTip[80];     /* the small one: "playing", "paused", "live" */
  char page[80], pageLb[100];     /* the button: the title's page, and its words */
  long long start, end;           /* ms since 1970; 0: none */
} PresAct;
typedef struct { PresAct act; PresOpts o; long long waitAt, liveAt; char liveName[256]; } PresView; /* zeroed at first */
/* what should be shown now (wallMs: the clock's time), into v->act */
void presence_next(PresView *v, const PresNow *n, const PresOpts *o, const PresWords *w, long long wallMs);
int  presence_same(const PresAct *a, const PresAct *b);      /* nothing a viewer would see differs (times: within 1.5 s) */
int  presence_poster(const char *url, const char *imdb, char *out, size_t cap); /* a public picture's address, or 0 */
char *presence_json(const PresAct *a, long pid, unsigned nonce, int plain); /* SET_ACTIVITY (free it); plain: without the fields an older Discord may refuse */
int  presence_id_ok(const char *id);                         /* an application id: 17 to 20 digits */

/* ---- the talk with Discord: frames of [what, length] (two little-endian words) and a JSON text ---- */
enum { PRES_OP_HELLO, PRES_OP_FRAME, PRES_OP_CLOSE, PRES_OP_PING, PRES_OP_PONG };
typedef struct {                  /* the pipe: none of these may wait long */
  int  (*dial)(void *ud);                          /* 1 open */
  int  (*put)(void *ud, const void *b, int n);     /* 1 all of it written */
  int  (*take)(void *ud, void *b, int n);          /* bytes read, 0 nothing there now, -1 gone */
  void (*hang)(void *ud);
  void *ud;
} PresPipe;
#define PRES_IN 65536
typedef struct {
  PresPipe p; char app[24]; long pid;
  int st, refused, plain, told;
  long long nextAt, pause, hsAt, readyAt, idleAt;  /* the next try and the pause before it */
  PresAct cur, seen; long long seenAt, chgAt;      /* what Discord has; what is wanted, since when it stands so */
  long long sentAt[5]; int nsent;                  /* the last five sends */
  unsigned nonce, actNonce; int nin; unsigned char in[PRES_IN];
} PresLink;
void presence_link_init(PresLink *l, const PresPipe *p, const char *appId, long pid);
/* one step, from one thread only (ms: a clock that only goes forward): how long to wait before the next, -1: until something changes */
int  presence_step(PresLink *l, const PresAct *want, int on, long long ms);
void presence_bye(PresLink *l, long long ms); /* cleared, closed with a goodbye */
#endif
