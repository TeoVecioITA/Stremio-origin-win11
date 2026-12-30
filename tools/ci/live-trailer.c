/* today's real page and playlist through the app's own reading of them (the tests use made-up ones): live-trailer page <file> | playlist <file> <lang> */
#include "core/trlang.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int c, char **v) {
  FILE *f = c > 2 ? fopen(v[2], "rb") : NULL; if (!f) return 2; char *b = malloc(4 << 20); size_t n = fread(b, 1, (4 << 20) - 1, f); b[n] = 0; fclose(f);
  static char o[8192]; int r = !strcmp(v[1], "page") ? trl_page_trailer(b, o, sizeof o) : trl_playlist(b, c > 3 ? v[3] : "it", 1920, 6e6, o, sizeof o);
  puts(o); free(b); return r == 1 ? 0 : 1; }
