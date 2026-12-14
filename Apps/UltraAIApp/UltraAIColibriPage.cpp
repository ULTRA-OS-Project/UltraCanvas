// Apps/UltraAIApp/UltraAIColibriPage.cpp
// The settings window's "Colibri" page (UltraAIColibriPage.h).
// Version: 0.3.1 - the model list: sizes in colibri's units, a wider picker, "recommended"
//                  said under it; Install colibri hidden while the models are listed
// Version: 0.3.0 - Install colibri: Python, colibri's release and a model, with
//                  progress and Cancel; the notes say UltraAI installs it
// Version: 0.2.0 - WatchColibriWait; "Open colibri's chat" only when the page answers
// Version: 0.1.0
// Last Modified: 2026-12-14
// Author: UltraAI Module

#include "UltraAIColibriPage.h"

#include "UltraAIAppSettings.h"
#include "UltraAIEndpoints.h"
#include "UltraAISettingsWidgets.h"

#include "UltraCanvasApplication.h"   // UltraCanvasApplicationBase::GetCurrent
#include "UltraCanvasUtils.h"         // OpenURL
#include "UltraLocalisation/UltraLocalisation.h"

#include <chrono>
#include <cstdio>
#include <optional>
#include <thread>
#include <utility>
#include <variant>

namespace UltraAIApp {

using namespace UltraCanvas;
using namespace SettingsWidgets;

namespace {

// Refresh, Start, Stop and "Open colibri's chat" fit the page's 480.
constexpr int kButtonWidth     = 100;
constexpr int kChatButtonWidth = 150;
constexpr int kWideButtonWidth = 160;
// The model picker and "Install model"; the progress bar and Cancel.
constexpr int kPickerWidth      = 352;   // with kModelButtonWidth: kTextWidth
constexpr int kModelButtonWidth = 120;
constexpr int kProgressWidth    = 370;

void OnUiThread(std::function<void()> fn) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (app) app->PostToUIThread(std::move(fn));
    else fn();
}

std::shared_ptr<UltraCanvasContainer> MakeButtonRow(const std::string& id) {
    auto row = std::make_shared<UltraCanvasContainer>(id);
    row->layout.SetFlexRow().SetFlexGap(8)
               .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    row->size.width  = CSSLayout::Dimension::Px(kTextWidth);
    row->size.height = CSSLayout::Dimension::Px(30);
    return row;
}

} // namespace

#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER

using UltraAI::ColibriServerState;
using UltraAI::ColibriServerStatus;
using UltraAI::ColibriSetup;

std::string ColibriServerText(const ColibriServerStatus& status) {
    switch (status.state) {
        case ColibriServerState::NotRunning:
            return TrF("Not running at {0}.", status.baseUrl);
        case ColibriServerState::Loading:
            return TrF("Loading its model at {0} - the largest take minutes.", status.baseUrl);
        case ColibriServerState::Restarting:
            return TrF("Starting its engine again at {0}.", status.baseUrl);
        case ColibriServerState::NotColibri:
            return TrF("Another program answers at {0}, not colibri.", status.baseUrl);
        case ColibriServerState::Unreachable:
            return TrF("colibri at {0} does not answer as it should.", status.baseUrl);
        case ColibriServerState::Ready:
            break;
    }
    if (status.needsKey) {
        return TrF("Ready at {0}, but it asks for an API key (COLI_API_KEY): give the "
                   "endpoint that key.", status.baseUrl);
    }
    if (status.modelId.empty()) return TrF("Ready at {0}.", status.baseUrl);
    if (status.contextTokens > 0) {
        return TrF("Ready at {0} - serves {1}, with {2} tokens of context.", status.baseUrl,
                   status.modelId, status.contextTokens);
    }
    return TrF("Ready at {0} - serves {1}.", status.baseUrl, status.modelId);
}

#endif

// ===== WHILE A REQUEST WAITS =====

namespace {

// What the wait is, as WatchColibriWait reports it.
enum class WaitKind { Starting, Loading, Restarting, Answering };

// "1:05": the minutes and seconds of the wait so far.
std::string Elapsed(std::chrono::steady_clock::duration wait) {
    const long long seconds = std::chrono::duration_cast<std::chrono::seconds>(wait).count();
    const long long rest = seconds % 60;
    return std::to_string(seconds / 60) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
}

std::string WaitText(WaitKind kind, const std::string& soFar) {
    switch (kind) {
        case WaitKind::Starting:
            return TrF("Starting colibri - {0} so far.", soFar);
        case WaitKind::Loading:
            return TrF("colibri is loading its model - {0} so far; the largest take minutes.", soFar);
        case WaitKind::Restarting:
            return TrF("colibri is starting its engine again - {0} so far.", soFar);
        case WaitKind::Answering:
            break;
    }
    return TrF("colibri is working on the answer - {0} so far.", soFar);
}

} // namespace

