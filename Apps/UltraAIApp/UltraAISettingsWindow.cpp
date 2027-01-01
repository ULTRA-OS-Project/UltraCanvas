// Apps/UltraAIApp/UltraAISettingsWindow.cpp
// UltraAI settings window: settings-page tree on the left, the selected page
// on the right — the layout, type scale and page skeleton of UltraFiler's
// settings window, so the two applications are set up the same way.
//
// Every page is built the same way (MakePage): a bold title, a one-line
// caption, the controls, and at the foot of the page, in its own tinted
// block, the notes that explain the setting. A page's "Restore defaults"
// button sits at the left end of the bottom bar, opposite Close. A page
// taller than the window scrolls, vertically, as UOS-Settings' pages do.
// Version: 0.8.0 - the endpoint editor sets how far an Ollama server drafts ahead
//                  (Endpoint::draftTokens)
// Version: 0.7.2 - the services' names (Default providers, the endpoint editor's
//                  modes) are translated: CapabilityTitle
// Version: 0.7.1 - the dark look: the window, the tree, the page area and every
//                  page take the theme's roles and follow a theme change, where they kept
//                  a light look's fixed colours (white pages, a light tree under light text)
// Version: 0.7.0 - Services > Colibri: colibri's setup and server, Start / Stop, an
//                  endpoint for it (UltraAIColibriPage); "colibri" in the endpoint
//                  editor's Fetch models
// Version: 0.6.0 - Display > Theme: System, Light or Dark for UltraAI alone (MakeAppLookPage)
// Version: 0.5.0 - every page scrolls when it is taller than the window (the
//                  Local models page lost its notes under the bottom bar); the
//                  Endpoints form keeps to its width (its status wraps)
// Version: 0.4.0 - Services > Proxy: the proxy the cloud providers are reached through,
//                  shared by every ULTRA OS application (MakeProxySettingsPage)
// Version: 0.3.0 - the Model topics page
// Version: 0.2.0 - the Local models page; the local provider's models in the endpoint editor
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "UltraAISettingsWindow.h"

#include "UltraAI.h"
#include "UltraAILocalRuntime.h"
#include "UltraAIAppSettings.h"
#include "UltraAIColibriPage.h"
#include "UltraAIPoolPages.h"
#include "UltraAILocalModelsPage.h"
#include "UltraAITopicsPage.h"
#include "UltraAISettingsWidgets.h"

#include "UltraCanvasApplication.h"   // UltraCanvasApplicationBase::GetCurrent
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasProxySettingsDialog.h"   // the shared Proxy page
#include "UltraCanvasAppLookChoice.h"         // the shared Theme page
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifdef ULTRAAI_HAS_ULTRAVAULT
#include <UltraVault/UltraVault.h>
#endif

#include <atomic>
#include <algorithm>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace UltraAIApp {

using namespace UltraCanvas;
using namespace UltraAI;

namespace {

    using namespace SettingsWidgets;

    // Default providers page: one row per service.
    constexpr int kServiceLabelWidth = 130;
    constexpr int kProviderWidth     = 210;
    constexpr int kResolvedWidth     = 130;


    // Page ids double as tree node ids.
    constexpr const char* kPageServices         = "services";
    constexpr const char* kPageDefaultProviders = "services/default-providers";
    constexpr const char* kPageLocalAndCloud    = "services/local-and-cloud";
    constexpr const char* kPageLocalModels      = "services/local-models";
    constexpr const char* kPageTopics           = "services/topics";
    constexpr const char* kPageColibri          = "services/colibri";
    constexpr const char* kPageProxy            = "services/proxy";
    constexpr const char* kPagePool             = "pool";
    constexpr const char* kPagePoolShare        = "pool/share";
    constexpr const char* kPagePoolMap          = "pool/map";
    constexpr const char* kPageAccounts         = "accounts";
    constexpr const char* kPageEndpointEditor   = "accounts/editor";
    constexpr const char* kPageDisplay          = "display";
    constexpr const char* kPageTheme            = "display/theme";
    constexpr const char* kPageStart            = "start";

    // Tree node ids for the Accounts > endpoint list. "New endpoint" is the
    // first child; each configured endpoint is kNodeEndpointPrefix + its id.
    constexpr const char* kNodeNewEndpoint      = "accounts/new";
    constexpr const char* kNodeEndpointPrefix   = "accounts/ep/";

    struct PageReset {
        std::string           label;
        int                   width = 170;
        std::function<void()> action;
    };

    // One service row on the Default providers page.
    struct ServiceRow {
        AICapability                          cap;
        std::shared_ptr<UltraCanvasDropdown>  dropdown;
        std::vector<std::string>              providerIds;   // [0] = automatic ("")
        std::shared_ptr<UltraCanvasLabel>     resolved;
    };

    // The one open settings window (or the last closed one, until reopened).
    struct DialogState {
        std::shared_ptr<UltraCanvasWindow>    window;
        bool                                  closed = false;
        std::shared_ptr<UltraCanvasTreeView>  tree;
        std::shared_ptr<UltraCanvasContainer> pageArea;
        std::map<std::string, std::shared_ptr<UltraCanvasContainer>> pages;
        std::map<std::string, PageReset>      resets;
        std::shared_ptr<UltraCanvasButton>    restoreButton;
        std::string                           shownPage;

        std::vector<ServiceRow>               serviceRows;
        std::shared_ptr<UltraCanvasCheckbox>  cloudFallbackBox;
        std::shared_ptr<UltraAILocalModelsPage> localModels;
        std::shared_ptr<UltraAITopicsPage>      topics;
        std::shared_ptr<UltraAIColibriPage>     colibri;
        std::shared_ptr<UltraAIPoolSharePage>   poolShare;
        std::shared_ptr<UltraAIPoolMapPage>     poolMap;

