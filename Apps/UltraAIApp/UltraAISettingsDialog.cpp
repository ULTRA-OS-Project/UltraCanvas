// Apps/UltraAIApp/UltraAISettingsDialog.cpp

#include "UltraAISettingsDialog.h"

#include "UltraCanvasContainer.h"
#include "UltraCanvasApplication.h"   // UltraCanvasApplicationBase::GetCurrent
#include "UltraCanvasThemeFollow.h"
#include "UltraAI.h"
#include "UltraLocalisation/UltraLocalisation.h"
#ifdef ULTRAAI_HAS_ULTRAVAULT
#include <UltraVault/UltraVault.h>
#endif

#include <algorithm>
#include <set>
#include <thread>
#include <utility>

namespace UltraAIApp {

using namespace UltraCanvas;
using namespace UltraAI;

namespace {
std::string NewEndpointLabel() { return "➕  " + Tr("New endpoint"); }
} // namespace

UltraAISettingsDialog::UltraAISettingsDialog() = default;

UltraAISettingsDialog::~UltraAISettingsDialog() {
    uiAlive_->store(false);
}

std::vector<std::string> UltraAISettingsDialog::AllKnownProviders() const {
    std::set<std::string> uniq;
    auto merge = [&](const std::vector<std::string>& v) {
        for (const auto& s : v) uniq.insert(s);
    };
    merge(ListTextLLMProviders());
    merge(ListEmbeddingsProviders());
    merge(ListSpeechToTextProviders());
    merge(ListTextToSpeechProviders());
    merge(ListTranslatorProviders());
    merge(ListImageGenProviders());
    merge(ListVisionAnalyzerProviders());
    merge(ListVideoGenProviders());
    merge(ListMusicGenProviders());
    merge(ListCodeAssistProviders());
    return {uniq.begin(), uniq.end()};
}

// Small helpers for building flex children. Keeping them local avoids leaking
// layout boilerplate into the header.
namespace {

using UltraCanvas::CSSLayout::Dimension;
using UltraCanvas::CSSLayout::AlignItems;

// As tall as its lines, and no lower than `h`: another language may need two.
std::shared_ptr<UltraCanvasLabel> FlexLabel(const std::string& id,
                                            const std::string& text, float h) {
    auto l = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, 0, text);
    l->SetWrap(TextWrap::WrapWord);
    l->size.height = Dimension::Auto();
    auto limits = l->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minHeight = Dimension::Px(h);
    l->boxConstraints = limits;
    l->layoutItem.SetFlexShrink(0);
    return l;
}

// A button as wide as its text, and no narrower than `minWidth`.
std::shared_ptr<UltraCanvasButton> FlexButton(const std::string& id, const std::string& text,
                                              float minWidth, float h) {
    auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, minWidth, h);
    b->SetText(text);
    b->size.width = Dimension::Auto();
    auto limits = b->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minWidth = Dimension::Px(minWidth);
    b->boxConstraints = limits;
    b->layoutItem.SetFlexShrink(0);
    return b;
}

// A "label above input" field group.
std::shared_ptr<UltraCanvasContainer> FieldColumn(
    const std::string& id, const std::string& label, const std::string& placeholder,
    std::shared_ptr<UltraCanvasTextInput>& out) {
    auto col = std::make_shared<UltraCanvasContainer>(id + "-grp");
    col->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    col->size.height = Dimension::Auto();
    col->layoutItem.SetFlexShrink(0);
    col->AddChild(FlexLabel(id + "-lbl", label, 18));
    out = std::make_shared<UltraCanvasTextInput>(id, 0, 0, 0, 28);
    out->SetPlaceholder(placeholder);
    out->size.height = Dimension::Px(28);
    col->AddChild(out);
    return col;
}

} // namespace

