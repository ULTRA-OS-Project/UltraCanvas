// UltraAI/adapters/colibri/src/ColibriInternal.h
// Helpers shared by the colibri provider's sources: the setup and probe
// (ColibriSetup.cpp), the chat (ColibriTextLLM.cpp) and the installer
// (ColibriInstall.cpp).
// Version: 0.2.0 - CleanTail, PythonCandidates and LauncherEnvironment, shared with
//                  the installer
// Version: 0.1.0
// Last Modified: 2026-12-14
// Author: UltraAI Module
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace UltraAI {
namespace colibri_detail {

// A server root as the requests are built on: no trailing "/" and no
// trailing "/v1" (an OpenAI base URL pasted as it is).
std::string NormalizeBaseUrl(std::string url);

// Whether a Server header is colibri's ("colibri Python/3.12.3").
bool IsColibriServerHeader(const std::string& serverHeader);

// Whether a model family answers a request that carries tools.
bool FamilyHasTools(const std::string& family);

// The last `maxLines` non-empty lines of what a launcher printed, without
// its colours, carriage returns or indentation.
std::string CleanTail(const std::string& text, size_t maxLines = 15);

// The Pythons to try for colibri's launcher, in order: `configured` alone
// when given; else the one the installer put in `setupHome` when it is
// there, then the system's (py -3 / python / python3 on Windows;
// Homebrew's, then python3 on macOS; python3, then python elsewhere).
std::vector<std::vector<std::string>> PythonCandidates(const std::string& setupHome,
                                                        const std::string& configured);

// What the launcher runs with: the same setup (COLI_SETUP_HOME), no
// colours, UTF-8 output whatever the console's code page.
std::vector<std::pair<std::string, std::string>> LauncherEnvironment(const std::string& setupHome);

} // namespace colibri_detail
} // namespace UltraAI
