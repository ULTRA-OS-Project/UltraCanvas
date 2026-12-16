// Apps/UltraSnip/ui/UltraSnipWindow.h
// UltraSnip's window: one bar at the top with Start, the shape (rectangle,
// window, whole screen) and the kind (picture, video) as icons, the delay,
// then Save as, Copy, Open folder and Edit in UltraPaint as icons, what just
// happened, and Settings; the last snip below it (the picture in an
// UltraCanvasZoomPanImage, a recording in the media viewer). Until there is
// a snip the window is the bar alone. The window hides itself while a snip
// is taken, so it is never in the picture, and comes back with the result.
// Version: 0.8.1 - the Print Screen key brings the bar up with every shape, Full screen too
// Version: 0.8.0 - printKeyProblem_: why the Print Screen key could not be taken, for the settings page
// Version: 0.7.0 - a whole-screen snip with more than one monitor asks which (OpenScreenChooser)
// Version: 0.6.2 - screenScale_: the capture's scale, for what is placed from its pixels
// Version: 0.6.1 - the bar over the selection on macOS too, at the top centre of its screen
// Version: 0.6.0 - the Print Screen key brings the bar up over the dimmed screen, as a start
//                  does (it opened the selection alone); the bar is kept above the selection
// Version: 0.5.2 - the bar on the screen the mouse pointer is on
// Version: 0.5.1 - the overlay is the framework's UltraCanvasScreenAreaPicker
// Version: 0.5.0 - the picture zooms (the wheel, about the cursor) and moves
//                  while zoomed (drag); a double-click fits it again
// Version: 0.4.0 - ApplyLook: the bar, the ground and the status line from the theme, again on a change
// Version: 0.3.0 - one bar at the top, icons, the bar alone until there is a snip
// Version: 0.2.0 - the settings window; pictures written in the chosen type and folder;
//                  the window stays hidden after a desktop snip when asked
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraSnipCapture.h"
#include "UltraSnipRecorder.h"
#include "UltraSnipRecordingBar.h"
#include "UltraSnipScreenChooser.h"
#include "UltraSnipSettings.h"
#include "UltraSnipTypes.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasScreenAreaPicker.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasButton;
class UltraCanvasContainer;
class UltraCanvasLabel;
class UltraCanvasMediaViewer;
class UltraCanvasSegmentedControl;
class UltraCanvasZoomPanImage;
}

namespace UltraSnip {

class UltraSnipWindow {
public:
    explicit UltraSnipWindow(UltraCanvas::UltraCanvasApplication& app);
    ~UltraSnipWindow();

    bool Create();
    void Show();
    // A request from the command line, the desktop or a second start: a
    // capture at once, or just the window forward
    void Present(const SnipRequest& request);
    // Resident for the session (--background, as UltraDesktop starts it):
    // closing the window hides it instead of ending UltraSnip, so the Print
    // Screen key and the desktop's snips find it running
    void SetResident(bool resident) { resident_ = resident; }
    // Begins a snip: the window hides, the delay passes, the screen is taken
    void StartCapture(const SnipRequest& request);
    // The bar at the top centre of the screen the mouse pointer is on, over
    // the screen already dimmed: the shape chosen on the bar can be dragged out (or a window
    // clicked) at once, without Start. Escape or a right click leaves the
    // bar alone; Start (with its delay) and Settings put the dim away first.
    void Arm();

private:
    enum class ResultKind { Nothing, Picture, Video };

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildToolbar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildContent();
    // The bar alone (no snip yet), or the bar with the snip under it
    void SetCompact(bool compact);
    void ApplySettingsToControls();
    // The Print Screen key, held while the setting says so (and given back
    // when it does not); a press brings the bar up over the dimmed screen
    // for a new snip, whatever the shape (Full screen too: Start takes it)
    void ApplyPrintKey();
    void OnPrintKey();
    SnipRequest RequestFromControls() const;