void UltraAISettingsDialog::CreateSettingsDialog(const std::string& selectEndpointId) {
    DialogConfig cfg;
    cfg.title      = Tr("UltraAI — Endpoints");
    cfg.width      = kW;
    cfg.height     = kH;
    cfg.dialogType = DialogType::Custom;        // drop the icon/message chrome
    cfg.buttons    = DialogButtons::NoButtons;  // we lay out our own footer
    cfg.position   = DialogPosition::CenterParent;
    cfg.resizable  = false;
    // Grow the dialog to fit its content (capped at the screen) so the editor
    // form never needs a scrollbar. The form is laid out for a fixed 780px
    // width, so pin the width and let only the height fit the content.
    cfg.autoResizeToContent = true;
    cfg.minWidth   = kW;
    cfg.maxWidth   = kW;
    CreateDialog(cfg);

    // The dialog itself is the root flex column.
    layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    SetPadding(16);

    // ===== Header =====
    AddChild(FlexLabel("set-title",
        Tr("Endpoints — one model can serve several modes"), 24));
    AddChild(FlexLabel("set-hint",
        Tr("Configure an endpoint once, then tick the modes it can serve."), 18));

    // ===== Endpoint picker row: dropdown (grows) + Delete =====
    auto pickRow = std::make_shared<UltraCanvasContainer>("set-pickrow");
    pickRow->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(AlignItems::Center);
    pickRow->size.height = Dimension::Px(30);
    pickRow->layoutItem.SetFlexShrink(0);

    endpointPicker_ = std::make_shared<UltraCanvasDropdown>("set-picker", 0, 0, 0, 28);
    endpointPicker_->size.height = Dimension::Px(28);
    endpointPicker_->layoutItem.SetFlexGrow(1);
    endpointPicker_->onSelectionChanged =
        [this](int, const DropdownItem&) { OnPickerChanged(); };
    pickRow->AddChild(endpointPicker_);

    auto deleteBtn = FlexButton("set-delete", Tr("Delete"), 110, 28);
    deleteBtn->onClick = [this]() { OnDelete(); };
    pickRow->AddChild(deleteBtn);
    AddChild(pickRow);

    // ===== Scrollable editor form (grows to fill; footer stays pinned) =====
    auto form = std::make_shared<UltraCanvasContainer>("set-form");
    form->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    form->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    // The dialog grows to show all of it; where the screen is too low for that,
    // and the texts of the language are long, the form scrolls.
    UltraCanvasThemeFollow::Style(form, "scroll", [](UltraCanvasContainer& c, const UltraCanvasTheme& theme) {
        ContainerStyle style = ContainerStyle::FromTheme(theme, c.GetContainerStyle());
        style.autoShowScrollbars          = true;
        style.autoShowVerticalScrollbar   = true;
        style.autoShowHorizontalScrollbar = false;
        c.SetContainerStyle(style);
    });

    form->AddChild(FieldColumn("set-name", Tr("Name"), Tr("e.g. My OpenAI account"),
                               nameInput_));

    // Provider row.
    auto provCol = std::make_shared<UltraCanvasContainer>("set-prov-grp");
    provCol->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    provCol->size.height = Dimension::Auto();
    provCol->layoutItem.SetFlexShrink(0);
    provCol->AddChild(FlexLabel("set-prov-lbl", Tr("Provider"), 18));
    providerDropdown_ = std::make_shared<UltraCanvasDropdown>("set-provider", 0, 0, 0, 28);
    providerDropdown_->size.height = Dimension::Px(28);
    for (const auto& p : AllKnownProviders()) providerDropdown_->AddItem(p);
    if (providerDropdown_->GetItemCount() > 0)
        providerDropdown_->SetSelectedIndex(0, false);
    provCol->AddChild(providerDropdown_);
    form->AddChild(provCol);

    form->AddChild(FlexLabel("set-localhint",
        Tr("Local server? Pick \"openai\", set Base URL http://127.0.0.1:8080, "
           "leave the key empty."), 16));

    form->AddChild(FieldColumn("set-baseurl", Tr("Base URL (optional, for self-hosted)"),
        Tr("https://... — leave empty for the provider default"), baseUrlInput_));
    // The key sits above the model/fetch row: fetching the server's model list
    // needs it, so it has to be filled in first.
    form->AddChild(FieldColumn("set-key",
        Tr("API key — cloud providers only; leave empty for local/self-hosted"),
        Tr("leave empty to keep the stored key"), keyInput_));
    form->AddChild(FieldColumn("set-model", Tr("Default model (id, GGUF path or checkpoint)"),
        Tr("provider default"), modelInput_));

    // Model discovery row: fetch the server's model list, then pick one (which
    // fills the model field above). Needs the Base URL and, usually, the key.
    {
        auto fetchRow = std::make_shared<UltraCanvasContainer>("set-fetch-row");
        fetchRow->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(AlignItems::Center);
        fetchRow->size.height = Dimension::Px(30);
        fetchRow->layoutItem.SetFlexShrink(0);

        auto fetchBtn = FlexButton("set-fetch", Tr("Fetch models"), 150, 28);
        fetchBtn->onClick = [this]() { OnFetchModels(); };
        fetchRow->AddChild(fetchBtn);

        modelDropdown_ = std::make_shared<UltraCanvasDropdown>("set-model-dd", 0, 0, 0, 28);
        modelDropdown_->size.height = Dimension::Px(28);
        modelDropdown_->layoutItem.SetFlexGrow(1);
        modelDropdown_->onSelectionChanged = [this](int, const DropdownItem& item) {
            if (modelInput_) modelInput_->SetText(item.value.empty() ? item.text : item.value);
        };
        fetchRow->AddChild(modelDropdown_);
        form->AddChild(fetchRow);
    }

    form->AddChild(FieldColumn("set-draft",
        Tr("Tokens drafted ahead — Ollama servers only (0 turns drafting off)"),
        Tr("automatic: 0 for Qwen4, otherwise the model's own setting"), draftInput_));

    // Mode checkboxes in a fixed two-column grid so the second column lines up
    // regardless of how wide each checkbox's label is (a flex row sized each
    // cell to its content, leaving the right column ragged).
    using namespace CSSLayout;
    form->AddChild(FlexLabel("set-modes-lbl", Tr("Modes this endpoint can serve"), 18));
    auto modesCol = std::make_shared<UltraCanvasContainer>("set-modes");
    const auto& caps = AllCapabilities();
    constexpr int kCols   = 2;
    constexpr int kRowH   = 24;
    constexpr int kRowGap = 4;
    const int rows = static_cast<int>((caps.size() + kCols - 1) / kCols);

    std::vector<GridTrackSize> colTracks(kCols, {GridTrackSizeKind::Fr, Dimension::Fr(1)});
    std::vector<GridTrackSize> rowTracks(
        static_cast<size_t>(std::max(0, rows)),
        {GridTrackSizeKind::Fixed, Dimension::Px(kRowH)});
    modesCol->layout.SetGrid()
                    .SetGridColumns(colTracks)
                    .SetGridRows(rowTracks)
                    .SetGridGap(kRowGap, 8)   // rowGap, columnGap
                    .SetGridJustifyItems(CSSLayout::JustifyItems::Stretch)
                    .SetGridAlignItems(CSSLayout::AlignItems::Stretch);
    modesCol->size.height =
        Dimension::Px(static_cast<float>(rows * kRowH + std::max(0, rows - 1) * kRowGap));
    modesCol->layoutItem.SetFlexShrink(0);

    for (size_t i = 0; i < caps.size(); ++i) {
        auto cb = std::make_shared<UltraCanvasCheckbox>(
            std::string("set-mode-") + caps[i].id, 0, 0, 0, 24, CapabilityTitle(caps[i].cap));
        cb->size.height = Dimension::Px(24);
        modeChecks_[caps[i].cap] = cb;
        modesCol->AddChild(cb);
        cb->layoutItem.SetGridRowColSimplified(
            static_cast<int>(i / kCols), static_cast<int>(i % kCols));
    }
    form->AddChild(modesCol);

    AddChild(form);

    // ===== Pinned footer: Save + status + Close =====
    auto footer = std::make_shared<UltraCanvasContainer>("set-footer");
    footer->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(AlignItems::Center);
    // As tall as the status beside the buttons, which may take two or three lines.
    footer->size.height = Dimension::Auto();
    auto footerLimits = footer->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    footerLimits.minHeight = Dimension::Px(34);
    footer->boxConstraints = footerLimits;
    footer->layoutItem.SetFlexShrink(0);

    auto saveBtn = FlexButton("set-save", Tr("Save endpoint"), 150, 30);
    saveBtn->onClick = [this]() { OnSave(); };
    footer->AddChild(saveBtn);

    statusLabel_ = std::make_shared<UltraCanvasLabel>("set-status", 0, 0, 0, 0, "");
    statusLabel_->SetWrap(TextWrap::WrapWord);
    statusLabel_->size.height = Dimension::Auto();
    statusLabel_->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
    statusLabel_->layoutItem.SetFlexBasis(Dimension::Px(0)).SetFlexGrow(1).SetFlexShrink(1);
    footer->AddChild(statusLabel_);

    auto closeBtn = FlexButton("set-close", Tr("Close"), 100, 30);
    closeBtn->onClick = [this]() { CloseDialog(DialogResult::Close); };
    footer->AddChild(closeBtn);
    AddChild(footer);

    // Populate the picker and load the requested endpoint (or the first one /
    // an empty editor when selectEndpointId is empty or unknown).
    RebuildEndpointPicker(selectEndpointId);
}

