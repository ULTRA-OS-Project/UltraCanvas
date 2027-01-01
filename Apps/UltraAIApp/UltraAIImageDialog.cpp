// Apps/UltraAIApp/UltraAIImageDialog.cpp
// The Image Generation window (UltraAIImageDialog.h).
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraAI Module

#include "UltraAIImageDialog.h"

#include "UltraAIAppSettings.h"
#include "UltraAIDialogs.h"           // ApplyCredential
#include "UltraAILocalModelDialog.h"
#include "UltraAILocalRuntime.h"
#include "UltraAISettingsDialog.h"
#include "UltraAISettingsWidgets.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <thread>

namespace UltraAIApp {

using namespace UltraCanvas;
using namespace UltraAI;
using UltraCanvas::CSSLayout::AlignItems;
using UltraCanvas::CSSLayout::Dimension;

namespace {

constexpr int kRowHeight    = 28;
constexpr int kButtonHeight = 30;

// Every model here makes pictures whose sides are multiples of this.
constexpr int32_t kSizeStep = 16;
// The longer side a picture to change is read at: more than the models use.
constexpr int kSourceSide   = 2048;

constexpr const char* kLocalProvider = "local";

struct PictureSize { int32_t width, height; };
constexpr PictureSize kSizes[] = {
    {512, 512}, {768, 768}, {1024, 1024},
    {768, 512}, {1152, 768}, {1344, 768},
    {512, 768}, {768, 1152}, {768, 1344},
};
constexpr int kCounts[] = {1, 2, 3, 4, 6, 8};

std::string SizeText(int32_t width, int32_t height) {
    return std::to_string(width) + " × " + std::to_string(height);
}

std::string FileNameOf(const std::string& path) {
    return PathToUtf8(PathFromUtf8(path).filename());
}

std::string LowerExtensionOf(const std::string& path) {
    std::string e = PathToUtf8(PathFromUtf8(path).extension());
    if (!e.empty() && e.front() == '.') e.erase(0, 1);
    for (char& c : e) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return e;
}

// "0:45", "12:03"
std::string ClockText(std::chrono::steady_clock::duration time) {
    const long long seconds = std::chrono::duration_cast<std::chrono::seconds>(time).count();
    char text[32];
    std::snprintf(text, sizeof(text), "%lld:%02lld", seconds / 60, seconds % 60);
    return text;
}

// A whole number of 0 or more; nothing typed leaves `out` alone.
template <typename T>
bool ReadNumber(const std::shared_ptr<UltraCanvasTextInput>& input, std::optional<T>& out, uint64_t most) {
    const std::string text = input ? Trim(input->GetText()) : "";
    if (text.empty()) return true;
    if (text.size() > 19 || text.find_first_not_of("0123456789") != std::string::npos) return false;
    const uint64_t value = std::stoull(text);
    if (value > most) return false;
    out = static_cast<T>(value);
    return true;
}

// "1280x720", with any of x, X, × or * between.
bool ReadSize(const std::string& text, int32_t& width, int32_t& height) {
    std::string digits[2];
    int part = 0;
    bool between = false;
    for (char c : text) {
        if (c >= '0' && c <= '9') {
            if (between && !digits[0].empty() && part == 0) part = 1;
            between = false;
            digits[part] += c;
        } else if (part == 0 || c == ' ') {
            between = true;
        } else {
            return false;
        }
    }
    if (digits[0].empty() || digits[1].empty() || digits[0].size() > 5 || digits[1].size() > 5) return false;
    width  = std::stoi(digits[0]);
    height = std::stoi(digits[1]);
    return width > 0 && height > 0;
}

// The seconds a picture takes on a processor are minutes.
bool ThisComputerHasGraphicsCard() {
    return LocalRuntime::Instance().Hardware().LargestGpuMemoryBytes() > 0;
}

std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, int height, int gap) {
    auto row = std::make_shared<UltraCanvasContainer>(id);
    row->layout.SetFlexRow().SetFlexGap(gap).SetFlexAlignItems(AlignItems::Center);
    row->size.height = Dimension::Px(height);
    row->layoutItem.SetFlexShrink(0);
    return row;
}

std::shared_ptr<UltraCanvasButton> MakeDialogButton(const std::string& id, const std::string& text, int width,
                                                    int height, std::function<void()> onClick) {
    auto button = std::make_shared<UltraCanvasButton>(id, 0, 0, width, height);
    button->SetText(text);
    button->size.width = Dimension::Px(width);
    button->layoutItem.SetFlexShrink(0);
    button->onClick = std::move(onClick);
    return button;
}

// As wide as its text, in the type size of the buttons beside it.
std::shared_ptr<UltraCanvasLabel> MakeLabel(const std::string& id, const std::string& text) {
    return SettingsWidgets::MakeLabel(id, text, UltraCanvasLabel("size").GetStyle().fontStyle.fontSize);
}

std::shared_ptr<UltraCanvasDropdown> MakePicker(const std::string& id, int width) {
    auto picker = std::make_shared<UltraCanvasDropdown>(id, 0, 0, width, kRowHeight);
    picker->size.width  = Dimension::Px(width);
    picker->size.height = Dimension::Px(kRowHeight);
    picker->layoutItem.SetFlexShrink(0);
    return picker;
}

std::shared_ptr<UltraCanvasTextInput> MakeEntry(const std::string& id, int width, const std::string& placeholder) {
    auto input = std::make_shared<UltraCanvasTextInput>(id, 0, 0, width, 24);
    input->SetPlaceholder(placeholder);
    input->size.height = Dimension::Px(24);
    if (width > 0) {
        input->size.width = Dimension::Px(width);
        input->layoutItem.SetFlexShrink(0);
    } else {
        input->layoutItem.SetFlexGrow(1);
    }
    return input;
}

} // namespace

