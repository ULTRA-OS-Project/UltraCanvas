// Apps/UltraAIApp/UltraAIColibriPage.cpp
// The settings window's "Colibri" page (UltraAIColibriPage.h).
// Version: 0.2.0 - WatchColibriWait; "Open colibri's chat" only when the page answers
// Version: 0.1.0
// Last Modified: 2026-12-13
// Author: UltraAI Module

#include "UltraAIColibriPage.h"

#include "UltraAIAppSettings.h"
#include "UltraAIEndpoints.h"
#include "UltraAISettingsWidgets.h"

#include "UltraCanvasApplication.h"   // UltraCanvasApplicationBase::GetCurrent
#include "UltraCanvasUtils.h"         // OpenURL
#include "UltraLocalisation/UltraLocalisation.h"

#include <chrono>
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

UltraAIColibriPage::~UltraAIColibriPage() = default;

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

    statusLabel_ = MakeText("uai-col-status", "", kTextWidth, kNoteFontSize, NoteTextColor());
    parts.body->AddChild(statusLabel_);

    AddNote(parts, "uai-col-note1",
            Tr("colibri runs models far larger than this computer's memory - GLM, Kimi, "
            "DeepSeek, Qwen and others - by reading their experts from the disk as it "
            "answers. It is installed and set up on its own, from "
            "github.com/JustVugg/colibri (start-here.sh, or START-HERE.bat on Windows): "
            "its setup downloads the engine and the model it picks for this computer."));
    AddNote(parts, "uai-col-note2",
            Tr("UltraAI then finds it by itself: the provider \"colibri\" reads colibri's "
            "setup for its address and asks the server which model it serves - no URL, "
            "no model and no key to type. It serves one model and one answer at a time; "
            "the first answer waits while the model loads."));
    AddNote(parts, "uai-col-note3",
            Tr("Start and Stop run colibri's own launcher, which needs Python 3. colibri "
            "listens on port 8000 by default, as vLLM does: a server there that is not "
            "colibri is reported, not used."));

#ifndef ULTRAAI_HAS_COLIBRI_ADAPTER
    setupLabel_->SetText(Tr("This build of UltraAI has no colibri provider."));
    for (auto* button : {refreshButton_.get(), startButton_.get(), stopButton_.get(),
                         chatButton_.get(), endpointButton_.get(), defaultButton_.get()}) {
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
    const bool canLaunch = haveSetup_ && UltraAI::ColibriCanRunLauncher();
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

void UltraAIColibriPage::RestoreDefaults() {
    auto& settings = UltraAIAppSettings::Instance();
    settings.colibriAutostart = false;
    settings.Save();
    if (autostartBox_) autostartBox_->SetChecked(false);
}

} // namespace UltraAIApp
