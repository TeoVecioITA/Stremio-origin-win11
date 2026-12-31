/* Windows 10/11 System Media Transport Controls (SMTC / Control Center / Media Keys) DLL.
   Compiled with clang++ + Windows SDK (no C++/WinRT NuGet dependency — uses raw WinRT ABI). */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <roapi.h>
#include <winstring.h>
#include <wrl/client.h>
#include <wrl/implements.h>
#include <windows.foundation.h>
#include <windows.media.h>
#include <SystemMediaTransportControlsInterop.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "sbsmtc.h"

using namespace ABI::Windows::Foundation;
using namespace ABI::Windows::Media;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::RuntimeClass;
using Microsoft::WRL::RuntimeClassFlags;
using Microsoft::WRL::ClassicCom;

static ComPtr<ISystemMediaTransportControls> g_smtc;
static ComPtr<ISystemMediaTransportControlsDisplayUpdater> g_updater;
static ComPtr<ISystemMediaTransportControlsTimelineProperties> g_timeline;
static EventRegistrationToken g_btn_tok = {};
static bool g_btn_registered = false;
static bool g_inited = false;
static bool g_ro_inited = false;
static std::atomic<int> g_pending_cmd{SBSMTC_CMD_NONE};

static int g_last_state = -1;
static std::string g_last_title;
static std::string g_last_sub;
static double g_last_pos = -1.0;
static double g_last_dur = -1.0;

static bool utf8_to_hstring(const char *s, HSTRING *out) {
  *out = nullptr;
  if (!s) s = "";
  int wlen = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
  if (wlen <= 0) return false;
  std::wstring ws(static_cast<size_t>(wlen), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s, -1, ws.data(), wlen);
  HRESULT hr = WindowsCreateString(ws.c_str(), static_cast<UINT32>(wlen - 1), out);
  return SUCCEEDED(hr);
}

class SmtcButtonHandler
    : public RuntimeClass<
          RuntimeClassFlags<ClassicCom>,
          ITypedEventHandler<SystemMediaTransportControls *, SystemMediaTransportControlsButtonPressedEventArgs *>> {
 public:
  HRESULT STDMETHODCALLTYPE Invoke(
      ISystemMediaTransportControls *,
      ISystemMediaTransportControlsButtonPressedEventArgs *args) override {
    if (!args) return S_OK;
    SystemMediaTransportControlsButton btn = SystemMediaTransportControlsButton_Play;
    if (SUCCEEDED(args->get_Button(&btn))) {
      switch (btn) {
        case SystemMediaTransportControlsButton_Play:
          g_pending_cmd.store(SBSMTC_CMD_PLAY, std::memory_order_relaxed);
          break;
        case SystemMediaTransportControlsButton_Pause:
          g_pending_cmd.store(SBSMTC_CMD_PAUSE, std::memory_order_relaxed);
          break;
        case SystemMediaTransportControlsButton_Stop:
          g_pending_cmd.store(SBSMTC_CMD_STOP, std::memory_order_relaxed);
          break;
        case SystemMediaTransportControlsButton_FastForward:
          g_pending_cmd.store(SBSMTC_CMD_FF, std::memory_order_relaxed);
          break;
        case SystemMediaTransportControlsButton_Rewind:
          g_pending_cmd.store(SBSMTC_CMD_REW, std::memory_order_relaxed);
          break;
        default:
          break;
      }
    }
    return S_OK;
  }
};

static int smtc_api_ver(void) { return SBSMTC_API_VERSION; }

static int smtc_init(uint64_t hwnd_val) {
  if (g_inited) return 1;
  HWND hwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(hwnd_val));
  if (!hwnd || !IsWindow(hwnd)) return 0;

  HRESULT hr = RoInitialize(RO_INIT_SINGLETHREADED);
  if (SUCCEEDED(hr)) g_ro_inited = true;
  /* RPC_E_CHANGED_MODE means COM/WinRT is already initialized on this thread (SDL/OLE), which is fine */
  else if (hr != RPC_E_CHANGED_MODE && hr != S_FALSE) return 0;

  ComPtr<ISystemMediaTransportControlsInterop> interop;
  HSTRING cls_smtc = nullptr;
  const wchar_t *name_smtc = RuntimeClass_Windows_Media_SystemMediaTransportControls;
  if (FAILED(WindowsCreateString(name_smtc, static_cast<UINT32>(wcslen(name_smtc)), &cls_smtc))) return 0;
  hr = RoGetActivationFactory(cls_smtc, IID_PPV_ARGS(&interop));
  WindowsDeleteString(cls_smtc);
  if (FAILED(hr) || !interop) return 0;

  hr = interop->GetForWindow(hwnd, IID_PPV_ARGS(&g_smtc));
  if (FAILED(hr) || !g_smtc) return 0;

  g_smtc->put_IsEnabled(false);
  g_smtc->put_IsPlayEnabled(true);
  g_smtc->put_IsPauseEnabled(true);
  g_smtc->put_IsStopEnabled(true);
  g_smtc->put_IsFastForwardEnabled(true);
  g_smtc->put_IsRewindEnabled(true);
  g_smtc->put_IsNextEnabled(false);
  g_smtc->put_IsPreviousEnabled(false);
  g_smtc->put_PlaybackStatus(MediaPlaybackStatus_Closed);

  g_smtc->get_DisplayUpdater(&g_updater);

  HSTRING cls_tl = nullptr;
  const wchar_t *name_tl = RuntimeClass_Windows_Media_SystemMediaTransportControlsTimelineProperties;
  if (SUCCEEDED(WindowsCreateString(name_tl, static_cast<UINT32>(wcslen(name_tl)), &cls_tl))) {
    IInspectable *insp = nullptr;
    if (SUCCEEDED(RoActivateInstance(cls_tl, &insp)) && insp) {
      insp->QueryInterface(IID_PPV_ARGS(&g_timeline));
      insp->Release();
    }
    WindowsDeleteString(cls_tl);
  }

  auto handler = Microsoft::WRL::Make<SmtcButtonHandler>();
  if (handler && SUCCEEDED(g_smtc->add_ButtonPressed(handler.Get(), &g_btn_tok))) {
    g_btn_registered = true;
  }

  g_inited = true;
  return 1;
}