// ===== ONE RUN =====

bool UltraAIImageDialog::Run::IsCancelled() {
    std::lock_guard<std::mutex> lock(mutex);
    return cancelled;
}

void UltraAIImageDialog::Run::Cancel() {
    StreamHandle running;
    {
        std::lock_guard<std::mutex> lock(mutex);
        cancelled = true;
        running = handle;
    }
    if (running) running->Cancel();
}

void UltraAIImageDialog::Run::SetHandle(StreamHandle h) {
    bool stop = false;
    {
        std::lock_guard<std::mutex> lock(mutex);
        handle = h;
        stop = cancelled;
    }
    if (stop && h) h->Cancel();
}

// ===== THE WINDOW =====

UltraAIImageDialog::UltraAIImageDialog() = default;

UltraAIImageDialog::~UltraAIImageDialog() {
    uiAlive_->store(false);
    if (run_) run_->Cancel();
    if (runTimer_ != InvalidTimerId) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(runTimer_);
    }
}

void UltraAIImageDialog::CreateImageDialog() {
    DialogConfig cfg;
    cfg.title      = TrF("UltraAI — {0}", CapabilityTitle(AICapability::ImageGen));
    cfg.width      = kW;
    cfg.height     = kH;
    cfg.dialogType = DialogType::Custom;        // drop the icon/message chrome
    cfg.buttons    = DialogButtons::NoButtons;
    cfg.position   = DialogPosition::CenterParent;
    cfg.resizable  = true;
    CreateDialog(cfg);

    layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(AlignItems::Stretch);
    SetPadding(16);

    BuildTopRow();
    BuildPrompt();
    BuildOptionsRow();
    BuildSettingsPanel();
    BuildPictureArea();
    BuildActionRow();

    onWindowClosing = [this]() { return OnWindowClosing(); };

    RebuildPlaces();
    UpdateButtons();
}

void UltraAIImageDialog::BuildTopRow() {
    auto row = MakeRow("img-top", kButtonHeight, 8);
    placePicker_ = std::make_shared<UltraCanvasDropdown>("img-place", 0, 0, 0, kRowHeight);
    placePicker_->size.height = Dimension::Px(kRowHeight);
    placePicker_->layoutItem.SetFlexGrow(1);
    placePicker_->onSelectionChanged = [this](int, const DropdownItem&) { OnPlaceChanged(); };
    row->AddChild(placePicker_);

    panelButton_ = MakeDialogButton("img-panel-toggle", Tr("Show settings"), 150, kRowHeight,
                                    [this]() { OnToggleSettings(); });
    row->AddChild(panelButton_);
    row->AddChild(MakeDialogButton("img-settings", "⚙  " + Tr("Settings"), 130, kRowHeight,
                                   [this]() { OnOpenSettings(); }));
    AddChild(row);
}

void UltraAIImageDialog::BuildPrompt() {
    promptLabel_ = std::make_shared<UltraCanvasLabel>("img-prompt-label", 0, 0, 0, 18,
                                                      Tr("What should the picture show?"));
    promptLabel_->size.height = Dimension::Px(18);
    promptLabel_->layoutItem.SetFlexShrink(0);
    AddChild(promptLabel_);

    prompt_ = std::make_shared<UltraCanvasTextArea>("img-prompt", 0, 0, 0, 66);
    prompt_->SetEditingMode(TextAreaEditingMode::PlainText);
    prompt_->SetWordWrap(true);
    prompt_->SetPlaceholder(Tr("a mountain lake at sunset, oil painting"));
    prompt_->size.height = Dimension::Px(66);
    prompt_->layoutItem.SetFlexShrink(0);
    SettingsWidgets::FrameWithRule(prompt_);
    AddChild(prompt_);
}