        // Inline endpoint editor (the one reusable "accounts/editor" page).
        std::shared_ptr<UltraCanvasTextInput> epName;
        std::shared_ptr<UltraCanvasDropdown>  epProvider;
        std::shared_ptr<UltraCanvasTextInput> epBaseUrl;
        std::shared_ptr<UltraCanvasTextInput> epModel;
        std::shared_ptr<UltraCanvasDropdown>  epModelDropdown;
        std::shared_ptr<UltraCanvasTextInput> epKey;
        std::shared_ptr<UltraCanvasTextInput> epDraft;
        std::map<AICapability, std::shared_ptr<UltraCanvasCheckbox>> epModes;
        std::shared_ptr<UltraCanvasLabel>     epStatus;
        std::string                           epEditingId;   // "" => New endpoint
        std::vector<Endpoint::DiscoveredModel> epModels;     // last fetch / loaded
        bool                                  epFetching = false;
        bool                                  rebuildingNodes = false;
        // False once the window has closed: a late /v1/model/info delivery then
        // becomes a no-op instead of touching torn-down widgets.
        std::shared_ptr<std::atomic<bool>>    alive =
            std::make_shared<std::atomic<bool>>(true);
    };

    std::shared_ptr<DialogState> g_dialog;

    // Inline endpoint editor helpers (defined further down).
    void LoadEndpointIntoEditor(DialogState* d, const Endpoint* e);
    void SaveEndpoint(DialogState* d);
    void DeleteEndpoint(DialogState* d);
    void RebuildEndpointNodes(DialogState* d, const std::string& selectNodeId);
    void OnFetchModels(DialogState* d);
    void PopulateModelDropdown(DialogState* d);

    // Union of every capability's registered providers, de-duplicated and
    // sorted — the choices for the editor's Provider dropdown.
    std::vector<std::string> AllKnownProviders() {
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

    // ===== APPLYING =====

    // Hand the settings to UltraAI's routing, save them, and bring the
    // "resolves to" column up to date — a change on one page can move what
    // "Automatic" resolves to on the other.
    // The "resolves to" column: the provider, green when it runs here and
    // amber when it is a cloud service. Painted again on a theme change.
    void PaintResolvedColumn(DialogState* d) {
        for (auto& row : d->serviceRows) {
            if (!row.resolved) continue;
            const std::string resolved = ResolvedDefaultProvider(row.cap);
            if (resolved.empty()) {
                row.resolved->SetText(Tr("→ nothing available"));
                row.resolved->SetTextColor(NoteTextColor());
                continue;
            }
            const std::string kind = ProviderKind(resolved);
            row.resolved->SetText("→ " + resolved);
            row.resolved->SetTextColor(kind == "local" ? LocalColor()
                                     : kind == "cloud" ? CloudColor()
                                                       : NoteTextColor());
        }
    }

    void ApplyAndSave(DialogState* d) {
        auto& settings = UltraAIAppSettings::Instance();
        settings.Apply();
        settings.Save();
        PaintResolvedColumn(d);
    }

    // Put the Default providers page's choices back in step with the
    // settings, after another page changed them (Services > Colibri).
    void SyncDefaultProviderRows(DialogState* d) {
        const auto& settings = UltraAIAppSettings::Instance();
        for (auto& row : d->serviceRows) {
            if (!row.dropdown) continue;
            const std::string chosen = settings.DefaultProviderFor(row.cap);
            for (size_t i = 0; i < row.providerIds.size(); ++i) {
                if (row.providerIds[i] == chosen) {
                    row.dropdown->SetSelectedIndex(static_cast<int>(i), /*runNotifications=*/false);
                    break;
                }
            }
        }
        ApplyAndSave(d);
    }

    // ===== PAGES =====

    std::shared_ptr<UltraCanvasContainer> BuildDefaultProvidersPage(DialogState* d) {
        PageParts parts = MakePage("uai-set-page-defaults", Tr("Default providers"),
                Tr("Which provider each service uses when a dialog is left on "
                "\"(default route)\":"));

        auto& settings = UltraAIAppSettings::Instance();
        for (const auto& info : AllCapabilities()) {
            ServiceRow row;
            row.cap = info.cap;
            const std::string idBase = std::string("uai-set-def-") + info.id;

            auto line = std::make_shared<UltraCanvasContainer>(idBase + "-row");
            line->layout.SetFlexRow().SetFlexGap(8)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Center);
            line->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            line->size.width  = CSSLayout::Dimension::Px(kTextWidth);
            line->size.height = CSSLayout::Dimension::Px(28);

            auto name = MakeLabel(idBase + "-lbl", CapabilityTitle(info.cap));
            name->size.width = CSSLayout::Dimension::Px(kServiceLabelWidth);
            line->AddChild(name);

            row.dropdown = std::make_shared<UltraCanvasDropdown>(
                idBase + "-dd", 0, 0, kProviderWidth, 26);
            row.dropdown->size.width  = CSSLayout::Dimension::Px(kProviderWidth);
            row.dropdown->size.height = CSSLayout::Dimension::Px(26);
            row.dropdown->layoutItem.SetFlexGrow(0).SetFlexShrink(0);

            row.dropdown->AddItem(Tr("Automatic — local first"));
            row.providerIds.push_back("");
            const std::string chosen = settings.DefaultProviderFor(info.cap);
            int selected = 0;
            for (const std::string& id : ProvidersFor(info.cap)) {
                row.dropdown->AddItem(id + "   (" + ProviderKind(id) + ")");
                row.providerIds.push_back(id);
                if (id == chosen) selected = static_cast<int>(row.providerIds.size()) - 1;
            }
            // A saved choice this build no longer has stays listed, so the
            // window shows what is stored instead of silently "Automatic".
            if (!chosen.empty() && selected == 0) {
                row.dropdown->AddItem(TrF("{0}   (not in this build)", chosen));
                row.providerIds.push_back(chosen);
                selected = static_cast<int>(row.providerIds.size()) - 1;
            }
            row.dropdown->SetSelectedIndex(selected, /*runNotifications=*/false);
            line->AddChild(row.dropdown);

            row.resolved = MakeLabel(idBase + "-resolved", "", kNoteFontSize);
            row.resolved->size.width = CSSLayout::Dimension::Px(kResolvedWidth);
            line->AddChild(row.resolved);

            const size_t index = d->serviceRows.size();
            row.dropdown->onSelectionChanged = [d, index](int selectedIndex,
                                                          const DropdownItem&) {
                if (index >= d->serviceRows.size()) return;
                ServiceRow& r = d->serviceRows[index];
                if (selectedIndex < 0 ||
                    selectedIndex >= static_cast<int>(r.providerIds.size())) {
                    return;
                }
                UltraAIAppSettings::Instance().SetDefaultProviderFor(
                    r.cap, r.providerIds[static_cast<size_t>(selectedIndex)]);
                ApplyAndSave(d);
            };

            parts.body->AddChild(line);
            d->serviceRows.push_back(std::move(row));
        }

        AddNote(parts, "uai-set-def-note1",
                Tr("Automatic uses a provider that runs on this computer — the "
                "local runtime's downloaded engine (\"local\", see Local "
                "models), llama.cpp or an Ollama / vLLM server for chat, "
                "ComfyUI for images, and so on — and the built-in test double "
                "where nothing local is available. The column on the right "
                "shows what Automatic resolves to right now."));
        AddNote(parts, "uai-set-def-note2",
                Tr("Picking a cloud provider here is a deliberate choice: it is "
                "used even while cloud fallback is off (Services > Local & "
                "cloud), and its usage may be charged."));

        d->resets[kPageDefaultProviders] = {Tr("Restore defaults"), 150, [d]() {
            UltraAIAppSettings::Instance().defaultProviders.clear();
            for (auto& row : d->serviceRows) {
                if (row.dropdown) row.dropdown->SetSelectedIndex(0, false);
            }
            ApplyAndSave(d);
        }};
        return parts.page;
    }

