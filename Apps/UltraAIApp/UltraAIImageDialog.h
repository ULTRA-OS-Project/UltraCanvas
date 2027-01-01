// Apps/UltraAIApp/UltraAIImageDialog.h
// The Image Generation window: a picture from a description, or a picture
// changed by one. It shows the picture while it is made (the provider's rough
// previews), then the finished one, and saves it. Every picture made while
// the window is open stays in it (Previous / Next), so a new try never
// replaces one that took minutes.
//
// It runs on this computer ("local": FLUX.2 klein on the local runtime's
// sd-server) unless another provider is picked: an endpoint whose modes
// include Image Generation, or a registered provider by its id, with the
// model, API key and ComfyUI workflow under "Show settings".
//
// Every picture goes through IImageGen::GenerateJob on a worker thread; the
// events come back to the UI thread. Cancel reaches the engine.
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraAI Module
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImageViewer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTimer.h"
#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"

#include "UltraAIEndpoints.h"
#include "UltraAIImageGen.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace UltraAIApp {

class UltraAIImageDialog : public UltraCanvas::UltraCanvasModalDialog {
public:
    UltraAIImageDialog();
    ~UltraAIImageDialog() override;

    void CreateImageDialog();

private:
    // Where a picture can be made: the picker's entries.
    struct Place {
        std::string providerId;
        std::optional<Endpoint> endpoint;   // a configured endpoint of that provider
    };

    // A finished picture.
    struct Made {
        UltraAI::MediaBlob image;
        uint64_t seed = 0;
        int32_t width = 0;
        int32_t height = 0;
        std::string savedPath;              // "" until it is saved
    };

    // One run, shared with its worker thread: Cancel can come before the
    // provider has handed over the handle.
    struct Run {
        std::mutex mutex;
        bool cancelled = false;
        UltraAI::StreamHandle handle;
        void Cancel();
        bool IsCancelled();
        void SetHandle(UltraAI::StreamHandle h);
    };

    void BuildTopRow();
    void BuildPrompt();
    void BuildOptionsRow();
    void BuildSettingsPanel();
    void BuildPictureArea();
    void BuildActionRow();

    void RebuildPlaces(const std::string& selectEndpointId = "");
    const Place* SelectedPlace() const;
    void OnPlaceChanged();
    void OnOpenSettings();
    void OnToggleSettings();

    // The sizes on offer: the usual ones, or - for a picture to change - that
    // picture's own shape in three sizes. The one picked before is kept.
    void RebuildSizes();
    void SelectStartSize();

    void OnPickSource();
    void SetSource(UltraAI::MediaBlob picture, const std::string& name);
    void OnRemoveSource();

    void OnCreate();
    // Reads the form into `request` and `config`; false with `error` when
    // something typed cannot be used.
    bool ReadForm(UltraAI::ImageGenRequest& request, UltraAI::ImageGenConfig& config, std::string& error);
    void StartRun(const UltraAI::ImageGenRequest& request, const UltraAI::ImageGenConfig& config);
    void OnRunEvent(const UltraAI::ImageJobEvent& event);
    void OnRunEnded(const UltraAI::Error& error);
    void OnCancel();
    void UpdateRunStatus();

    void Show(size_t index);
    void OnSave();
    bool WritePicture(const std::string& path, const UltraCanvas::FileSaveImageSize& size, std::string& error);
    bool OnWindowClosing();
    void UpdateButtons();
    void SetStatus(const std::string& text);

    // Widgets.
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown>     placePicker_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>       panelButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        promptLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea>     prompt_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown>     sizePicker_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown>     countPicker_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>       sourceButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        sourceLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>       sourceRemoveButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer>    panel_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>    modelInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>    otherSizeInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>    stepsInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>    seedInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>    keyInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>    workflowInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasZoomPanImage> view_;
    std::shared_ptr<UltraCanvas::UltraCanvasGaugeDiagramElement> progressBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        statusLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>       createButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>       saveButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>       changeButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>       previousButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>       nextButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        whichLabel_;

    std::vector<Place> places_;                       // aligned with the picker's items
    std::vector<std::pair<int32_t, int32_t>> sizes_;  // aligned with the size picker; 0 x 0 = the provider's own

    std::optional<UltraAI::MediaBlob> source_;        // the picture to change
    int32_t sourceWidth_ = 0;
    int32_t sourceHeight_ = 0;

    std::vector<Made> made_;
    size_t shown_ = 0;

    std::shared_ptr<Run> run_;                        // null while nothing runs
    std::chrono::steady_clock::time_point runStart_;
    std::string runState_;                            // "Step 2 of 4", without the time
    UltraCanvas::TimerId runTimer_ = UltraCanvas::InvalidTimerId;
    bool closeConfirmed_ = false;

    // Flipped in the destructor so a late delivery becomes a no-op instead
    // of calling into a destroyed window (as in the other service dialogs).
    std::shared_ptr<std::atomic<bool>> uiAlive_ = std::make_shared<std::atomic<bool>>(true);

    static constexpr long kW = 860;
    static constexpr long kH = 720;
};

} // namespace UltraAIApp