void UltraAIImageDialog::BuildOptionsRow() {
    auto row = MakeRow("img-options", kButtonHeight, 8);

    row->AddChild(MakeLabel("img-size-label", Tr("Size")));
    sizePicker_ = MakePicker("img-size", 140);
    row->AddChild(sizePicker_);

    row->AddChild(MakeLabel("img-count-label", Tr("Pictures")));
    countPicker_ = MakePicker("img-count", 64);
    for (int count : kCounts) countPicker_->AddItem(std::to_string(count), std::to_string(count));
    countPicker_->SetSelectedIndex(0, false);
    row->AddChild(countPicker_);

    sourceButton_ = MakeDialogButton("img-source", Tr("Change a picture"), 170, kRowHeight,
                                     [this]() { OnPickSource(); });
    sourceButton_->SetTooltip(Tr("Choose a picture and describe what should change in it"));
    row->AddChild(sourceButton_);

    sourceLabel_ = MakeLabel("img-source-name", "");
    sourceLabel_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(sourceLabel_);

    sourceRemoveButton_ = MakeDialogButton("img-source-remove", Tr("Remove"), 110, kRowHeight,
                                           [this]() { OnRemoveSource(); });
    sourceRemoveButton_->SetVisible(false);
    row->AddChild(sourceRemoveButton_);
    AddChild(row);
    RebuildSizes();
}

void UltraAIImageDialog::BuildSettingsPanel() {
    panel_ = std::make_shared<UltraCanvasContainer>("img-panel");
    panel_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(AlignItems::Stretch);
    panel_->layoutItem.SetFlexShrink(0);

    auto first = MakeRow("img-panel-model", 26, 8);
    first->AddChild(MakeLabel("img-model-label", Tr("Model")));
    modelInput_ = MakeEntry("img-model", 0, Tr("default"));
    first->AddChild(modelInput_);
    first->AddChild(MakeLabel("img-other-size-label", Tr("Another size")));
    otherSizeInput_ = MakeEntry("img-other-size", 100, "1280x720");
    first->AddChild(otherSizeInput_);
    first->AddChild(MakeLabel("img-steps-label", Tr("Steps")));
    stepsInput_ = MakeEntry("img-steps", 70, Tr("default"));
    first->AddChild(stepsInput_);
    first->AddChild(MakeLabel("img-seed-label", Tr("Seed")));
    seedInput_ = MakeEntry("img-seed", 110, Tr("random"));
    seedInput_->SetTooltip(Tr("The same seed, description and size make the same picture again"));
    first->AddChild(seedInput_);
    panel_->AddChild(first);

    auto second = MakeRow("img-panel-cloud", 26, 8);
    second->AddChild(MakeLabel("img-key-label", Tr("API key (cloud services)")));
    keyInput_ = MakeEntry("img-key", 0, Tr("leave empty to keep the stored key"));
    second->AddChild(keyInput_);
    second->AddChild(MakeLabel("img-workflow-label", Tr("ComfyUI workflow file")));
    workflowInput_ = MakeEntry("img-workflow", 0, "workflow_api.json");
    second->AddChild(workflowInput_);
    panel_->AddChild(second);

    panel_->SetVisible(false);
    AddChild(panel_);
}

void UltraAIImageDialog::BuildPictureArea() {
    view_ = std::make_shared<UltraCanvasZoomPanImage>("img-view");
    view_->SetCanvasColor(SettingsWidgets::PageBackground());
    view_->SetPanKeptInView(true);
    view_->layoutItem.SetFlexGrow(1);
    // The viewer paints its whole place: the frame is of a box around it.
    auto frame = std::make_shared<UltraCanvasContainer>("img-view-frame");
    frame->layout.SetFlexColumn().SetFlexAlignItems(AlignItems::Stretch);
    frame->layoutItem.SetFlexGrow(1);
    SettingsWidgets::FrameWithRule(frame);
    frame->AddChild(view_);
    AddChild(frame);

    auto row = MakeRow("img-progress-row", 22, 10);
    progressBar_ = CreateGaugeDiagramElement("img-progress", 0, 0, 200, 10);
    progressBar_->SetMode(GaugeMode::LinearBar);
    progressBar_->SetOrientation(GaugeOrientation::Horizontal);
    progressBar_->SetMinValue(0.0);
    progressBar_->SetMaxValue(100.0);
    progressBar_->SetValue(0.0);
    progressBar_->SetTitle("");
    progressBar_->SetUnit("");
    progressBar_->size.width  = Dimension::Px(200);
    progressBar_->size.height = Dimension::Px(10);
    progressBar_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    progressBar_->SetVisible(false);
    row->AddChild(progressBar_);
    statusLabel_ = std::make_shared<UltraCanvasLabel>("img-status", 0, 0, 0, 20, "");
    statusLabel_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(statusLabel_);
    AddChild(row);
}

