// UltraAI/adapters/moonshine/include/UltraAIMoonshine.h
// Local text to speech through Moonshine Voice (moonshine-ai/moonshine):
// Kokoro and Piper voices run on ONNX Runtime with Moonshine's own
// grapheme-to-phoneme code, so no GPL program (espeak-ng) is involved.
// Built only with ULTRAAI_ADAPTER_MOONSHINE=ON; the provider id is
// "moonshine". See Docs/Modules/UltraAI/Adapters.md, "Moonshine".
//
// A voice is a set of files under an asset root (providerOptions
// "assetRoot"), laid out as Moonshine's download host has them
// (de/dict.tsv, de/piper-voices/<voice>.*, kokoro/...).
// MoonshineVoiceFiles() names them; InstallMoonshineVoice() fetches the
// missing ones.
//
// Voices: every Kokoro voice (Apache-2.0 weights), and the Piper voices
// whose training data and base model were checked for commercial use
// (ReviewedMoonshineVoices()). Any other Piper voice is refused unless
// providerOptions "allowUnreviewedVoices" is true: some are
// non-commercial (de_DE-pavoque is CC BY-NC-SA).
// Version: 0.1.0
// Last Modified: 2026-12-05
// Author: UltraAI Module
#pragma once

#include "UltraAITextToSpeech.h"
#include "UltraAITransport.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraAI {

// One file of a voice: `name` is its path under the asset root, with '/'.
struct MoonshineVoiceFile {
    std::string name;
    std::string url;
    bool present = false;   // exists under the asset root asked about
};

// Options read from TextToSpeechConfig::providerOptions:
//   "assetRoot"             folder the voice files are in (required to speak)
//   "language"              Moonshine language tag, default "en-us"
//                           (SpeakRequest::language wins when set)
//   "voice"                 default voice, e.g. "piper_de_DE-thorsten-medium"
//                           or "kokoro_af_heart" (SpeakRequest::voiceId wins);
//                           empty: the language's reviewed default
//   "allowUnreviewedVoices" true (or "true") to speak a Piper voice outside
//                           ReviewedMoonshineVoices()
std::unique_ptr<ITextToSpeech> CreateMoonshineTextToSpeech(
    const TextToSpeechConfig& config, Error* outError = nullptr);

// The Piper voices cleared for commercial use, as Moonshine names them
// ("piper_de_DE-thorsten-medium"). Kokoro voices are not listed: all of
// them are accepted.
const std::vector<std::string>& ReviewedMoonshineVoices();

// True for a Kokoro voice and for a reviewed Piper voice.
bool IsReviewedMoonshineVoice(const std::string& voice);

// The voice a language speaks with when none is named: the reviewed Piper
// voice for German, "" (Moonshine's own default, a Kokoro voice) where
// Kokoro covers the language. "" as well for a language with neither - such
// a language needs a voice named and "allowUnreviewedVoices".
std::string DefaultMoonshineVoice(const std::string& language);

// The files `voice` needs to speak `language`, each marked present or not
// under `assetRoot` (pass "" to list without looking). Empty with an error
// for a language or voice Moonshine does not know.
std::vector<MoonshineVoiceFile> MoonshineVoiceFiles(
    const std::string& language, const std::string& voice,
    const std::string& assetRoot, Error* outError = nullptr);

// Fetches the files of a voice that are missing under `assetRoot`, one GET
// each, written to a ".part" file and renamed when complete. `baseUrl`
// replaces Moonshine's host when not empty (a mirror with the same layout,
// ending in '/'). `onProgress(done, total, name)` is called before each file
// and once at the end; return false from it to stop. Moonshine publishes no
// checksums for these files, so none is verified: use an https URL.
bool InstallMoonshineVoice(
    const std::string& language, const std::string& voice,
    const std::string& assetRoot, ITransport& transport,
    const std::string& baseUrl = "",
    std::function<bool(size_t done, size_t total, const std::string& name)> onProgress = nullptr,
    Error* outError = nullptr);

} // namespace UltraAI
