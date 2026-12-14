// UltraAI/adapters/colibri/src/ColibriInternal.h
// Helpers shared by the colibri provider's two sources: the setup and probe
// (ColibriSetup.cpp) and the chat (ColibriTextLLM.cpp).
// Version: 0.1.0
// Last Modified: 2026-12-13
// Author: UltraAI Module
#pragma once

#include <string>

namespace UltraAI {
namespace colibri_detail {

// A server root as the requests are built on: no trailing "/" and no
// trailing "/v1" (an OpenAI base URL pasted as it is).
std::string NormalizeBaseUrl(std::string url);

// Whether a Server header is colibri's ("colibri Python/3.12.3").
bool IsColibriServerHeader(const std::string& serverHeader);

// Whether a model family answers a request that carries tools.
bool FamilyHasTools(const std::string& family);

} // namespace colibri_detail
} // namespace UltraAI
