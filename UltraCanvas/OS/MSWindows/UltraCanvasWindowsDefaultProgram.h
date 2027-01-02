// OS/MSWindows/UltraCanvasWindowsDefaultProgram.h
// The program a file type names as its default, where Windows answers with
// its chooser instead. As soon as a second program offers itself for a type
// and the user has never picked one, AssocQueryString names OpenWith.exe and
// a double-click asks - also when the type's default is there and works. A
// Markdown file our setup gave to UltraTexter therefore looked like a type
// nothing is registered for, and UltraFiler showed its preview.
// Needs nothing of the framework, so the setup's test on Windows compiles it
// too (Windows/Installer/FileTypesTest.ps1).
// Author: UltraCanvas Framework
#pragma once

#include <windows.h>
#include <shlwapi.h>

#include <iterator>
#include <string>

namespace UltraCanvas {
namespace WindowsDefaultProgram {

    // What the shell says about an extension (".md") or a class.
    inline std::wstring AssocText(const std::wstring& association, ASSOCSTR what) {
        wchar_t buffer[2048] = {};
        DWORD size = static_cast<DWORD>(std::size(buffer));
        // S_FALSE means "the buffer was too small", and leaves it unwritten -
        // a success test that lets that through returns whatever was on the
        // stack.
        if (AssocQueryStringW(ASSOCF_NONE, what, association.c_str(), nullptr, buffer, &size) != S_OK)
            return {};
        return buffer;
    }

    // The chooser: what the shell names when it has no program to start.
    inline bool IsChooser(const std::wstring& executable) {
        return lstrcmpiW(PathFindFileNameW(executable.c_str()), L"OpenWith.exe") == 0;
    }

    // The class whose program opens files with this extension although the
    // shell would ask. Empty when the shell names a program itself (the
    // user's choice is always among those), and when the type names no class
    // or one whose program is gone.
    inline std::wstring ClassBehindChooser(const std::wstring& extension) {
        if (extension.empty() || !IsChooser(AssocText(extension, ASSOCSTR_EXECUTABLE))) return {};
        wchar_t name[256] = {};   // a class is a registry key: at most 255 characters
        DWORD size = sizeof(name);
        if (RegGetValueW(HKEY_CLASSES_ROOT, extension.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, name, &size) !=
                    ERROR_SUCCESS || !name[0])
            return {};
        const std::wstring executable = AssocText(name, ASSOCSTR_EXECUTABLE);
        if (executable.empty() || IsChooser(executable) ||
            GetFileAttributesW(executable.c_str()) == INVALID_FILE_ATTRIBUTES)
            return {};
        return name;
    }

} // namespace WindowsDefaultProgram
} // namespace UltraCanvas