void UltraAIImageDialog::BuildActionRow() {
    auto row = MakeRow("img-actions", 34, 8);
    createButton_ = MakeDialogButton("img-create", Tr("Create"), 120, kButtonHeight, [this]() {
        if (run_) OnCancel();
        else OnCreate();
    });
    createButton_->SetThemeVariant(ButtonVariant::Primary);
    row->AddChild(createButton_);
    saveButton_ = MakeDialogButton("img-save", Tr("Save"), 110, kButtonHeight, [this]() { OnSave(); });
    row->AddChild(saveButton_);
    changeButton_ = MakeDialogButton("img-change", Tr("Change this picture"), 180, kButtonHeight, [this]() {
        if (shown_ >= made_.size()) return;
        SetSource(made_[shown_].image, Tr("the picture shown"));
    });
    row->AddChild(changeButton_);

    auto space = std::make_shared<UltraCanvasContainer>("img-actions-space");
    space->layoutItem.SetFlexGrow(1);
    row->AddChild(space);

    previousButton_ = MakeDialogButton("img-previous", "‹", 32, kButtonHeight, [this]() {
        if (shown_ > 0) Show(shown_ - 1);
    });
    previousButton_->SetTooltip(Tr("Previous"));
    row->AddChild(previousButton_);
    whichLabel_ = MakeLabel("img-which", "");
    row->AddChild(whichLabel_);
    nextButton_ = MakeDialogButton("img-next", "›", 32, kButtonHeight, [this]() {
        if (shown_ + 1 < made_.size()) Show(shown_ + 1);
    });
    nextButton_->SetTooltip(Tr("Next"));
    row->AddChild(nextButton_);

    row->AddChild(MakeDialogButton("img-close", Tr("Close"), 100, kButtonHeight,
                                   [this]() { CloseDialog(DialogResult::Close); }));
    AddChild(row);
}

// ===== WHERE IT IS MADE =====

void UltraAIImageDialog::RebuildPlaces(const std::string& selectEndpointId) {
    places_.clear();
    placePicker_->ClearItems();

    const std::vector<std::string> providers = ListImageGenProviders();
    const auto registered = [&providers](const std::string& id) {
        return std::find(providers.begin(), providers.end(), id) != providers.end();
    };
    const std::string usual = ResolvedDefaultProvider(AICapability::ImageGen);
    int select = -1;

    const auto add = [this](Place place, const std::string& text) {
        places_.push_back(std::move(place));
        placePicker_->AddItem(text);
        return static_cast<int>(places_.size()) - 1;
    };
    if (registered(kLocalProvider)) {
        const int index = add({kLocalProvider, std::nullopt}, Tr("On this computer"));
        if (usual == kLocalProvider) select = index;
    }
    for (const Endpoint& e : EndpointStore::Instance().ForCapability(AICapability::ImageGen)) {
        const int index = add({e.providerId, e}, (e.name.empty() ? e.id : e.name) + "   (" + e.providerId + ")");
        if (!selectEndpointId.empty() && e.id == selectEndpointId) select = index;
    }
    for (const std::string& id : providers) {
        if (id == kLocalProvider) continue;
        const int index = add({id, std::nullopt}, id);
        if (select < 0 && id == usual) select = index;
    }
    if (places_.empty()) return;
    placePicker_->SetSelectedIndex(std::max(0, select), false);
    OnPlaceChanged();
}

const UltraAIImageDialog::Place* UltraAIImageDialog::SelectedPlace() const {
    const int index = placePicker_ ? placePicker_->GetSelectedIndex() : -1;
    return index >= 0 && index < static_cast<int>(places_.size()) ? &places_[static_cast<size_t>(index)] : nullptr;
}

void UltraAIImageDialog::OnPlaceChanged() {
    SelectStartSize();
    const Place* place = SelectedPlace();
    if (run_) return;
    SetStatus(place && place->providerId == kLocalProvider && !ThisComputerHasGraphicsCard()
                  ? Tr("Without a graphics card a picture takes minutes; a small one is done sooner.")
                  : "");
}

void UltraAIImageDialog::OnOpenSettings() {
    const Place* place = SelectedPlace();
    const std::string selected = place && place->endpoint ? place->endpoint->id : "";
    auto dialog = std::make_shared<UltraAISettingsDialog>();
    dialog->CreateSettingsDialog(selected);
    dialog->ShowModal(this);
    RebuildPlaces(selected);
}