void UltraAISettingsDialog::RebuildEndpointPicker(const std::string& selectId) {
    if (!endpointPicker_) return;
    endpointPicker_->ClearItems();
    pickerIds_.clear();

    endpointPicker_->AddItem(NewEndpointLabel());
    pickerIds_.push_back("");   // index 0 => new

    int selectIndex = 0;
    const auto& all = EndpointStore::Instance().All();
    for (const auto& e : all) {
        const std::string label =
            (e.name.empty() ? e.id : e.name) + "   (" + e.providerId + ")";
        endpointPicker_->AddItem(label);
        pickerIds_.push_back(e.id);
        if (e.id == selectId) selectIndex = static_cast<int>(pickerIds_.size()) - 1;
    }

    endpointPicker_->SetSelectedIndex(selectIndex, /*runNotifications=*/false);
    const std::string& id = pickerIds_[selectIndex];
    LoadIntoEditor(id.empty() ? nullptr : EndpointStore::Instance().FindById(id));
}

void UltraAISettingsDialog::OnPickerChanged() {
    const int idx = endpointPicker_ ? endpointPicker_->GetSelectedIndex() : 0;
    if (idx < 0 || idx >= static_cast<int>(pickerIds_.size())) return;
    const std::string& id = pickerIds_[idx];
    LoadIntoEditor(id.empty() ? nullptr : EndpointStore::Instance().FindById(id));
}

