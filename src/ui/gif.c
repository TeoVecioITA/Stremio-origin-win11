/* GIFs, a frame at a time (see gif.h): stb_image's own decoder, driven here because its public call returns every frame at once. */
#include "ui/gif.h"
#include <stdlib.h>
#include <string.h>
#if defined(__GNUC__) /* (to the end of the file: what of the decoder is not used here is only known there) */
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#include "stb_image.h"

struct Gif { const unsigned char *data; int len, frames, loops; stbi__context s; stbi__gif g; };
static void rewind_(Gif *g) { STBI_FREE(g->g.out); STBI_FREE(g->g.background); STBI_FREE(g->g.history); memset(&g->g, 0, sizeof g->g); stbi__start_mem(&g->s, g->data, g->len); g->frames = 0; }
Gif *gif_open(const unsigned char *data, size_t len) {
  if (!data || len < 14 || len > 64u * 1024 * 1024 || memcmp(data, "GIF8", 4)) return NULL;
  unsigned w = data[6] | (unsigned)data[7] << 8, h = data[8] | (unsigned)data[9] << 8; if (!w || !h || w * h > 2100000u) return NULL;
  Gif *g = calloc(1, sizeof *g); if (!g) return NULL; g->data = data; g->len = (int)len; rewind_(g); return g; }
const unsigned char *gif_next(Gif *g, int *w, int *h, int *ms) {
  for (int go = 0; g && go < 2; go++) { int comp;
    stbi_uc *u = stbi__gif_load_next(&g->s, &g->g, &comp, 4, NULL); /* (NULL: "put back what was there" takes the picture kept from before the last frame, which is that) */
    if (u && u != (stbi_uc *)&g->s) { g->frames++; *w = g->g.w; *h = g->g.h; *ms = g->g.delay < 20 ? 100 : g->g.delay; return u; } /* (no time, or next to none: a tenth of a second, as browsers do) */
    if (!g->frames) return NULL;
    if (g->frames == 1 && !g->loops) g->loops = -1; else if (g->loops >= 0) g->loops++;
    rewind_(g); } /* (its end, or where a cut-off file stops: from the start) */
  return NULL; }
int gif_moves(const Gif *g) { return g && g->loops >= 0; }
void gif_close(Gif *g) { if (!g) return; STBI_FREE(g->g.out); STBI_FREE(g->g.background); STBI_FREE(g->g.history); free(g); }
