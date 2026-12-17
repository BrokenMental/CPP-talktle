#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <gdiplus.h>
#include <cwchar>
#include "timer.hpp"

using namespace talktle;
namespace {
Settings cfg;
Timer clockwork;
int visible = 0;
HWND window;
Gdiplus::Bitmap *atlas;
NOTIFYICONDATAW tray{};
wchar_t settingsPath[MAX_PATH];
const UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
constexpr UINT trayMessage = WM_APP + 1;
bool smoke, bench, dragging, realtime;
bool reachedAlert;
int cyclesLeft = 0;
POINT press, origin;

Ms now() { return static_cast<Ms>(GetTickCount64()); }

constexpr int bubbleDuration = 800;

bool render(int index, int opening = bubbleDuration) {
    // A top-down, premultiplied alpha bitmap is required by UpdateLayeredWindow.
    BITMAPINFO info{};
    auto &header = info.bmiHeader;
    header.biSize = sizeof header;
    header.biWidth = width;
    header.biHeight = -height;
    header.biPlanes = 1;
    header.biBitCount = 32;
    void *pixels = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!dib) {
        DeleteDC(dc);
        return false;
    }
    bool ok;
    {
        Gdiplus::Bitmap target(width, height, width * 4, PixelFormat32bppPARGB, (BYTE *)pixels);
        Gdiplus::Graphics g(&target);
        g.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
        const int x = index % columns * width, y = index / columns * height;
        // Row 40 separates the speech bubble from the head in the final sprite.
        const int split = opening < bubbleDuration ? 40 : 0;
        ok = g.DrawImage(atlas, Gdiplus::Rect(0, split, width, height - split), x, y + split,
                         width, height - split, Gdiplus::UnitPixel) == Gdiplus::Ok;
        if (split && opening > 0) {
            float remaining = 1.f - float(opening) / bubbleDuration;
            float scale = 1.f - 0.8f * remaining * remaining;
            Gdiplus::RectF bubble(89.f * (1 - scale), split * (1 - scale),
                                  width * scale, split * scale);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            ok = ok && g.DrawImage(atlas, bubble, float(x), float(y), float(width), float(split),
                                   Gdiplus::UnitPixel) == Gdiplus::Ok;
        }
    }
    auto old = SelectObject(dc, dib);
    POINT src{};
    SIZE size{width, height};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, static_cast<BYTE>(cfg.alpha * 255 / 100), AC_SRC_ALPHA};
    ok = ok && UpdateLayeredWindow(window, nullptr, nullptr, &size, dc, &src, 0, &blend, ULW_ALPHA);
    SelectObject(dc, old);
    DeleteObject(dib);
    DeleteDC(dc);
    return ok;
}

bool refresh() {
    KillTimer(window, 1);
    const Ms time = now();
    auto frame = clockwork.next(time, cfg);
    visible = frame.index;
    int opening = visible == last && clockwork.retreat ? 0 : bubbleDuration;
    if (visible == last && !clockwork.retreat) {
        Ms elapsed = time - clockwork.start - cfg.seconds * 1000;
        opening = int(std::clamp<Ms>(elapsed, 0, bubbleDuration));
        if (opening < bubbleDuration)
            frame.delay = std::min(32, bubbleDuration - opening);
    }
    if (!render(visible, opening))
        return false;
    return !frame.delay || SetTimer(window, 1, frame.delay, nullptr);
}

