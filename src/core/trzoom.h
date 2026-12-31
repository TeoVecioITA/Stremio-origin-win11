/* Home's trailer going full screen and back: where its picture is on the way. Two framings (the page's own, or its
   poster's; and the whole screen) and everything between them, as the part of the film's frame to show and the box of
   the screen to show it in. No drawing and no TV here: the player asks for it a step at a time. */
#ifndef SB_TRZOOM_H
#define SB_TRZOOM_H
/* vx..vh: the whole frame as if nothing cut it (it may leave the screen); cx..ch: the window it is seen through; r: that window's corners */
typedef struct { float vx, vy, vw, vh, cx, cy, cw, ch, r; } TzGeom;
TzGeom tz_page(int vw, int vh);                                         /* behind the page: 2.5% larger around (960, 400), down to its foot (809) */
TzGeom tz_card(int vw, int vh, float x, float y, float w, float h);     /* in a poster grown to that card: filled, a 16:9 picture's own bars cut */
TzGeom tz_screen(int vw, int vh, float scale);                          /* full screen, centred, at that scale */
TzGeom tz_mix(const TzGeom *a, const TzGeom *b, float k);               /* a (k 0) .. b (k 1) */
int    tz_cut(const TzGeom *g, int vw, int vh, int src[4], float dst[4]); /* the part of the frame (its pixels) and its box on the screen; 0: nothing to show */
float  tz_ease(double t);     /* 0..1: slow, quick, slow */
double tz_ease_at(float v);   /* the t that gives v: a move turned round goes back from where it is */
#endif
