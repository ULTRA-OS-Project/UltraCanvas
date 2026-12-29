// OS/MSWindows/UltraCanvasWindowsPackage.h
// Whether this process runs from an MSIX package - the Microsoft Store copy,
// or one installed with Add-AppxPackage (package-win-msix.sh) - and what that
// package declares. A packaged program lives under rules an installed one does
// not: its writes under HKEY_CURRENT_USER land in the package's own registry,
// which nothing outside the package reads; it may start an elevated process
// only when its package declares the restricted capability allowElevation; and
// Windows shows its toasts only under the package's own applications, whose
// names, icons and toast activators come from the package manifest. The
// features that rely on any of that ask here first (the desktop switch, the
// elevated delete, the toasts and their activator). See
// Docs/UltraCanvas/UltraCanvasWindowsMSIX.md.
//
// Header-only, kernel32 alone and every call looked up at run time (Windows 7
// has none of them, and nothing there is packaged): the UltraMessage library,
// which shows the toasts and does not link the core, includes it as well.
// Internal to the Windows sources; not a public header.
//
// Version: 1.3.0 - the kind of window an application of any installed package
//                  shows, read from that package's manifest (KindOfApplication)
// Version: 1.2.0 - the package's folder, and the Application Id the manifest
//                  gives one of its programs (ApplicationIdOfProgram)
// Version: 1.1.0 - header-only; the package family name, another process's
//                  AppUserModelID, any text in the manifest
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace UltraCanvas {
namespace WindowsPackage {

namespace Detail {

    // GetCurrentPackageFullName, GetCurrentPackageFamilyName and
    // GetCurrentPackagePath share this shape: the length in characters in and
    // out (the terminating null counted), the buffer, or none to ask the length.
    using PackageStringFn = LONG(WINAPI*)(UINT32*, PWSTR);
    using ProcessAppIdFn = LONG(WINAPI*)(HANDLE, UINT32*, PWSTR);

    inline FARPROC KernelProcedure(const char* name) {
        const HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
        return kernel ? GetProcAddress(kernel, name) : nullptr;
    }

    // One of the package strings above; empty outside a package.
    inline std::wstring CurrentPackageString(const char* function) {
        const auto get = reinterpret_cast<PackageStringFn>(reinterpret_cast<void*>(KernelProcedure(function)));
        if (!get) return {};
        UINT32 length = 0;
        if (get(&length, nullptr) != ERROR_INSUFFICIENT_BUFFER || length == 0) return {};
        std::wstring text(length, L'\0');
        if (get(&length, text.data()) != ERROR_SUCCESS) return {};
        text.resize(length > 0 ? length - 1 : 0);
        return text;
    }

    // The package's AppxManifest.xml, read once; empty outside a package.
    inline const std::string& Manifest() {
        static const std::string manifest = [] {
            const std::wstring folder = CurrentPackageString("GetCurrentPackagePath");
            if (folder.empty()) return std::string();
            const std::filesystem::path file = std::filesystem::path(folder) / L"AppxManifest.xml";   // path-string-ok: wide
            std::ifstream in(file, std::ios::binary);
            return in ? std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>())
                      : std::string();
        }();
        return manifest;
    }

} // namespace Detail

// True when this process has a package identity. It cannot change while the
// process runs, so it is worked out once.
inline bool IsRunningFromPackage() {
    static const bool packaged = !Detail::CurrentPackageString("GetCurrentPackageFullName").empty();
    return packaged;
}

// The package family name ("ULTRAOSDevelopment.UltraCanvas_8wekyb3d8bbwe"),
// which begins every AppUserModelID of the package's applications; empty
// outside a package.
inline std::wstring CurrentPackageFamilyName() {
    static const std::wstring family = Detail::CurrentPackageString("GetCurrentPackageFamilyName");
    return family;
}

// The AppUserModelID Windows gave the process `processId`
// ("<package family name>!<Application Id>") when it runs from a package;
// empty when it does not, has quit, or cannot be asked.
inline std::wstring ApplicationUserModelIdOfProcess(DWORD processId) {
    const auto get = reinterpret_cast<Detail::ProcessAppIdFn>(
            reinterpret_cast<void*>(Detail::KernelProcedure("GetApplicationUserModelId")));
    if (!get || processId == 0) return {};
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return {};
    std::wstring id;
    UINT32 length = 0;
    if (get(process, &length, nullptr) == ERROR_INSUFFICIENT_BUFFER && length > 0) {
        id.assign(length, L'\0');
        if (get(process, &length, id.data()) == ERROR_SUCCESS) id.resize(length > 0 ? length - 1 : 0);
        else id.clear();
    }
    CloseHandle(process);
    return id;
}

// The folder the package is installed in (under C:\Program Files\WindowsApps);
// empty outside a package.
inline std::wstring CurrentPackagePath() {
    static const std::wstring folder = Detail::CurrentPackageString("GetCurrentPackagePath");
    return folder;
}

// The Id of the <Application> the package manifest declares for the program
// `program` (a full path) - "UltraFeedback" for <package>\UltraFeedback.exe -
// so it can be started as that application, under its own AppUserModelID
// ("<package family name>!<Id>"); empty outside a package, for a program
// outside it, and for one the manifest makes no application of.
inline std::string ApplicationIdOfProgram(const std::filesystem::path& program) {
    const std::wstring folder = CurrentPackagePath();
    if (folder.empty()) return {};
    std::error_code ec;
    const std::filesystem::path relative = std::filesystem::relative(program, std::filesystem::path(folder), ec);   // path-string-ok: wide
    if (ec || relative.empty() || relative.native().rfind(L"..", 0) == 0) return {};
    auto lower = [](std::string text) {
        for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return text;
    };
    // The manifest's Executable is relative to the package folder, with
    // backslashes; the names are ASCII (makeappx refuses others in an Id).
    std::string wanted;
    for (wchar_t c : relative.native()) {
        if (c > 0x7f) return {};
        wanted += c == L'/' ? '\\' : static_cast<char>(c);
    }
    wanted = lower(wanted);
    auto attribute = [](const std::string& tag, const std::string& name) -> std::string {
        for (const char quote : {'"', '\''}) {
            const std::string start = " " + name + "=" + quote;
            const size_t at = tag.find(start);
            if (at == std::string::npos) continue;
            const size_t from = at + start.size();
            const size_t to = tag.find(quote, from);
            if (to != std::string::npos) return tag.substr(from, to - from);
        }
        return {};
    };
    const std::string& manifest = Detail::Manifest();
    for (size_t at = manifest.find("<Application "); at != std::string::npos;
         at = manifest.find("<Application ", at + 1)) {
        const size_t end = manifest.find('>', at);
        if (end == std::string::npos) break;
        const std::string tag = manifest.substr(at, end - at);
        std::string executable = attribute(tag, "Executable");
        for (char& c : executable) if (c == '/') c = '\\';
        if (!executable.empty() && lower(executable) == wanted) return attribute(tag, "Id");
    }
    return {};
}

// Whether the installed AppxManifest.xml contains `text` as written - a
// CLSID, a capability's quoted name. False outside a package, and when the
// manifest cannot be read.
inline bool ManifestMentions(const std::string& text) {
    return !text.empty() && IsRunningFromPackage() && Detail::Manifest().find(text) != std::string::npos;
}

// Whether the package's manifest declares the capability `name` (such as
// "allowElevation"): <rescap:Capability Name="allowElevation" />, quoted as
// it was written - Windows installs the manifest exactly as it was packed.
inline bool DeclaresCapability(const std::string& name) {
    return !name.empty() &&
           (ManifestMentions("Name=\"" + name + "\"") || ManifestMentions("Name='" + name + "'"));
}

// ===== ANOTHER PACKAGE'S APPLICATIONS =====

// What draws the window of an application a package declares. A packaged
// desktop program (Windows Terminal, a Windows App SDK application) opens an
// ordinary window of its own. A Store application proper (Settings,
// Calculator) has a core window inside a frame ApplicationFrameHost draws,
// which shows only while the session has a host for it - Explorer, or
// ShellAppRuntime (UltraCanvasShellGuard).
enum class ApplicationKind {
    Unknown,   // no such package or application, or a manifest that does not say
    Classic,   // a window of its own
    Hosted     // a frame the session's shell host draws
};

namespace Detail {

    inline std::string LowerAscii(std::string text) {
        for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return text;
    }

    inline bool IsXmlSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

    // The attributes of the start tag at `at` (its '<'), as written across
    // however many lines: their names without a namespace prefix and in
    // lower case, with their values. `end` is set past the tag.
    inline std::vector<std::pair<std::string, std::string>> TagAttributes(const std::string& xml, size_t at,
                                                                          size_t& end) {
        std::vector<std::pair<std::string, std::string>> attributes;
        size_t i = at + 1;
        while (i < xml.size() && !IsXmlSpace(xml[i]) && xml[i] != '>' && xml[i] != '/') ++i;   // the element's name
        for (;;) {
            while (i < xml.size() && IsXmlSpace(xml[i])) ++i;
            if (i >= xml.size() || xml[i] == '>' || xml[i] == '/') break;
            const size_t nameStart = i;
            while (i < xml.size() && !IsXmlSpace(xml[i]) && xml[i] != '=' && xml[i] != '>' && xml[i] != '/') ++i;
            std::string name = xml.substr(nameStart, i - nameStart);
            while (i < xml.size() && IsXmlSpace(xml[i])) ++i;
            if (i >= xml.size() || xml[i] != '=') break;   // not XML as a manifest has it
            ++i;
            while (i < xml.size() && IsXmlSpace(xml[i])) ++i;
            if (i >= xml.size() || (xml[i] != '"' && xml[i] != '\'')) break;
            const char quote = xml[i++];
            const size_t valueEnd = xml.find(quote, i);
            if (valueEnd == std::string::npos) break;
            const size_t colon = name.rfind(':');
            if (colon != std::string::npos) name.erase(0, colon + 1);
            attributes.emplace_back(LowerAscii(std::move(name)), xml.substr(i, valueEnd - i));
            i = valueEnd + 1;
        }
        const size_t close = xml.find('>', i);
        end = close == std::string::npos ? xml.size() : close + 1;
        return attributes;
    }

    using PackagesOfFamilyFn = LONG(WINAPI*)(PCWSTR, UINT32*, PWSTR*, UINT32*, WCHAR*);
    using PackagePathFn = LONG(WINAPI*)(PCWSTR, UINT32*, PWSTR);

} // namespace Detail

// The kind of the <Application Id="applicationId"> a manifest declares (the
// Id compared without case, as Windows compares an AppUserModelID's).
// Classic: EntryPoint "Windows.FullTrustApplication" or
// "Windows.PartialTrustApplication", or a uap10:RuntimeBehavior other than
// "windowsApp" (packagedClassicApp, win32App, appSilo), or uap10:TrustLevel
// "mediumIL". Hosted: any other EntryPoint (a class of the application, as
// "SystemSettings.App"), a StartPage, or RuntimeBehavior "windowsApp".
inline ApplicationKind ApplicationKindInManifest(const std::string& manifest, const std::string& applicationId) {
    const std::string wanted = Detail::LowerAscii(applicationId);
    for (size_t at = manifest.find("<Application"); at != std::string::npos;
         at = manifest.find("<Application", at + 1)) {
        const size_t after = at + 12;   // "<Application": not <Applications>
        if (after >= manifest.size() || !Detail::IsXmlSpace(manifest[after])) continue;
        size_t end = 0;
        std::string id, entryPoint, startPage, runtimeBehavior, trustLevel;
        for (auto& [name, value] : Detail::TagAttributes(manifest, at, end)) {
            if (name == "id") id = Detail::LowerAscii(value);
            else if (name == "entrypoint") entryPoint = Detail::LowerAscii(value);
            else if (name == "startpage") startPage = value;
            else if (name == "runtimebehavior") runtimeBehavior = Detail::LowerAscii(value);
            else if (name == "trustlevel") trustLevel = Detail::LowerAscii(value);
        }
        if (id != wanted) continue;
        if (runtimeBehavior == "windowsapp") return ApplicationKind::Hosted;
        if (!runtimeBehavior.empty() || trustLevel == "mediumil" ||
            entryPoint == "windows.fulltrustapplication" || entryPoint == "windows.partialtrustapplication")
            return ApplicationKind::Classic;
        if (!entryPoint.empty() || !startPage.empty()) return ApplicationKind::Hosted;
        return ApplicationKind::Unknown;
    }
    return ApplicationKind::Unknown;
}

// The kind of the application an AppUserModelID names - "<package family
// name>!<Application Id>", as a Store application's is - by the manifest of
// the package this user has installed for that family. Unknown for an id of
// another shape (a desktop program's), for a family with no package here,
// and before Windows 8.1.
inline ApplicationKind KindOfApplication(const std::wstring& appUserModelId) {
    const size_t bang = appUserModelId.find(L'!');
    if (bang == std::wstring::npos || bang == 0 || bang + 1 >= appUserModelId.size()) return ApplicationKind::Unknown;
    const std::wstring family = appUserModelId.substr(0, bang);
    std::string applicationId;
    for (size_t i = bang + 1; i < appUserModelId.size(); ++i) {
        if (appUserModelId[i] > 0x7f) return ApplicationKind::Unknown;   // an Id is ASCII
        applicationId += static_cast<char>(appUserModelId[i]);
    }
    const auto packagesOf = reinterpret_cast<Detail::PackagesOfFamilyFn>(
            reinterpret_cast<void*>(Detail::KernelProcedure("GetPackagesByPackageFamily")));
    const auto pathOf = reinterpret_cast<Detail::PackagePathFn>(
            reinterpret_cast<void*>(Detail::KernelProcedure("GetPackagePathByFullName")));
    if (!packagesOf || !pathOf) return ApplicationKind::Unknown;
    UINT32 count = 0;
    UINT32 length = 0;
    if (packagesOf(family.c_str(), &count, nullptr, &length, nullptr) != ERROR_INSUFFICIENT_BUFFER || count == 0)
        return ApplicationKind::Unknown;
    std::vector<PWSTR> fullNames(count, nullptr);
    std::vector<wchar_t> names(length + 1, L'\0');
    if (packagesOf(family.c_str(), &count, fullNames.data(), &length, names.data()) != ERROR_SUCCESS)
        return ApplicationKind::Unknown;
    for (UINT32 i = 0; i < count && i < fullNames.size(); ++i) {
        if (!fullNames[i]) continue;
        UINT32 pathLength = 0;
        if (pathOf(fullNames[i], &pathLength, nullptr) != ERROR_INSUFFICIENT_BUFFER || pathLength == 0) continue;
        std::wstring folder(pathLength, L'\0');
        if (pathOf(fullNames[i], &pathLength, folder.data()) != ERROR_SUCCESS) continue;
        folder.resize(pathLength > 0 ? pathLength - 1 : 0);
        const std::filesystem::path file = std::filesystem::path(folder) / L"AppxManifest.xml";   // path-string-ok: wide
        std::ifstream in(file, std::ios::binary);
        if (!in) continue;
        const std::string manifest((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const ApplicationKind kind = ApplicationKindInManifest(manifest, applicationId);
        if (kind != ApplicationKind::Unknown) return kind;
    }
    return ApplicationKind::Unknown;
}

} // namespace WindowsPackage
} // namespace UltraCanvas
