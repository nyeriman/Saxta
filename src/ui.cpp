#include "ui.h"
#include "i18n.h"
#include "settings.h"
#include "snowui.h"
#include <commctrl.h>
#include <shellapi.h>

HICON AppIcon(bool smallIcon, UINT dpi) {
    HICON icon = nullptr;
    int cx = smallIcon ? GetSystemMetricsForDpi(SM_CXSMICON, dpi) : GetSystemMetricsForDpi(SM_CXICON, dpi);
    LoadIconWithScaleDown(AppInstance(), MAKEINTRESOURCEW(IDI_APP), cx, cx, &icon);
    return icon;
}

// ---------- Tray icon ----------

static NOTIFYICONDATAW g_nid = {};

bool TrayAdd(HWND owner) {
    if (g_nid.hIcon) { DestroyIcon(g_nid.hIcon); g_nid.hIcon = nullptr; }
    g_nid = {};
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = owner;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    g_nid.uCallbackMessage = WM_APP_TRAY;
    g_nid.hIcon = AppIcon(true, GetDpiForSystem());
    wcscpy_s(g_nid.szTip, Tr(S_TRAY_TIP));
    if (!Shell_NotifyIconW(NIM_ADD, &g_nid)) return false;
    g_nid.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &g_nid);
    return true;
}

