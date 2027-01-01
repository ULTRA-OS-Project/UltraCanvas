// UltraAI/adapters/marian/include/UltraAIMarianTranslator.h
// Offline translation with small dedicated models: no chat model, no server
// and no account, and nothing leaves the device. The models are the ones
// Firefox translates web pages with (Mozilla, MPL-2.0; the Bergamot project's
// format, made with Marian), about 18 to 61 MB for one direction. The engine
// is UltraAI's own C++ and links no library.
//
// Provider id "marian". 30 languages; any two of them besides English go
// through it.
//
// Models are folders under one root, named source-target, each with the files
// model.bin and vocab.spm (or srcvocab.spm and trgvocab.spm, where each
// language has its own). UltraAIMarianModels.h fetches them for an
// application, scripts/fetch_translation_models.py for a developer.
//
// Not yet there: a choice between "du" and "Sie".
// See Docs/Modules/UltraAI/OfflineTranslation.md.
// Version: 0.4.0 - Japanese, and Chinese in both its ways of writing
// Version: 0.3.0 - 21 more languages
// Version: 0.2.0 - finds out which language a text is in
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include "UltraAITranslator.h"

#include <memory>
#include <string>
#include <vector>

namespace UltraAI {

// Options read from TranslatorConfig::providerOptions:
//   "modelRoot"   the folder with the model folders (UTF-8). Without it,
//                 MarianModelFolder() (UltraAIMarianModels.h).
// A model is loaded the first time it is needed and kept until the translator
// goes. Translate() may be called from several threads at once. A request
// without a sourceLanguage has the language of each text found out, the
// request's other texts helping; when that is not clear the answer is
// ErrorCode::InvalidRequest with Error::providerCode "unknown-language". A
// model that is not there is ErrorCode::ModelNotFound with the direction
// ("es-en") in providerCode.
std::unique_ptr<ITranslator> CreateMarianTranslator(const TranslatorConfig& config,
                                                    Error* outError = nullptr);

// The directions whose files are in `modelRoot`, e.g. {"de", "en"}.
std::vector<LanguagePairInfo> ListMarianModels(const std::string& modelRoot);

// Which language a message is in ("de", "es"), from its letters and words
// alone: no model is needed. Empty when that is not clear, as with "ok" or
// "Hallo", which several languages write. `sameWriter`: other messages of the
// same person, which then decide. Knows more languages than there are models
// for: an Italian message is "it".
std::string GuessMarianLanguage(const std::string& text, const std::vector<std::string>& sameWriter = {});

// Whether there is a word in a text that would be translated: not in an
// emoji, a number, a link or a mention, nor in Chinese or Arabic writing.
bool HasWordsToTranslate(const std::string& text);

} // namespace UltraAI
