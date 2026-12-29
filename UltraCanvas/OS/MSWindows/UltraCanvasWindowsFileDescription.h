// OS/MSWindows/UltraCanvasWindowsFileDescription.h
// What a program calls itself: the FileDescription of its version resource, in
// the language of the system where Windows has it ("Microsoft Word", "Editor").
// Header-only, so a test that compiles one backend file needs no more of the
// library.
// Version: 1.0.0 - from UltraCanvasWindowsRemovableDrives.cpp, for the hardware probe too
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

namespace UltraCanvas {

// The description of the program file `program` in UTF-8; empty without one.
// Reads the file: not for every row of a list on the UI thread. version.dll is
// loaded when asked, so the library links no more than it did.
inline std::string WindowsFileDescription(const std::wstring& program) {
    using SizeFn = DWORD(WINAPI*)(LPCWSTR, LPDWORD);
    using InfoFn = BOOL(WINAPI*)(LPCWSTR, DWORD, DWORD, LPVOID);
    using QueryFn = BOOL(WINAPI*)(LPCVOID, LPCWSTR, LPVOID*, PUINT);
    static HMODULE dll = ::LoadLibraryExW(L"version.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll || program.empty()) return std::string();
    auto sizeOf = reinterpret_cast<SizeFn>(reinterpret_cast<void*>(::GetProcAddress(dll, "GetFileVersionInfoSizeW")));
    auto infoOf = reinterpret_cast<InfoFn>(reinterpret_cast<void*>(::GetProcAddress(dll, "GetFileVersionInfoW")));
    auto query = reinterpret_cast<QueryFn>(reinterpret_cast<void*>(::GetProcAddress(dll, "VerQueryValueW")));
    if (!sizeOf || !infoOf || !query) return std::string();
    DWORD ignored = 0;
    const DWORD size = sizeOf(program.c_str(), &ignored);
    if (size == 0) return std::string();
    std::vector<BYTE> data(size);
    if (!infoOf(program.c_str(), 0, size, data.data())) return std::string();
    struct Translation { WORD language, codePage; };
    Translation* translations = nullptr;
    UINT length = 0;
    if (!query(data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<LPVOID*>(&translations), &length) ||
        length < sizeof(Translation))
        return std::string();
    wchar_t key[64];
    swprintf(key, 64, L"\\StringFileInfo\\%04x%04x\\FileDescription",
             translations[0].language, translations[0].codePage);
    wchar_t* text = nullptr;
    if (!query(data.data(), key, reinterpret_cast<LPVOID*>(&text), &length) || !text || length == 0)
        return std::string();
    const int bytes = ::WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (bytes <= 1) return std::string();
    std::string utf8(static_cast<size_t>(bytes), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8.data(), bytes, nullptr, nullptr);
    utf8.resize(static_cast<size_t>(bytes) - 1);   // without its zero
    const size_t first = utf8.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return std::string();
    return utf8.substr(first, utf8.find_last_not_of(" \t\r\n") - first + 1);
}

} // namespace UltraCanvas
