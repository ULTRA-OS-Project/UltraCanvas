// Apps/UltraAIApp/UltraAIPoolPages.h
// The settings window's "Ultra AI Pool" section, two pages:
//
// - "Share this computer" (UltraAIPoolSharePage): join a pool - its address,
//   a name for its administrator, an invitation, where the computer is on
//   the map - then tick what may answer (installed chat models, chat
//   endpoints of the Accounts page), when it may (away from the computer, on
//   mains power), and start or stop. What was given so far comes from the
//   pool.
// - "Capacity and map" (UltraAIPoolMapPage): what is connected to the pool
//   now, where the offers and the universities and schools are, and the last
//   24 hours. It needs no account.
//
// The sharing itself is UltraAIPoolSharing.h's and goes on when this window
// is closed. Every call to the pool is off the UI thread; a report that
// comes after the window closed does nothing.
// Version: 0.2.0 - sharing while UltraAI is closed; the user's own AI comes first
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module
#pragma once

#include "UltraAIPoolSharing.h"
#include "UltraAISettingsWidgets.h"

#include "Plugins/Charts/UltraCanvasChartDataStructures.h"
#include "Plugins/Charts/UltraCanvasSpecificChartElements.h"
#include "UltraCanvasMapView.h"

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasWindowBase;
}

namespace UltraAIApp {

class UltraAIPoolSharePage {
public:
    explicit UltraAIPoolSharePage(std::shared_ptr<std::atomic<bool>> alive);
    ~UltraAIPoolSharePage();

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build(UltraCanvas::UltraCanvasWindowBase* parent);
    // When the page is shown: the models and endpoints again, and what the
    // pool says of this donor.
    void Refresh();
    // "Restore defaults": only while away, only on mains power.
    void RestoreDefaults();

private:
    void BuildJoin(UltraCanvas::UltraCanvasContainer& body);
    void BuildShare(UltraCanvas::UltraCanvasContainer& body);
    void ShowState();
    void ShowSources();
    void ShowGiven();
    void AskPool();                 // what it says of this donor
    void OnJoin();
    void OnLeave();
    void OnDailyTokens();
    void OnBackground(bool on);
    void OfferBackground();         // asked once, when sharing is first started
    void SetNote(const std::string& text);

    std::shared_ptr<std::atomic<bool>> alive_;
    UltraCanvas::UltraCanvasWindowBase* parent_ = nullptr;
    int                       listener_ = 0;        // with UltraAIPoolSharing
    bool                      busy_ = false;        // joining or leaving
    std::vector<PoolSource>   sources_;
    int64_t                   answersSeen_ = 0;     // of the worker, when the pool was asked last
    bool                      askFailed_ = false;   // the note says that the pool did not answer
    bool                      listed_ = false;      // sources_ has come
    UltraAI::PoolDonor        donor_;               // what the pool said last; id empty: nothing yet

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> joinBlock_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> address_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> name_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> contact_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> invite_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>  onMapBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     mapHint_;
    std::shared_ptr<UltraCanvas::UltraCanvasMapView>   map_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    joinButton_;

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> shareBlock_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     joinedLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> offers_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     noOffers_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> apiBlock_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>  termsBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> dailyTokens_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>  awayBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>  mainsBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>  backgroundBox_;     // null where it cannot be done
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    startButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    stopButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    leaveButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     stateLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     givenLabel_;

    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     noteLabel_;
};

class UltraAIPoolMapPage {
public:
    explicit UltraAIPoolMapPage(std::shared_ptr<std::atomic<bool>> alive);

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build(UltraCanvas::UltraCanvasWindowBase* parent);
    // When the page is shown, and by its button: ask the pool.
    void Refresh();

private:
    void Show(const UltraAI::PoolCapacity& capacity);

    std::shared_ptr<std::atomic<bool>> alive_;
    UltraCanvas::UltraCanvasWindowBase* parent_ = nullptr;
    int  asked_ = 0;            // the last question to the pool; an older one's answer is dropped

    std::array<std::shared_ptr<UltraCanvas::UltraCanvasLabel>, 4> figures_;
    std::shared_ptr<UltraCanvas::UltraCanvasMapView>          map_;
    std::shared_ptr<UltraCanvas::UltraCanvasLineChartElement> chart_;
    std::shared_ptr<UltraCanvas::ChartDataVector>             chartData_;
    std::shared_ptr<std::vector<std::string>>                 chartTexts_ =
        std::make_shared<std::vector<std::string>>();       // each point's, for the pointer
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>            models_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>           openButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>            note_;
};

} // namespace UltraAIApp
