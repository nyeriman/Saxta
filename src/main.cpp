#include "common.h"
#include "i18n.h"
#include "install.h"
#include "physics_clock.h"
#include "render.h"
#include "settings.h"
#include "snow.h"
#include "ui.h"
#include "world.h"
#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <cstring>

static HINSTANCE g_inst;
static constexpr wchar_t kOverlayClass[] = L"Saxta.Overlay";
HINSTANCE AppInstance() { return g_inst; }

std::wstring ExePath() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    return std::wstring(buf, n);
}

DWORD WindowsBuild() {
    static DWORD build = [] {
        RTL_OSVERSIONINFOW v = {sizeof(v)};
        using Fn = LONG(WINAPI*)(RTL_OSVERSIONINFOW*);
        if (auto fn = (Fn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")) fn(&v);
        return v.dwBuildNumber;
    }();
    return build;
}

static float PrimaryScale() {
    UINT dx = 96, dy = 96;
    GetDpiForMonitor(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), MDT_EFFECTIVE_DPI, &dx, &dy);
    return dx / 96.0f;
}

// A window moved, was minimized or reordered: refresh in the same frame instead of waiting for the poll
static bool g_worldDirty = true;

static void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObject, LONG idChild, DWORD, DWORD) {
    if (event == EVENT_OBJECT_LOCATIONCHANGE &&
        (idObject != OBJID_WINDOW || idChild != CHILDID_SELF || !hwnd || GetAncestor(hwnd, GA_ROOT) != hwnd))
        return;  // ignore the cursor, caret and child objects
    g_worldDirty = true;
}

static std::vector<HWINEVENTHOOK> InstallWinEventHooks() {
    const DWORD ranges[][2] = {
        {EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND},
        {EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MINIMIZEEND},
        {EVENT_OBJECT_DESTROY, EVENT_OBJECT_REORDER},
        {EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE},
        {EVENT_OBJECT_CLOAKED, EVENT_OBJECT_UNCLOAKED},
    };
    std::vector<HWINEVENTHOOK> hooks;
    for (auto& r : ranges)
        if (HWINEVENTHOOK h = SetWinEventHook(r[0], r[1], nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT))
            hooks.push_back(h);
    return hooks;
}

class App {
public:
    int Run(bool welcome);

private:
    static LRESULT CALLBACK MsgProc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK OverlayProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMsg(HWND, UINT, WPARAM, LPARAM);
    void Tick();
    void HandleCmd(int cmd);
    void DestroyOverlays();
    bool EnsureOverlays();
    bool MonitorsChanged() const;
    void UpdateOverlayInput();
    int FrameRate() const;

    struct Overlay {
        HWND hwnd = nullptr;
        RectI viewport;
        RECT screen{};
        float scale = 1.0f;
        bool visible = false;
        bool transparent = true;
        Renderer renderer;
    };

    HWND msgWnd_ = nullptr;
    World world_;
    Snow snow_;
    ComPtr<ID3D11Device> device_;
    std::vector<Overlay> overlays_;
    UINT taskbarCreated_ = 0;
    bool running_ = true, shown_ = false, wasIdle_ = false, reinit_ = false;
    bool redraw_ = true;
    bool autoHover_ = false;
    HCURSOR handCursor_ = nullptr;
    PhysicsClock physics_;
    POINT physicsCursor_{};
    bool physicsCursorValid_ = false;
    bool displayOn_ = true;
    double interval_ = 1.0 / 30, worldTimer_ = 1, topmostTimer_ = 0;
    LARGE_INTEGER freq_{}, last_{};
};

static App* g_app;
static constexpr UINT_PTR kModalTimer = 7;
static constexpr int kPlowHotkey = 8;
static constexpr int kSantaHotkey = 10;