    std::shared_ptr<UltraCanvasContainer> BuildLocalAndCloudPage(DialogState* d) {
        PageParts parts = MakePage("uai-set-page-cloud", Tr("Local & cloud"),
                Tr("What the default route may use when no local provider is "
                "available:"));

        d->cloudFallbackBox = MakeCheckbox("uai-set-cloud-fallback",
                Tr("Fall back to cloud services when nothing local is available"),
                kTextWidth, UltraAIAppSettings::Instance().allowCloudFallback,
                [d](bool on) {
                    UltraAIAppSettings::Instance().allowCloudFallback = on;
                    ApplyAndSave(d);
                });
        parts.body->AddChild(d->cloudFallbackBox);

        AddNote(parts, "uai-set-cloud-note1",
                Tr("Off (the default): a service runs on this computer when a "
                "local provider can serve it — chat and embeddings through the "
                "models on the Local models page, the rest through a program "
                "you run — and the test double otherwise. A cloud service — "
                "ElevenLabs, OpenAI, Anthropic, MiniMax, ... — is only used "
                "when it is chosen: in a service dialog, on the Default "
                "providers page, or through an endpoint."));
        AddNote(parts, "uai-set-cloud-note2",
                Tr("On: a service with no local provider uses the first cloud "
                "provider that is set up, instead of the test double. Cloud "
                "services send your input over the internet and may charge "
                "for it."));
        AddNote(parts, "uai-set-cloud-note3",
                Tr("Deployments can also turn this on with the environment "
                "variable ULTRAAI_ALLOW_CLOUD_FALLBACK=1."));

        d->resets[kPageLocalAndCloud] = {Tr("Restore default"), 150, [d]() {
            UltraAIAppSettings::Instance().allowCloudFallback = false;
            if (d->cloudFallbackBox) d->cloudFallbackBox->SetChecked(false);
            ApplyAndSave(d);
        }};
        return parts.page;
    }

    // Fill the editor widgets from `e` (nullptr => an empty "New endpoint"
    // form). The API key is never surfaced — the field always starts blank.
    void LoadEndpointIntoEditor(DialogState* d, const Endpoint* e) {
        d->epEditingId = e ? e->id : "";

        if (d->epName)    d->epName->SetText(e ? e->name : "");
        if (d->epBaseUrl) d->epBaseUrl->SetText(e ? e->baseUrl : "");
        if (d->epModel)   d->epModel->SetText(e ? e->defaultModel : "");
        if (d->epKey)     d->epKey->SetText("");
        if (d->epDraft)   d->epDraft->SetText(e ? DraftTokensText(e->draftTokens) : "");

        // Offer the endpoint's previously-fetched models without re-querying.
        d->epModels = e ? e->models : std::vector<Endpoint::DiscoveredModel>{};
        PopulateModelDropdown(d);

        if (d->epProvider && e && !e->providerId.empty()) {
            for (int i = 0; i < d->epProvider->GetItemCount(); ++i) {
                if (const auto* item = d->epProvider->GetItem(i);
                    item && item->text == e->providerId) {
                    d->epProvider->SetSelectedIndex(i, false);
                    break;
                }
            }
        } else if (d->epProvider && d->epProvider->GetItemCount() > 0) {
            d->epProvider->SetSelectedIndex(0, false);
        }

        for (auto& [cap, cb] : d->epModes) {
            cb->SetChecked(e ? e->Supports(cap) : false);
        }

        if (d->epStatus) {
            d->epStatus->SetText(
                e ? std::string() : Tr("Editing a new endpoint — fill in the form and Save."));
        }
    }

