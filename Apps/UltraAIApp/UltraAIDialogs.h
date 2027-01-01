// Apps/UltraAIApp/UltraAIDialogs.h
// One per-capability service dialog class for each of UltraAI's ten
// interfaces. Each subclass owns its input form and the logic that runs
// the provider picked in the dialog (or the default route) on "Run".
// Version: 0.3.0 - Image Generation has a window of its own; ApplyCredential
// Version: 0.2.0
// Last Modified: 2027-01-01
// Author: UltraAI Module
#pragma once

#include "UltraAIServiceDialog.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasLabel.h"

#include "UltraAICommon.h"

#include <memory>

namespace UltraAIApp {

// Route a typed key into UltraVault (or, in a build without it, straight
// into the config) and point `config` at the stored reference. Shared by
// every dialog whose providers include cloud services; a local provider
// takes no key. False with *outStatus set when the key could not be stored.
bool ApplyCredential(const std::string& provider,
                     const std::shared_ptr<UltraCanvas::UltraCanvasTextInput>& keyInput,
                     UltraAI::ProviderConfig& config, std::string* outStatus);

#define ULTRAAI_DECLARE_DIALOG(NameType)                                \
class NameType : public UltraAIServiceDialog {                          \
public:                                                                 \
    NameType();                                                         \
protected:                                                              \
    long BuildForm(long formTop) override;                              \
    void RunCapability() override;                                      \
private:                                                                \
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input1_;        \
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input2_;        \
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input3_;        \
};

// Every dialog carries a provider picker (the base class helper, fed by
// the capability's List<X>Providers). Video generation additionally
// has an optional model field and an API-key field that stores into UltraVault
// as ai.<provider>.api_key instead of living in the widget — the providers
// behind them include cloud services (Anthropic, OpenAI, MiniMax) and local
// ones (llama-cpp, qwen, comfyui) whose "model" means a checkpoint file name.
//
// NOTE: the Chat (LLM) capability no longer lives here — it has its own
// multi-turn, streaming, attachment-capable dialog in UltraAIChatDialog.h,
// driven by the endpoints configured in the Settings dialog.
// Embeddings: a multi-line list of input strings (one per line) plus an
// optional dimensions field.
class EmbeddingsDialog : public UltraAIServiceDialog {
public:
    EmbeddingsDialog();
protected:
    long BuildForm(long formTop) override;
    void RunCapability() override;
private:
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea>   input1_;   // input strings (multi-line)
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input2_;   // dimensions
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input3_;
};
ULTRAAI_DECLARE_DIALOG(SpeechToTextDialog)
// Speech synthesis: text and voice id, plus the model and a credential —
// the cloud providers behind this capability need both, and their voice ids
// come from the provider rather than a fixed list.
class TextToSpeechDialog : public UltraAIServiceDialog {
public:
    TextToSpeechDialog();
protected:
    long BuildForm(long formTop) override;
    void RunCapability() override;
private:
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea>   input1_;   // text (multi-line)
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input2_;   // voice id
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  modelInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  keyInput_;
};
// NOTE: Image generation no longer lives here — it has its own window, which
// shows the picture while it is made and saves it, in UltraAIImageDialog.h.
ULTRAAI_DECLARE_DIALOG(VisionDialog)
// NOTE: Translation no longer lives here — like Chat, it has its own dedicated
// dialog with an endpoint picker and a Settings button, in
// UltraAITranslatorDialog.h.
// Video generation: prompt, size and duration, plus the model (a checkpoint
// file name for ComfyUI) and a credential for cloud providers.
class VideoGenDialog : public UltraAIServiceDialog {
public:
    VideoGenDialog();
protected:
    long BuildForm(long formTop) override;
    void RunCapability() override;
private:
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea>   input1_;   // prompt (multi-line)
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input2_;   // size
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input3_;   // duration
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  modelInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  keyInput_;
};
// Music generation: a multi-line prompt plus duration and BPM.
class MusicGenDialog : public UltraAIServiceDialog {
public:
    MusicGenDialog();
protected:
    long BuildForm(long formTop) override;
    void RunCapability() override;
private:
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea>   input1_;   // prompt (multi-line)
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input2_;   // duration
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input3_;   // bpm
};
// Code assist: an instruction, a language, and a multi-line code field.
class CodeAssistDialog : public UltraAIServiceDialog {
public:
    CodeAssistDialog();
protected:
    long BuildForm(long formTop) override;
    void RunCapability() override;
private:
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input1_;   // instruction
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  input2_;   // language
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea>   input3_;   // code (multi-line)
};

#undef ULTRAAI_DECLARE_DIALOG

} // namespace UltraAIApp