void UltraAISettingsDialog::LoadIntoEditor(const Endpoint* e) {
    editingId_ = e ? e->id : "";

    if (nameInput_)    nameInput_->SetText(e ? e->name : "");
    if (baseUrlInput_) baseUrlInput_->SetText(e ? e->baseUrl : "");
    if (modelInput_)   modelInput_->SetText(e ? e->defaultModel : "");
    if (keyInput_)     keyInput_->SetText("");   // never surface stored keys
    if (draftInput_)   draftInput_->SetText(e ? DraftTokensText(e->draftTokens) : "");

    // Offer the endpoint's previously-fetched models without re-querying.
    fetchedModels_ = e ? e->models : std::vector<Endpoint::DiscoveredModel>{};
    PopulateModelDropdown();

    if (providerDropdown_ && e && !e->providerId.empty()) {
        for (int i = 0; i < providerDropdown_->GetItemCount(); ++i) {
            if (const auto* item = providerDropdown_->GetItem(i);
                item && item->text == e->providerId) {
                providerDropdown_->SetSelectedIndex(i, false);
                break;
            }
        }
    } else if (providerDropdown_ && providerDropdown_->GetItemCount() > 0) {
        providerDropdown_->SetSelectedIndex(0, false);
    }

    for (auto& [cap, cb] : modeChecks_) {
        cb->SetChecked(e ? e->Supports(cap) : false);
    }

    SetStatus(e ? std::string() : Tr("Editing a new endpoint — fill in the form and Save."));
}

void UltraAISettingsDialog::OnDelete() {
    if (editingId_.empty()) { SetStatus(Tr("Nothing to delete.")); return; }
    EndpointStore::Instance().Remove(editingId_);
    EndpointStore::Instance().Save();
    editingId_.clear();
    RebuildEndpointPicker("");
    SetStatus(Tr("Endpoint deleted."));
}