void UltraAIImageDialog::OnToggleSettings() {
    const bool show = !panel_->IsVisible();
    panel_->SetVisible(show);
    panelButton_->SetText(show ? Tr("Hide settings") : Tr("Show settings"));
    InvalidateLayout();
}

// ===== SIZE =====

void UltraAIImageDialog::RebuildSizes() {
    const int before = sizePicker_->GetSelectedIndex();
    const auto kept = before >= 0 && before < static_cast<int>(sizes_.size()) ? sizes_[static_cast<size_t>(before)]
                                                                             : std::pair<int32_t, int32_t>{0, 0};
    sizes_.assign(1, {0, 0});
    if (source_ && sourceWidth_ > 0 && sourceHeight_ > 0) {
        // The picture's own shape, with as many pixels as the square sizes.
        const double shape = static_cast<double>(sourceWidth_) / sourceHeight_;
        for (const int32_t side : {512, 768, 1024}) {
            const auto fit = [](double length) {
                return std::max(64, static_cast<int32_t>(std::lround(length / kSizeStep)) * kSizeStep);
            };
            sizes_.emplace_back(fit(side * std::sqrt(shape)), fit(side / std::sqrt(shape)));
        }
    } else {
        for (const PictureSize& s : kSizes) sizes_.emplace_back(s.width, s.height);
    }

    sizePicker_->ClearItems();
    int select = 0;
    double nearest = 0.0;
    for (size_t i = 0; i < sizes_.size(); ++i) {
        const auto [width, height] = sizes_[i];
        sizePicker_->AddItem(width ? SizeText(width, height) : Tr("Automatic"));
        if (!width || !kept.first) continue;
        const double ratio = static_cast<double>(width) * height / (static_cast<double>(kept.first) * kept.second);
        const double distance = std::abs(std::log(ratio));
        if (select == 0 || distance < nearest) { select = static_cast<int>(i); nearest = distance; }
    }
    sizePicker_->SetSelectedIndex(select, false);
}

// "Automatic" - the provider's own size - but for a picture made on this
// computer's processor: there the smallest is the one that is done soonest.
void UltraAIImageDialog::SelectStartSize() {
    const Place* place = SelectedPlace();
    const bool slow = place && place->providerId == kLocalProvider && !ThisComputerHasGraphicsCard();
    sizePicker_->SetSelectedIndex(slow ? 1 : 0, false);
}

// ===== THE PICTURE TO CHANGE =====

void UltraAIImageDialog::OnPickSource() {
    FileDialogOptions opts;
    opts.SetTitle(Tr("Choose the picture to change")).SetParentWindow(this);
    UltraCanvasFileLoader::AddPictureLoadTypes(opts);
    opts.AddFilter(Tr("All files"), "*");
    UltraCanvasFileLoader::OpenFileDialog(opts, [this, alive = uiAlive_](DialogResult result, const std::string& path) {
        if (!alive->load() || result != DialogResult::OK || path.empty()) return;
        SetStatus(TrF("Loading {0}…", FileNameOf(path)));
        struct Loaded { bool ok = false; FilePictureFile picture; std::string error; };
        auto loaded = std::make_shared<Loaded>();
        UltraCanvasFileLoader::LoadInBackground(
            [loaded, path]() {
                FilePictureFormats formats;
                formats.types = {"png"};       // what every engine and service reads
                formats.maxSide = kSourceSide;
                loaded->ok = UltraCanvasFileLoader::LoadPictureAs(path, formats, loaded->picture, loaded->error);
            },
            [this, alive, loaded, path]() {
                if (!alive->load()) return;
                if (!loaded->ok) { SetStatus(loaded->error); return; }
                MediaBlob picture;
                picture.bytes    = std::move(loaded->picture.bytes);
                picture.mimeType = loaded->picture.mimeType;
                picture.filename = loaded->picture.name;
                SetSource(std::move(picture), FileNameOf(path));
            });
    });
}

void UltraAIImageDialog::SetSource(MediaBlob picture, const std::string& name) {
    const std::shared_ptr<UCImage> image = UCImage::LoadFromMemory(picture.bytes);
    if (!image || !image->IsValid()) {
        SetStatus(Tr("The picture could not be read."));
        return;
    }
    sourceWidth_  = image->GetWidth();
    sourceHeight_ = image->GetHeight();
    source_ = std::move(picture);
    sourceLabel_->SetText(name);
    sourceRemoveButton_->SetVisible(true);
    promptLabel_->SetText(Tr("What should change in the picture?"));
    prompt_->SetPlaceholder(Tr("make it winter, with snow on the roofs"));
    prompt_->SetText("");
    RebuildSizes();
    if (!run_) {
        view_->SetImage(image);
        SetStatus("");
    }
    InvalidateLayout();
    prompt_->SetFocus(true);
}

