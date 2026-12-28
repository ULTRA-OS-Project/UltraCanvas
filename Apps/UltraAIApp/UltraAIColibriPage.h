// Apps/UltraAIApp/UltraAIColibriPage.h
// The settings window's "Colibri" page (Services > Colibri): colibri
// (github.com/JustVugg/colibri), a separate program that runs very large
// models - GLM, Kimi, DeepSeek, Qwen and others - on this computer and
// serves them to UltraAI as the `colibri` provider (UltraAIColibri.h).
//
// - What colibri's own setup chose: the model, the backend, the folder
//   (setup.json in colibri's setup home), or that it is not set up.
// - Its server: not running, loading the model, ready (the model it serves
//   and its context), another program on its port, or a key it asks for.
// - Refresh, Start and Stop (colibri's own launcher, `coli start` /
//   `coli stop`), and "Open colibri's chat" (its own web page).
// - "Add chat endpoint": an endpoint for the chat and translation dialogs
//   (provider "colibri", no URL, no model, no key: the adapter finds them);
//   "Use by default": colibri as the default provider for chat and
//   translation (Services > Default providers).
// - "Start colibri when a chat needs it" (UltraAIAppSettings::
//   colibriAutostart): a colibri endpoint then starts the server, and waits
//   for its model, on the first request.
// - "Install colibri" (UltraAI::InstallColibriRuntime): a portable Python
//   when this computer has no 3.10 or newer, and colibri's release; then a
//   list of the models that fit this computer, and "Install model"
//   (UltraAI::RunColibriSetup), which downloads the one picked and starts
//   colibri with it. Each step shows its progress and can be cancelled; a
//   model download that is stopped (Cancel, or the window closed) goes on
//   where it stopped the next time. With colibri set up, the same button
//   offers another model.
//
// Every probe and launcher run is off the UI thread and reports through
// PostToUIThread; a report that comes after the window closed does
// nothing. After Start, the page asks the server again every two seconds
// until the model is in, so it shows Loading, then Ready.
//
// WatchColibriWait, below, is the chat and translation dialogs': what a
// request to colibri is waiting for, while it waits.
// Version: 0.3.1 - installRow_: Install colibri hidden while the models are listed
// Version: 0.3.0 - Install colibri: Python, colibri's release, a model picked from the
//                  ones that fit, with progress and Cancel
// Version: 0.2.0 - WatchColibriWait
// Version: 0.1.0
// Last Modified: 2026-12-14
// Author: UltraAI Module
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"

#include "UltraAITextLLM.h"   // UltraAI::TextLLMConfig

#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
#include "UltraAIColibri.h"
#endif

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasWindowBase;
}

namespace UltraAIApp {

#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
// A colibri server's state in words, for the page and the endpoint editor:
// "Ready at http://127.0.0.1:8000 - serves glm-5.2-colibri", ...
std::string ColibriServerText(const UltraAI::ColibriServerStatus& status);
#endif

// While a request to colibri waits for its first words - colibri starting,
// loading a model that can take minutes, reading its experts from the disk
// for the first answer - say what it is waiting for. For a `config` whose
// provider is "colibri" (anything else: nothing happens), a thread of its
// own asks the server every two seconds (UltraAI::ProbeColibriServerFor)
// and hands `show`, on the UI thread, a line with the time so far:
// "colibri is loading its model - 1:20 so far; the largest take minutes."
// It stops once `waiting` is false - the caller clears it at the first
// event of the answer and when the request ends - or `alive` is (the
// dialog closed); `show` is not called after either.
void WatchColibriWait(const UltraAI::TextLLMConfig& config,
                      std::shared_ptr<std::atomic<bool>> alive,
                      std::shared_ptr<std::atomic<bool>> waiting,
                      std::function<void(const std::string&)> show);

class UltraAIColibriPage {
public:
    // `alive` is the settings window's flag: a report that arrives after the
    // window closed does nothing.
    explicit UltraAIColibriPage(std::shared_ptr<std::atomic<bool>> alive);
    ~UltraAIColibriPage();

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build(
        UltraCanvas::UltraCanvasWindowBase* parent);

    // Read colibri's setup and ask its server, off the UI thread. Called
    // when the page is shown.
    void Refresh();

    // The page's "Restore defaults": colibri is not started on its own.
    void RestoreDefaults();

    // The window's to fill in: an endpoint was added (the Accounts list is
    // rebuilt), the default providers changed (their page follows).
    std::function<void()> onEndpointsChanged;
    std::function<void()> onDefaultsChanged;

private:
    void OnStart();
    void OnStop();
    void OnOpenChat();
    void OnAddEndpoint();
    void OnUseByDefault();
    void OnInstall();
    void OnInstallModel();
    void OnCancelInstall();
    void OnModelPicked();
    void SetStatus(const std::string& text);
    void SetBusy(bool busy);
    // The install block while a step runs: progress and Cancel shown, the
    // other buttons off.
    void SetInstalling(bool installing);

#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    // Show what a worker found. `chatPageUp`: colibri's own chat page
    // answers (UltraAI::ColibriChatPageAnswers) - not when it was started
    // with `coli serve`.
    void Show(const UltraAI::ColibriSetup& setup, bool haveSetup,
              const std::string& setupError, const UltraAI::ColibriServerStatus& status,
              bool chatPageUp);
    // Ask the server on a thread of its own; `afterStart`: keep asking while
    // the model loads.
    void ProbeOnThread(bool afterStart, std::string doneText);
    // The install block's text and button for what Show found.
    void ShowInstallState();
    void ShowInstallProgress(const UltraAI::ColibriInstallProgress& progress);
    // The models that fit, in the picker.
    void ShowModels(const std::vector<UltraAI::ColibriModelChoice>& models);
    // An install step's options: colibri's own folders, this run's cancel
    // flag, and progress handed to the UI thread.
    UltraAI::ColibriInstallOptions InstallOptions();

    UltraAI::ColibriSetup        setup_;
    UltraAI::ColibriServerStatus status_;
    bool                         haveSetup_ = false;
    bool                         chatPageUp_ = false;
    // What "Install colibri" found or installed: the Python and the
    // launcher "Install model" runs.
    UltraAI::ColibriRuntime                  runtime_;
    std::vector<UltraAI::ColibriModelChoice> models_;   // the picker's, in its order
#endif

    std::shared_ptr<std::atomic<bool>> alive_;
    // A probe or a launcher run in flight; shared with its thread.
    std::shared_ptr<std::atomic<bool>> busy_ = std::make_shared<std::atomic<bool>>(false);
    // An install step in flight, and the flag that stops it (set when the
    // page goes, too).
    std::shared_ptr<std::atomic<bool>> installing_ = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<bool>> cancel_;
    UltraCanvas::UltraCanvasWindowBase* parent_ = nullptr;

    std::shared_ptr<UltraCanvas::UltraCanvasLabel>    setupLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>    serverLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>   refreshButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>   startButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>   stopButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>   chatButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>   endpointButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>   defaultButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> autostartBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>    statusLabel_;

    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     installText_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> installRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    installButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> modelRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown>  modelPicker_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    installModelButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     modelText_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> progressRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasGaugeDiagramElement> progressBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    cancelButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     progressText_;
};

} // namespace UltraAIApp
