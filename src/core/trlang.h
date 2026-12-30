/* A trailer's language: the choices in Settings as an ordered list, and the parts of finding one in that language that
   need neither the network nor the TV (tests/trailerlang runs them on their own). */
#ifndef SB_TRLANG_H
#define SB_TRLANG_H
#include <stddef.h>
#define TRL_MAX 3
#define TRL_ORIG "orig"   /* the trailer as the film has it: what the app always picked */
typedef struct { const char *code, *tag, *store; } TrlLang; /* the settings' code ("ita"), its language tag ("it"), the country whose store speaks it ("it", "" none) */
const TrlLang *trl_lang(const char *codeOrTag);              /* NULL: not one of them */
/* the choices in order, as tags ("it", "en") or TRL_ORIG, no doubles; uiLang stands in for "auto" (an English app: TRL_ORIG,
   as it always was). "" and "none" are skipped, and nothing after TRL_ORIG counts. Returns how many (0: TRL_ORIG alone, nothing to look for) */
int trl_choices(const char *uiLang, const char *a, const char *b, const char *c, char out[TRL_MAX][8]);
int trl_match(const char *tag, const char *want);            /* "it-IT" for "it": 0 no, 1 the language, 2 the region's own too */
/* the first trailer's playlist on a title's public Apple TV page (its Trailers shelf; never an extra or the header's clip) */
int trl_page_trailer(const char *html, char *out, size_t cap);
/* a playlist with one picture and its sound in that language, out of a master playlist: the sound is a list of its own there,
   and the TV starts on the first picture it is given, so it is given the one worth playing. maxW, maxBps: no larger picture, no
   heavier where there is a lighter one. 1 made; 0 no sound in that language (or nothing this app plays); -1 protected: left alone */
int trl_playlist(const char *master, const char *want, int maxW, double maxBps, char *out, size_t cap);
#endif
