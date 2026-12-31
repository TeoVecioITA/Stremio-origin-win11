/* C ABI header for libsbsmtc.dll (Windows 10/11 System Media Transport Controls / Control Center).
   Loaded dynamically via dlopen("libsbsmtc.dll", RTLD_NOW) by src/main.c on SB_WIN. */
#ifndef SB_SMTC_H
#define SB_SMTC_H

#include <stdint.h>

#define SBSMTC_API_VERSION 1

/* Playback state values (matches player_cast_state()) */
enum {
  SBSMTC_CLOSED  = 0,
  SBSMTC_LOADING = 1,
  SBSMTC_PLAYING = 2,
  SBSMTC_PAUSED  = 3,
  SBSMTC_STOPPED = 4
};

/* Commands polled from Windows Control Center / hardware media keys */
enum {
  SBSMTC_CMD_NONE  = 0,
  SBSMTC_CMD_PLAY  = 1,
  SBSMTC_CMD_PAUSE = 2,
  SBSMTC_CMD_STOP  = 3,
  SBSMTC_CMD_FF    = 4,
  SBSMTC_CMD_REW   = 5
};

typedef struct {
  int  (*api)(void);
  int  (*init)(uint64_t hwnd);
  void (*update)(int state, const char *title, const char *subtitle, double pos_sec, double dur_sec);
  int  (*poll_cmd)(void);
  void (*shutdown)(void);
} sbsmtc_api;

typedef const sbsmtc_api *(*sbsmtc_get_fn)(void);

#endif
