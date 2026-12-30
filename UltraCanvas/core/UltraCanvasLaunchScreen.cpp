// core/UltraCanvasLaunchScreen.cpp
// The monitor a program is started from (UltraCanvasLaunchScreen.h). Standard
// library and the platform's environment calls only: UltraCanvasUtils.cpp
// uses it and is linked on its own by tests.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraCanvasLaunchScreen.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace UltraCanvas {

    namespace {

        constexpr const char* kVariable = "ULTRACANVAS_LAUNCH_SCREEN";
        // A start on a slow disk, its libraries checked by a virus scanner,
        // takes its time before the first window.
        constexpr long long kValidSeconds = 60;
#if defined(_WIN32)
        constexpr const wchar_t* kVariableW = L"ULTRACANVAS_LAUNCH_SCREEN";
        constexpr long long kLeftValidSeconds = 10;
#endif

        std::mutex g_mutex;
        std::function<bool(LaunchScreen&)> g_provider;
        std::thread::id g_providerThread;
        bool g_startRead = false;
        LaunchScreen g_start;
        long long g_startTime = 0;

        long long Now() {
            return std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();
        }

        // "x,y,width,height,move@seconds"
        std::string Stamped(const LaunchScreen& screen) {
            return LaunchScreenToText(screen) + "@" + std::to_string(Now());
        }

        bool ReadStamped(const std::string& text, long long validSeconds, LaunchScreen& screen, long long& time) {
            const size_t at = text.find('@');
            if (at == std::string::npos) return false;
            time = std::strtoll(text.c_str() + at + 1, nullptr, 10);
            const long long age = Now() - time;
            return age >= -1 && age <= validSeconds && LaunchScreenFromText(text.substr(0, at), screen);
        }

#if defined(_WIN32)
        std::wstring LeftFile() {
            wchar_t folder[MAX_PATH + 1] = {};
            const DWORD length = GetTempPathW(MAX_PATH + 1, folder);
            if (length == 0 || length > MAX_PATH) return {};
            return std::wstring(folder) + L"UltraCanvasLaunchScreen.txt";
        }

        std::string TakeLeft() {
            const std::wstring file = LeftFile();
            if (file.empty()) return {};
            HANDLE handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (handle == INVALID_HANDLE_VALUE) return {};
            char buffer[128] = {};
            DWORD count = 0;
            const BOOL ok = ReadFile(handle, buffer, sizeof buffer - 1, &count, nullptr);
            CloseHandle(handle);
            DeleteFileW(file.c_str());
            return ok ? std::string(buffer, count) : std::string();
        }
#endif

        // With g_mutex held.
        void ReadStart() {
            if (g_startRead) return;
            g_startRead = true;
            LaunchScreen screen;
            long long time = 0;
#if defined(_WIN32)
            char value[128] = {};
            const DWORD length = GetEnvironmentVariableA(kVariable, value, sizeof value);
            const std::string text = length > 0 && length < sizeof value ? std::string(value, length) : std::string();
            SetEnvironmentVariableW(kVariableW, nullptr);
            bool found = ReadStamped(text, kValidSeconds, screen, time);
            if (!found) found = ReadStamped(TakeLeft(), kLeftValidSeconds, screen, time);
#else
            const char* value = std::getenv(kVariable);
            const bool found = value && ReadStamped(value, kValidSeconds, screen, time);
            if (value) ::unsetenv(kVariable);
#endif
            if (!found) return;
            g_start = screen;
            g_startTime = time;
        }

    } // namespace

    std::string LaunchScreenToText(const LaunchScreen& screen) {
        return std::to_string(screen.x) + "," + std::to_string(screen.y) + "," + std::to_string(screen.width) + "," +
               std::to_string(screen.height) + "," + (screen.moveOpenWindow ? "1" : "0");
    }

    bool LaunchScreenFromText(const std::string& text, LaunchScreen& screen) {
        LaunchScreen read;
        int move = 0, used = 0;
        if (std::sscanf(text.c_str(), "%d,%d,%d,%d,%d%n", &read.x, &read.y, &read.width, &read.height, &move,
                        &used) != 5) {
            return false;
        }
        if (static_cast<size_t>(used) != text.size() || !read.IsValid()) return false;
        read.moveOpenWindow = move != 0;
        screen = read;
        return true;
    }

    void SetLaunchScreenProvider(std::function<bool(LaunchScreen& screen)> provider) {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_provider = std::move(provider);
        g_providerThread = std::this_thread::get_id();
    }

    bool HasLaunchScreenProvider() {
        std::lock_guard<std::mutex> lock(g_mutex);
        return static_cast<bool>(g_provider);
    }

    bool CurrentLaunchScreen(LaunchScreen& screen) {
        std::function<bool(LaunchScreen&)> provider;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (!g_provider || g_providerThread != std::this_thread::get_id()) return false;
            provider = g_provider;
        }
        LaunchScreen asked;
        if (!provider(asked) || !asked.IsValid()) return false;
        screen = asked;
        return true;
    }

    std::vector<std::pair<std::string, std::string>> LaunchScreenEnvironment() {
        LaunchScreen screen;
        if (!CurrentLaunchScreen(screen)) return {};
        return {{kVariable, Stamped(screen)}};
    }

    void LeaveLaunchScreenForNextStart() {
#if defined(_WIN32)
        LaunchScreen screen;
        const std::wstring file = LeftFile();
        if (file.empty() || !CurrentLaunchScreen(screen)) return;
        HANDLE handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                                    nullptr);
        if (handle == INVALID_HANDLE_VALUE) return;
        const std::string text = Stamped(screen);
        DWORD count = 0;
        WriteFile(handle, text.data(), static_cast<DWORD>(text.size()), &count, nullptr);
        CloseHandle(handle);
#endif
    }

    bool GetStartScreen(LaunchScreen& screen) {
        std::lock_guard<std::mutex> lock(g_mutex);
        ReadStart();
        if (!g_start.IsValid() || Now() - g_startTime > kValidSeconds) return false;
        screen = g_start;
        return true;
    }

    void ForgetStartScreen() {
        std::lock_guard<std::mutex> lock(g_mutex);
        ReadStart();
        g_start = LaunchScreen();
    }

} // namespace UltraCanvas
