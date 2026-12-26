// UltraAI/adapters/marian/include/UltraAIMarianTranslator.h
// Offline translation with small dedicated models: no chat model, no server
// and no account, and nothing leaves the device. The models are the ones
// Firefox translates web pages with (Mozilla, MPL-2.0; the Bergamot project's
// format, made with Marian), about 32 to 44 MB for one direction. The engine
// is UltraAI's own C++ and links no library.
//
// Provider id "marian". A prototype: German, English, French, Portuguese, Russian
// and Spanish were tried; any two of them besides English go through it.
//
// Models are folders under one root, named source-target, each with the files
// model.bin and vocab.spm. scripts/fetch_translation_models.py fetches them.
//
// Not yet there: finding out the source language (TranslateRequest::
// sourceLanguage has to be set), and a choice between "du" and "Sie".
// See Docs/Modules/UltraAI/OfflineTranslation.md.
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module
#pragma once

#include "UltraAITranslator.h"

#include <memory>
#include <string>
#include <vector>

namespace UltraAI {

// Options read from TranslatorConfig::providerOptions:
//   "modelRoot"   the folder with the model folders (UTF-8). Without it the
//                 environment variable ULTRAAI_MARIAN_MODELS names it.
// A model is loaded the first time it is needed and kept until the translator
// goes. Translate() may be called from several threads at once.
std::unique_ptr<ITranslator> CreateMarianTranslator(const TranslatorConfig& config,
                                                    Error* outError = nullptr);

// The directions whose files are in `modelRoot`, e.g. {"de", "en"}.
std::vector<LanguagePairInfo> ListMarianModels(const std::string& modelRoot);

} // namespace UltraAI
