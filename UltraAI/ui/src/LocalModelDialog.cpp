// UltraAI/ui/src/LocalModelDialog.cpp
// The "Get a local model" dialog (UltraAILocalModelDialog.h).
// Author: UltraAI Module

#include "UltraAILocalRuntime.h"
#include "UltraAILocalModelDialog.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasContainer.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace UltraAI {

using namespace UltraCanvas;

namespace {

// The width the texts read well at; the dialog widens itself for a language
// whose buttons need more, and is as tall as its content.
constexpr int   kWidth      = 600;
constexpr int   kHeight     = 360;
constexpr float kFont       = 10.0f;
constexpr float kSmallFont  = 9.0f;
// The least room for a model's text, which a failed download's reason takes.
constexpr float kDetailsHeight = 70.0f;

// The one open dialog, kept alive until it closes; the modal keeps the
// window, this keeps the object the callbacks point at.
std::shared_ptr<UltraAILocalModelDialog> g_open;

std::string Bytes(uint64_t bytes) {
    return bytes ? UltraLocalisation::FormatFileSize(bytes) : Tr("size unknown");
}

// What the picker says of one model: its name, its size, how it runs here.
std::string PickerText(const LocalModelInfo& m, bool recommended) {
    const std::string size = Bytes(m.sizeBytes);
    std::string text = m.fit == ModelFit::Recommended ? TrF("{0} - {1}, runs on your GPU", m.displayName, size)
                     : m.fit == ModelFit::RunsOnCpu   ? TrF("{0} - {1}, runs on the CPU", m.displayName, size)
                                                      : m.displayName + " - " + size;
    return recommended ? TrF("{0} (recommended)", text) : text;
}

// The heading: the service, and the kind of model it needs.
std::string HeadingText(const std::string& service, const std::string& capability) {
    if (capability == "embeddings")   return TrF("{0}: an embedding model is needed on this computer.", service);
    if (capability == "speechtotext") return TrF("{0}: a speech-to-text model is needed on this computer.", service);
    if (capability == "imagegen")     return TrF("{0}: a picture model is needed on this computer.", service);
    return TrF("{0}: a language model is needed on this computer.", service);
}

// What is under the picker for one model, a line each: what it is good at,
// what else is downloaded with it, what is here already, its licence.
std::string DetailsText(const LocalModelInfo& m) {
    std::string text;
    auto line = [&text](const std::string& more) {
        if (!text.empty()) text += "\n";
        text += more;
    };
    // The catalogue's own words, in English; those of the catalogue UltraAI
    // ships with are translated (scripts/extract_ui_strings.py reads it).
    if (!m.description.empty()) line(Tr(m.description));
    EngineBundleInfo bundle;
    if (LocalRuntime::Instance().ChooseBundle(m.engineId, bundle) && !bundle.installed)
        line(TrF("Also downloads the {0} engine ({1}).", m.engineId, Bytes(bundle.sizeBytes)));
    if (m.sharedBytes) line(TrF("{0} of the model is here already, from another one.", Bytes(m.sharedBytes)));
    if (!m.license.empty()) line(TrF("Licence: {0}", m.license));
    return text;
}

// A text as wide as the window, wrapped, as tall as it needs.
std::shared_ptr<UltraCanvasLabel> Text(const std::string& id, const std::string& text, float fontSize = kFont,
                                       LabelVariant variant = LabelVariant::Body) {
    auto l = std::make_shared<UltraCanvasLabel>(id);
    l->SetThemeVariant(variant);
    l->SetText(text);
    l->SetFontSize(fontSize);
    l->SetWrap(TextWrap::WrapWord);
    l->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
    l->layoutItem.SetFlexShrink(0);
    return l;
}

std::shared_ptr<UltraCanvasContainer> Row(const std::string& id, int height) {
    auto row = std::make_shared<UltraCanvasContainer>(id);
    row->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->size.height = CSSLayout::Dimension::Px(static_cast<float>(height));
    row->layoutItem.SetFlexShrink(0);
    return row;
}

void OnUiThread(std::function<void()> fn) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (app) app->PostToUIThread(std::move(fn));
    else fn();
}

} // namespace

