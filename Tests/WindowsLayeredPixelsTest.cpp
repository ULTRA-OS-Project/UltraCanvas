// Tests/WindowsLayeredPixelsTest.cpp
// A window shown with its pixels' own transparency on Windows
// (OS/MSWindows/UltraCanvasWindowsLayeredPixels.h): what a dock's soft edges
// are made with.
//
// A layered window over a window of one colour, in this process, read back
// from the screen:
//
// - a transparent part shows the window behind, a half transparent one the
//   two mixed, an opaque one itself;
// - the pointer: a part that is to have it although nothing is seen there
//   takes it, one that is seen and is not to have it does not, and elsewhere
//   it goes to the window behind;
// - a larger picture makes the window larger;
// - a window that is not a layered one is refused, which the caller is told.
//
// Another program's window may lie on top of every other and stay there (a
// dialog of Windows' own on a build machine): the test looks for a place on the
// screen that is free first, and names the window where a check finds one. With
// the whole screen taken - the "Microsoft account" page of a Windows that was
// never set up, over which no program's window can go - it runs on a desktop of
// its own (CreateDesktop), which is in sight for that second.
//
// Win32 alone, no framework: one file to build,
//   g++ -std=c++20 -I UltraCanvas/OS/MSWindows Tests/WindowsLayeredPixelsTest.cpp -lgdi32 -luser32
// Author: UltraCanvas Framework

#include "UltraCanvasWindowsLayeredPixels.h"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

using UltraCanvas::WindowsLayeredPixels;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  ok   " : "  FAIL ") << what << std::endl;
    if (!condition) ++g_failures;
}

constexpr COLORREF kBehind = RGB(200, 100, 40);
constexpr int kPart = 20, kHeight = 20;         // one part of the picture: small, to fit beside another window
constexpr int kParts = 5;
constexpr int kAround = 20;                     // of the window behind, round the layered one
int g_left = 0, g_top = 0;                      // of the layered window on the screen

WindowsLayeredPixels g_pixels;

LRESULT CALLBACK BehindProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        HBRUSH brush = CreateSolidBrush(kBehind);
        RECT all;
        GetClientRect(window, &all);
        FillRect(dc, &all, brush);
        DeleteObject(brush);
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

// As UltraCanvasWindowsWindow answers it
LRESULT CALLBACK LayeredProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCHITTEST) {
        POINT at = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ScreenToClient(window, &at);
        return g_pixels.TakesPointerAt(at.x, at.y) ? HTCLIENT : HTTRANSPARENT;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

HWND Open(const wchar_t* name, WNDPROC proc, DWORD exStyle, int x, int y, int width, int height) {
    WNDCLASSW windowClass = {};
    windowClass.lpfnWndProc = proc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    windowClass.lpszClassName = name;
    RegisterClassW(&windowClass);
    return CreateWindowExW(exStyle | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, name, name, WS_POPUP, x, y,
                           width, height, nullptr, nullptr, windowClass.hInstance, nullptr);
}

void Turn(DWORD milliseconds) {
    const DWORD until = GetTickCount() + milliseconds;
    do {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        Sleep(10);
    } while (static_cast<LONG>(until - GetTickCount()) > 0);
}

COLORREF ScreenPixel(int x, int y) {
    HDC screen = GetDC(nullptr);
    const COLORREF colour = GetPixel(screen, x, y);
    ReleaseDC(nullptr, screen);
    return colour;
}

bool Near(COLORREF a, COLORREF b, int by) {
    return std::abs(GetRValue(a) - GetRValue(b)) <= by && std::abs(GetGValue(a) - GetGValue(b)) <= by &&
           std::abs(GetBValue(a) - GetBValue(b)) <= by;
}

// A window for a person to find: its class, its title, its program.
std::string Named(HWND window) {
    if (!window) return "no window";
    const auto text = [](const wchar_t* from) {
        std::string to;
        for (; *from; ++from) to += *from < 128 ? static_cast<char>(*from) : '?';
        return to;
    };
    wchar_t name[256] = L"", title[256] = L"", program[MAX_PATH] = L"?";
    GetClassNameW(window, name, 256);
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process == GetCurrentProcessId()) return "the test's own " + text(name);
    GetWindowTextW(window, title, 256);
    if (HANDLE of = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process)) {
        DWORD length = MAX_PATH;
        QueryFullProcessImageNameW(of, 0, program, &length);
        CloseHandle(of);
    }
    RECT at = {};
    GetWindowRect(window, &at);
    return text(name) + " \"" + text(title) + "\" of " + text(program) + " at " + std::to_string(at.left) + "," +
           std::to_string(at.top) + " to " + std::to_string(at.right) + "," + std::to_string(at.bottom);
}