static void smtc_update(int state, const char *title, const char *subtitle, double pos_sec, double dur_sec) {
  if (!g_inited || !g_smtc) return;
  if (!title) title = "";
  if (!subtitle) subtitle = "";

  bool state_changed = (state != g_last_state);
  bool meta_changed = (g_last_title != title || g_last_sub != subtitle);
  bool time_changed = (std::fabs(pos_sec - g_last_pos) >= 0.75 || std::fabs(dur_sec - g_last_dur) >= 1.0);

  if (!state_changed && !meta_changed && !time_changed) return;

  if (state_changed) {
    g_last_state = state;
    bool active = (state == SBSMTC_LOADING || state == SBSMTC_PLAYING || state == SBSMTC_PAUSED);
    g_smtc->put_IsEnabled(active ? TRUE : FALSE);
    MediaPlaybackStatus st = MediaPlaybackStatus_Closed;
    if (state == SBSMTC_LOADING) st = MediaPlaybackStatus_Changing;
    else if (state == SBSMTC_PLAYING) st = MediaPlaybackStatus_Playing;
    else if (state == SBSMTC_PAUSED) st = MediaPlaybackStatus_Paused;
    else if (state == SBSMTC_STOPPED) st = MediaPlaybackStatus_Stopped;
    g_smtc->put_PlaybackStatus(st);
  }

  if ((meta_changed || state_changed) && g_updater) {
    g_last_title = title;
    g_last_sub = subtitle;
    if (state == SBSMTC_CLOSED || state == SBSMTC_STOPPED) {
      g_updater->ClearAll();
      g_updater->Update();
    } else {
      g_updater->put_Type(MediaPlaybackType_Video);
      ComPtr<IVideoDisplayProperties> vp;
      if (SUCCEEDED(g_updater->get_VideoProperties(&vp)) && vp) {
        HSTRING ht = nullptr, hs = nullptr;
        if (utf8_to_hstring(title[0] ? title : "Stremio Origin", &ht)) {
          vp->put_Title(ht);
          WindowsDeleteString(ht);
        }
        if (utf8_to_hstring(subtitle[0] ? subtitle : "Stremio Origin", &hs)) {
          vp->put_Subtitle(hs);
          WindowsDeleteString(hs);
        }
      }
      g_updater->Update();
    }
  }

  if (g_timeline && dur_sec > 0.5 && (state == SBSMTC_PLAYING || state == SBSMTC_PAUSED) && (time_changed || state_changed)) {
    g_last_pos = pos_sec;
    g_last_dur = dur_sec;
    TimeSpan ts0 = { 0 };
    TimeSpan ts_end = { static_cast<INT64>(dur_sec * 10000000.0) };
    TimeSpan ts_pos = { static_cast<INT64>((pos_sec < 0 ? 0.0 : pos_sec > dur_sec ? dur_sec : pos_sec) * 10000000.0) };
    g_timeline->put_StartTime(ts0);
    g_timeline->put_MinSeekTime(ts0);
    g_timeline->put_EndTime(ts_end);
    g_timeline->put_MaxSeekTime(ts_end);
    g_timeline->put_Position(ts_pos);
    ComPtr<ISystemMediaTransportControls2> smtc2;
    if (SUCCEEDED(g_smtc.As(&smtc2)) && smtc2) {
      smtc2->UpdateTimelineProperties(g_timeline.Get());
    }
  }
}

static int smtc_poll_cmd(void) {
  return g_pending_cmd.exchange(SBSMTC_CMD_NONE, std::memory_order_relaxed);
}

static void smtc_shutdown(void) {
  if (!g_inited) return;
  if (g_smtc) {
    g_smtc->put_PlaybackStatus(MediaPlaybackStatus_Closed);
    g_smtc->put_IsEnabled(FALSE);
    if (g_btn_registered) {
      g_smtc->remove_ButtonPressed(g_btn_tok);
      g_btn_registered = false;
    }
  }
  if (g_updater) g_updater->ClearAll();
  g_timeline.Reset();
  g_updater.Reset();
  g_smtc.Reset();
  if (g_ro_inited) {
    RoUninitialize();
    g_ro_inited = false;
  }
  g_inited = false;
}

static const sbsmtc_api g_api = {
  smtc_api_ver,
  smtc_init,
  smtc_update,
  smtc_poll_cmd,
  smtc_shutdown
};

extern "C" __declspec(dllexport) const sbsmtc_api *sbsmtc_get(void) {
  return &g_api;
}
