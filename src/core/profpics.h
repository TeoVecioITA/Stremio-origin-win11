/* A profile's picture instead of its drawn face: the characters it can be chosen from (films, series, anime: a list of
   addresses made every week, tools/characters/build.mjs) and what a link typed on the phone leads to. Nothing here
   draws or asks the network (ui/facepic.c does): text and bytes in, answers out. */
#ifndef SB_PROFPICS_H
#define SB_PROFPICS_H
#include <stddef.h>

#define PIC_URL 512       /* an address, its end included */
#define PP_SETS 3         /* films, series, anime */
#define PP_TITLES 12
#define PP_CHARS 12
#define PIC_BYTES (10 * 1024 * 1024) /* the largest file taken */

typedef struct { char name[64]; char *pic, *small; } PpChar;  /* small: the grid's (the same as pic when there is no other) */
typedef struct { char name[96]; int n; PpChar c[PP_CHARS]; } PpTitle;
typedef struct { int n; PpTitle t[PP_TITLES]; } PpSet;
typedef struct { PpSet s[PP_SETS]; char *text; } PpList;       /* text: what the addresses point into */

PpList *pp_parse(const char *json, const char *lang);  /* titles in lang when it has them; NULL: not a list */
void    pp_free(PpList *l);
int     pp_find(const PpList *l, const char *pic, int *set, int *title, int *chr); /* where a picture is in the list */

int pic_url_ok(const char *u);                         /* http(s)://, no spaces or control characters, short enough to keep */
enum { PIC_NONE, PIC_STILL, PIC_GIF, PIC_PAGE, PIC_WEBPS }; /* WEBPS: a moving WebP, which the app does not draw */
int pic_kind(const unsigned char *b, size_t n);        /* what the bytes are: a picture the app draws, a GIF, a web page */
int pic_as_gif(const char *url, char *out, size_t cap); /* the GIF beside a moving WebP (Giphy's pages show the WebP): ".webp" at the end of its path made ".gif"; 0: no such ending */
int pic_page_image(const char *html, const char *base, char *out, size_t cap); /* the picture a page shows for itself (og:image) */
#endif