void UltraAIImageDialog::OnRemoveSource() {
    source_.reset();
    sourceWidth_ = sourceHeight_ = 0;
    sourceLabel_->SetText("");
    sourceRemoveButton_->SetVisible(false);
    promptLabel_->SetText(Tr("What should the picture show?"));
    prompt_->SetPlaceholder(Tr("a mountain lake at sunset, oil painting"));
    RebuildSizes();
    if (!run_) {
        if (shown_ < made_.size()) Show(shown_);
        else view_->SetImage(nullptr);
    }
    InvalidateLayout();
}

// ===== MAKING ONE =====

bool UltraAIImageDialog::ReadForm(ImageGenRequest& request, ImageGenConfig& config, std::string& error) {
    const Place* place = SelectedPlace();
    if (!place) return false;

    request.prompt = Trim(prompt_->GetText());
    if (request.prompt.empty()) {
        error = source_ ? Tr("Describe what should change first.") : Tr("Describe the picture first.");
        prompt_->SetFocus(true);
        return false;
    }
    const int size = sizePicker_->GetSelectedIndex();
    if (size >= 0 && size < static_cast<int>(sizes_.size())) {
        request.width  = sizes_[static_cast<size_t>(size)].first;
        request.height = sizes_[static_cast<size_t>(size)].second;
    }
    const std::string otherSize = Trim(otherSizeInput_->GetText());
    if (!otherSize.empty() && !ReadSize(otherSize, request.width, request.height)) {
        error = TrF("{0} is not a size: type it as {1}.", otherSize, "1280x720");
        return false;
    }
    const int count = countPicker_->GetSelectedIndex();
    request.count = kCounts[count > 0 ? count : 0];
    if (!ReadNumber(stepsInput_, request.steps, 200)) {
        error = TrF("{0} must be a number from {1} to {2}.", Tr("Steps"), 1, 200);
        return false;
    }
    if (request.steps && *request.steps == 0) request.steps.reset();
    if (!ReadNumber(seedInput_, request.seed, 4294967295ull)) {
        error = TrF("{0} must be a number from {1} to {2}.", Tr("Seed"), 0, 4294967295ull);
        return false;
    }
    if (source_) {
        request.mode = ImageGenMode::ImageToImage;
        request.sourceImage = source_;
    }
    const std::string workflow = Trim(workflowInput_->GetText());
    if (!workflow.empty() && place->providerId == "comfyui") {
        const auto file = UltraCanvasFileLoader::LoadFile(workflow);
        if (!file.success) {
            error = TrF("Could not read {0}.", workflow);
            return false;
        }
        request.options["workflow"] = std::string(file.bytes.begin(), file.bytes.end());
    }

    if (place->endpoint) {
        config = ToTextLLMConfig(*place->endpoint);
    } else {
        config.providerId = place->providerId;
        if (!ApplyCredential(place->providerId, keyInput_, config, &error)) return false;
    }
    const std::string model = Trim(modelInput_->GetText());
    if (!model.empty()) config.defaultModel = model;
    return true;
}

void UltraAIImageDialog::OnCreate() {
    ImageGenRequest request;
    ImageGenConfig config;
    std::string error;
    if (!ReadForm(request, config, error)) {
        SetStatus(error);
        return;
    }
    StartRun(request, config);
}

void UltraAIImageDialog::StartRun(const ImageGenRequest& request, const ImageGenConfig& config) {
    auto run = std::make_shared<Run>();
    run_ = run;
    runStart_ = std::chrono::steady_clock::now();
    runState_ = Tr("Preparing…");
    progressBar_->SetValue(0.0);
    progressBar_->SetVisible(true);
    createButton_->SetText(Tr("Cancel"));
    UpdateButtons();
    UpdateRunStatus();
    InvalidateLayout();
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        runTimer_ = app->StartTimer(1000, true, [this, alive = uiAlive_](TimerId) {
            if (alive->load()) UpdateRunStatus();
        });
    }

    // The first picture on this computer also starts the engine, which
    // takes seconds: nothing of it on the UI thread.
    std::thread([this, alive = uiAlive_, run, request, config]() {
        const auto post = [this, alive, run](std::function<void()> task) {
            auto deliver = [this, alive, run, task = std::move(task)]() {
                if (alive->load() && run_ == run) task();   // else: the window, or this run, is gone
            };
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(std::move(deliver));
            else deliver();
        };

        Error error;
        std::unique_ptr<IImageGen> provider = CreateImageGen(config, &error);
        if (!provider) {
            if (error.IsOk()) error.code = ErrorCode::Unknown;
            post([this, error]() { OnRunEnded(error); });
            return;
        }
        auto ended = std::make_shared<std::atomic<bool>>(false);
        StreamHandle handle = provider->GenerateJob(request, [this, post, ended](const ImageJobEvent& event) {
            if (event.kind == ImageJobEventKind::Completed || event.kind == ImageJobEventKind::Error) {
                ended->store(true);
            }
            post([this, event]() { OnRunEvent(event); });
        });
        run->SetHandle(handle);
        // The provider lives until its work is over.
        while (handle && !handle->IsDone()) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (!ended->load()) {
            // Cancelled, in a provider that then says nothing more.
            Error silent;
            silent.code = ErrorCode::Cancelled;
            post([this, silent]() { OnRunEnded(silent); });
        }
    }).detach();
}

