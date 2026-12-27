// OS/MSWindows/UltraCanvasWindowsTrayIcon.cpp
// UltraCanvasTrayIcon on Windows: Shell_NotifyIcon, on a hidden window of the
// icon's own that the application's message loop serves - so a click and a
// menu choice arrive on the UI thread.
//
//   - A left click (NIN_SELECT, or Enter on the icon) is the icon's click;
//     a right click (WM_CONTEXTMENU) opens the menu as a pop-up menu, built
//     from the entries each time, and reports the entry chosen.
//   - Explorer starting again broadcasts TaskbarCreated; the icon is added
//     again. The window is a hidden top-level one, not a message-only one,
//     because a message-only window hears no broadcast.
//   - The picture is the file drawn at the small icon size the system uses
//     (SM_CXSMICON), the program's own icon when the file cannot be read.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasTrayIconBackend.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasWindowsApplication.h"

#include <windows.h>
#include <shellapi.h>

#include <cwchar>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {
namespace TrayIconBackend {

struct Native {
    Description description;
    EventCallback onEvent;
    HWND window = nullptr;
    HICON icon = nullptr;
    bool ownIcon = false;
    bool added = false;
    // The pop-up menu runs a modal loop of its own: Destroy arriving inside
    // it (a timer, a message) leaves the freeing to OpenMenu.
    bool inMenu = false;
    bool destroyPending = false;
};

namespace {

    constexpr UINT kTrayMessage = WM_APP + 0x31;
    constexpr UINT kIconId = 1;
    // NIN_SELECT / NIN_KEYSELECT (NOTIFYICON_VERSION_4), spelt out: older
    // headers hide them behind _WIN32_IE.
    constexpr UINT kSelectEvent = WM_USER + 0;
    constexpr UINT kKeySelectEvent = kSelectEvent | 0x1;
    constexpr const wchar_t* kWindowClass = L"UltraCanvasTrayIconWindow";

    UINT TaskbarCreatedMessage() {
        static const UINT message = RegisterWindowMessageW(L"TaskbarCreated");
        return message;
    }

    void FreeIcon(Native* native) {
        if (native->ownIcon && native->icon) DestroyIcon(native->icon);
        native->icon = nullptr;
        native->ownIcon = false;
    }

    void LoadPicture(Native* native) {
        FreeIcon(native);
        const int size = GetSystemMetrics(SM_CXSMICON);
        if (!native->description.iconFile.empty()) {
            auto image = UCImageRaster::Load(native->description.iconFile, false);
            if (image && image->IsValid()) {
                auto pixmap = image->GetPixmap(size, size);
                if (pixmap && pixmap->IsValid()) {
                    native->icon = UltraCanvasWindowsApplication::IconFromPixmap(*pixmap, false, 0, 0);
                    native->ownIcon = native->icon != nullptr;
                }
            }
        }
        if (!native->icon) {
            // The program's own, as the taskbar shows it.
            wchar_t path[MAX_PATH] = {};
            const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
            HICON bigIcon = nullptr;
            HICON smallOne = nullptr;
            if (length > 0 && length < MAX_PATH) ExtractIconExW(path, 0, &bigIcon, &smallOne, 1);
            if (bigIcon) DestroyIcon(bigIcon);
            native->icon = smallOne;
            native->ownIcon = smallOne != nullptr;
        }
        if (!native->icon) native->icon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));   // IDI_APPLICATION, shared
    }

    NOTIFYICONDATAW IconData(const Native* native) {
        NOTIFYICONDATAW data{};
        data.cbSize = sizeof(data);
        data.hWnd = native->window;
        data.uID = kIconId;
        return data;
    }

    void FillTip(NOTIFYICONDATAW& data, const std::string& tooltip) {
        std::wstring tip = UltraCanvasWindowsApplication::Utf8ToUtf16(tooltip);
        const size_t room = sizeof(data.szTip) / sizeof(wchar_t) - 1;
        if (tip.size() > room) tip.resize(room);
        std::wmemcpy(data.szTip, tip.c_str(), tip.size());
        data.szTip[tip.size()] = L'\0';
    }

    bool AddIcon(Native* native) {
        NOTIFYICONDATAW data = IconData(native);
        data.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE | NIF_SHOWTIP;
        data.uCallbackMessage = kTrayMessage;
        data.hIcon = native->icon;
        FillTip(data, native->description.tooltip);
        if (!Shell_NotifyIconW(NIM_ADD, &data)) return false;
        data.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &data);
        native->added = true;
        return true;
    }

    // A label as a Win32 menu reads it: "&" marks the mnemonic, so one meant
    // as a character is doubled.
    std::wstring MenuLabel(const std::string& label) {
        const std::wstring text = UltraCanvasWindowsApplication::Utf8ToUtf16(label);
        std::wstring escaped;
        escaped.reserve(text.size());
        for (const wchar_t c : text) {
            escaped += c;
            if (c == L'&') escaped += L'&';
        }
        return escaped;
    }

    void FreeNative(Native* native);

    void OpenMenu(Native* native, int x, int y) {
        const std::vector<MenuLine> menu = native->description.menu;
        if (menu.empty()) return;
        HMENU popup = CreatePopupMenu();
        if (!popup) return;
        for (size_t i = 0; i < menu.size(); ++i) {
            const MenuLine& line = menu[i];
            if (line.separator) {
                AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
                continue;
            }
            UINT flags = MF_STRING;
            if (!line.enabled) flags |= MF_GRAYED;
            if (line.checkable && line.checked) flags |= MF_CHECKED;
            AppendMenuW(popup, flags, static_cast<UINT_PTR>(i + 1), MenuLabel(line.label).c_str());
        }
        // The menu closes on a click elsewhere only while its window is in
        // front, and the empty message after it lets it close at once
        // (Microsoft's own advice for notification-area menus).
        SetForegroundWindow(native->window);
        const UINT flags = TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY |
                           (GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN);
        native->inMenu = true;
        const int chosen = static_cast<int>(TrackPopupMenuEx(popup, flags, x, y, native->window, nullptr));
        native->inMenu = false;
        DestroyMenu(popup);
        if (native->destroyPending) {
            FreeNative(native);
            return;
        }
        PostMessageW(native->window, WM_NULL, 0, 0);
        if (chosen > 0 && native->onEvent) native->onEvent(chosen - 1);
    }

    LRESULT CALLBACK TrayWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_NCCREATE) {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
            return DefWindowProcW(window, message, wParam, lParam);
        }
        auto* native = reinterpret_cast<Native*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (native && message == kTrayMessage) {
            // NOTIFYICON_VERSION_4: the event in the low word of lParam, the
            // point (screen coordinates) in wParam.
            const UINT event = LOWORD(lParam);
            const int x = static_cast<short>(LOWORD(wParam));
            const int y = static_cast<short>(HIWORD(wParam));
            if (event == kSelectEvent || event == kKeySelectEvent) {
                if (native->onEvent) native->onEvent(-1);
            } else if (event == WM_CONTEXTMENU) {
                OpenMenu(native, x, y);
            }
            return 0;
        }
        if (native && message == TaskbarCreatedMessage() && TaskbarCreatedMessage() != 0) {
            native->added = false;
            AddIcon(native);
            return 0;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }

    bool RegisterTrayWindowClass() {
        static bool registered = false;
        if (registered) return true;
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = TrayWindowProc;
        windowClass.hInstance = GetModuleHandleW(nullptr);
        windowClass.lpszClassName = kWindowClass;
        registered = RegisterClassExW(&windowClass) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
        return registered;
    }

} // namespace

