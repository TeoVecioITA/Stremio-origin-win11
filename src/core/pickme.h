/* "Pick for me": one title for tonight. From what is asked (film or series, the time there is, a genre) a title out of
   the installed catalogs that this person has never started, one at a time.
   - Where from: the genres' folders of Discover (core/folders.h), up to six catalogs; with no genre asked, four genres
     taken at random, and the For you picks.
   - What is left out: anything ever played or marked watched, "Not for me", what a Kids profile may not see, titles
     with a rating under 6 (while there are others), and those proposed already since the app started.
   - The time: a film's length, a series' episode. Most catalogs tell it; for the others the title's page is asked, one
     title at a time, PICK_TRIES at most.
   Main thread only, never blocks. Logs carry counts, never a title. */
#ifndef SB_PICKME_H
#define SB_PICKME_H
#include "core/stremio.h"
#define PICK_TRIES 16
enum { PICK_ANY = 0, PICK_FILM, PICK_SERIES };
enum { PICK_IDLE = 0, PICK_LOOKING, PICK_FOUND, PICK_NONE };
typedef struct { int type, minutes; char genre[96]; } PickAsk; /* minutes 0: no limit; genre: a folder's name, "" any */
void pick_start(const PickAsk *a);     /* asks the catalogs */
void pick_next(void);                  /* another one, from the same */
void pick_stop(void);                  /* let go: what is on its way is ignored */
void pick_tick(double now);
int  pick_state(void);
const Item *pick_item(int *minutes);   /* the one found (minutes 0: not told) */
int  pick_genres(const char **out, int max); /* the genres that can be asked */
int  pick_fits(int series, int runtime, int limit);
#endif