void UltraAIImageDialog::OnRunEvent(const ImageJobEvent& event) {
    switch (event.kind) {
        case ImageJobEventKind::Queued:
            break;
        case ImageJobEventKind::InProgress:
            progressBar_->SetValue(std::clamp(event.progress, 0.0, 1.0) * 100.0);
            // A step that ends after Cancel does not take its word back.
            if (event.totalSteps > 0 && !run_->IsCancelled()) runState_ = TrF("Step {0} of {1}", event.step, event.totalSteps);
            UpdateRunStatus();
            break;
        case ImageJobEventKind::PreviewImage:
            if (event.preview && event.preview->IsInline()) {
                const std::shared_ptr<UCImage> rough = UCImage::LoadFromMemory(event.preview->bytes);
                if (rough && rough->IsValid()) view_->SetImage(rough);
            }
            break;
        case ImageJobEventKind::Error:
            OnRunEnded(event.error);
            break;
        case ImageJobEventKind::Completed: {
            Error error = event.result ? event.result->error : Error{};
            const size_t before = made_.size();
            if (event.result) {
                for (const GeneratedImage& g : event.result->images) {
                    if (!g.image.IsInline()) continue;
                    const std::shared_ptr<UCImage> image = UCImage::LoadFromMemory(g.image.bytes);
                    if (!image || !image->IsValid()) continue;
                    made_.push_back({g.image, g.seed, image->GetWidth(), image->GetHeight(), ""});
                }
            }
            if (made_.size() > before) shown_ = before;
            else if (error.IsOk()) {
                error.code = ErrorCode::Unknown;
                error.message = Tr("No picture came back.");
            }
            OnRunEnded(error);
            break;
        }
    }
}

void UltraAIImageDialog::OnRunEnded(const Error& error) {
    const std::string time = ClockText(std::chrono::steady_clock::now() - runStart_);
    if (runTimer_ != InvalidTimerId) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(runTimer_);
        runTimer_ = InvalidTimerId;
    }
    run_.reset();
    progressBar_->SetVisible(false);
    createButton_->SetText(Tr("Create"));
    InvalidateLayout();

    // A rough preview left by a stopped run makes way for the last picture.
    if (shown_ < made_.size()) Show(shown_);
    else view_->SetImage(source_ ? UCImage::LoadFromMemory(source_->bytes) : nullptr);
    UpdateButtons();

    if (UltraAILocalModelDialog::NeedsInstall(error)) {
        SetStatus(error.message);
        const Place* place = SelectedPlace();
        const std::string wanted = Trim(modelInput_->GetText());
        UltraAILocalModelDialog::Show(
            this, CapabilityTitle(AICapability::ImageGen), RoutingCapabilityName(AICapability::ImageGen),
            !wanted.empty() || !place || !place->endpoint ? wanted : place->endpoint->defaultModel,
            [this, alive = uiAlive_](const std::string&) {
                if (alive->load()) OnCreate();
            });
        return;
    }
    if (error.code == ErrorCode::Cancelled) {
        SetStatus(Tr("Cancelled"));
    } else if (!error.IsOk()) {
        SetStatus(TrF("Error: {0}", error.message.empty() ? Tr("No picture came back.") : error.message));
    } else if (shown_ < made_.size()) {
        const Made& m = made_[shown_];
        SetStatus(TrF("Done in {0}: {1}, seed {2}", time, SizeText(m.width, m.height), m.seed));
    }
}

void UltraAIImageDialog::OnCancel() {
    if (!run_) return;
    runState_ = Tr("Cancelling…");
    UpdateRunStatus();
    run_->Cancel();
}

void UltraAIImageDialog::UpdateRunStatus() {
    if (run_) SetStatus(runState_ + "   " + ClockText(std::chrono::steady_clock::now() - runStart_));
}