    std::shared_ptr<UltraCanvasContainer> BuildEndpointEditorPage(DialogState* d) {
        PageParts parts = MakePage("uai-set-page-endpoint-editor", Tr("Endpoints"),
                Tr("Providers set up once — base URL, default model, API key — "
                "and the services each one may serve:"));

        // The form is a fixed-width column so its inputs line up like the
        // controls on the sibling pages.
        auto form = std::make_shared<UltraCanvasContainer>("uai-ep-form");
        form->layout.SetFlexColumn().SetFlexGap(8)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        form->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        form->size.width = CSSLayout::Dimension::Px(kTextWidth);

        form->AddChild(MakeField("uai-ep-name", Tr("Name"), Tr("e.g. My OpenAI account"),
                                 d->epName));

        // Provider.
        auto provCol = std::make_shared<UltraCanvasContainer>("uai-ep-prov-grp");
        provCol->layout.SetFlexColumn().SetFlexGap(4)
                       .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        provCol->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        provCol->size.height = CSSLayout::Dimension::Px(50);
        auto provLbl = MakeLabel("uai-ep-prov-lbl", Tr("Provider"));
        provLbl->size.height = CSSLayout::Dimension::Px(18);
        provCol->AddChild(provLbl);
        d->epProvider = std::make_shared<UltraCanvasDropdown>("uai-ep-provider",
                                                              0, 0, 0, 28);
        d->epProvider->size.height = CSSLayout::Dimension::Px(28);
        d->epProvider->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        for (const auto& p : AllKnownProviders()) d->epProvider->AddItem(p);
        if (d->epProvider->GetItemCount() > 0)
            d->epProvider->SetSelectedIndex(0, false);
        provCol->AddChild(d->epProvider);
        form->AddChild(provCol);

        form->AddChild(MakeText("uai-ep-localhint",
            Tr("A model on this computer? Pick \"local\" and Fetch models; no URL, "
            "no key. A server you run (Ollama, llama.cpp)? Pick \"openai\", set "
            "Base URL http://127.0.0.1:8080, leave the key empty."),
            kTextWidth, kNoteFontSize, NoteTextColor()));

        form->AddChild(MakeField("uai-ep-baseurl",
            Tr("Base URL (optional, for self-hosted)"),
            Tr("https://... — leave empty for the provider default"), d->epBaseUrl));
        // The key sits above the model/fetch row: fetching the server's model
        // list needs it, so it has to be filled in first.
        form->AddChild(MakeField("uai-ep-key",
            Tr("API key — cloud providers only; leave empty for local/self-hosted"),
            Tr("leave empty to keep the stored key"), d->epKey));
        form->AddChild(MakeField("uai-ep-model",
            Tr("Default model (id, GGUF path or checkpoint)"),
            Tr("provider default"), d->epModel));

        // Model discovery: fetch the server's model list, then pick one (which
        // fills the model field above). Needs the Base URL and, usually, a key.
        {
            auto fetchRow = std::make_shared<UltraCanvasContainer>("uai-ep-fetch-row");
            fetchRow->layout.SetFlexRow().SetFlexGap(8)
                           .SetFlexAlignItems(CSSLayout::AlignItems::Center);
            fetchRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            fetchRow->size.height = CSSLayout::Dimension::Px(30);
            fetchRow->AddChild(MakeButton("uai-ep-fetch", Tr("Fetch models"), 150,
                                          [d]() { OnFetchModels(d); }));
            d->epModelDropdown = std::make_shared<UltraCanvasDropdown>(
                "uai-ep-model-dd", 0, 0, 0, 28);
            d->epModelDropdown->size.height = CSSLayout::Dimension::Px(28);
            d->epModelDropdown->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            d->epModelDropdown->onSelectionChanged =
                [d](int, const DropdownItem& item) {
                    if (d->epModel)
                        d->epModel->SetText(item.value.empty() ? item.text : item.value);
                };
            fetchRow->AddChild(d->epModelDropdown);
            form->AddChild(fetchRow);
        }

        form->AddChild(MakeField("uai-ep-draft",
            Tr("Tokens drafted ahead — Ollama servers only (0 turns drafting off)"),
            Tr("automatic: 0 for Qwen4, otherwise the model's own setting"), d->epDraft));

        // Mode checkboxes in a fixed two-column grid (as the former dialog).
        form->AddChild(MakeLabel("uai-ep-modes-lbl",
                                 Tr("Modes this endpoint can serve")));
        auto modesCol = std::make_shared<UltraCanvasContainer>("uai-ep-modes");
        const auto& caps = AllCapabilities();
        constexpr int kCols   = 2;
        constexpr int kRowH   = 24;
        constexpr int kRowGap = 4;
        const int rows = static_cast<int>((caps.size() + kCols - 1) / kCols);
        {
            using namespace CSSLayout;
            std::vector<GridTrackSize> colTracks(
                kCols, {GridTrackSizeKind::Fr, Dimension::Fr(1)});
            std::vector<GridTrackSize> rowTracks(
                static_cast<size_t>(std::max(0, rows)),
                {GridTrackSizeKind::Fixed, Dimension::Px(kRowH)});
            modesCol->layout.SetGrid()
                            .SetGridColumns(colTracks)
                            .SetGridRows(rowTracks)
                            .SetGridGap(kRowGap, 8)   // rowGap, columnGap
                            .SetGridJustifyItems(JustifyItems::Stretch)
                            .SetGridAlignItems(AlignItems::Stretch);
        }
        modesCol->size.height = CSSLayout::Dimension::Px(
            static_cast<float>(rows * kRowH + std::max(0, rows - 1) * kRowGap));
        modesCol->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        for (size_t i = 0; i < caps.size(); ++i) {
            auto cb = std::make_shared<UltraCanvasCheckbox>(
                std::string("uai-ep-mode-") + caps[i].id, 0, 0, 0, 24,
                CapabilityTitle(caps[i].cap));
            StyleCheckbox(cb);
            cb->size.height = CSSLayout::Dimension::Px(24);
            d->epModes[caps[i].cap] = cb;
            modesCol->AddChild(cb);
            cb->layoutItem.SetGridRowColSimplified(
                static_cast<int>(i / kCols), static_cast<int>(i % kCols));
        }
        form->AddChild(modesCol);

        // Footer: Save + status + Delete (the window keeps its own Close).
        auto footer = std::make_shared<UltraCanvasContainer>("uai-ep-footer");
        footer->layout.SetFlexRow().SetFlexGap(8)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        footer->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        footer->size.height = CSSLayout::Dimension::Px(34);
        footer->AddChild(MakeButton("uai-ep-save", Tr("Save endpoint"), 150,
                                    [d]() { SaveEndpoint(d); }));
        d->epStatus = MakeLabel("uai-ep-status", "", kTextFontSize, NoteTextColor());
        d->epStatus->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        // Between the two buttons the status has about 200 px of the form's
        // 480. On one line ("Editing a new endpoint - fill in the form and
        // Save.") it widened the whole form past the page, so every field ran
        // under the page's edge and Delete was cut off. It wraps instead: two
        // lines fit the row.
        d->epStatus->SetWrap(TextWrap::WrapWord);
        footer->AddChild(d->epStatus);
        footer->AddChild(MakeButton("uai-ep-delete", Tr("Delete"), 110,
                                    [d]() { DeleteEndpoint(d); }));
        form->AddChild(footer);

        parts.body->AddChild(form);

        AddNote(parts, "uai-set-endpoints-note1",
                Tr("API keys are kept in UltraVault, never in the settings "
                "files. Local servers (Ollama, vLLM, llama.cpp server) need "
                "no key: pick \"openai\" and set the server's base URL."));
        AddNote(parts, "uai-set-endpoints-note2",
                Tr("For the hosted ULTRA service, an endpoint points at the "
                "relay's URL; the account's own keys are used when it points "
                "at the provider directly."));
        return parts.page;
    }

