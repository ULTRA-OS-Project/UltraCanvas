// Apps/Texter/UltraCanvasTextEditorTranslate.cpp
// Edit > Translate Selection...: the selected text, translated through
// UltraAI - a model on this computer first (the local runtime's), a cloud
// service only when the user set one up - and put back in place of the
// selection. The first time nothing is installed, the module's "Get a local
// model" dialog offers the download and the translation runs once it is
// done. A build without UltraAI says so instead.
// Author: UltraCanvas Framework

#ifdef TEXTER_HAS_ULTRAAI
#include "UltraAILocalRuntime.h"
#include "UltraAILocalModelDialog.h"
#include "UltraAITranslator.h"
#include <thread>
#endif

#include "UltraCanvasTextEditor.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasModalDialog.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <memory>
#include <string>

namespace UltraCanvas {

#ifndef TEXTER_HAS_ULTRAAI

void UltraCanvasTextEditor::OnEditTranslateSelection() {
    UltraCanvasDialogManager::ShowInformation(
        Tr("This build of UltraTexter has no UltraAI module to translate with."),
        Tr("Translate Selection"), nullptr, GetWindow());
}

void UltraCanvasTextEditor::TranslateSelection(const std::string&, const std::string&) {}

#else

void UltraCanvasTextEditor::OnEditTranslateSelection() {
    std::string selected;
    if (UltraCanvasRichTextEdit* rich = GetActiveRichEdit()) {
        selected = rich->GetSelectedText();
    } else if (auto doc = GetActiveDocument(); doc && doc->textArea) {
        selected = doc->textArea->GetSelectedText();
    }
    if (selected.empty()) {
        UltraCanvasDialogManager::ShowInformation(
            Tr("Select the text to translate first."), Tr("Translate Selection"), nullptr, GetWindow());
        return;
    }
    UltraCanvasDialogManager::ShowInputDialog(
        Tr("Translate into (a language code such as en, de, fr or pt-BR):"),
        Tr("Translate Selection"), lastTranslateLanguage, InputType::Text,
        [this, selected, here = weak_from_this()](DialogResult result, const std::string& language) {
            if (here.expired()) return;
            if (result != DialogResult::OK || language.empty()) return;
            lastTranslateLanguage = language;
            TranslateSelection(selected, language);
        },
        GetWindow());
}

void UltraCanvasTextEditor::TranslateSelection(const std::string& text, const std::string& language) {
    if (translating) return;
    translating = true;
    if (statusLabel) statusLabel->SetText(TrF("Translating into {0}...", language));

    // The provider call runs off the UI thread; the result comes back
    // through the event loop, to an editor that may have closed meanwhile:
    // the thread itself does not touch it.
    std::thread worker([this, here = weak_from_this(), text, language]() {
        UltraAI::TranslatorConfig cfg;          // empty providerId: local first
        UltraAI::Error createError;
        std::unique_ptr<UltraAI::ITranslator> translator = UltraAI::CreateTranslator(cfg, &createError);
        UltraAI::TranslateResponse resp;
        if (!translator) {
            resp.error = createError;
            if (resp.error.IsOk()) {
                resp.error.code    = UltraAI::ErrorCode::ProviderError;
                resp.error.message = Tr("no translation provider is available");
            }
        } else {
            UltraAI::TranslateRequest req;
            req.texts = {text};
            req.targetLanguage = language;
            req.preserveFormatting = true;
            resp = translator->Translate(req);
        }
        auto deliver = [this, here, text, language, resp]() {
            if (here.expired()) return;
            translating = false;
            if (UltraAI::UltraAILocalModelDialog::NeedsInstall(resp.error)) {
                if (statusLabel) statusLabel->SetText(Tr("Translation needs a model on this computer."));
                UltraAI::UltraAILocalModelDialog::Show(GetWindow(), Tr("Translation"), "textllm", "",
                    [this, here, text, language](const std::string&) {
                        if (!here.expired()) TranslateSelection(text, language);
                    });
                return;
            }
            if (!resp.error.IsOk() || resp.results.empty()) {
                if (statusLabel) statusLabel->SetText(Tr("Translation failed."));
                UltraCanvasDialogManager::ShowError(
                    resp.error.message.empty() ? Tr("The translation returned nothing.") : resp.error.message,
                    Tr("Translate Selection"), nullptr, GetWindow());
                return;
            }
            // Put the translation where the selection was. The user may have
            // moved on meanwhile; InsertText replaces whatever is selected now
            // and otherwise inserts at the caret, which is still the right
            // place for a translation they asked for.
            const std::string& translated = resp.results.front().text;
            if (UltraCanvasRichTextEdit* rich = GetActiveRichEdit()) {
                rich->InsertText(translated);
            } else if (auto doc = GetActiveDocument(); doc && doc->textArea) {
                doc->textArea->InsertText(translated);
            }
            if (statusLabel) statusLabel->SetText(TrF("Translated into {0}.", language));
        };
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (app) app->PostToUIThread(std::move(deliver));
    });
    worker.detach();
}

#endif

} // namespace UltraCanvas
