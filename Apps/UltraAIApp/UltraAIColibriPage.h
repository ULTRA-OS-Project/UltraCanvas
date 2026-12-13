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
//
// Every probe and launcher run is off the UI thread and reports through
// PostToUIThread; a report that comes after the window closed does
// nothing. After Start, the page asks the server again every two seconds
// until the model is in, so it shows Loading, then Ready.
// Version: 0.1.0
// Last Modified: 2026-12-13
// Author: UltraAI Module
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"

#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
#include "UltraAIColibri.h"
#endif

#include <atomic>
#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {
class UltraCanvasWindowBase;
}

namespace UltraAIApp {

#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
// A colibri server's state in words, for the page and the endpoint editor:
// "Ready at http://127.0.0.1:8000 - serves glm-5.2-colibri", ...
std::string ColibriServerText(const UltraAI::ColibriServerStatus& status);
#endif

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
    void SetStatus(const std::string& text);
    void SetBusy(bool busy);

#ifdef ULTRAAI_HAS_COLIBRI_ADAPTER
    // Show what a worker found.
    void Show(const UltraAI::ColibriSetup& setup, bool haveSetup,
              const std::string& setupError, const UltraAI::ColibriServerStatus& status);
    // Ask the server on a thread of its own; `afterStart`: keep asking while
    // the model loads.
    void ProbeOnThread(bool afterStart, std::string doneText);

    UltraAI::ColibriSetup        setup_;
    UltraAI::ColibriServerStatus status_;
    bool                         haveSetup_ = false;
#endif

    std::shared_ptr<std::atomic<bool>> alive_;
    // A probe or a launcher run in flight; shared with its thread.
    std::shared_ptr<std::atomic<bool>> busy_ = std::make_shared<std::atomic<bool>>(false);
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
};

} // namespace UltraAIApp