bool UltraAILocalModelDialog::NeedsInstall(const Error& error) {
    return error.code == ErrorCode::ModelNotFound && error.providerCode == "needs-install";
}

void UltraAILocalModelDialog::Show(UltraCanvasWindowBase* parent, const std::string& serviceName,
                                   const std::string& capability, const std::string& preferredModelId,
                                   std::function<void(const std::string&)> onReady) {
    if (g_open) return;   // one at a time
    auto dlg = std::make_shared<UltraAILocalModelDialog>(serviceName, capability, preferredModelId,
                                                         std::move(onReady));
    dlg->CreateLocalModelDialog();
    g_open = dlg;
    dlg->ShowModal(parent);
}

UltraAILocalModelDialog::UltraAILocalModelDialog(std::string serviceName, std::string capability,
                                                 std::string preferredModelId,
                                                 std::function<void(const std::string&)> onReady)
    : serviceName_(std::move(serviceName)), capability_(std::move(capability)),
      preferredModelId_(std::move(preferredModelId)), onReady_(std::move(onReady)) {}

UltraAILocalModelDialog::~UltraAILocalModelDialog() {
    uiAlive_->store(false);
}

void UltraAILocalModelDialog::CreateLocalModelDialog() {
    DialogConfig cfg;
    cfg.title     = Tr("Get a local model");
    cfg.width     = kWidth;
    cfg.height    = kHeight;
    cfg.message   = "";
    cfg.buttons   = DialogButtons::NoButtons;   // two of its own, added below
    cfg.position  = DialogPosition::CenterParent;
    cfg.resizable = false;
    cfg.showIcon  = false;
    CreateDialog(cfg);
    SetMessageVisible(false);

    LocalRuntime& rt = LocalRuntime::Instance();
    for (const LocalModelInfo& m : rt.ListModels(capability_)) {
        if (m.fit == ModelFit::TooLarge) continue;
        if (m.installed) continue;             // an installed one would have served
        choices_.push_back(m);
    }
    // The recommendation first, then the rest in catalogue order.
    const LocalModelInfo recommended = rt.Recommend(capability_);
    std::stable_sort(choices_.begin(), choices_.end(), [&](const LocalModelInfo& a, const LocalModelInfo& b) {
        return (a.id == recommended.id) > (b.id == recommended.id);
    });

    auto body = std::make_shared<UltraCanvasContainer>("lm-body");
    body->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexShrink(0);

    auto title = Text("lm-title", HeadingText(serviceName_, capability_), 12.0f);
    title->SetFontWeight(FontWeight::Bold);
    body->AddChild(title);

    body->AddChild(Text("lm-intro",
        choices_.empty()
            ? Tr("Nothing is installed, and the catalogue has no model that runs on this computer.")
            : Tr("Nothing is installed yet. UltraAI can download one now; it runs on this "
                 "computer and nothing you type leaves it.")));

    auto pickRow = Row("lm-pick-row", 28);
    auto pickLabel = Text("lm-pick-lbl", TrC("AI model", "Model"));
    pickLabel->SetWrap(TextWrap::WrapNone);
    pickRow->AddChild(pickLabel);
    picker_ = std::make_shared<UltraCanvasDropdown>("lm-picker", 0, 0, 0, 28);
    picker_->size.height = CSSLayout::Dimension::Px(28);
    picker_->SetFontSize(kFont);
    picker_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    int selected = 0;
    for (size_t i = 0; i < choices_.size(); ++i) {
        const LocalModelInfo& m = choices_[i];
        picker_->AddItem(PickerText(m, m.id == recommended.id), m.id);
        if (m.id == preferredModelId_) selected = static_cast<int>(i);
    }
    if (choices_.empty()) picker_->AddItem(Tr("No model of the catalogue fits this computer"), "");
    picker_->SetSelectedIndex(selected, false);
    picker_->onSelectionChanged = [this](int, const DropdownItem&) { OnChoiceChanged(); };
    pickRow->AddChild(picker_);
    body->AddChild(pickRow);

    details_ = Text("lm-details", "", kSmallFont, LabelVariant::Muted);
    body->AddChild(details_);

    automaticBox_ = std::make_shared<UltraCanvasCheckbox>("lm-automatic", 0, 0, 0, 22,
        Tr("Download future models without asking"));
    automaticBox_->size.height = CSSLayout::Dimension::Px(22);
    automaticBox_->layoutItem.SetFlexShrink(0);
    automaticBox_->SetFontSize(kFont);
    automaticBox_->SetChecked(false);
    body->AddChild(automaticBox_);

    // The row keeps its place while there is nothing to show in it.
    auto progressRow = Row("lm-progress-row", 20);
    progressLabel_ = Text("lm-progress-lbl", "", kSmallFont, LabelVariant::Muted);
    progressLabel_->SetWrap(TextWrap::WrapNone);
    progressLabel_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    progressLabel_->SetVisible(false);
    progressRow->AddChild(progressLabel_);
    progressBar_ = CreateGaugeDiagramElement("lm-progress", 0, 0, 150, 8);
    progressBar_->size.width  = CSSLayout::Dimension::Px(150);
    progressBar_->size.height = CSSLayout::Dimension::Px(8);
    progressBar_->layoutItem.SetFlexShrink(0);
    progressBar_->SetMode(GaugeMode::LinearBar);
    progressBar_->SetOrientation(GaugeOrientation::Horizontal);
    progressBar_->SetMinValue(0.0);
    progressBar_->SetMaxValue(100.0);
    progressBar_->SetValue(0.0);
    progressBar_->SetTitle("");
    progressBar_->SetUnit("");
    progressBar_->SetGaugeColor(Color(37, 99, 235, 255));
    progressBar_->SetVisible(false);
    progressRow->AddChild(progressBar_);
    body->AddChild(progressRow);
    AddDialogElement(body);

    // The dialog's own buttons, in its button bar: as wide as their words,
    // Return for the download and Escape for "Not now". What they do replaces
    // the dialog's handler, which closes the window after any answer.
    AddCustomButton(Tr("Not now"), DialogResult::Cancel, DialogButtonRole::Cancel);
    notNowButton_ = dialogButtons.back().button;
    notNowButton_->onClick = [this]() { OnNotNow(); };
    AddCustomButton(Tr("Download and continue"), DialogResult::OK, DialogButtonRole::Default);
    downloadButton_ = dialogButtons.back().button;
    downloadButton_->onClick = [this]() { OnDownload(); };
    if (choices_.empty()) downloadButton_->SetDisabled(true);

    ReserveDetails();
    OnChoiceChanged();
}