void WatchColibriWait(const UltraAI::TextLLMConfig& config,
                      std::shared_ptr<std::atomic<bool>> alive,
                      std::shared_ptr<std::atomic<bool>> waiting,
                      std::function<void(const std::string&)> show) {
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    if (config.providerId != "colibri" || !alive || !waiting || !show) return;
    // The provider starts colibri itself only for its own setup's server,
    // never for an endpoint that names another address.
    bool autostart = false;
    if (auto it = config.providerOptions.find("autostart");
        it != config.providerOptions.end() && config.baseUrl.empty()) {
        if (const bool* on = std::get_if<bool>(&it->second)) autostart = *on;
    }
    std::thread([config, alive, waiting, show = std::move(show), autostart]() {
        using Clock = std::chrono::steady_clock;
        const auto begin = Clock::now();
        // Sleep up to `ms`, waking as soon as the answer has come or the
        // dialog has closed; whether to go on.
        auto stillWaiting = [&](int ms) {
            for (int slept = 0; slept < ms; slept += 100) {
                if (!waiting->load() || !alive->load()) return false;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            return waiting->load() && alive->load();
        };
        // A ready colibri with a small model answers within a moment: say
        // nothing until the wait is one a person notices.
        if (!stillWaiting(1500)) return;
        for (;;) {
            const ColibriServerStatus status = UltraAI::ProbeColibriServerFor(config);
            if (!waiting->load() || !alive->load()) return;
            std::optional<WaitKind> kind;
            switch (status.state) {
                case ColibriServerState::Loading:    kind = WaitKind::Loading; break;
                case ColibriServerState::Restarting: kind = WaitKind::Restarting; break;
                case ColibriServerState::Ready:      kind = WaitKind::Answering; break;
                // Nothing listening: the provider is starting it, or it has
                // already said that it is not running.
                case ColibriServerState::NotRunning:
                    if (autostart) kind = WaitKind::Starting;
                    break;
                case ColibriServerState::NotColibri:
                case ColibriServerState::Unreachable:
                    break;
            }
            if (kind) {
                const std::string soFar = Elapsed(Clock::now() - begin);
                OnUiThread([alive, waiting, show, k = *kind, soFar]() {
                    if (alive->load() && waiting->load()) show(WaitText(k, soFar));
                });
            }
            if (!stillWaiting(2000)) return;
        }
    }).detach();
#else
    (void)config;
    (void)alive;
    (void)waiting;
    (void)show;
#endif
}

// ===== THE PAGE =====

UltraAIColibriPage::UltraAIColibriPage(std::shared_ptr<std::atomic<bool>> alive)
    : alive_(std::move(alive)) {}

UltraAIColibriPage::~UltraAIColibriPage() {
    // An install step that still runs stops: a model download goes on
    // where it stopped the next time.
    if (cancel_) cancel_->store(true);
}

std::shared_ptr<UltraCanvasContainer> UltraAIColibriPage::Build(UltraCanvasWindowBase* parent) {
    parent_ = parent;
    PageParts parts = MakePage("uai-set-page-colibri", Tr("Colibri"),
            Tr("Very large models on this computer, through colibri - a program of its own:"));

    setupLabel_  = MakeText("uai-col-setup", "", kTextWidth);
    serverLabel_ = MakeText("uai-col-server", "", kTextWidth);
    parts.body->AddChild(setupLabel_);
    parts.body->AddChild(serverLabel_);

    auto controls = MakeButtonRow("uai-col-controls");
    refreshButton_ = MakeButton("uai-col-refresh", Tr("Refresh"), kButtonWidth,
                                [this]() { Refresh(); });
    startButton_ = MakeButton("uai-col-start", Tr("Start"), kButtonWidth,
                              [this]() { OnStart(); });
    stopButton_ = MakeButton("uai-col-stop", Tr("Stop"), kButtonWidth,
                             [this]() { OnStop(); });
    chatButton_ = MakeButton("uai-col-chat", Tr("Open colibri's chat"), kChatButtonWidth,
                             [this]() { OnOpenChat(); });
    controls->AddChild(refreshButton_);
    controls->AddChild(startButton_);
    controls->AddChild(stopButton_);
    controls->AddChild(chatButton_);
    parts.body->AddChild(controls);

    auto use = MakeButtonRow("uai-col-use");
    endpointButton_ = MakeButton("uai-col-endpoint", Tr("Add chat endpoint"), kWideButtonWidth,
                                 [this]() { OnAddEndpoint(); });
    defaultButton_ = MakeButton("uai-col-default", Tr("Use by default"), kWideButtonWidth,
                                [this]() { OnUseByDefault(); });
    use->AddChild(endpointButton_);
    use->AddChild(defaultButton_);
    parts.body->AddChild(use);

    autostartBox_ = MakeCheckbox("uai-col-autostart",
            Tr("Start colibri when a chat needs it"), kTextWidth,
            UltraAIAppSettings::Instance().colibriAutostart,
            [](bool on) {
                auto& settings = UltraAIAppSettings::Instance();
                settings.colibriAutostart = on;
                settings.Save();
            });
    parts.body->AddChild(autostartBox_);

    // Install colibri: the button, then the models that fit, then the
    // progress of whatever runs.
    installText_ = MakeText("uai-col-install-text", "", kTextWidth);
    parts.body->AddChild(installText_);
    installRow_ = MakeButtonRow("uai-col-install-row");
    installButton_ = MakeButton("uai-col-install", Tr("Install colibri"), kWideButtonWidth,
                                [this]() { OnInstall(); });
    installRow_->AddChild(installButton_);
    parts.body->AddChild(installRow_);

    modelRow_ = MakeButtonRow("uai-col-model-row");
    modelPicker_ = std::make_shared<UltraCanvasDropdown>("uai-col-model", 0, 0, kPickerWidth, 26);
    modelPicker_->size.width  = CSSLayout::Dimension::Px(kPickerWidth);
    modelPicker_->size.height = CSSLayout::Dimension::Px(26);
    modelPicker_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    modelPicker_->onSelectionChanged = [this](int, const DropdownItem&) { OnModelPicked(); };
    installModelButton_ = MakeButton("uai-col-install-model", Tr("Install model"),
                                     kModelButtonWidth, [this]() { OnInstallModel(); });
    modelRow_->AddChild(modelPicker_);
    modelRow_->AddChild(installModelButton_);
    modelRow_->SetVisible(false);
    parts.body->AddChild(modelRow_);
    modelText_ = MakeText("uai-col-model-text", "", kTextWidth, kNoteFontSize, NoteTextColor());
    modelText_->SetVisible(false);
    parts.body->AddChild(modelText_);

    progressRow_ = MakeButtonRow("uai-col-progress-row");
    progressBar_ = CreateGaugeDiagramElement("uai-col-progress", 0, 0, kProgressWidth, 10);
    progressBar_->SetMode(GaugeMode::LinearBar);
    progressBar_->SetOrientation(GaugeOrientation::Horizontal);
    progressBar_->SetMinValue(0.0);
    progressBar_->SetMaxValue(100.0);
    progressBar_->SetValue(0.0);
    progressBar_->SetTitle("");
    progressBar_->SetUnit("");
    progressBar_->size.width  = CSSLayout::Dimension::Px(kProgressWidth);
    progressBar_->size.height = CSSLayout::Dimension::Px(10);
    progressBar_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    cancelButton_ = MakeButton("uai-col-cancel", Tr("Cancel"), kButtonWidth,
                               [this]() { OnCancelInstall(); });
    progressRow_->AddChild(progressBar_);
    progressRow_->AddChild(cancelButton_);
    progressRow_->SetVisible(false);
    parts.body->AddChild(progressRow_);
    progressText_ = MakeText("uai-col-progress-text", "", kTextWidth);
    progressText_->SetVisible(false);
    parts.body->AddChild(progressText_);

    statusLabel_ = MakeText("uai-col-status", "", kTextWidth, kNoteFontSize, NoteTextColor());
    parts.body->AddChild(statusLabel_);

    AddNote(parts, "uai-col-note1",
            Tr("colibri runs models far larger than this computer's memory - GLM, Kimi, "
            "DeepSeek, Qwen and others - by reading their experts from the disk as it "
            "answers. Install colibri sets it up here; it can also be installed on its own, "
            "from github.com/JustVugg/colibri (start-here.sh, or START-HERE.bat on Windows)."));
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    AddNote(parts, "uai-col-note-install",
            TrF("Install colibri downloads a portable Python {0} (python-build-standalone) when "
                "this computer has no Python 3.10 or newer, and colibri's release for this "
                "computer from github.com/JustVugg/colibri; each is checked against its SHA-256 "
                "before it is unpacked into {1}. The model comes from Hugging Face, into the "
                "colibri-models folder in your home folder. A model download that is stopped - "
                "Cancel, or closing this window - goes on where it stopped the next time.",
                UltraAI::ColibriPortablePythonVersion(), UltraAI::ColibriSetupHome()));
#endif
    AddNote(parts, "uai-col-note2",
            Tr("UltraAI then finds it by itself: the provider \"colibri\" reads colibri's "
            "setup for its address and asks the server which model it serves - no URL, "
            "no model and no key to type. It serves one model and one answer at a time; "
            "the first answer waits while the model loads."));
    AddNote(parts, "uai-col-note3",
            Tr("Start and Stop run colibri's own launcher, which needs Python 3.10 or newer: "
            "the one Install colibri put there, else this computer's. colibri listens on "
            "port 8000 by default, as vLLM does: a server there that is not colibri is "
            "reported, not used."));

#ifndef ULTRAAI_HAS_COLIBRI_ADAPTER
    setupLabel_->SetText(Tr("This build of UltraAI has no colibri provider."));
    for (auto* button : {refreshButton_.get(), startButton_.get(), stopButton_.get(),
                         chatButton_.get(), endpointButton_.get(), defaultButton_.get(),
                         installButton_.get()}) {
        button->SetDisabled(true);
    }
    autostartBox_->SetDisabled(true);
#endif
    return parts.page;
}

void UltraAIColibriPage::SetStatus(const std::string& text) {
    if (statusLabel_) statusLabel_->SetText(text);
}

void UltraAIColibriPage::SetBusy(bool busy) {
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    const bool ready = status_.state == ColibriServerState::Ready;
    const bool loading = status_.state == ColibriServerState::Loading ||
                         status_.state == ColibriServerState::Restarting;
    const bool canLaunch = haveSetup_ && UltraAI::ColibriCanRunLauncher() &&
                           !installing_->load();
    if (refreshButton_) refreshButton_->SetDisabled(busy);
    if (startButton_) {
        startButton_->SetDisabled(busy || !canLaunch || !setup_.ready ||
                                  status_.state != ColibriServerState::NotRunning);
    }
    if (stopButton_) stopButton_->SetDisabled(busy || !canLaunch || !(ready || loading));
    // colibri's chat page is a server of its own: `coli serve` runs without
    // it, and a button that opened a page that does not load would mislead.
    if (chatButton_) chatButton_->SetDisabled(!ready || !chatPageUp_);
#else
    (void)busy;
#endif
}

void UltraAIColibriPage::Refresh() {
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    ProbeOnThread(/*afterStart=*/false, "");
#endif
}

#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER

void UltraAIColibriPage::Show(const ColibriSetup& setup, bool haveSetup,
                              const std::string& setupError, const ColibriServerStatus& status,
                              bool chatPageUp) {
    setup_      = setup;
    haveSetup_  = haveSetup;
    status_     = status;
    chatPageUp_ = chatPageUp;
    std::string setupText;
    if (!haveSetup) {
        setupText = setup.found
            ? TrF("colibri's setup could not be read: {0}", setupError)
            : TrF("colibri is not set up on this computer (no setup in {0}).",
                  setup.setupHome.empty() ? Tr("its setup folder") : setup.setupHome);
    } else if (!setup.ready) {
        setupText = TrF("colibri's setup has not finished ({0}): run it again.",
                        setup.status.empty() ? Tr("no status") : setup.status);
    } else {
        const std::string model = setup.modelName.empty() ? setup.modelCatalogueId : setup.modelName;
        setupText = setup.backend.empty()
            ? TrF("Set up with {0}, in {1}.", model, setup.setupHome)
            : TrF("Set up with {0} on {1}, in {2}.", model, setup.backend, setup.setupHome);
    }
    if (setupLabel_) setupLabel_->SetText(setupText);
    std::string serverText = ColibriServerText(status);
    if (status.state == ColibriServerState::Ready && !chatPageUp && !setup.browserUrl.empty()) {
        serverText += " " + TrF("Its own chat page does not answer at {0}: colibri was started "
                                "without it (coli serve). The command \"{1}\" starts the page "
                                "beside it.", setup.browserUrl, UltraAI::ColibriChatPageCommand(setup));
    }
    if (serverLabel_) serverLabel_->SetText(serverText);
    ShowInstallState();
}

void UltraAIColibriPage::ProbeOnThread(bool afterStart, std::string doneText) {
    if (busy_->exchange(true)) return;
    SetBusy(true);
    std::thread([this, alive = alive_, busy = busy_, afterStart, doneText]() {
        using Clock = std::chrono::steady_clock;
        const auto begin = Clock::now();
        auto elapsedS = [&] {
            return std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - begin).count();
        };
        for (;;) {
            ColibriSetup setup;
            std::string setupError;
            const bool haveSetup = UltraAI::ReadColibriSetup(setup, &setupError);
            const ColibriServerStatus status = UltraAI::ProbeColibriServer(
                haveSetup ? setup.baseUrl : std::string(), {}, nullptr, 2000);
            const bool chatPageUp = haveSetup && status.state == ColibriServerState::Ready &&
                                    UltraAI::ColibriChatPageAnswers(setup);
            // After a start: Python starting up (the port still closed, a
            // minute at most), then the model loading (up to 20 minutes).
            const bool waiting = afterStart && elapsedS() < 20 * 60 &&
                (status.state == ColibriServerState::Loading ||
                 status.state == ColibriServerState::Restarting ||
                 (status.state == ColibriServerState::NotRunning && elapsedS() < 60));
            OnUiThread([this, alive, busy, setup, haveSetup, setupError, status, chatPageUp,
                        waiting, doneText]() {
                if (!waiting) busy->store(false);
                if (!alive->load()) return;
                Show(setup, haveSetup, setupError, status, chatPageUp);
                SetBusy(waiting);
                if (!waiting && !doneText.empty()) SetStatus(doneText);
            });
            if (!waiting || !alive->load()) return;
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }
    }).detach();
}

