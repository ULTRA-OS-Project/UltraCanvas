// OS/MSWindows/UltraCanvasWindowsUserFonts.cpp
// UltraCanvasUserFonts on Windows: the per-user font install Windows 10 1809
// introduced, and that Explorer's "Install" performs - the file in
// %LOCALAPPDATA%\Microsoft\Windows\Fonts and a value naming it under
// HKCU\Software\Microsoft\Windows NT\CurrentVersion\Fonts, which Windows
// loads at every sign-in. For the session that is running, the font is
// added with AddFontResourceEx and WM_FONTCHANGE is posted to the top-level
// windows, as the font documentation asks of a program that installs one.
// Not available before Windows 10 1809, which reads no per-user fonts, nor
// in an MSIX package, whose writes to HKCU and %LOCALAPPDATA% stay inside
// the package where neither Windows nor other programs look.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework
#include "UltraCanvasUserFonts.h"
#include "UltraCanvasUtils.h"          // Utf8ToWide / WideToUtf8
#include "UltraLocalisation/UltraLocalisation.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>        // SHGetKnownFolderPath

#ifndef APPMODEL_ERROR_NO_PACKAGE
#define APPMODEL_ERROR_NO_PACKAGE 15700L   // winerror.h; older MinGW headers lack it
#endif

#include <cwctype>
#include <string>
#include <vector>

namespace UltraCanvas {

namespace {

constexpr const wchar_t* kFontsKey = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts";
constexpr DWORD kFirstPerUserFontsBuild = 17763;   // Windows 10 1809

// GetVersionEx answers what the manifest claims; RtlGetVersion the truth.
DWORD WindowsBuild() {
    using RtlGetVersionFn = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return 0;
    auto fn = reinterpret_cast<RtlGetVersionFn>(
        reinterpret_cast<void*>(GetProcAddress(ntdll, "RtlGetVersion")));
    if (!fn) return 0;
    RTL_OSVERSIONINFOW version{};
    version.dwOSVersionInfoSize = sizeof(version);
    if (fn(&version) != 0) return 0;
    return version.dwBuildNumber;
}

// GetCurrentPackageFullName is Windows 8 and later, so it is looked up
// rather than linked.
bool IsPackaged() {
    using GetPackageFn = LONG(WINAPI*)(UINT32*, PWSTR);
    HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    if (!kernel) return false;
    auto fn = reinterpret_cast<GetPackageFn>(
        reinterpret_cast<void*>(GetProcAddress(kernel, "GetCurrentPackageFullName")));
    if (!fn) return false;
    UINT32 length = 0;
    return fn(&length, nullptr) != APPMODEL_ERROR_NO_PACKAGE;
}

std::wstring LocalAppData() {
    PWSTR path = nullptr;
    std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path)) && path) {
        result = path;
    }
    if (path) CoTaskMemFree(path);
    return result;
}

std::string FileNameOf(const std::string& path) {
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::wstring LowerWide(std::wstring text) {
    for (wchar_t& c : text) c = static_cast<wchar_t>(std::towlower(c));
    return text;
}

// The value's name as Explorer writes it: the faces' full names, joined by
// " & " for a collection, then the kind of outlines.
std::wstring ValueNameFor(const FontFileInfo& info, const std::wstring& fileName) {
    std::string names;
    for (const FontFaceInfo& face : info.faces) {
        std::string name = !face.fullName.empty() ? face.fullName
                                                  : (face.family + (face.subfamily.empty() ? "" : " " + face.subfamily));
        if (name.empty()) continue;
        if (!names.empty()) names += " & ";
        names += name;
    }
    std::wstring wide = names.empty() ? fileName : Utf8ToWide(names);
    wide += info.format == FontFileFormat::OpenType ? L" (OpenType)" : L" (TrueType)";
    return wide;
}

// Every value under the Fonts key whose data is this file, by its full path
// or by its bare name (how the system-wide key names a file in C:\Windows\Fonts).
std::vector<std::wstring> ValuesNaming(HKEY key, const std::wstring& path) {
    std::vector<std::wstring> names;
    const std::wstring wantedPath = LowerWide(path);
    const size_t slash = path.find_last_of(L"\\/");
    const std::wstring wantedName = LowerWide(slash == std::wstring::npos ? path : path.substr(slash + 1));
    for (DWORD index = 0;; ++index) {
        wchar_t name[16384];
        DWORD nameLength = static_cast<DWORD>(sizeof(name) / sizeof(name[0]));
        wchar_t data[MAX_PATH * 4];
        DWORD dataSize = sizeof(data);
        DWORD type = 0;
        const LONG r = RegEnumValueW(key, index, name, &nameLength, nullptr, &type,
                                     reinterpret_cast<BYTE*>(data), &dataSize);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) continue;
        std::wstring value(data, dataSize / sizeof(wchar_t));
        while (!value.empty() && value.back() == L'\0') value.pop_back();
        const std::wstring lower = LowerWide(value);
        if (lower == wantedPath || lower == wantedName) names.emplace_back(name, nameLength);
    }
    return names;
}