Native* Create(const Description& description, EventCallback onEvent, std::string& error) {
    if (!RegisterTrayWindowClass()) {
        error = "The tray icon's window class could not be registered.";
        return nullptr;
    }
    TaskbarCreatedMessage();
    auto* native = new Native();
    native->description = description;
    native->onEvent = std::move(onEvent);
    native->window = CreateWindowExW(WS_EX_TOOLWINDOW, kWindowClass, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr,
                                     GetModuleHandleW(nullptr), native);
    if (!native->window) {
        error = "The tray icon's window could not be made.";
        delete native;
        return nullptr;
    }
    LoadPicture(native);
    if (!AddIcon(native)) {
        error = "The notification area refused the icon (is Explorer running?).";
        DestroyWindow(native->window);
        FreeIcon(native);
        delete native;
        return nullptr;
    }
    return native;
}

void Update(Native* native, const Description& description, bool iconChanged) {
    if (!native) return;
    native->description = description;
    if (iconChanged) LoadPicture(native);
    if (!native->added) {
        AddIcon(native);
        return;
    }
    NOTIFYICONDATAW data = IconData(native);
    data.uFlags = NIF_TIP | NIF_SHOWTIP | (iconChanged ? NIF_ICON : 0);
    data.hIcon = native->icon;
    FillTip(data, description.tooltip);
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

namespace {
    void FreeNative(Native* native) {
        if (native->window) {
            SetWindowLongPtrW(native->window, GWLP_USERDATA, 0);
            DestroyWindow(native->window);
        }
        FreeIcon(native);
        delete native;
    }
} // namespace

void Destroy(Native* native) {
    if (!native) return;
    native->onEvent = nullptr;
    if (native->added) {
        NOTIFYICONDATAW data = IconData(native);
        Shell_NotifyIconW(NIM_DELETE, &data);
        native->added = false;
    }
    if (native->inMenu) {
        // Inside the menu's own loop: closed now, freed once it returns.
        native->destroyPending = true;
        EndMenu();
        return;
    }
    FreeNative(native);
}

bool Available(std::string& reason) {
    if (FindWindowW(L"Shell_TrayWnd", nullptr)) {
        reason.clear();
        return true;
    }
    reason = "There is no taskbar notification area (Explorer is not running).";
    return false;
}

} // namespace TrayIconBackend
} // namespace UltraCanvas