// ===== THE PICTURES =====

void UltraAIImageDialog::Show(size_t index) {
    if (index >= made_.size()) return;
    shown_ = index;
    view_->SetImage(UCImage::LoadFromMemory(made_[index].image.bytes));
    if (!run_) {
        const Made& m = made_[index];
        SetStatus(SizeText(m.width, m.height) + ", " + TrF("seed {0}", m.seed) +
                  (m.savedPath.empty() ? "" : "   " + TrF("Saved as {0}", FileNameOf(m.savedPath))));
    }
    UpdateButtons();
}

void UltraAIImageDialog::UpdateButtons() {
    const bool have = shown_ < made_.size();
    saveButton_->SetDisabled(!have);
    changeButton_->SetDisabled(!have || run_);
    sourceButton_->SetDisabled(run_ != nullptr);
    sourceRemoveButton_->SetDisabled(run_ != nullptr);
    const bool several = made_.size() > 1;
    previousButton_->SetVisible(several);
    nextButton_->SetVisible(several);
    previousButton_->SetDisabled(shown_ == 0);
    nextButton_->SetDisabled(shown_ + 1 >= made_.size());
    whichLabel_->SetText(several ? std::to_string(shown_ + 1) + " / " + std::to_string(made_.size()) : "");
    InvalidateLayout();
}

void UltraAIImageDialog::OnSave() {
    if (shown_ >= made_.size()) return;
    const size_t index = shown_;
    const Made& m = made_[index];
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save as"))
        .SetParentWindow(this)
        .SetDefaultFileName("picture-" + std::to_string(m.seed) + ".png")
        .SetDefaultExtension("png")
        .SetImageSize(m.width, m.height)
        .SetPicturePixels(UltraCanvasFileLoader::PicturePixels(UCImage::LoadFromMemory(m.image.bytes)));
    UltraCanvasFileLoader::AddImageSaveTypes(opts);
    UltraCanvasFileLoader::SaveFileDialog(
        opts, [this, alive = uiAlive_, index](DialogResult result, const std::string& path, const FileSaveImageSize& size) {
            if (!alive->load() || result != DialogResult::OK || path.empty() || index >= made_.size()) return;
            std::string error;
            shown_ = index;
            if (!WritePicture(path, size, error)) {
                UltraCanvasAlert::Error(TrF("Could not save {0}", path) + "\n" + error, Tr("Save as"), nullptr, this);
                return;
            }
            made_[index].savedPath = path;
            Show(index);
        });
}

// The picture as the provider gave it - with its note that AI made it - when
// the type and the size are its own; else written by the framework.
bool UltraAIImageDialog::WritePicture(const std::string& path, const FileSaveImageSize& size, std::string& error) {
    const Made& m = made_[shown_];
    std::string type = LowerExtensionOf(path);
    if (type == "jpeg") type = "jpg";
    const std::string own = m.image.mimeType == "image/png" ? "png" : m.image.mimeType == "image/jpeg" ? "jpg" : "";
    if (size.IsOriginal() && type == own) return UltraCanvasFileLoader::SaveFile(path, m.image.bytes, error);

    const std::shared_ptr<UCImage> picture = UCImage::LoadFromMemory(m.image.bytes);
    UCImageSave::ImageExportOptions options;
    if (!picture || !picture->IsValid()) error = Tr("The picture could not be read.");
    else if (!UltraCanvasFileLoader::GetImageExportOptions(path, size, options)) error = TrF("This build cannot write .{0} pictures.", type);
    else error = picture->Save(path, options);
    return error.empty();
}

bool UltraAIImageDialog::OnWindowClosing() {
    const bool unsaved = std::any_of(made_.begin(), made_.end(), [](const Made& m) { return m.savedPath.empty(); });
    if (closeConfirmed_ || (!run_ && !unsaved)) return true;
    UltraCanvasAlert::Confirm(run_ ? Tr("A picture is still being made. Stop and close the window?")
                                   : Tr("There are pictures that are not saved. Close the window without them?"),
                              CapabilityTitle(AICapability::ImageGen),
                              [this, alive = uiAlive_, running = run_ != nullptr](bool confirmed) {
                                  if (!confirmed || !alive->load()) return;
                                  // Finished while the question stood: that
                                  // picture is asked about, not thrown away.
                                  closeConfirmed_ = !running || run_;
                                  CloseDialog(DialogResult::Close);
                              }, this);
    return false;
}

void UltraAIImageDialog::SetStatus(const std::string& text) {
    if (statusLabel_) statusLabel_->SetText(text);
}

} // namespace UltraAIApp
