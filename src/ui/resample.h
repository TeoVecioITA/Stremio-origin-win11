#ifndef SB_RESAMPLE_H
#define SB_RESAMPLE_H
/* Area-average when shrinking; centre-aligned, alpha-aware interpolation when
   any source axis needs enlargement. Result is a new allocated RGBA buffer. */
unsigned char *sb_resample_rgba(const unsigned char *src, int w, int h,
                                float cx, float cy, float cw, float ch,
                                int nw, int nh);
/* a square of the picture (x0, y0, side: it may reach past it, where the result is see-through) as n x n */
unsigned char *sb_resample_square(const unsigned char *src, int w, int h, float x0, float y0, float side, int n);
#endif