#endif

void UltraAIColibriPage::OnStart() {
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    if (busy_->exchange(true)) return;
    SetBusy(true);
    SetStatus(Tr("Starting colibri…"));
    const ColibriSetup setup = setup_;
    std::thread([this, alive = alive_, busy = busy_, setup]() {
        const UltraAI::ColibriCommandResult result = UltraAI::StartColibriServer(setup);
        OnUiThread([this, alive, busy, result]() {
            busy->store(false);
            if (!alive->load()) return;
            if (!result.ok) {
                SetStatus(TrF("colibri could not be started: {0}", result.error));
                SetBusy(false);
                return;
            }
            SetStatus(Tr("colibri is starting; its model loads before it answers."));
            ProbeOnThread(/*afterStart=*/true, Tr("colibri is ready."));
        });
    }).detach();
#endif
}

void UltraAIColibriPage::OnStop() {
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    if (busy_->exchange(true)) return;
    SetBusy(true);
    SetStatus(Tr("Stopping colibri…"));
    const ColibriSetup setup = setup_;
    std::thread([this, alive = alive_, busy = busy_, setup]() {
        const UltraAI::ColibriCommandResult result = UltraAI::StopColibriServer(setup);
        OnUiThread([this, alive, busy, result]() {
            busy->store(false);
            if (!alive->load()) return;
            SetStatus(result.ok ? Tr("colibri was stopped.")
                                : TrF("colibri could not be stopped: {0}", result.error));
            Refresh();
        });
    }).detach();
#endif
}