    std::shared_ptr<UltraCanvasContainer> BuildStartPage(DialogState* /*d*/) {
        PageParts parts = MakePage("uai-set-page-start", Tr("Settings"),
                Tr("Open a section on the left and choose the page to set:"));
        AddNote(parts, "uai-set-start-note1",
                Tr("Services - which provider each service uses by default, the "
                "models that run on this computer (Local models), and whether "
                "the default may fall back to a cloud service. Out of the box "
                "everything runs locally."));
        AddNote(parts, "uai-set-start-note2",
                Tr("Accounts - the endpoints: providers with their base URL, "
                "model and API key."));
        AddNote(parts, "uai-set-start-note3",
                Tr("Every change applies straight away and is saved; there is "
                "nothing to confirm."));
        return parts.page;
    }

    // ===== PAGE SWITCHING =====

    void UpdateRestoreButton(DialogState* d) {
        if (!d->restoreButton) return;
        auto it = d->resets.find(d->shownPage);
        if (it == d->resets.end()) {
            d->restoreButton->SetVisible(false);
            d->restoreButton->RequestRedraw();
            return;
        }
        d->restoreButton->SetText(it->second.label);
        d->restoreButton->size.width = CSSLayout::Dimension::Px(it->second.width);
        d->restoreButton->SetVisible(true);
        d->restoreButton->RequestRedraw();
    }

    void ShowPage(DialogState* d, const std::string& nodeId) {
        std::string target = nodeId;
        if (!d->pages.count(target)) {
            // A section: fall back to its first page in tree order.
            TreeNode* node = d->tree ? d->tree->FindNode(nodeId) : nullptr;
            while (node && node->HasChildren()) node = node->FirstChild();
            if (!node || !d->pages.count(node->data.nodeId)) return;
            target = node->data.nodeId;
        }
        d->shownPage = target;
        for (auto& [id, page] : d->pages) page->SetVisible(id == target);
        // The Local models page reads the runtime afresh each time it is
        // shown: an engine may have stopped, a service may have installed.
        if (target == kPageLocalModels && d->localModels) d->localModels->Refresh();
        if (target == kPageTopics && d->topics) d->topics->Refresh();
        if (target == kPageColibri && d->colibri) d->colibri->Refresh();
        if (target == kPagePoolShare && d->poolShare) d->poolShare->Refresh();
        if (target == kPagePoolMap && d->poolMap) d->poolMap->Refresh();
        UpdateRestoreButton(d);
    }

    void SelectPage(DialogState* d, const std::string& pageId) {
        TreeNode* node = d->tree ? d->tree->FindNode(pageId) : nullptr;
        if (node) {
            for (TreeNode* parent = node->parent; parent; parent = parent->parent)
                d->tree->ExpandNode(parent);
            d->tree->SelectNode(node);
        }
        ShowPage(d, pageId);
    }

    void AddPage(DialogState* d, const char* pageId,
                 const std::shared_ptr<UltraCanvasContainer>& page) {
        page->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        // A page taller than the window scrolls - the Local models page is,
        // and every page is in a window made small - rather than losing its
        // notes under the bottom bar. The page itself is the scroll view, so
        // each keeps its own place when another is shown. Vertically only:
        // the bar narrows the page, which would otherwise make a horizontal
        // overflow of its own width. A page that fits shows no bar, and its
        // spacer still holds the notes at the foot. The bar is the theme's,
        // as the lists' beside it are; the page's own flags stay.
        auto scrollVertically = [](UltraCanvasUIElement& e) {
            auto& container = static_cast<UltraCanvasContainer&>(e);
            ContainerStyle scrolling = ContainerStyle::FromTheme(UltraCanvasTheme::Current(),
                                                                 container.GetContainerStyle());
            scrolling.autoShowScrollbars          = true;
            scrolling.autoShowVerticalScrollbar   = true;
            scrolling.autoShowHorizontalScrollbar = false;
            container.SetContainerStyle(scrolling);
        };
        scrollVertically(*page);
        // A style set by hand stops the page's own following: its scroll
        // bar takes the theme again here when the look changes.
        SettingsPageKit::FollowKitLook(page, scrollVertically);
        d->pages[pageId] = page;
        d->pageArea->AddChild(page);
    }

    void AddTreeNode(DialogState* d, const char* parentId, const char* id,
                     const std::string& text) {
        TreeNodeData data;
        data.nodeId = id;
        data.text = text;
        d->tree->AddNode(parentId, data);
    }

    // Rebuild the Accounts section's children — "New endpoint" first, then one
    // node per stored endpoint — and, when `selectNodeId` is given, reveal and
    // select that node (which reloads the editor through onNodeSelected). Only
    // the Accounts subtree is touched; Services is left alone.
    void RebuildEndpointNodes(DialogState* d, const std::string& selectNodeId) {
        if (!d->tree) return;
        TreeNode* accounts = d->tree->FindNode(kPageAccounts);
        if (!accounts) return;

        d->rebuildingNodes = true;
        std::vector<std::string> childIds;
        for (const auto& child : accounts->children)
            childIds.push_back(child->data.nodeId);
        for (const auto& id : childIds) d->tree->RemoveNode(id);

        AddTreeNode(d, kPageAccounts, kNodeNewEndpoint, Tr("New endpoint"));
        for (const auto& e : EndpointStore::Instance().All()) {
            TreeNodeData data;
            data.nodeId = std::string(kNodeEndpointPrefix) + e.id;
            data.text   = e.name.empty() ? e.id : e.name;
            d->tree->AddNode(kPageAccounts, data);
        }
        d->rebuildingNodes = false;

        if (!selectNodeId.empty()) {
            if (TreeNode* node = d->tree->FindNode(selectNodeId)) {
                for (TreeNode* p = node->parent; p; p = p->parent)
                    d->tree->ExpandNode(p);
                d->tree->SelectNode(node);
            }
        }
    }