void UltraAISettingsDialog::OnSave() {
    const std::string name = nameInput_ ? nameInput_->GetText() : "";
    std::string provider;
    if (providerDropdown_) {
        if (const auto* item = providerDropdown_->GetSelectedItem()) provider = item->text;
    }

    if (provider.empty()) { SetStatus(Tr("Pick a provider first.")); return; }

    Endpoint e;
    auto& store = EndpointStore::Instance();
    if (!editingId_.empty()) {
        if (const auto* existing = store.FindById(editingId_)) e = *existing;
    }
    // Checked before anything is stored: the key goes into the vault below.
    if (draftInput_ && !ParseDraftTokens(draftInput_->GetText(), e.draftTokens)) {
        SetStatus(TrF("Tokens drafted ahead: a whole number from 0 to {0}, or empty.", kMaxDraftTokens));
        return;
    }
    if (e.id.empty()) e.id = store.MakeId(name.empty() ? provider : name);

    e.name         = name.empty() ? e.id : name;
    e.providerId   = provider;
    e.baseUrl      = baseUrlInput_ ? baseUrlInput_->GetText() : "";
    e.defaultModel = modelInput_ ? modelInput_->GetText() : "";
    e.models       = fetchedModels_;   // cache the discovered model list
    e.modes.clear();
    for (auto& [cap, cb] : modeChecks_) {
        if (cb->IsChecked()) e.modes.insert(cap);
    }

    // Store a freshly-typed API key in the vault, then blank the field.
    if (keyInput_ && !keyInput_->GetText().empty()) {
#ifdef ULTRAAI_HAS_ULTRAVAULT
        if (!UltraVault::IsAvailable()) UltraVault::Initialize();
        auto stored = UltraVault::Put(
            e.VaultRef(), UltraVault::SecretValue::FromString(keyInput_->GetText()));
        if (!stored.IsOk()) {
            SetStatus(TrF("Could not store the key: {0}", stored.message));
            return;
        }
#endif
        keyInput_->SetText("");
    }

    store.Upsert(e);
    if (!store.Save()) {
        SetStatus(TrF("Saved in memory, but writing {0} failed.", EndpointStore::ConfigPath()));
        return;
    }
    editingId_ = e.id;
    RebuildEndpointPicker(e.id);
    SetStatus(TrF("Saved \"{0}\".", e.name));
}

void UltraAISettingsDialog::OnFetchModels() {
    if (fetching_) return;

    const std::string baseUrl = baseUrlInput_ ? baseUrlInput_->GetText() : "";
    if (baseUrl.empty()) {
        SetStatus(Tr("Set a Base URL first (e.g. https://ai.ultraos.eu)."));
        return;
    }

    // Resolve the key: a freshly-typed one wins; otherwise the stored key of
    // the endpoint being edited (a new, unsaved endpoint has none yet).
    std::string key = keyInput_ ? keyInput_->GetText() : "";
#ifdef ULTRAAI_HAS_ULTRAVAULT
    if (key.empty() && !editingId_.empty()) {
        if (const auto* e = EndpointStore::Instance().FindById(editingId_)) {
            if (!UltraVault::IsAvailable()) UltraVault::Initialize();
            UltraVault::SecretValue sv;
            if (UltraVault::Get(e->VaultRef(), sv).IsOk()) key = sv.AsString();
        }
    }
#endif

    fetching_ = true;
    SetStatus(TrF("Fetching models from {0}…", baseUrl));

    // Off the UI thread: a reachable server answers in well under a second, an
    // unreachable one blocks to the timeout — either way the window stays live.
    std::thread worker([this, alive = uiAlive_, baseUrl, key]() {
        ModelInfoFetch res = FetchModelInfo(baseUrl, key);
        auto deliver = [this, alive, res]() {
            if (!alive->load()) return;    // the dialog is gone
            fetching_ = false;
            if (!res.ok) {
                SetStatus(res.error.empty() ? Tr("Fetch failed.") : res.error);
                return;
            }
            fetchedModels_ = res.models;
            PopulateModelDropdown();
            SetStatus(TrN("Found {n} model — pick it to set the model field.",
                          "Found {n} models — pick one to set the model field.",
                          static_cast<long long>(res.models.size())));
        };
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (app) app->PostToUIThread(std::move(deliver));
        else deliver();
    });
    worker.detach();
}

void UltraAISettingsDialog::PopulateModelDropdown() {
    if (!modelDropdown_) return;
    modelDropdown_->ClearItems();
    for (const auto& m : fetchedModels_) {
        const std::string label = m.task.empty() ? m.name : (m.name + "  — " + m.task);
        modelDropdown_->AddItem(label, m.name);   // value = the model_name
    }
    // Reflect the model field as the selected row when it names a listed model.
    const std::string cur = modelInput_ ? modelInput_->GetText() : "";
    for (size_t i = 0; i < fetchedModels_.size(); ++i) {
        if (fetchedModels_[i].name == cur) {
            modelDropdown_->SetSelectedIndex(static_cast<int>(i), false);
            break;
        }
    }
}

void UltraAISettingsDialog::SetStatus(const std::string& text) {
    if (!statusLabel_) return;
    statusLabel_->SetText(text);
    statusLabel_->SetTooltip(text);   // whole, where a low screen leaves the message too little room
}

} // namespace UltraAIApp