    // The capture, step by step
    void TakeScreen();
    // More than one monitor in a whole-screen capture: the frozen screen
    // dimmed behind a panel a monitor and All; a drag on the dimmed screen
    // takes an area instead
    void OpenScreenChooser(const std::vector<SnipScreen>& screens);
    void CloseScreenChooser();
    // The window out of the way, the delay, then ArmNow
    void BeginArm(int delaySeconds);
    void ArmNow();
    void Disarm();
    // No longer armed: the bar an ordinary window again, its line of news
    // and a snip that was on show back as they were
    void LeaveArmed();
    // Escape or a right click over the dimmed screen: the selection goes;
    // the bar stays for a start, and goes too where the Print Screen key
    // brought it up over a hidden window
    void CancelArmed();
    void PlaceBarTopCentre();
    // The selection's hint line under the bar, wherever its content lies
    // once the system has given the bar its title bar
    void PlaceHintUnderBar();
    std::vector<SnipWindowBounds> ListPickableWindows() const;
    void OnAreaChosen(const UltraCanvas::Rect2Di& area);
    void OnCaptureCancelled();
    void FinishPicture(const UltraCanvas::Rect2Di& area);
    void BeginRecording(const UltraCanvas::Rect2Di& area);
    void StopRecording();
    void OnRecordingFailed(const std::string& reason);
    void TickRecording();
    void ShowWindowAgain();
    void Fail(const std::string& message);

    // The result
    void ShowPicture();
    void ShowVideo(const std::string& path);
    void ShowNothing(const std::string& message);
    void UpdateActions();
    void SetStatus(const std::string& text, bool error = false);
    void ApplyLook();                                   // the colours set by hand, from the theme
    bool CopyPictureToClipboard();
    bool SavePictureTo(const std::string& path, std::string& error);
    void SaveAs();
    void OpenFolder();
    void EditInPaint();
    void OpenSettings();
    bool OnKey(const UltraCanvas::UCEvent& event);

    UltraCanvas::UltraCanvasApplication& app_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    UltraSnipSettings settings_;
    UltraCanvas::UltraCanvasGlobalShortcut printKey_;   // the Print Screen key, taken from the system
    std::string printKeyProblem_;                       // why it could not be taken; "" when it was or is not wanted
    bool resident_ = false;                             // --background: a close hides the window

    // The bar
    std::shared_ptr<UltraCanvas::UltraCanvasButton> startButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> modes_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> kinds_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> delays_;
    // The result
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> content_;
    std::shared_ptr<UltraCanvas::UltraCanvasZoomPanImage> picture_;
    std::shared_ptr<UltraCanvas::UltraCanvasMediaViewer> viewer_;
    // The actions and options, in the bar after the choices
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> actions_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> saveButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> copyButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> folderButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> paintButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> settingsButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> status_;
    bool statusError_ = false;                          // the status line says what went wrong
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> bar_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> actionsRule_;
    int themeHandler_ = 0;                              // UltraCanvasTheme change handler: ApplyLook

    bool compact_ = true;                               // the bar alone
    int openHeight_ = 600;                              // the window's height opened out

    // A capture in flight
    SnipRequest pending_;
    bool capturing_ = false;
    bool windowWasShown_ = false;
    bool armed_ = false;                                // the dimmed screen is up under the bar
    bool armedByKey_ = false;                           // ... for the Print Screen key, not for a start
    bool shownBeforeArm_ = false;                       // the window was on screen when the key was pressed
    std::string statusBeforeArm_;                       // the line of news the armed bar's hint replaced
    bool statusErrorBeforeArm_ = false;
    UltraCanvas::TimerId delayTimer_ = 0;
    UltraCanvas::TimerId hintTimer_ = 0;                // PlaceHintUnderBar once the bar has its frame
    UltraCanvas::DesktopScreenImage shot_;              // the frozen screen
    UltraCanvas::Rect2Di screenBounds_;                 // where the shot lies
    float screenScale_ = 1.0f;                          // the shot's pixels per unit a window is placed in
    std::unique_ptr<UltraCanvas::UltraCanvasScreenAreaPicker> overlay_;   // the dimmed screen
    std::unique_ptr<UltraSnipScreenChooser> screenChooser_;               // which monitor, over the dim
    std::unique_ptr<UltraSnipRecorder> recorder_;
    std::unique_ptr<UltraSnipRecordingBar> recordingBar_;
    UltraCanvas::TimerId recordingTimer_ = 0;

    // The result
    ResultKind result_ = ResultKind::Nothing;
    UltraCanvas::ClipboardDib::RgbaImage resultImage_;  // the picture
    std::vector<uint8_t> resultPng_;                    // ... as PNG
    std::string resultPath_;                            // where it is on disk; "" when unsaved
};

} // namespace UltraSnip