// The window behind put where nothing lies over the place of the layered one,
// which is to open there. False: no such place on the main screen.
bool FindPlace(HWND behind) {
    std::vector<RECT> taken;   // by windows that stay on top of the test's
    const int screenWidth = GetSystemMetrics(SM_CXSCREEN), screenHeight = GetSystemMetrics(SM_CYSCREEN);
    const int width = kParts * kPart + 2 * kAround, height = kHeight + 2 * kAround;
    for (int y = 0; y + height <= screenHeight; y += height) {
        for (int x = 0; x + width <= screenWidth; x += width / 2) {
            if (std::any_of(taken.begin(), taken.end(), [&](const RECT& r) {
                    return x < r.right && x + width > r.left && y < r.bottom && y + height > r.top;
                })) {
                continue;
            }
            SetWindowPos(behind, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            Turn(120);   // long enough for one that puts itself on top again
            HWND over = nullptr;
            for (int down = kAround / 2; down < height && !over; down += kAround / 2) {
                for (int along = kAround / 2; along < width && !over; along += kAround / 2) {
                    HWND there = WindowFromPoint(POINT{x + along, y + down});
                    if (there != behind) over = there ? GetAncestor(there, GA_ROOT) : GetDesktopWindow();
                }
            }
            if (!over) {
                g_left = x + kAround;
                g_top = y + kAround;
                return true;
            }
            std::cout << "  (over the place at " << x << "," << y << ": " << Named(over) << ")" << std::endl;
            RECT its = {};
            if (GetWindowRect(over, &its)) taken.push_back(its);
        }
    }
    return false;
}

// The screen's pixel once it is what it should be, or what it is after two
// seconds: the desktop is put together a moment later.
bool Shows(int x, int y, COLORREF wanted, int by, const std::string& what) {
    COLORREF now = CLR_INVALID;
    for (int i = 0; i < 40; ++i) {
        now = ScreenPixel(x, y);
        if (now != CLR_INVALID && Near(now, wanted, by)) break;
        Turn(50);
    }
    const bool right = now != CLR_INVALID && Near(now, wanted, by);
    Check(right, what + (right ? "" : ": " + std::to_string(GetRValue(now)) + "," + std::to_string(GetGValue(now)) +
                                              "," + std::to_string(GetBValue(now)) + ", over it " +
                                              Named(WindowFromPoint(POINT{x, y}))));
    return right;
}

uint32_t Pixel(int alpha, int red, int green, int blue) {
    const auto by = [alpha](int value) { return static_cast<uint32_t>((value * alpha + 127) / 255); };
    return static_cast<uint32_t>(alpha) << 24 | by(red) << 16 | by(green) << 8 | by(blue);
}

// The test, on the desktop of the thread it runs in. False: it has no place there.
bool Run() {
    HWND behind = Open(L"UltraCanvasTestBehind", BehindProc, 0, 0, 0, 1, 1);
    if (!behind) {
        Check(false, "a window: " + std::to_string(GetLastError()));
        return true;
    }
    if (!FindPlace(behind)) {
        DestroyWindow(behind);
        return false;
    }
    HWND window = Open(L"UltraCanvasTestLayered", LayeredProc, WS_EX_LAYERED, g_left, g_top, kParts * kPart, kHeight);
    Check(window != nullptr, "a layered window");
    if (!window) return true;
    UpdateWindow(behind);
    SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    // Five parts side by side; rows with room at their end, as Cairo's may have
    enum Part { Clear, ClearForThePointer, Half, Opaque, OpaqueNotForThePointer };
    constexpr int kWide = kParts * kPart, kRow = kWide + 3;
    std::vector<uint32_t> picture(static_cast<size_t>(kRow * kHeight), 0xFF00FF00u);
    const auto fill = [&picture](int part, uint32_t pixel) {
        for (int y = 0; y < kHeight; ++y) {
            for (int x = part * kPart; x < (part + 1) * kPart; ++x) picture[static_cast<size_t>(y * kRow + x)] = pixel;
        }
    };
    fill(Clear, 0);
    fill(ClearForThePointer, 0);
    fill(Half, Pixel(128, 255, 255, 255));
    fill(Opaque, Pixel(255, 20, 40, 220));
    fill(OpaqueNotForThePointer, Pixel(255, 30, 160, 60));
    g_pixels.SetPointerParts({{ClearForThePointer * kPart, 0, (Opaque + 1) * kPart, kHeight}});
    const auto show = [&](int width, int height) {
        return g_pixels.Show(window, reinterpret_cast<const unsigned char*>(picture.data()),
                             kRow * static_cast<int>(sizeof(uint32_t)), width, height);
    };
    Check(show(kWide, kHeight), "Windows takes the picture");
    ShowWindow(window, SW_SHOWNOACTIVATE);
    Turn(200);

    const auto at = [](int part) { return g_left + part * kPart + kPart / 2; };
    const int y = g_top + kHeight / 2;
    std::cout << "On the screen" << std::endl;
    if (!Shows(g_left - kAround / 2, y, kBehind, 2, "the window behind")) {
        // No screen to read (a service's session): the rest would say nothing
        std::cout << "  (the screen's pixels cannot be read here)" << std::endl;
    }
    Shows(at(Clear), y, kBehind, 2, "a transparent part shows the window behind it");
    Shows(at(ClearForThePointer), y, kBehind, 2, "so does one that takes the pointer");
    Shows(at(Half), y, RGB(228, 178, 148), 4, "a half transparent one the two mixed");
    Shows(at(Opaque), y, RGB(20, 40, 220), 2, "an opaque one itself");

    std::cout << "The pointer" << std::endl;
    const auto under = [y](int x) { return WindowFromPoint(POINT{x, y}); };
    Check(under(at(Half)) == window && under(at(Opaque)) == window, "is the window's where it is seen");
    Check(under(at(ClearForThePointer)) == window, "and where nothing is seen of a part that takes it");
    Check(under(at(OpaqueNotForThePointer)) == behind, "and not on a part that is only to be seen");
    Check(under(at(Clear)) == behind, "nor on a transparent one");

    std::cout << "Another size" << std::endl;
    RECT place;
    Check(show(3 * kPart, kHeight / 2) && GetWindowRect(window, &place) && place.left == g_left && place.top == g_top &&
              place.right - place.left == 3 * kPart && place.bottom - place.top == kHeight / 2,
          "the window takes the picture's, in its place");
    Shows(at(Opaque), y, kBehind, 2, "and nothing stays of what it was");

    Check(!g_pixels.Show(behind, reinterpret_cast<const unsigned char*>(picture.data()),
                         kRow * static_cast<int>(sizeof(uint32_t)), kPart, kHeight) &&
              !show(0, 0),
          "a window without WS_EX_LAYERED is refused, and a picture without a size");

    DestroyWindow(window);
    DestroyWindow(behind);
    return true;
}

// The same on a desktop of its own, put in sight for it: there is no other
// program's window on it.
bool RunOnOwnDesktop() {
    HDESK before = OpenInputDesktop(0, FALSE, DESKTOP_SWITCHDESKTOP);
    HDESK own = before ? CreateDesktopW(L"UltraCanvasTest", nullptr, nullptr, 0, GENERIC_ALL, nullptr) : nullptr;
    bool ran = false;
    if (own) {
        // A thread that has no window yet can go to another desktop
        std::thread([&] {
            if (!SetThreadDesktop(own) || !SwitchDesktop(own)) {
                std::cout << "  (no desktop of its own: " << GetLastError() << ")" << std::endl;
                return;
            }
            Turn(300);
            ran = Run();
            SwitchDesktop(before);
        }).join();
        CloseDesktop(own);
    } else {
        std::cout << "  (no desktop of its own: " << GetLastError() << ")" << std::endl;
    }
    if (before) CloseDesktop(before);
    return ran;
}

} // namespace

int main() {
    std::cout << "=== Windows layered pixels test ===" << std::endl;
    bool ran = false;
    std::thread([&ran] { ran = Run(); }).join();
    if (!ran) {
        std::cout << "The screen is taken: on a desktop of its own" << std::endl;
        ran = RunOnOwnDesktop();
    }
    Check(ran, "a place on the screen with no other program's window over it");
    std::cout << (g_failures ? "FAILED" : "all passed") << std::endl;
    return g_failures ? 1 : 0;
}