void UltraAIColibriPage::OnOpenChat() {
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    if (chatPageUp_ && !setup_.browserUrl.empty()) OpenURL(setup_.browserUrl);
#endif
}

void UltraAIColibriPage::OnAddEndpoint() {
    auto& store = EndpointStore::Instance();
    for (const Endpoint& e : store.All()) {
        if (e.providerId == "colibri") {
            SetStatus(TrF("The endpoint \"{0}\" already uses colibri: pick it in the chat "
                          "and translation dialogs.", e.name.empty() ? e.id : e.name));
            return;
        }
    }
    Endpoint e;
    e.id         = store.MakeId("colibri");
    e.name       = "Colibri";   // the program's name, as the endpoint list shows it
    e.providerId = "colibri";
    // No base URL, no model, no key: the adapter reads colibri's setup and
    // asks the server.
    e.modes = {AICapability::Chat, AICapability::Translation};
    store.Upsert(e);
    if (!store.Save()) {
        SetStatus(TrF("Added in memory, but writing {0} failed.", EndpointStore::ConfigPath()));
        return;
    }
    SetStatus(Tr("Added the endpoint \"Colibri\": pick it in the chat and translation dialogs."));
    if (onEndpointsChanged) onEndpointsChanged();
}

void UltraAIColibriPage::OnUseByDefault() {
    auto& settings = UltraAIAppSettings::Instance();
    settings.SetDefaultProviderFor(AICapability::Chat, "colibri");
    settings.SetDefaultProviderFor(AICapability::Translation, "colibri");
    settings.Apply();
    settings.Save();
    SetStatus(Tr("colibri is now the default for chat and translation (Services > Default "
                 "providers)."));
    if (onDefaultsChanged) onDefaultsChanged();
}