LRESULT CALLBACK App::MsgProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    return g_app ? g_app->HandleMsg(h, m, w, l) : DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK App::OverlayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_DPICHANGED) g_worldDirty = true;
    if (!g_app) return DefWindowProcW(hwnd, msg, wp, lp);
    auto& app = *g_app;
    const bool interactive = app.autoHover_ || app.snow_.HoldingAny();
    if (msg == WM_NCHITTEST) return interactive ? HTCLIENT : HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (msg == WM_SETCURSOR && LOWORD(lp) == HTCLIENT && interactive) {
        SetCursor(app.handCursor_);
        return TRUE;
    }
    if (msg == WM_CAPTURECHANGED) app.snow_.ReleaseInteractive();
    if (interactive) {
        if (msg == WM_RBUTTONDOWN) {
            app.autoHover_ = false;
            app.UpdateOverlayInput();
            return 0;
        }
        if (msg == WM_LBUTTONUP) {
            app.snow_.ReleaseInteractive();
            if (GetCapture() == hwnd) ReleaseCapture();
            app.redraw_ = true;
            return 0;
        }
        if (msg == WM_LBUTTONDOWN || (msg == WM_MOUSEMOVE && GetCapture() == hwnd)) {
            POINT p{(short)LOWORD(lp), (short)HIWORD(lp)};
            ClientToScreen(hwnd, &p);
            const float x = (float)(p.x - app.world_.virt.l), y = (float)(p.y - app.world_.virt.t);
            if (msg == WM_MOUSEMOVE) {
                app.snow_.DragInteractive(x, y);
            } else if (!app.snow_.ClickGift(x, y) && !app.snow_.ClickSanta(x, y) && app.snow_.GrabInteractive(x, y)) {
                SetCapture(hwnd);
            }
            app.redraw_ = true;
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void App::UpdateOverlayInput() {
    const bool wantTransparent = !(autoHover_ || snow_.HoldingAny());
    for (auto& overlay : overlays_) {
        if (overlay.transparent == wantTransparent) continue;
        overlay.transparent = wantTransparent;
        const auto style = GetWindowLongPtrW(overlay.hwnd, GWL_EXSTYLE);
        SetWindowLongPtrW(overlay.hwnd, GWL_EXSTYLE,
                          wantTransparent ? (style | WS_EX_TRANSPARENT) : (style & ~WS_EX_TRANSPARENT));
        SetWindowPos(overlay.hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
}

int App::FrameRate() const {
    if (Cfg().energySaver) return 15;
    return std::max((autoHover_ || snow_.HoldingAny()) ? 30 : 15, Cfg().fps);
}

LRESULT App::HandleMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == taskbarCreated_ && taskbarCreated_) {  // Explorer restarted: add the tray icon again
        TrayAdd(msgWnd_);
        return 0;
    }
    switch (msg) {
    case WM_HOTKEY:
        if (wp == kPlowHotkey && Cfg().enabled) snow_.StartPlows();
        if (wp == kSantaHotkey && Cfg().enabled && Cfg().santaSleigh) { snow_.TriggerSanta(world_); redraw_ = true; }
        return 0;
    case WM_APP_TRAY:
        switch (LOWORD(lp)) {
        case WM_CONTEXTMENU:
        case NIN_SELECT:
        case NIN_KEYSELECT: ShowTrayFlyout(msgWnd_); break;
        }
        return 0;
    case WM_APP_SHOWSETTINGS: ShowTrayFlyout(msgWnd_); return 0;
    case WM_APP_CFGCHANGED:   snow_.Sync(world_); redraw_ = true; return 0;
    case WM_APP_SHAKE:        snow_.ShakeAll(); return 0;
    case WM_APP_TRAYCMD:      HandleCmd((int)wp); return 0;
    case WM_APP_RELOADUI:     ReloadUi(); return 0;
    case WM_APP_MODALLOOP:
        // Dragging a window runs a modal loop that starves our main loop; keep ticking from WM_TIMER meanwhile.
        if (wp && displayOn_) SetTimer(hwnd, kModalTimer, 1000 / FrameRate(), nullptr);
        else KillTimer(hwnd, kModalTimer);
        return 0;
    case WM_TIMER:
        if (wp == kModalTimer) Tick();
        return 0;
    case WM_DISPLAYCHANGE:    g_worldDirty = true; reinit_ = true; return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_POWERSETTINGCHANGE && lp) {
            const auto* setting = reinterpret_cast<const POWERBROADCAST_SETTING*>(lp);
            if (IsEqualGUID(setting->PowerSetting, GUID_SESSION_DISPLAY_STATUS) && setting->DataLength == sizeof(DWORD)) {
                DWORD state;
                std::memcpy(&state, setting->Data, sizeof(state));
                displayOn_ = state != 0;
                if (displayOn_) g_worldDirty = true;
                else {
                    KillTimer(hwnd, kModalTimer);
                    DestroyOverlays();
                }
            }
        }
        return TRUE;
    case WM_QUERYENDSESSION:  SaveSettings(); return TRUE;
    case WM_CLOSE:            running_ = false; return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void App::HandleCmd(int cmd) {
    switch (cmd) {
    case CMD_SHAKE:    snow_.ShakeAll(); break;
    case CMD_PLOW:     if (Cfg().enabled) snow_.StartPlows(); break;
    case CMD_EXIT:     running_ = false; break;
    }
}

void App::DestroyOverlays() {
    autoHover_ = false;
    snow_.ReleaseInteractive();
    for (auto& overlay : overlays_) {
        overlay.renderer.Shutdown();
        if (overlay.hwnd) DestroyWindow(overlay.hwnd);
    }
    overlays_.clear();
    device_.Reset();
    physics_.Reset();
    physicsCursorValid_ = false;
    shown_ = false;
}

bool App::MonitorsChanged() const {
    if (overlays_.size() != world_.monitors.size()) return true;
    for (size_t i = 0; i < overlays_.size(); ++i) {
        const auto& overlay = overlays_[i];
        const auto& monitor = world_.monitors[i];
        if (!(overlay.viewport == monitor.rc) || overlay.scale != monitor.scale ||
            overlay.screen.left != world_.virt.l + monitor.rc.l ||
            overlay.screen.top != world_.virt.t + monitor.rc.t) return true;
    }
    return false;
}

bool App::EnsureOverlays() {
    if (!overlays_.empty() && !reinit_) return true;
    DestroyOverlays();
    if (world_.monitors.empty()) return false;
    auto createDevice = [&](D3D_DRIVER_TYPE type) {
        return D3D11CreateDevice(nullptr, type, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                 nullptr, 0, D3D11_SDK_VERSION, &device_, nullptr, nullptr);
    };
    if (FAILED(createDevice(D3D_DRIVER_TYPE_HARDWARE)) && FAILED(createDevice(D3D_DRIVER_TYPE_WARP))) return false;
    overlays_.reserve(world_.monitors.size());
    for (const auto& monitor : world_.monitors) {
        auto& overlay = overlays_.emplace_back();
        overlay.viewport = monitor.rc;
        overlay.scale = monitor.scale;
        const auto& rc = monitor.rc;
        overlay.screen = {world_.virt.l + rc.l, world_.virt.t + rc.t,
                          world_.virt.l + rc.r, world_.virt.t + rc.b};
        overlay.hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT |
                                       WS_EX_NOACTIVATE | WS_EX_NOREDIRECTIONBITMAP,
                                       kOverlayClass, L"", WS_POPUP, overlay.screen.left, overlay.screen.top,
                                       rc.w(), rc.h(), nullptr, nullptr, g_inst, nullptr);
        if (!overlay.hwnd || !SetLayeredWindowAttributes(overlay.hwnd, 0, 255, LWA_ALPHA) ||
            !overlay.renderer.Init(overlay.hwnd, device_.Get(), rc, monitor.scale)) {
            DestroyOverlays();
            return false;
        }
        BOOL excluded = TRUE;
        DwmSetWindowAttribute(overlay.hwnd, DWMWA_EXCLUDED_FROM_PEEK, &excluded, sizeof(excluded));
    }
    reinit_ = false;
    return true;
}

void App::Tick() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const double elapsed = (double)(now.QuadPart - last_.QuadPart) / freq_.QuadPart;
    last_ = now;

    if (!displayOn_) {
        interval_ = 1.0;
        return;
    }

    worldTimer_ += elapsed;
    if (g_worldDirty || worldTimer_ >= 0.25) {  // on window events, plus a fallback poll 4 times a second
        g_worldDirty = false;
        worldTimer_ = 0;
        World previous = std::move(world_);
        world_.Refresh();
        if (world_.LayoutChanged(previous)) redraw_ = true;
        if (MonitorsChanged()) {
            reinit_ = true;
            snow_.SetScale(PrimaryScale());
        }
        snow_.Sync(world_);
    }

    const Settings& c = Cfg();
    const auto shouldShow = [&](const MonitorInfo& monitor) {
        return !c.pauseFullscreen || !monitor.gameOrFullscreen;
    };
    const bool active = c.enabled && std::any_of(world_.monitors.begin(), world_.monitors.end(), shouldShow);
    if (!active) {  // disabled or a game is running: hide the overlay and free GPU memory
        if (shown_) DestroyOverlays();
        interval_ = 0.25;
        return;
    }
    if (!EnsureOverlays()) { interval_ = 1.0; return; }
    for (size_t i = 0; i < overlays_.size(); ++i) {
        auto& overlay = overlays_[i];
        const bool visible = shouldShow(world_.monitors[i]);
        if (overlay.visible != visible) {
            if (!visible && GetCapture() == overlay.hwnd) ReleaseCapture();
            ShowWindow(overlay.hwnd, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
            overlay.visible = visible;
            redraw_ = true;
        }
    }
    shown_ = true;

    topmostTimer_ += elapsed;
    if (topmostTimer_ > 2) {  // other topmost windows may have covered us
        topmostTimer_ = 0;
        for (const auto& overlay : overlays_)
            if (overlay.visible)
                SetWindowPos(overlay.hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }

    POINT cur{};
    const bool rawCursor = GetCursorPos(&cur) != 0;
    cur.x -= world_.virt.l;
    cur.y -= world_.virt.t;
    if (rawCursor) {
        bool overWindow = false;
        for (const auto& wi : world_.wins)
            if (wi.rc.contains((float)cur.x, (float)cur.y)) { overWindow = true; break; }
        bool wantHover = snow_.HoldingAny();
        if (!wantHover && !overWindow)
            wantHover = snow_.IsInteractiveAt((float)cur.x, (float)cur.y);
        if (!autoHover_ && wantHover && (GetAsyncKeyState(VK_LBUTTON) & 0x8000))
            wantHover = false;
        autoHover_ = wantHover;
    } else {
        autoHover_ = false;
    }
    UpdateOverlayInput();

    const bool cv = rawCursor && !snow_.HoldingAny();
    if (!cv) physicsCursorValid_ = false;
    const int steps = physics_.Advance(elapsed);
    bool ballsMoving = snow_.BallsFalling();
    const bool plowing = !snow_.Plows().empty();
    for (int i = 1; i <= steps; ++i) {
        POINT sample = cur;
        if (cv && physicsCursorValid_) {
            const double fraction = (double)i / steps;
            sample.x = std::lround(physicsCursor_.x + (cur.x - physicsCursor_.x) * fraction);
            sample.y = std::lround(physicsCursor_.y + (cur.y - physicsCursor_.y) * fraction);
        }
        snow_.Update((float)PhysicsClock::step, world_, sample, cv && physicsCursorValid_);
        ballsMoving |= snow_.UpdateBalls((float)PhysicsClock::step, world_.virt.h(), world_.virt.w());
        if (plowing) snow_.UpdatePlows((float)PhysicsClock::step);
    }
    if (steps) {
        physicsCursor_ = cur;
        physicsCursorValid_ = cv;
    }

    bool idle = !plowing && !ballsMoving && snow_.Idle();
    if (!idle || !wasIdle_ || redraw_) {
        redraw_ = false;
        for (auto& overlay : overlays_)
            if (overlay.visible && !overlay.renderer.Draw(snow_, world_)) reinit_ = true;
    }
    wasIdle_ = idle;
    interval_ = idle && c.intensity == 0 && !autoHover_ ? 0.25 : 1.0 / FrameRate();
    if (!idle && !plowing && !ballsMoving && !autoHover_ && !snow_.VisibleMotion())
        interval_ = std::max(interval_, 0.1);
}

int App::Run(bool welcome) {
    g_app = this;
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.lpfnWndProc = MsgProc;
    wc.hInstance = g_inst;
    wc.hIcon = AppIcon(false);
    wc.lpszClassName = kMsgWndClass;
    RegisterClassExW(&wc);
    msgWnd_ = CreateWindowExW(0, kMsgWndClass, APP_NAME, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, g_inst, nullptr);

    handCursor_ = LoadCursorW(nullptr, IDC_HAND);

    WNDCLASSEXW oc = {sizeof(oc)};
    oc.lpfnWndProc = OverlayProc;
    oc.hCursor = handCursor_;
    oc.hInstance = g_inst;
    oc.lpszClassName = kOverlayClass;
    if (!msgWnd_ || !RegisterClassExW(&oc)) {
        if (msgWnd_) DestroyWindow(msgWnd_);
        return 1;
    }

    taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
    // When started as administrator, UIPI drops messages from non-elevated processes:
    // tray clicks come from Explorer, "open settings" and "close" from other copies of the app.
    for (UINT m : {(UINT)WM_APP_TRAY, (UINT)WM_APP_SHOWSETTINGS, (UINT)WM_CLOSE, taskbarCreated_})
        ChangeWindowMessageFilterEx(msgWnd_, m, MSGFLT_ALLOW, nullptr);
    TrayAdd(msgWnd_);
    const HPOWERNOTIFY displayNotification = RegisterPowerSettingNotification(
        msgWnd_, &GUID_SESSION_DISPLAY_STATUS, DEVICE_NOTIFY_WINDOW_HANDLE);
    RegisterHotKey(msgWnd_, kPlowHotkey, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'P');
    RegisterHotKey(msgWnd_, kSantaHotkey, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'S');
    if (welcome)
        TrayBalloon(Tr(S_WELCOME_TITLE), Tr(S_WELCOME_TEXT));

    world_.Refresh();
    snow_.SetScale(PrimaryScale());
    snow_.Sync(world_);
    reinit_ = true;
    std::vector<HWINEVENTHOOK> hooks = InstallWinEventHooks();

    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    QueryPerformanceFrequency(&freq_);
    QueryPerformanceCounter(&last_);
    auto arm = [&](double seconds) {
        LARGE_INTEGER due;
        due.QuadPart = -(LONGLONG)(std::max(0.001, seconds) * 1e7);
        SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
    };
    arm(0.01);

    while (running_) {
        DWORD r = MsgWaitForMultipleObjectsEx(1, &timer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { running_ = false; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (running_ && r == WAIT_OBJECT_0) {
            LARGE_INTEGER t0, t1;
            QueryPerformanceCounter(&t0);
            Tick();
            QueryPerformanceCounter(&t1);
            arm(interval_ - (double)(t1.QuadPart - t0.QuadPart) / freq_.QuadPart);
        }
    }

    for (HWINEVENTHOOK h : hooks) UnhookWinEvent(h);
    TrayRemove();
    if (displayNotification) UnregisterPowerSettingNotification(displayNotification);
    UnregisterHotKey(msgWnd_, kPlowHotkey);
    UnregisterHotKey(msgWnd_, kSantaHotkey);
    DestroyOverlays();
    CloseHandle(timer);
    DestroyWindow(msgWnd_);
    g_app = nullptr;
    return 0;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    g_inst = inst;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    bool uninstall = false, install = false, quiet = false, portable = false, welcome = false, autostart = false;
    int argc = 0;
    if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        for (int i = 1; i < argc; ++i) {
            if (!_wcsicmp(argv[i], L"/uninstall")) uninstall = true;
            else if (!_wcsicmp(argv[i], L"/install")) install = true;
            else if (!_wcsicmp(argv[i], L"/quiet")) quiet = true;
            else if (!_wcsicmp(argv[i], L"/portable")) portable = true;
            else if (!_wcsicmp(argv[i], L"/welcome")) welcome = true;
            else if (!_wcsicmp(argv[i], L"/autostart")) autostart = true;
        }
        LocalFree(argv);
    }

    // Double-clicking Saxta.exe launches directly; *Setup* triggers installer; *Uninstall* removes.
    std::wstring exe = ExePath();
    std::wstring name = exe.substr(exe.find_last_of(L"\\/") + 1);
    for (auto& ch : name) ch = (wchar_t)towlower(ch);
    if (name.find(L"uninstall") != std::wstring::npos) uninstall = true;
    else if (name.find(L"setup") != std::wstring::npos || name.find(L"install") != std::wstring::npos) install = true;

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    LoadSettings();  // the installer needs the language too
    int rc = 0;
    if (uninstall) {
        rc = RunUninstaller(quiet);
    } else if (install && !portable && !autostart) {
        rc = RunInstaller(quiet);
    } else {
        (void)portable;
        HANDLE mutex = CreateMutexW(nullptr, TRUE, kMutexName);
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            // Already running: open settings in that copy
            if (HWND w = FindWindowW(kMsgWndClass, nullptr); w && !autostart) {
                DWORD pid = 0;
                GetWindowThreadProcessId(w, &pid);
                AllowSetForegroundWindow(pid);
                PostMessageW(w, WM_APP_SHOWSETTINGS, 0, 0);
            }
        } else {
            App app;
            rc = app.Run(welcome);
            SaveSettings();
        }
        if (mutex) CloseHandle(mutex);
    }
    CoUninitialize();
    return rc;
}
