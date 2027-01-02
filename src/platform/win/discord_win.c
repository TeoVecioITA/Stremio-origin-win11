/* Discord's local pipe (see discord_win.h). */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include "platform/win/discord_win.h"
#include "discordid.h" /* made by win32/build.py: DISCORD_APP_ID, "" when none was given */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *app_id(void) { static const char *id; if (!id) { const char *e = getenv("SB_DISCORD_ID"); id = e && presence_id_ok(e) ? e : presence_id_ok(DISCORD_APP_ID) ? DISCORD_APP_ID : ""; } return id; } /* (SB_DISCORD_ID, development: another application's) */
int discord_built(void) { return app_id()[0] != 0; }

/* ---- the pipe (the thread's alone) ---- */
static HANDLE dpPipe = INVALID_HANDLE_VALUE, dpIo;
static int dp_dial(void *ud) { (void)ud;
  for (int i = 0; i < 10; i++) { char n[40]; snprintf(n, sizeof n, "\\\\.\\pipe\\discord-ipc-%d", i);
    dpPipe = CreateFileA(n, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, NULL); /* (whoever is at the other end cannot act as the user) */
    if (dpPipe != INVALID_HANDLE_VALUE) return 1; }
  return 0; }
/* a read or a write, two seconds at most: a Discord that hangs never holds the thread, nor the app's end */
static int dp_do(int wr, void *b, int n) {
  OVERLAPPED o; memset(&o, 0, sizeof o); o.hEvent = dpIo; ResetEvent(dpIo); DWORD got = 0;
  BOOL ok = wr ? WriteFile(dpPipe, b, (DWORD)n, NULL, &o) : ReadFile(dpPipe, b, (DWORD)n, NULL, &o);
  if (!ok) { if (GetLastError() != ERROR_IO_PENDING) return -1;
    if (WaitForSingleObject(dpIo, 2000) != WAIT_OBJECT_0) { CancelIoEx(dpPipe, &o); GetOverlappedResult(dpPipe, &o, &got, TRUE); return -1; } }
  return GetOverlappedResult(dpPipe, &o, &got, FALSE) ? (int)got : -1; }
static int dp_put(void *ud, const void *b, int n) { (void)ud; return dp_do(1, (void *)b, n) == n; }
static int dp_take(void *ud, void *b, int n) { (void)ud; DWORD there = 0; if (!PeekNamedPipe(dpPipe, NULL, 0, NULL, &there, NULL)) return -1; if (!there || n <= 0) return 0; return dp_do(0, b, there < (DWORD)n ? (int)there : n); }
static void dp_hang(void *ud) { (void)ud; if (dpPipe != INVALID_HANDLE_VALUE) CloseHandle(dpPipe); dpPipe = INVALID_HANDLE_VALUE; }

/* ---- the thread ---- */
static pthread_mutex_t dpMu = PTHREAD_MUTEX_INITIALIZER;
static PresAct dpWant; static int dpOn, dpQuit, dpUp; static HANDLE dpWake, dpDone; /* dpWant, dpOn, dpQuit: under the lock */
static PresLink dpLink;
static void *dp_thread(void *ud) { (void)ud; static PresAct a; int quit = 0;
  while (!quit) { pthread_mutex_lock(&dpMu); a = dpWant; int on = dpOn; quit = dpQuit; pthread_mutex_unlock(&dpMu);
    if (quit) { presence_bye(&dpLink, (long long)GetTickCount64()); break; }
    int w = presence_step(&dpLink, &a, on, (long long)GetTickCount64());
    WaitForSingleObject(dpWake, w < 0 ? INFINITE : (DWORD)(w < 20 ? 20 : w)); }
  SetEvent(dpDone); return NULL; }
void discord_show(const PresAct *a, int on) {
  static PresAct told; static int toldOn; if (!discord_built()) return; on = !!on;
  if (!dpUp) { if (!on) return; /* (never turned on: no thread, no pipe) */
    dpUp = -1; dpIo = CreateEventA(NULL, TRUE, FALSE, NULL); dpWake = CreateEventA(NULL, FALSE, FALSE, NULL); dpDone = CreateEventA(NULL, TRUE, FALSE, NULL); if (!dpIo || !dpWake || !dpDone) return;
    PresPipe p = { dp_dial, dp_put, dp_take, dp_hang, NULL }; presence_link_init(&dpLink, &p, app_id(), (long)GetCurrentProcessId());
    pthread_t t; if (pthread_create(&t, NULL, dp_thread, NULL)) return; pthread_detach(t); dpUp = 1; }
  if (dpUp < 0 || (on == toldOn && presence_same(a, &told))) return; /* (nothing new: the thread sleeps on) */
  told = *a; toldOn = on; pthread_mutex_lock(&dpMu); dpWant = *a; dpOn = on; pthread_mutex_unlock(&dpMu); SetEvent(dpWake); }
void discord_end(void) { if (dpUp != 1) return; dpUp = -1; pthread_mutex_lock(&dpMu); dpQuit = 1; pthread_mutex_unlock(&dpMu); SetEvent(dpWake); WaitForSingleObject(dpDone, 1500); }
