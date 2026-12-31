#include "core/trzoom.h"
#include <math.h>
#define W 1920.0f
#define H 1080.0f
TzGeom tz_page(int vw, int vh) {
  const float bx = -24, by = -10, bw = 1968, bh = 819; float k = bw / vw > bh / vh ? bw / vw : bh / vh; TzGeom g;
  g.vw = vw * k; g.vh = vh * k; g.vx = bx + (bw - g.vw) / 2; g.vy = by + (bh - g.vh) / 2; g.cx = 0; g.cy = 0; g.cw = W; g.ch = by + bh; g.r = 0; return g; }
TzGeom tz_card(int vw, int vh, float x, float y, float w, float h) {
  float va = (float)vw / vh, ca = w / h, bars = va > 1.70f && va < 1.82f ? 1.34f : 1.0f, sw = (va > ca ? vh * ca : vw) / bars, k = w / sw; TzGeom g;
  g.vw = vw * k; g.vh = vh * k; g.vx = x + (w - g.vw) / 2; g.vy = y + (h - g.vh) / 2; g.cx = x; g.cy = y; g.cw = w; g.ch = h; g.r = 26; return g; }
TzGeom tz_screen(int vw, int vh, float s) {
  TzGeom g; g.vw = roundf(vw * s); g.vh = roundf(vh * s); g.vx = roundf((W - g.vw) / 2); g.vy = roundf((H - g.vh) / 2); g.cx = 0; g.cy = 0; g.cw = W; g.ch = H; g.r = 0; return g; }
TzGeom tz_mix(const TzGeom *a, const TzGeom *b, float k) {
  if (k <= 0) return *a; if (k >= 1) return *b;
#define M(f) g.f = a->f + (b->f - a->f) * k
  TzGeom g; M(vx); M(vy); M(vw); M(vh); M(cx); M(cy); M(cw); M(ch); M(r); return g;
#undef M
}
int tz_cut(const TzGeom *g, int vw, int vh, int s[4], float d[4]) {
  if (vw <= 0 || vh <= 0 || g->vw <= 0 || g->vh <= 0) return 0;
  float x0 = fmaxf(fmaxf(g->vx, g->cx), 0), y0 = fmaxf(fmaxf(g->vy, g->cy), 0), x1 = fminf(fminf(g->vx + g->vw, g->cx + g->cw), W), y1 = fminf(fminf(g->vy + g->vh, g->cy + g->ch), H);
  if (x1 - x0 < 2 || y1 - y0 < 2) return 0;
  float kx = g->vw / vw, ky = g->vh / vh;
  int sx = (int)lroundf((x0 - g->vx) / kx), sy = (int)lroundf((y0 - g->vy) / ky), sw = (int)lroundf((x1 - x0) / kx), sh = (int)lroundf((y1 - y0) / ky);
  if (sx < 0) sx = 0; if (sy < 0) sy = 0; if (sx > vw - 1) sx = vw - 1; if (sy > vh - 1) sy = vh - 1; if (sw < 1) sw = 1; if (sh < 1) sh = 1; if (sx + sw > vw) sw = vw - sx; if (sy + sh > vh) sh = vh - sy;
  s[0] = sx; s[1] = sy; s[2] = sw; s[3] = sh; d[0] = x0; d[1] = y0; d[2] = x1 - x0; d[3] = y1 - y0; return 1; }
float tz_ease(double t) { if (t <= 0) return 0; if (t >= 1) return 1; return (float)(t * t * t * (t * (t * 6 - 15) + 10)); }
double tz_ease_at(float v) { if (v <= 0) return 0; if (v >= 1) return 1; double lo = 0, hi = 1; for (int i = 0; i < 40; i++) { double m = (lo + hi) / 2; if (tz_ease(m) < v) lo = m; else hi = m; } return (lo + hi) / 2; }