// As much room as the longest text of any model offered takes, so that the
// window keeps its height when another one is picked.
void UltraAILocalModelDialog::ReserveDetails() {
    const float width = static_cast<float>(kWidth) - 2.0f * style.padding;
    float height = kDetailsHeight;
    for (const LocalModelInfo& m : choices_) {
        details_->SetText(DetailsText(m));
        height = std::max(height, details_->MeasureOwnContent(width, CSSLayout::LayoutContext{}).height);
    }
    details_->size.height = CSSLayout::Dimension::Px(std::ceil(height));
}

void UltraAILocalModelDialog::OnChoiceChanged() {
    if (!details_ || !picker_) return;
    const int index = picker_->GetSelectedIndex();
    if (index < 0 || index >= static_cast<int>(choices_.size())) {
        // A picture model is several files: none that one could add by hand.
        details_->SetText(!choices_.empty() ? ""
            : capability_ == "imagegen"
                ? Tr("Pictures can be made with another service: a cloud service or a ComfyUI of your own.")
                : Tr("Add a GGUF of your own, or a Hugging Face file, on UltraAI's Local models settings page."));
        return;
    }
    details_->SetText(DetailsText(choices_[static_cast<size_t>(index)]));
    details_->RequestRedraw();
}

void UltraAILocalModelDialog::SetButtonTexts(const std::string& download, const std::string& notNow) {
    if (downloadButton_) downloadButton_->SetText(download);
    if (notNowButton_) notNowButton_->SetText(notNow);
    AssignButtonMnemonics();   // the letters of the new words
}