// ===== INSTALLING COLIBRI =====

void UltraAIColibriPage::SetInstalling(bool installing) {
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    const bool canInstall = UltraAI::ColibriCanInstall();
#else
    const bool canInstall = false;
#endif
    if (installButton_) installButton_->SetDisabled(installing || !canInstall);
    if (modelPicker_) modelPicker_->SetDisabled(installing);
    if (installModelButton_) installModelButton_->SetDisabled(installing);
    if (cancelButton_) cancelButton_->SetDisabled(!installing);
    if (progressRow_) progressRow_->SetVisible(installing);
    if (progressText_) {
        progressText_->SetVisible(installing);
        if (installing) progressText_->SetText("");
    }
    if (progressBar_) progressBar_->SetValue(0.0);
    SetBusy(busy_->load());
}

void UltraAIColibriPage::OnCancelInstall() {
    if (!cancel_) return;
    cancel_->store(true);
    if (cancelButton_) cancelButton_->SetDisabled(true);
    if (progressText_) progressText_->SetText(Tr("Stopping…"));
}

#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER

namespace {

// "9.7": a speed with one decimal.
std::string OneDecimal(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.1f", value);   // locale-ok: shown to the user
    return buffer;
}

// "8.6 GB", "30 MB": sizes as colibri gives them, in units of 10^9 and
// 10^6 bytes - its catalogue's download and memory figures and its own
// download progress - so the page says what colibri's own setup says.
std::string Size(uint64_t bytes) {
    if (!bytes) return "—";
    char buffer[32];
    if (bytes >= 1000000000ull) {
        std::snprintf(buffer, sizeof(buffer), "%.1f GB", static_cast<double>(bytes) / 1e9);   // locale-ok: shown to the user
    } else if (bytes >= 1000000ull) {
        std::snprintf(buffer, sizeof(buffer), "%.0f MB", static_cast<double>(bytes) / 1e6);   // locale-ok: shown to the user
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.0f kB", static_cast<double>(bytes) / 1e3);   // locale-ok: shown to the user
    }
    return buffer;
}

std::string GbSize(double gb) {
    return Size(gb > 0 ? static_cast<uint64_t>(gb * 1e9 + 0.5) : 0);
}

std::string StageText(const UltraAI::ColibriInstallProgress& p) {
    using UltraAI::ColibriInstallStage;
    const std::string done  = Size(p.done);
    const std::string total = Size(p.total);
    switch (p.stage) {
        case ColibriInstallStage::FindingPython:
            return Tr("Looking for Python 3.10 or newer…");
        case ColibriInstallStage::DownloadingPython:
            return p.total ? TrF("Downloading Python {0}: {1} of {2}", p.item, done, total)
                           : TrF("Downloading Python {0}…", p.item);
        case ColibriInstallStage::UnpackingPython:
            return Tr("Unpacking Python…");
        case ColibriInstallStage::FindingRelease:
            return Tr("Looking up colibri's release…");
        case ColibriInstallStage::DownloadingColibri:
            return p.total ? TrF("Downloading colibri {0}: {1} of {2}", p.item, done, total)
                           : TrF("Downloading colibri {0}…", p.item);
        case ColibriInstallStage::UnpackingColibri:
            return Tr("Unpacking colibri…");
        case ColibriInstallStage::ListingModels:
            return Tr("colibri is measuring this computer for the models that fit…");
        case ColibriInstallStage::Preparing:
            return Tr("colibri's setup is choosing the engine for this computer…");
        case ColibriInstallStage::DownloadingModel: {
            if (!p.total) return Tr("Downloading the model…");
            std::string text = TrF("Downloading the model: {0} of {1}", done, total);
            if (p.bytesPerSecond > 0) {
                text += TrF(", {0} a second", Size(static_cast<uint64_t>(p.bytesPerSecond)));
            }
            if (p.secondsLeft >= 0) {
                text += TrF(", {0} left", Elapsed(std::chrono::seconds(p.secondsLeft)));
            }
            return text;
        }
        case ColibriInstallStage::Finishing:
            return Tr("The model is here; colibri's setup is finishing…");
    }
    return {};
}

// "Ternary-Bonsai-2-4B Q2_0 - 1.2 GB": the name and the download. Whether
// colibri recommends it is said under the list, which has no room for it.
std::string ModelItemText(const UltraAI::ColibriModelChoice& m) {
    return TrF("{0} - {1}", m.name, GbSize(m.downloadGb));
}

} // namespace