    void SaveEndpoint(DialogState* d) {
        const std::string name = d->epName ? d->epName->GetText() : "";
        std::string provider;
        if (d->epProvider) {
            if (const auto* item = d->epProvider->GetSelectedItem())
                provider = item->text;
        }
        if (provider.empty()) {
            if (d->epStatus) d->epStatus->SetText(Tr("Pick a provider first."));
            return;
        }

        Endpoint e;
        auto& store = EndpointStore::Instance();
        if (!d->epEditingId.empty()) {
            if (const auto* existing = store.FindById(d->epEditingId)) e = *existing;
        }
        // Checked before anything is stored: the key goes into the vault below.
        if (d->epDraft && !ParseDraftTokens(d->epDraft->GetText(), e.draftTokens)) {
            if (d->epStatus)
                d->epStatus->SetText(TrF("Tokens drafted ahead: a whole number from 0 to {0}, or empty.",
                                         kMaxDraftTokens));
            return;
        }
        if (e.id.empty()) e.id = store.MakeId(name.empty() ? provider : name);

        e.name         = name.empty() ? e.id : name;
        e.providerId   = provider;
        e.baseUrl      = d->epBaseUrl ? d->epBaseUrl->GetText() : "";
        e.defaultModel = d->epModel ? d->epModel->GetText() : "";
        e.models       = d->epModels;   // cache the discovered model list
        e.modes.clear();
        for (auto& [cap, cb] : d->epModes) {
            if (cb->IsChecked()) e.modes.insert(cap);
        }

        // Store a freshly-typed API key in the vault, then blank the field.
        if (d->epKey && !d->epKey->GetText().empty()) {
#ifdef ULTRAAI_HAS_ULTRAVAULT
            if (!UltraVault::IsAvailable()) UltraVault::Initialize();
            auto stored = UltraVault::Put(
                e.VaultRef(),
                UltraVault::SecretValue::FromString(d->epKey->GetText()));
            if (!stored.IsOk()) {
                if (d->epStatus)
                    d->epStatus->SetText(TrF("Could not store the key: {0}", stored.message));
                return;
            }
#endif
            d->epKey->SetText("");
        }

        store.Upsert(e);
        if (!store.Save()) {
            if (d->epStatus)
                d->epStatus->SetText(TrF("Saved in memory, but writing {0} failed.",
                                         EndpointStore::ConfigPath()));
            return;
        }
        d->epEditingId = e.id;
        // Reselecting the saved node reloads the editor and clears the status,
        // so the confirmation is set afterwards.
        RebuildEndpointNodes(d, std::string(kNodeEndpointPrefix) + e.id);
        if (d->epStatus) d->epStatus->SetText(TrF("Saved \"{0}\".", e.name));
    }

    void DeleteEndpoint(DialogState* d) {
        if (d->epEditingId.empty()) {
            if (d->epStatus) d->epStatus->SetText(Tr("Nothing to delete."));
            return;
        }
        EndpointStore::Instance().Remove(d->epEditingId);
        EndpointStore::Instance().Save();
        d->epEditingId.clear();
        RebuildEndpointNodes(d, kNodeNewEndpoint);
        if (d->epStatus) d->epStatus->SetText(Tr("Endpoint deleted."));
    }

    void PopulateModelDropdown(DialogState* d) {
        if (!d || !d->epModelDropdown) return;
        d->epModelDropdown->ClearItems();
        for (const auto& m : d->epModels) {
            const std::string label =
                m.task.empty() ? m.name : (m.name + "  — " + m.task);
            d->epModelDropdown->AddItem(label, m.name);   // value = the model_name
        }
        const std::string cur = d->epModel ? d->epModel->GetText() : "";
        for (size_t i = 0; i < d->epModels.size(); ++i) {
            if (d->epModels[i].name == cur) {
                d->epModelDropdown->SetSelectedIndex(static_cast<int>(i), false);
                break;
            }
        }
    }

    void OnFetchModels(DialogState* d) {
        if (!d || d->epFetching) return;

        // The `local` provider has no server to ask: its models are the local
        // runtime's, installed or offered, by catalogue id.
        std::string provider;
        if (d->epProvider) {
            if (const auto* item = d->epProvider->GetSelectedItem()) provider = item->text;
        }
        if (provider == "local") {
            d->epModels.clear();
            for (const LocalModelInfo& m : LocalRuntime::Instance().ListModels()) {
                if (m.fit == ModelFit::TooLarge) continue;
                // A catalogue source's models by the thousand are found on
                // the Local models page; here, the installed ones of them.
                if (m.source == LocalModelSource::Gallery && !m.installed) continue;
                Endpoint::DiscoveredModel dm;
                dm.name = m.id;
                // The task is stored with the endpoint and compared ("translation"):
                // data, not text, so it stays English.
                dm.task = (m.capability == "embeddings"     ? "embeddings"
                           : m.capability == "speechtotext" ? "speech to text"
                           : m.capability == "imagegen"     ? "images"
                                                            : "chat") +
                          std::string(m.installed ? ", installed" : ", not installed");
                d->epModels.push_back(std::move(dm));
            }
            PopulateModelDropdown(d);
            if (d->epStatus)
                d->epStatus->SetText(TrF("Local models: {0} — pick one; it is downloaded when first used "
                                         "(Services > Local models).", d->epModels.size()));
            return;
        }

        const std::string baseUrl = d->epBaseUrl ? d->epBaseUrl->GetText() : "";
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
        // colibri serves one model: ask its server (the setup's address when
        // the Base URL is empty) which one.
        if (provider == "colibri") {
            d->epFetching = true;
            if (d->epStatus) d->epStatus->SetText(Tr("Asking colibri which model it serves…"));
            std::thread([d, alive = d->alive, baseUrl]() {
                ColibriSetup setup;
                const bool haveSetup = baseUrl.empty() && ReadColibriSetup(setup);
                const ColibriServerStatus status = ProbeColibriServer(
                    baseUrl.empty() ? (haveSetup ? setup.baseUrl : std::string()) : baseUrl,
                    {}, nullptr, 3000, /*requireColibri=*/baseUrl.empty());
                auto deliver = [d, alive, status]() {
                    if (!alive->load()) return;    // the window is gone
                    d->epFetching = false;
                    d->epModels.clear();
                    if (status.state == ColibriServerState::Ready && !status.modelId.empty()) {
                        Endpoint::DiscoveredModel dm;
                        dm.name = status.modelId;
                        dm.task = "chat";   // data, compared: stays English
                        d->epModels.push_back(std::move(dm));
                    }
                    PopulateModelDropdown(d);
                    // The model may stay empty: the adapter asks the server
                    // each time it starts, so a model switched in colibri's
                    // setup is followed.
                    if (d->epStatus) d->epStatus->SetText(ColibriServerText(status));
                };
                auto* app = UltraCanvasApplicationBase::GetCurrent();
                if (app) app->PostToUIThread(std::move(deliver));
                else deliver();
            }).detach();
            return;
        }
#endif
        if (baseUrl.empty()) {
            if (d->epStatus)
                d->epStatus->SetText(Tr("Set a Base URL first (e.g. https://ai.ultraos.eu)."));
            return;
        }

        // A freshly-typed key wins; otherwise the stored key of the endpoint
        // being edited (a new, unsaved endpoint has none yet).
        std::string key = d->epKey ? d->epKey->GetText() : "";
#ifdef ULTRAAI_HAS_ULTRAVAULT
        if (key.empty() && !d->epEditingId.empty()) {
            if (const auto* e = EndpointStore::Instance().FindById(d->epEditingId)) {
                if (!UltraVault::IsAvailable()) UltraVault::Initialize();
                UltraVault::SecretValue sv;
                if (UltraVault::Get(e->VaultRef(), sv).IsOk()) key = sv.AsString();
            }
        }
#endif

        d->epFetching = true;
        if (d->epStatus) d->epStatus->SetText(TrF("Fetching models from {0}…", baseUrl));

        std::thread worker([d, alive = d->alive, baseUrl, key]() {
            ModelInfoFetch res = FetchModelInfo(baseUrl, key);
            auto deliver = [d, alive, res]() {
                if (!alive->load()) return;    // the window is gone
                d->epFetching = false;
                if (!res.ok) {
                    if (d->epStatus)
                        d->epStatus->SetText(res.error.empty() ? Tr("Fetch failed.") : res.error);
                    return;
                }
                d->epModels = res.models;
                PopulateModelDropdown(d);
                if (d->epStatus)
                    d->epStatus->SetText(TrN("Found {n} model — pick it to set the model field.",
                                             "Found {n} models — pick one to set the model field.",
                                             static_cast<long long>(res.models.size())));
            };
            auto* app = UltraCanvasApplicationBase::GetCurrent();
            if (app) app->PostToUIThread(std::move(deliver));
            else deliver();
        });
        worker.detach();
    }