void UltraAILocalModelDialog::ShowProgress(const InstallProgress& p) {
    std::string text = p.what;
    switch (p.state) {
        case InstallProgress::State::Queued: text = TrF("{0}: queued", p.what); break;
        case InstallProgress::State::Downloading:
            if (p.bytesTotal) {
                const int percent = static_cast<int>(p.bytesDone * 100 / p.bytesTotal);
                text = TrF("{0}: downloading {1}% of {2}", p.what, percent, Bytes(p.bytesTotal));
                if (progressBar_) progressBar_->SetValue(percent);
            } else {
                text = TrF("{0}: downloading {1}", p.what, Bytes(p.bytesDone));
            }
            break;
        case InstallProgress::State::Verifying:
            text = TrF("{0}: verifying", p.what);
            if (progressBar_) progressBar_->SetValue(100);
            break;
        case InstallProgress::State::Unpacking: text = TrF("{0}: unpacking", p.what); break;
        default: break;
    }
    if (progressLabel_) {
        progressLabel_->SetText(text);
        progressLabel_->SetVisible(true);
        progressLabel_->RequestRedraw();
    }
    if (progressBar_) {
        progressBar_->SetVisible(true);
        progressBar_->RequestRedraw();
    }
}

void UltraAILocalModelDialog::OnDownload() {
    if (!picker_ || !activeJobId_.empty()) return;
    const int index = picker_->GetSelectedIndex();
    if (index < 0 || index >= static_cast<int>(choices_.size())) return;
    const std::string modelId = choices_[static_cast<size_t>(index)].id;

    LocalRuntime& rt = LocalRuntime::Instance();
    if (automaticBox_ && automaticBox_->IsChecked()) {
        LocalRuntimeSettings s = rt.GetSettings();
        s.policy = DownloadPolicy::Automatic;
        rt.SetSettings(s);
    }
    OnChoiceChanged();   // the model's text again, after a failure's
    if (downloadButton_) downloadButton_->SetDisabled(true);
    SetButtonTexts(Tr("Downloading"), Tr("Cancel"));
    if (picker_) picker_->SetDisabled(true);

    activeJobId_ = rt.InstallModel(modelId, [this, alive = uiAlive_, modelId](const InstallProgress& p) {
        OnUiThread([this, alive, modelId, p]() {
            if (!alive->load()) return;
            switch (p.state) {
                case InstallProgress::State::Done: {
                    activeJobId_.clear();
                    auto ready = onReady_;
                    PerformClose();
                    if (ready) ready(modelId);
                    break;
                }
                case InstallProgress::State::Failed:
                    activeJobId_.clear();
                    if (progressLabel_) {
                        progressLabel_->SetText(Tr("The download failed."));
                        progressLabel_->SetVisible(true);
                        progressLabel_->RequestRedraw();
                    }
                    // Why, where there is room for an address and a reason.
                    if (details_) { details_->SetText(p.error); details_->RequestRedraw(); }
                    if (progressBar_) progressBar_->SetVisible(false);
                    if (downloadButton_) downloadButton_->SetDisabled(false);
                    SetButtonTexts(Tr("Try again"), Tr("Not now"));
                    if (picker_) picker_->SetDisabled(false);
                    break;
                case InstallProgress::State::Cancelled:
                    activeJobId_.clear();
                    PerformClose();
                    break;
                default:
                    ShowProgress(p);
                    break;
            }
        });
    });
}

void UltraAILocalModelDialog::OnNotNow() {
    if (!activeJobId_.empty()) {
        LocalRuntime::Instance().Cancel(activeJobId_);   // the Cancelled event closes the dialog
        if (progressLabel_) progressLabel_->SetText(Tr("Cancelling…"));
        return;
    }
    PerformClose();
}

void UltraAILocalModelDialog::PerformClose() {
    uiAlive_->store(false);
    UltraCanvasModalDialog::PerformClose();
    // Let go of the object once this call has returned to the event loop.
    OnUiThread([]() { g_open.reset(); });
}

} // namespace UltraAI
