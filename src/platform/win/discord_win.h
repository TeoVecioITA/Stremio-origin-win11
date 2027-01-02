/* Discord on this PC: its named pipe and the thread that talks to it (what is said: core/presence.h). Nothing here waits
   on the drawing thread: it leaves what to show and goes on. */
#ifndef SB_DISCORD_WIN_H
#define SB_DISCORD_WIN_H
#include "core/presence.h"
int  discord_built(void);                     /* this build has an application id (win32/build.py, DISCORD_APP_ID): without one nothing starts and Settings has no page for it */
void discord_show(const PresAct *a, int on);  /* from the main loop, as often as it likes; on 0: Discord is left alone. The thread starts at the first on */
void discord_end(void);                       /* the app closes: cleared, at most a second and a half */
#endif
