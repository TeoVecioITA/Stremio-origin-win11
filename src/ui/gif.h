/* A GIF read one frame at a time: only the frame on screen is held, however many it has (a minute of one, all its frames
   decoded, is hundreds of MB). Starts again by itself after the last. For one thread at a time. */
#ifndef SB_GIF_H
#define SB_GIF_H
#include <stddef.h>
typedef struct Gif Gif;
Gif *gif_open(const unsigned char *data, size_t len);  /* the data stays the caller's, and there until gif_close; NULL: not one */
const unsigned char *gif_next(Gif *g, int *w, int *h, int *ms); /* the next frame, RGBA (good until the next call), and how long it stays; NULL: broken */
int  gif_moves(const Gif *g);                          /* 0 once it has been found to have a single frame */
void gif_close(Gif *g);
#endif