void style() {
    LONG_PTR flags = GetWindowLongPtrW(window, GWL_EXSTYLE);
    SetWindowLongPtrW(window, GWL_EXSTYLE,
                      cfg.pass ? flags | WS_EX_TRANSPARENT : flags & ~WS_EX_TRANSPARENT);
    SetWindowPos(window, cfg.top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

RECT workArea(POINT p) {
    MONITORINFO m{};
    m.cbSize = sizeof m;
    GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &m);
    return m.rcWork;
}

POINT fit(POINT p, RECT a) {
    return {std::clamp(p.x, a.left, std::max(a.left, a.right - width)),
            std::clamp(p.y, a.top, std::max(a.top, a.bottom - height))};
}

void saveSettings() {
    if (!smoke && !bench && !cfg.save(_wfopen(settingsPath, L"wb")))
        MessageBoxW(window, L"설정을 저장할 수 없습니다.", L"Talktle", MB_OK);
}

void rememberPosition() {
    RECT r;
    if (GetWindowRect(window, &r)) {
        cfg.positioned = true;
        cfg.x = r.left;
        cfg.y = r.top;
        saveSettings();
    }
}

void command(int id) {
    if (!id)
        return;
    if (id == 5) {
        DestroyWindow(window);
        return;
    }
    if (id == 4) {
        RECT a = workArea({0, 0});
        if (SetWindowPos(window, nullptr, (a.left + a.right - width) / 2,
                     (a.top + a.bottom - height) / 2, 0, 0,
                     SWP_NOZORDER | SWP_NOSIZE | SWP_NOACTIVATE))
            rememberPosition();
        return;
    }
    if (id == 1)
        clockwork.reset(now(), visible);
    else {
        if (id == 2)
            cfg.top = !cfg.top;
        else if (id == 3)
            cfg.pass = !cfg.pass;
        else if (id >= 10 && id < 17) {
            cfg.seconds = periods[id - 10];
            clockwork.reset(now(), visible);
        } else if (id >= 20 && id < 24)
            cfg.alpha = opacity[id - 20];
        else
            return;
        style();
        saveSettings();
    }
    refresh();
}

void menu() {
    HMENU root = CreatePopupMenu(), times = CreatePopupMenu(), levels = CreatePopupMenu();
    wchar_t label[32];
    int id = 10;
    for (int seconds : periods) {
        swprintf(label, 32, L"%d분", seconds / 60);
        AppendMenuW(times, seconds == cfg.seconds ? MF_CHECKED : 0, id++,
                    seconds == 20 ? L"20초 체험" : label);
    }
    id = 20;
    for (int alpha : opacity) {
        swprintf(label, 32, L"%d%%", alpha);
        AppendMenuW(levels, alpha == cfg.alpha ? MF_CHECKED : 0, id++, label);
    }
    AppendMenuW(root, 0, 1, L"자세 확인 · 다시 시작");
    AppendMenuW(root, MF_POPUP, (UINT_PTR)times, L"알림 주기");
    AppendMenuW(root, cfg.top ? MF_CHECKED : 0, 2, L"항상 위에 표시");
    AppendMenuW(root, cfg.pass ? MF_CHECKED : 0, 3, L"클릭 통과 · 7초 뒤 자동 초기화");
    AppendMenuW(root, MF_POPUP, (UINT_PTR)levels, L"불투명도");
    AppendMenuW(root, 0, 4, L"화면 가운데로");
    AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(root, 0, 5, L"Talktle 종료");
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(window);
    int selected =
        TrackPopupMenu(root, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, window, nullptr);
    DestroyMenu(root);
    PostMessageW(window, WM_NULL, 0, 0);
    command(selected);
}

LRESULT CALLBACK handler(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == taskbarCreated && tray.hIcon)
        Shell_NotifyIconW(NIM_ADD, &tray);
    switch (msg) {
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE: {
        RECT r;
        if (hwnd == window && GetWindowRect(hwnd, &r)) {
            POINT p{r.left, r.top};
            POINT next = fit(p, workArea(p));
            if (p.x != next.x || p.y != next.y)
                SetWindowPos(hwnd, nullptr, next.x, next.y, 0, 0,
                             SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        break;
    }
    case WM_TIMER:
        if (wp == 1) {
            if (!refresh() && cyclesLeft) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (cyclesLeft && visible == last && !clockwork.retreat)
                reachedAlert = true;
            if (cyclesLeft && reachedAlert && visible <= 1 && !clockwork.retreat) {
                reachedAlert = false;
                if (--cyclesLeft == 0)
                    DestroyWindow(hwnd);
            }
        } else if (wp == 2)
            DestroyWindow(hwnd);
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case trayMessage:
        if (lp == WM_RBUTTONUP || lp == WM_LBUTTONUP)
            menu();
        return 0;
    case WM_RBUTTONUP:
        menu();
        return 0;
    case WM_LBUTTONDOWN: {
        RECT r;
        GetWindowRect(hwnd, &r);
        origin = {r.left, r.top};
        GetCursorPos(&press);
        dragging = false;
        SetCapture(hwnd);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (GetCapture() == hwnd && (wp & MK_LBUTTON)) {
            POINT p;
            GetCursorPos(&p);
            LONG dx = p.x - press.x, dy = p.y - press.y;
            if (abs(dx) > 4 || abs(dy) > 4)
                dragging = true;
            if (dragging) {
                POINT next = fit({origin.x + dx, origin.y + dy}, workArea(p));
                SetWindowPos(hwnd, nullptr, next.x, next.y, 0, 0,
                             SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            }
        }
        return 0;
    case WM_LBUTTONUP:
        if (GetCapture() == hwnd) {
            ReleaseCapture();
            if (dragging)
                rememberPosition();
            else
                command(1);
        }
        return 0;
    case WM_DESTROY:
        Shell_NotifyIconW(NIM_DELETE, &tray);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool checkClickThrough() {
    // Probe an opaque point on the shell without moving the user's mouse.
    POINT shell{36, 97};
    if (!ClientToScreen(window, &shell))
        return false;
    HWND behind = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"BUTTON", L"",
                                  WS_POPUP, shell.x - 4, shell.y - 4, 9, 9, nullptr,
                                  nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!behind)
        return false;
    bool ready = SetWindowPos(behind, window, 0, 0, 0, 0,
                              SWP_SHOWWINDOW | SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    bool normal = WindowFromPoint(shell) == window;
    command(3);
    bool passed = WindowFromPoint(shell) == behind;
    command(3);
    bool restored = WindowFromPoint(shell) == window;
    DestroyWindow(behind);
    return ready && normal && passed && restored;
}

bool runSmoke() {
    POINT negative = fit({-2000, 1200}, {-1920, 0, 0, 1032});
    POINT removed = fit({2170, 300}, {0, 0, 1920, 1032});
    if (negative.x != -1920 || negative.y != 1032 - height ||
        removed.x != 1920 - width || removed.y != 300)
        return false;
    for (int ms : {0, 200, 400, 600, bubbleDuration})
        if (!render(last, ms))
            return false;
    constexpr LONG_PTR required = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST;
    auto flags = GetWindowLongPtrW(window, GWL_EXSTYLE);
    if ((flags & required) != required || (flags & WS_EX_APPWINDOW) ||
        SendMessageW(window, WM_MOUSEACTIVATE, (WPARAM)window,
                     MAKELPARAM(HTCLIENT, WM_LBUTTONDOWN)) != MA_NOACTIVATE)
        return false;
    command(2);
    if (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOPMOST)
        return false;
    command(2);
    if (!(GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOPMOST))
        return false;
    command(22);
    if (cfg.alpha != 60 || !render(40))
        return false;
    command(20);
    command(10);
    clockwork.start = now() - 20000;
    if (!refresh() || visible != last)
        return false;
    SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, 0);
    SendMessageW(window, WM_LBUTTONUP, 0, 0);
    return clockwork.retreat == last;
}

int run(HINSTANCE instance) {
    wchar_t path[MAX_PATH];
    if (GetModuleFileNameW(nullptr, path, MAX_PATH) >= MAX_PATH)
        return 1;
    auto name = wcsrchr(path, L'\\');
    if (!name || name - path > MAX_PATH - 16)
        return 1;
    wcscpy(name + 1, L"talktle.png");
    Gdiplus::Bitmap sprites(path);
    if (sprites.GetWidth() != width * columns || sprites.GetHeight() != height * columns)
        return 2;
    atlas = &sprites;
    if (!bench && !smoke) {
        wchar_t folder[MAX_PATH];
        if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, folder)) ||
            wcslen(folder) > MAX_PATH - 25)
            return 3;
        wcscat(folder, L"\\talktle");
        CreateDirectoryW(folder, nullptr);
        swprintf(settingsPath, MAX_PATH, L"%ls\\talktle.json", folder);
        cfg.load(_wfopen(settingsPath, L"rb"));
    }
    WNDCLASSW wc{};
    wc.lpfnWndProc = handler;
    wc.hInstance = instance;
    wc.lpszClassName = L"TalktlePet";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    if (!RegisterClassW(&wc))
        return 4;
    RECT a = workArea({0, 0});
    POINT pos{a.right - width - 25, a.bottom - height - 20};
    if (cfg.positioned) {
        pos = {cfg.x, cfg.y};
        a = workArea(pos);
    }
    pos = fit(pos, a);
    window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE |
                                 (cfg.top ? WS_EX_TOPMOST : 0), wc.lpszClassName,
                             L"Talktle", WS_POPUP, pos.x, pos.y,
                             width, height, nullptr, nullptr, instance, nullptr);
    if (!window)
        return 5;
    tray.cbSize = sizeof tray;
    tray.hWnd = window;
    tray.uID = 1;
    tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    tray.uCallbackMessage = trayMessage;
    wcscpy(tray.szTip, L"Talktle");
    auto icon = sprites.Clone(0, 61, 72, 72, PixelFormat32bppARGB);
    if (!icon)
        return 6;
    icon->GetHICON(&tray.hIcon);
    delete icon;
    if (!tray.hIcon || !Shell_NotifyIconW(NIM_ADD, &tray))
        return 7;
    style();
    clockwork.reset(now(), 0);
    if (!refresh())
        return 8;
    SetWindowPos(window, nullptr, 0, 0, 0, 0,
                 SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
    if (smoke && !checkClickThrough())
        return 13;
    if (smoke && (!IsWindowVisible(window) || !runSmoke()))
        return 9;
    if (realtime) {
        command(10);
        command(3);
    }
    if (cyclesLeft && !realtime) {
        // Run the normal timer without loading or writing the user's settings.
        if (!SetTimer(window, 2, (cfg.seconds + 7) * 1000 * cyclesLeft + 60000, nullptr))
            return 8;
    } else if (bench || smoke)
        SetTimer(window, 2, realtime ? 32000 : bench ? 25000 : 600, nullptr);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    DestroyIcon(tray.hIcon);
    if (cyclesLeft)
        return 12;
    return 0;
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR args, int) {
    realtime = wcscmp(args, L"--realtime") == 0;
    smoke = realtime || wcscmp(args, L"--smoke") == 0;
    bench = wcscmp(args, L"--bench") == 0;
    if (realtime)
        cyclesLeft = 1;
    if (wcsncmp(args, L"--soak", 6) == 0) {
        int count = 0, seconds = 0;
        wchar_t extra;
        if (swscanf(args, L"--soak %d %d%lc", &seconds, &count, &extra) != 2 ||
            (seconds != 1200 && seconds != 20) || count < 1 || count > 86400 / seconds)
            return 14;
        bench = true;
        cfg.seconds = seconds;
        cfg.pass = true;
        cyclesLeft = count;
    }
    HANDLE lock =
        CreateMutexW(nullptr, FALSE, smoke || bench ? L"Local\\TalktleTest" : L"Local\\TalktlePet");
    if (!lock || GetLastError() == ERROR_ALREADY_EXISTS)
        return 10;
    ULONG_PTR token;
    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok)
        return 11;
    int result = run(instance);
    Gdiplus::GdiplusShutdown(token);
    CloseHandle(lock);
    if (result && !smoke && !bench)
        MessageBoxW(nullptr, L"실행에 실패했습니다. talktle.png와 트레이를 확인하세요.", L"Talktle",
                    MB_OK);
    return result;
}