    void BuildWindow(DialogState* d, UltraCanvasWindowBase* parent) {
        WindowConfig wc;
        wc.title = Tr("UltraAI - Settings");
        wc.width = 720;
        wc.height = 800;
        wc.resizable = true;
        wc.type = WindowType::Dialog;
        wc.parentWindow = parent;
        d->window = CreateWindow(wc);
        if (!d->window || !d->window->IsCreated()) { d->window.reset(); return; }

        d->window->layout.SetFlexColumn()
                         .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        d->window->SetBackgroundColor(WindowBackground());

        // ----- settings-page tree | page area -----
        auto content = std::make_shared<UltraCanvasContainer>("uai-set-content");
        content->layout.SetFlexRow()
                       .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        content->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        d->tree = std::make_shared<UltraCanvasTreeView>("uai-set-tree");
        d->tree->SetFontSize(kTreeFontSize);
        d->tree->SetRowHeight(24);
        d->tree->SetSelectionMode(TreeSelectionMode::Single);
        d->tree->SetLineStyle(TreeLineStyle::NoLine);
        d->tree->SetBackgroundColor(TreeBackground());
        d->tree->SetShowFirstChildOnExpand(true);
        d->tree->SetAutoExpandSelectedNode(true);
        d->tree->size.width = CSSLayout::Dimension::Px(180);
        d->tree->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        TreeNodeData rootData;
        rootData.nodeId = "settings";
        rootData.text = Tr("Settings");
        d->tree->SetRootNode(rootData);

        AddTreeNode(d, "settings", kPageServices, Tr("Services"));
        AddTreeNode(d, kPageServices, kPageDefaultProviders, Tr("Default providers"));
        AddTreeNode(d, kPageServices, kPageLocalModels, Tr("Local models"));
        AddTreeNode(d, kPageServices, kPageTopics, Tr("Model topics"));
        AddTreeNode(d, kPageServices, kPageColibri, Tr("Colibri"));
        AddTreeNode(d, kPageServices, kPageLocalAndCloud, Tr("Local & cloud"));
        AddTreeNode(d, "settings", kPagePool, "Ultra AI Pool");
        AddTreeNode(d, kPagePool, kPagePoolShare, Tr("Share this computer"));
        AddTreeNode(d, kPagePool, kPagePoolMap, Tr("Capacity and map"));
        AddTreeNode(d, "settings", kPageAccounts, Tr("Accounts"));
        // Accounts' children — "New endpoint" plus one node per endpoint — are
        // built dynamically (and rebuilt after every Save/Delete). No selection
        // here: the window opens on the start page.
        RebuildEndpointNodes(d, "");
        // Services > Proxy, last under Services: the proxy the providers are
        // reached through.
        AddTreeNode(d, kPageServices, kPageProxy, Tr("Proxy"));
        // Display > Theme: System, Light or Dark for UltraAI alone - the
        // application's own look, which the framework keeps and applies.
        AddTreeNode(d, "settings", kPageDisplay, Tr("Display"));
        AddTreeNode(d, kPageDisplay, kPageTheme, AppLookCaption());

        d->tree->SetRootVisible(false);
        content->AddChild(d->tree);

        d->pageArea = std::make_shared<UltraCanvasContainer>("uai-set-pages");
        d->pageArea->layout.SetFlexColumn()
                           .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        d->pageArea->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                               .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        d->pageArea->SetBackgroundColor(PageBackground());
        content->AddChild(d->pageArea);

        AddPage(d, kPageDefaultProviders, BuildDefaultProvidersPage(d));
        d->localModels = std::make_shared<UltraAILocalModelsPage>(d->alive);
        AddPage(d, kPageLocalModels, d->localModels->Build(d->window.get()));
        d->resets[kPageLocalModels] = {Tr("Restore defaults"), 150, [d]() {
            if (d->localModels) d->localModels->RestoreDefaults();
        }};
        d->topics = std::make_shared<UltraAITopicsPage>(d->alive);
        AddPage(d, kPageTopics, d->topics->Build(d->window.get()));
        d->resets[kPageTopics] = {Tr("Restore defaults"), 150, [d]() {
            if (d->topics) d->topics->RestoreDefaults();
        }};
        d->colibri = std::make_shared<UltraAIColibriPage>(d->alive);
        AddPage(d, kPageColibri, d->colibri->Build(d->window.get()));
        d->colibri->onEndpointsChanged = [d]() { RebuildEndpointNodes(d, ""); };
        d->colibri->onDefaultsChanged  = [d]() { SyncDefaultProviderRows(d); };
        d->resets[kPageColibri] = {Tr("Restore default"), 150, [d]() {
            if (d->colibri) d->colibri->RestoreDefaults();
        }};
        d->poolShare = std::make_shared<UltraAIPoolSharePage>(d->alive);
        AddPage(d, kPagePoolShare, d->poolShare->Build(d->window.get()));
        d->resets[kPagePoolShare] = {Tr("Restore defaults"), 150, [d]() {
            if (d->poolShare) d->poolShare->RestoreDefaults();
        }};
        d->poolMap = std::make_shared<UltraAIPoolMapPage>(d->alive);
        AddPage(d, kPagePoolMap, d->poolMap->Build(d->window.get()));
        AddPage(d, kPageLocalAndCloud, BuildLocalAndCloudPage(d));
        // Every provider is reached over UltraNet, so through this proxy; a
        // local model on this machine never is.
        AddPage(d, kPageProxy, MakeProxySettingsPage("uai-set-proxy", d->window.get()));
        AddPage(d, kPageTheme, MakeAppLookPage("uai-set-theme"));
        AddPage(d, kPageEndpointEditor, BuildEndpointEditorPage(d));
        AddPage(d, kPageStart, BuildStartPage(d));

        d->window->AddChild(content);

        // ----- bottom bar: [Restore defaults]            [Close] -----
        auto bottom = std::make_shared<UltraCanvasContainer>("uai-set-bottom");
        bottom->layout.SetFlexRow().SetFlexGap(8)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        bottom->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        bottom->SetPadding(8, 12, 8, 12);
        bottom->SetBorderTop(1, Rule());

        auto bottomLeft = std::make_shared<UltraCanvasContainer>("uai-set-bottom-left");
        bottomLeft->layout.SetFlexRow()
                          .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        bottomLeft->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                              .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        d->restoreButton = MakeButton("uai-set-restore", Tr("Restore defaults"), 150,
                [d]() {
            auto it = d->resets.find(d->shownPage);
            if (it != d->resets.end() && it->second.action) it->second.action();
        });
        d->restoreButton->SetVisible(false);
        bottomLeft->AddChild(d->restoreButton);
        bottom->AddChild(bottomLeft);

        bottom->AddChild(MakeButton("uai-set-close", Tr("Close"), 90,
                [d]() { if (d->window) d->window->Close(); }));
        d->window->AddChild(bottom);

        // The window's own surfaces follow a theme change - Display > Theme
        // switches it while the window is open - as its pages' parts do
        // (UltraAISettingsWidgets.h). The window owns these elements, and
        // they the restyles: `d` outlives every one of them.
        SettingsPageKit::FollowKitLook(d->window, [](UltraCanvasUIElement& e) {
            e.SetBackgroundColor(WindowBackground());
        });
        SettingsPageKit::FollowKitLook(d->tree, [](UltraCanvasUIElement& e) {
            e.SetBackgroundColor(TreeBackground());
        });
        SettingsPageKit::FollowKitLook(d->pageArea, [d](UltraCanvasUIElement& e) {
            e.SetBackgroundColor(PageBackground());
            PaintResolvedColumn(d);
        });
        SettingsPageKit::FollowKitLook(bottom, [](UltraCanvasUIElement& e) {
            e.SetBorderTop(1, Rule());
        });

        d->tree->onNodeSelected = [d](TreeNode* node) {
            if (!node) return;
            if (d->rebuildingNodes) return;
            const std::string& id = node->data.nodeId;

            // Accounts' endpoint nodes all share the one editor page; selecting
            // one loads that endpoint (or an empty form for "New endpoint").
            if (id == kNodeNewEndpoint) {
                ShowPage(d, kPageEndpointEditor);
                LoadEndpointIntoEditor(d, nullptr);
                return;
            }
            if (id.rfind(kNodeEndpointPrefix, 0) == 0) {
                ShowPage(d, kPageEndpointEditor);
                const std::string epId =
                    id.substr(std::strlen(kNodeEndpointPrefix));
                LoadEndpointIntoEditor(d,
                                       EndpointStore::Instance().FindById(epId));
                return;
            }

            // A section has no page of its own: selecting one moves on to
            // its first page.
            TreeNode* leaf = node;
            while (leaf && leaf->HasChildren()) leaf = leaf->FirstChild();
            if (leaf && leaf != node) {
                d->tree->SelectNode(leaf);
                return;
            }
            ShowPage(d, node->data.nodeId);
        };

        ApplyAndSave(d);   // fills the "resolves to" column
        ShowPage(d, kPageStart);

        // Escape closes, matching the framework's dialog convention.
        d->window->SetEventCallback([](const UCEvent& event) {
            if (event.type == UCEventType::KeyUp &&
                event.virtualKey == UCKeys::Escape) {
                if (auto tw = event.targetWindow.lock())
                    static_cast<UltraCanvasWindow*>(tw.get())->Close();
                return true;
            }
            return false;
        });
        d->window->onWindowClosed = [d]() {
            d->closed = true;
            if (d->alive) d->alive->store(false);   // silence in-flight fetches
        };

        d->window->Show();
    }

} // namespace