UltraAI::ColibriInstallOptions UltraAIColibriPage::InstallOptions() {
    UltraAI::ColibriInstallOptions options;
    options.cancel = cancel_;
    // Progress comes on the step's thread: shown on the UI thread, and not
    // at all once the window has closed.
    options.onProgress = [this, alive = alive_](const UltraAI::ColibriInstallProgress& p) {
        OnUiThread([this, alive, p]() {
            if (alive->load()) ShowInstallProgress(p);
        });
    };
    return options;
}

void UltraAIColibriPage::ShowInstallProgress(const UltraAI::ColibriInstallProgress& p) {
    if (cancel_ && cancel_->load()) return;   // "Stopping…" stays
    if (progressBar_) {
        progressBar_->SetValue(p.total ? 100.0 * static_cast<double>(p.done) /
                                             static_cast<double>(p.total)
                                       : 0.0);
    }
    if (progressText_) progressText_->SetText(StageText(p));
}

void UltraAIColibriPage::ShowInstallState() {
    if (!installText_ || !installButton_) return;
    const bool canInstall = UltraAI::ColibriCanInstall();
    const bool supported  = UltraAI::ColibriInstallPlatformHere().supported;
    const bool installed  = haveSetup_ && setup_.ready;
    std::string text;
    if (!canInstall) {
        text = Tr("This build of UltraAI cannot install colibri: install it with its own setup.");
    } else if (installed) {
        const std::string model = setup_.modelName.empty() ? setup_.modelCatalogueId
                                                           : setup_.modelName;
        text = TrF("colibri is installed with {0}. Another model can take its place: "
                   "colibri lists the ones that fit this computer.", model);
    } else if (!supported && !haveSetup_) {
        text = Tr("colibri publishes no ready-made program for this computer: build it from "
                  "its source (github.com/JustVugg/colibri).");
    } else {
        text = Tr("UltraAI can install colibri here: Python when this computer has none it can "
                  "use, colibri's release, then a model you pick from the ones that fit.");
    }
    installText_->SetText(text);
    // While the models are listed, picking one is the next step.
    if (installRow_) installRow_->SetVisible(!(modelRow_ && modelRow_->IsVisible()));
    installButton_->SetText(installed ? Tr("Choose another model") : Tr("Install colibri"));
    installButton_->SetDisabled(installing_->load() || !canInstall ||
                                (!supported && !haveSetup_));
}

