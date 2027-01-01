/* The test panel (F12, Windows only): what would take a wait, a rare film or a broken source to see, started by hand. Every
   entry calls the app's own code with only its waiting left out; one that can't start now says why. Nothing of it is in
   the app's words files: Italian, or English for everyone else */
#ifndef SB_DEVPANEL_H
#define SB_DEVPANEL_H
#include <string.h>
#include "core/i18n.h"
#define DL(en, it) (strcmp(i18n_lang(), "it") ? (en) : (it))
int  devpanel_on(void);
void devpanel_toggle(void);
int  devpanel_key(int sym, int down);        /* an SDL key while it is open (and the release of the one that closed it): 1 taken */
void devpanel_ptr(float x, float y);         /* the pointer moved */
void devpanel_click(float x, float y);       /* released */
void devpanel_wheel(float dy);
void devpanel_draw(float dt);
void devpanel_run(const char *id);           /* one entry, by name ("still"): the scripts */
/* the player's own (screens/player.c): run 0 only asks. NULL: it can be done (done), else why not */
const char *player_dev(const char *id, int run);
int  player_dev_info(char *out, size_t cap); /* where the film is, for the panel's foot */
#endif