void TrayUpdateTip() {
    if (!g_nid.hWnd) return;
    NOTIFYICONDATAW n = g_nid;
    n.uFlags = NIF_TIP | NIF_SHOWTIP;
    wcscpy_s(n.szTip, Tr(S_TRAY_TIP));
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

void TrayBalloon(const wchar_t* title, const wchar_t* text) {
    if (!g_nid.hWnd) return;
    NOTIFYICONDATAW n = g_nid;
    n.uFlags = NIF_INFO;
    n.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON;
    n.hBalloonIcon = AppIcon(false, GetDpiForSystem());
    wcscpy_s(n.szInfoTitle, title);
    wcscpy_s(n.szInfo, text);
    Shell_NotifyIconW(NIM_MODIFY, &n);
    if (n.hBalloonIcon) DestroyIcon(n.hBalloonIcon);
}

void TrayRemove() {
    if (g_nid.hWnd) Shell_NotifyIconW(NIM_DELETE, &g_nid);
    if (g_nid.hIcon) { DestroyIcon(g_nid.hIcon); g_nid.hIcon = nullptr; }
    g_nid.hWnd = nullptr;
}

// ---------- Tray menu ----------

static std::unique_ptr<SnowPanel> g_flyout;
static HWND g_notify = nullptr;
static UINT_PTR g_saveTimer = 0;

static void CALLBACK SaveTimerProc(HWND, UINT, UINT_PTR id, DWORD) {
    KillTimer(nullptr, id);
    g_saveTimer = 0;
    SaveSettings();
}

static void Changed() {
    if (g_notify) PostMessageW(g_notify, WM_APP_CFGCHANGED, 0, 0);
    if (g_saveTimer) KillTimer(nullptr, g_saveTimer);
    g_saveTimer = SetTimer(nullptr, 0, 700, SaveTimerProc);
}

void ReloadUi() {
    TrayUpdateTip();
    if (g_flyout && g_flyout->Hwnd()) DestroyWindow(g_flyout->Hwnd());
}

void ShowTrayFlyout(HWND notify) {
    g_notify = notify;
    if (HWND w = g_flyout ? g_flyout->Hwnd() : nullptr) {  // a second click closes it
        DestroyWindow(w);
        return;
    }
    g_flyout = std::make_unique<SnowPanel>();
    SnowPanel& p = *g_flyout;
    p.SetHeader(APP_NAME, L"");
    p.AddCaption({220, 22, 298, 42}, L"v" APP_VERSION, true);

    p.AddToggle({18, 60, 298, 86}, Tr(S_SNOW_ON),
                [] { return Cfg().enabled ? 1 : 0; }, [](int v) { Cfg().enabled = v != 0; });
    p.AddToggle({18, 88, 298, 114}, Tr(S_SHOW_FALLING),
                [] { return Cfg().showFalling ? 1 : 0; }, [](int v) { Cfg().showFalling = v != 0; });
    p.AddToggle({18, 116, 298, 142}, Tr(S_SANTA_SLEIGH),
                [] { return Cfg().santaSleigh ? 1 : 0; }, [](int v) { Cfg().santaSleigh = v != 0; });
    p.AddToggle({18, 144, 298, 170}, Tr(S_STICKMEN),
                [] { return Cfg().stickmen ? 1 : 0; }, [](int v) { Cfg().stickmen = v != 0; });
    p.AddToggle({18, 172, 298, 198}, Tr(S_WINDOW_LIGHTS),
                [] { return Cfg().windowLights ? 1 : 0; }, [](int v) { Cfg().windowLights = v != 0; });
    p.AddToggle({18, 200, 298, 226}, Tr(S_ENERGY_SAVER),
                [] { return Cfg().energySaver ? 1 : 0; }, [](int v) { Cfg().energySaver = v != 0; });
    p.AddToggle({18, 228, 298, 254}, Tr(S_AUTOSTART),
                [] { return IsAutostartEnabled() ? 1 : 0; }, [](int v) { SetAutostart(v != 0); });

    p.AddCaption({20, 262, 298, 278}, Tr(S_MODE));
    p.AddSegment({16, 280, 300, 310}, {Tr(S_MODE_TOP), Tr(S_MODE_BEHIND)},
                 [] { return Cfg().mode; }, [](int v) { Cfg().mode = v; });
    p.AddCaption({20, 318, 298, 334}, Tr(S_SNOWFALL_STRENGTH));
    p.AddSegment({16, 336, 300, 366},
                 {Tr(S_PRESET_LIGHT), Tr(S_PRESET_NORMAL), Tr(S_PRESET_STRONG), Tr(S_PRESET_BLIZZARD)},
                 [] { return CurrentPreset(); }, [](int v) { ApplyPreset((Preset)v); });
    p.AddCaption({20, 374, 298, 390}, Tr(S_SMOOTHNESS_FPS));
    std::vector<std::wstring> fps;
    for (int f : kFpsChoices) fps.push_back(std::to_wstring(f));
    p.AddSegment({16, 392, 300, 422}, fps,
                 [] {
                     for (int i = 0; i < kFpsChoiceCount; ++i)
                         if (Cfg().fps == kFpsChoices[i]) return i;
                     return -1;
                 },
                 [](int v) { Cfg().fps = kFpsChoices[v]; });

    p.AddItem({8, 434, 308, 462}, Tr(S_SHAKE_ALL), CMD_SHAKE);
    p.AddItem({8, 464, 308, 492}, Tr(S_PLOW), CMD_PLOW);
    p.AddItem({8, 494, 308, 522}, Tr(S_EXIT), CMD_EXIT);
    p.AddLink({20, 534, 200, 554}, L"★ GitHub", APP_REPO);
    p.AddCaption({180, 534, 296, 554}, APP_NAME, true);

    p.onDestroy = [] {
        if (g_saveTimer) { KillTimer(nullptr, g_saveTimer); g_saveTimer = 0; }
        SaveSettings();
    };
    auto onEvent = [](int id) {
        if (id == 0) {
            Changed();
            if (g_flyout) g_flyout->Redraw();
            return;
        }
        PostMessageW(g_notify, WM_APP_TRAYCMD, id, 0);
        if (g_flyout && g_flyout->Hwnd()) PostMessageW(g_flyout->Hwnd(), WM_CLOSE, 0, 0);
    };
    POINT pt;
    GetCursorPos(&pt);
    if (!p.Create(APP_NAME, 316, 572, onEvent, &pt)) g_flyout.reset();
}