void UltraAIColibriPage::ShowModels(const std::vector<UltraAI::ColibriModelChoice>& models) {
    // Text models that fit: the chat and translation dialogs talk to it,
    // and colibri's setup refuses one this computer cannot hold.
    models_.clear();
    for (const UltraAI::ColibriModelChoice& m : models) {
        if (m.fits && m.kind == "text") models_.push_back(m);
    }
    modelPicker_->ClearItems();
    int selected = 0;
    for (size_t i = 0; i < models_.size(); ++i) {
        modelPicker_->AddItem(ModelItemText(models_[i]), models_[i].id);
        if (haveSetup_ && models_[i].id == setup_.modelCatalogueId) {
            selected = static_cast<int>(i);
        } else if (models_[i].recommended && !(haveSetup_ && !setup_.modelCatalogueId.empty())) {
            selected = static_cast<int>(i);
        }
    }
    const bool any = !models_.empty();
    modelRow_->SetVisible(any);
    modelText_->SetVisible(any);
    if (any) {
        modelPicker_->SetSelectedIndex(selected, /*runNotifications=*/false);
        OnModelPicked();
    }
}

#endif

void UltraAIColibriPage::OnModelPicked() {
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    if (!modelPicker_ || !modelText_) return;
    const int index = modelPicker_->GetSelectedIndex();
    if (index < 0 || static_cast<size_t>(index) >= models_.size()) return;
    const UltraAI::ColibriModelChoice& m = models_[static_cast<size_t>(index)];
    // colibri's own description, in its words, then what it needs here.
    std::string text = m.summary;
    if (!text.empty()) text += "\n";
    if (m.recommended) text += Tr("colibri recommends it for this computer.") + " ";
    text += TrF("{0} to download; it needs {1} of memory and runs best with {2}.",
                GbSize(m.downloadGb), GbSize(m.ramMinGb), GbSize(m.ramGoodGb));
    if (m.tokensPerSecond > 0) {
        text += " " + TrF("colibri expects about {0} tokens a second here.",
                          OneDecimal(m.tokensPerSecond));
    }
    if (!m.licenseNote.empty()) text += "\n" + TrF("Licence: {0}", m.licenseNote);
    modelText_->SetText(text);
#endif
}