void AnnounceFontChange() {
    // Posted, not sent: a window that does not answer holds nothing up.
    PostMessageW(HWND_BROADCAST, WM_FONTCHANGE, 0, 0);
}

} // namespace

namespace UserFontBackend {

    bool Available() {
        static const bool available = WindowsBuild() >= kFirstPerUserFontsBuild && !IsPackaged() &&
                                      !LocalAppData().empty();
        return available;
    }

    std::string Directory() {
        const std::wstring base = LocalAppData();
        if (base.empty()) return {};
        return WideToUtf8(base + L"\\Microsoft\\Windows\\Fonts");
    }

    bool Activate(const std::string& installedPath, const FontFileInfo& info, std::string& error) {
        error.clear();
        const std::wstring path = Utf8ToWide(installedPath);
        const size_t slash = path.find_last_of(L"\\/");
        const std::wstring fileName = slash == std::wstring::npos ? path : path.substr(slash + 1);

        HKEY key = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, kFontsKey, 0, nullptr, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, nullptr,
                            &key, nullptr) != ERROR_SUCCESS) {
            error = TrF("\"{0}\" could not be installed.", FileNameOf(installedPath));
            return false;
        }
        bool registered = !ValuesNaming(key, path).empty();
        if (!registered) {
            std::wstring name = ValueNameFor(info, fileName);
            // A value of that name for another file (the same font installed
            // twice under two file names) is kept: this one is told apart.
            DWORD type = 0;
            if (RegQueryValueExW(key, name.c_str(), nullptr, &type, nullptr, nullptr) == ERROR_SUCCESS) {
                name += L" [" + fileName + L"]";
            }
            const LONG r = RegSetValueExW(key, name.c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(path.c_str()),
                                          static_cast<DWORD>((path.size() + 1) * sizeof(wchar_t)));
            registered = r == ERROR_SUCCESS;
        }
        RegCloseKey(key);
        if (!registered) {
            error = TrF("\"{0}\" could not be installed.", FileNameOf(installedPath));
            return false;
        }

        // For the session that is running; sign-in reads the value above.
        if (AddFontResourceExW(path.c_str(), 0, nullptr) == 0) {
            std::string ignored;
            Deactivate(installedPath, ignored);
            error = TrF("\"{0}\" could not be installed.", FileNameOf(installedPath));
            return false;
        }
        AnnounceFontChange();
        return true;
    }

    bool Deactivate(const std::string& installedPath, std::string& error) {
        error.clear();
        const std::wstring path = Utf8ToWide(installedPath);
        // Added once per Activate; a font added more often (by hand, by
        // another installer) is released as often as GDI holds it.
        for (int i = 0; i < 16 && RemoveFontResourceExW(path.c_str(), 0, nullptr); ++i) {
        }
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kFontsKey, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
            for (const std::wstring& name : ValuesNaming(key, path)) RegDeleteValueW(key, name.c_str());
            RegCloseKey(key);
        }
        AnnounceFontChange();
        return true;
    }

    void AfterRemoval(const std::string& installedPath) {
        (void)installedPath;
    }

} // namespace UserFontBackend

} // namespace UltraCanvas
