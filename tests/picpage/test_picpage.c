/* tests/picpage: the page opened, a link sent and what the TV said of it read back, as the page's script does; what is not a link
   refused; nothing without the code's word. The page itself is written to the file named, to look at */
#include "core/httpd.h"
#include "core/app.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
uint32_t ACC = 0xff7b5bf5u, ACC2 = 0xffa48bffu;
const char *i18n_lang(void) { return "it"; }
int i18n_rtl(void) { return 0; }
const char *T(const char *k) { return !strcmp(k, "Profile picture") ? "Immagine del <profilo>" : k; }
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL %s (line %d)\n", what, __LINE__); } } while (0)
static char R[65536];
static int ask(const char *path) { int s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(HTTPD_PORT); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); R[0] = 0;
  if (connect(s, (struct sockaddr *)&a, sizeof a)) { close(s); return -1; } char q[3000]; int n = snprintf(q, sizeof q, "GET %s HTTP/1.1\r\nHost: tv\r\n\r\n", path); if (write(s, q, (size_t)n) != n) { close(s); return -1; }
  size_t o = 0; ssize_t k; while (o < sizeof R - 1 && (k = read(s, R + o, sizeof R - 1 - o)) > 0) o += (size_t)k; R[o] = 0; close(s); return atoi(R + 9); }
static const char *body(void) { const char *b = strstr(R, "\r\n\r\n"); return b ? b + 4 : ""; }
#define P "/t/0123456789abcdef/pic"
int main(int argc, char **argv) { char u[1024] = "";
  CHECK(httpd_start(), "the server"); usleep(100000);
  CHECK(ask(P) == 200 && strstr(body(), "id=\"k\"") && strstr(body(), "Immagine del &lt;profilo&gt;") && strstr(body(), "</html>"), "the page, in the app's language");
  if (argc > 1) { FILE *f = fopen(argv[1], "wb"); if (f) { fputs(body(), f); fclose(f); } }
  int seq = httpd_pic(0, NULL, 0); CHECK(ask(P "/set?url=https%3A%2F%2Fm.t%2Fa.gif%3Fx%3D1%26y%3D2") == 204, "a link taken");
  CHECK(httpd_pic(seq, u, sizeof u) == seq + 1 && !strcmp(u, "https://m.t/a.gif?x=1&y=2"), "whole, for the TV"); seq++;
  CHECK(ask(P "/st") == 200 && !strcmp(body(), "0"), "nothing said yet"); httpd_pic_said(seq, 2); CHECK(ask(P "/st") == 200 && !strcmp(body(), "2"), "no picture there");
  CHECK(ask(P "/set?url=https%3A%2F%2Fm.t%2Fb.png") == 204, "another"); httpd_pic_said(seq, 1); CHECK(ask(P "/st") == 200 && !strcmp(body(), "0"), "an answer about the one before does not count");
  u[0] = 0; CHECK(httpd_pic(seq + 1, u, sizeof u) == seq + 1 && !u[0], "seen once");
  CHECK(ask(P "/set?url=ciao") == 400 && ask(P "/set?url=file%3A%2F%2F%2Fetc%2Fpasswd") == 400 && ask(P "/set") == 400 && ask(P "/set?url=https%3A%2F%2Fa.b%2F%22%3E") == 400 && httpd_pic(0, NULL, 0) == seq + 1, "not links");
  CHECK(ask("/t/0000000000000000/pic") == 404 && ask("/pic") == 404 && ask("/t/0123456789abcdef/pic/x") == 404 && ask("/t/0000000000000000/pic/set?url=https%3A%2F%2Fm.t%2Fc.png") == 404 && httpd_pic(0, NULL, 0) == seq + 1, "nothing without the code's word");
  CHECK(ask("/t/0123456789abcdef/note") == 200 && ask("/t/0123456789abcdef") == 200, "the other pages as before");
  printf(fails ? "%d of %d checks FAILED\n" : "all ok (%d checks)\n", fails ? fails : checks, checks); return fails ? 1 : 0; }