void UltraAIColibriPage::OnInstall() {
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    if (installing_->exchange(true)) return;
    cancel_ = std::make_shared<std::atomic<bool>>(false);
    SetInstalling(true);
    SetStatus("");
    const UltraAI::ColibriInstallOptions options = InstallOptions();
    std::thread([this, alive = alive_, installing = installing_, options]() {
        const UltraAI::ColibriRuntime runtime = UltraAI::InstallColibriRuntime(options);
        UltraAI::ColibriModelList list;
        if (runtime.ok) list = UltraAI::ListColibriModels(runtime, options);
        OnUiThread([this, alive, installing, runtime, list]() {
            installing->store(false);
            if (!alive->load()) return;
            SetInstalling(false);
            if (!runtime.ok) {
                SetStatus(runtime.cancelled ? Tr("Stopped: nothing was installed.")
                                            : TrF("colibri could not be installed: {0}",
                                                  runtime.error));
                ShowInstallState();
                return;
            }
            runtime_ = runtime;
            std::string done;
            if (runtime.colibriDownloaded && runtime.pythonDownloaded) {
                done = TrF("Installed colibri {0}, with Python {1}.", runtime.releaseTag,
                           runtime.pythonVersion);
            } else if (runtime.colibriDownloaded) {
                done = TrF("Installed colibri {0}; it runs on this computer's Python {1}.",
                           runtime.releaseTag, runtime.pythonVersion);
            } else if (runtime.pythonDownloaded) {
                done = TrF("Installed Python {0} for colibri.", runtime.pythonVersion);
            }
            if (!list.ok) {
                SetStatus((done.empty() ? std::string() : done + " ") +
                          (list.cancelled ? Tr("Stopped.")
                                          : TrF("colibri could not list its models: {0}",
                                                list.error)));
                ShowInstallState();
                return;
            }
            ShowModels(list.models);
            if (models_.empty()) {
                SetStatus((done.empty() ? std::string() : done + " ") +
                          Tr("None of colibri's models fits this computer's memory and disk."));
            } else {
                SetStatus((done.empty() ? std::string() : done + " ") +
                          Tr("Pick a model and install it."));
            }
            ShowInstallState();
        });
    }).detach();
#endif
}

void UltraAIColibriPage::OnInstallModel() {
#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    if (!modelPicker_ || !runtime_.ok) return;
    const int index = modelPicker_->GetSelectedIndex();
    if (index < 0 || static_cast<size_t>(index) >= models_.size()) return;
    if (installing_->exchange(true)) return;
    const UltraAI::ColibriModelChoice model = models_[static_cast<size_t>(index)];
    cancel_ = std::make_shared<std::atomic<bool>>(false);
    SetInstalling(true);
    SetStatus("");
    const bool wasRunning = status_.state != ColibriServerState::NotRunning;
    const UltraAI::ColibriInstallOptions options = InstallOptions();
    const UltraAI::ColibriRuntime runtime = runtime_;
    std::thread([this, alive = alive_, installing = installing_, options, runtime, model,
                 wasRunning]() {
        const UltraAI::ColibriSetupRun run = UltraAI::RunColibriSetup(runtime, model.id, options);
        OnUiThread([this, alive, installing, run, model, wasRunning]() {
            installing->store(false);
            if (!alive->load()) return;
            SetInstalling(false);
            if (!run.ok) {
                SetStatus(run.cancelled
                              ? Tr("Stopped: installing the model again goes on where it stopped.")
                              : TrF("{0} could not be installed: {1}", model.name, run.error));
                Refresh();
                return;
            }
            setup_     = run.setup;
            haveSetup_ = true;
            if (wasRunning) {
                // The server that runs still serves the model it was started with.
                SetStatus(TrF("{0} is installed: stop colibri and start it again to use it.",
                              model.name));
                Refresh();
                return;
            }
            SetStatus(TrF("{0} is installed; colibri is starting with it.", model.name));
            OnStart();
        });
    }).detach();
#endif
}

void UltraAIColibriPage::RestoreDefaults() {
    auto& settings = UltraAIAppSettings::Instance();
    settings.colibriAutostart = false;
    settings.Save();
    if (autostartBox_) autostartBox_->SetChecked(false);
}

} // namespace UltraAIApp