void UltraAISettingsWindow::Show(UltraCanvasWindowBase* parent, Page page) {
    const char* pageId = nullptr;
    switch (page) {
        case Page::DefaultProviders: pageId = kPageDefaultProviders; break;
        case Page::LocalModels:      pageId = kPageLocalModels; break;
        case Page::Topics:           pageId = kPageTopics; break;
        case Page::Colibri:          pageId = kPageColibri; break;
        case Page::PoolShare:        pageId = kPagePoolShare; break;
        case Page::PoolMap:          pageId = kPagePoolMap; break;
        case Page::LocalAndCloud:    pageId = kPageLocalAndCloud; break;
        case Page::Endpoints:        pageId = kNodeNewEndpoint; break;
        default: break;
    }
    if (g_dialog && g_dialog->window && !g_dialog->closed) {
        if (pageId) SelectPage(g_dialog.get(), pageId);
        g_dialog->window->Show();
        return;
    }

    auto state = std::make_shared<DialogState>();
    BuildWindow(state.get(), parent);
    if (!state->window) return;
    g_dialog = state;   // keeps the widgets alive
    if (pageId) SelectPage(state.get(), pageId);
}

void UltraAISettingsWindow::Shutdown() {
    if (g_dialog && g_dialog->alive) g_dialog->alive->store(false);
    g_dialog.reset();
}

} // namespace UltraAIApp
