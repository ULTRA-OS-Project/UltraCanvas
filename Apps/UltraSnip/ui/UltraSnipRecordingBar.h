// Apps/UltraSnip/ui/UltraSnipRecordingBar.h
// The small bar that floats beside the area being recorded: the red mark
// and the elapsed time, the switches of the computer's sound and the
// microphone, Pause / Resume and Stop. A notification-type window
// (kept above everything, on every virtual desktop, never taking the
// keyboard), placed outside the recorded area where there is room, so it
// stays out of the recording.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasWindow.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {
class UltraCanvasButton;
class UltraCanvasLabel;
}

namespace UltraSnip {

class UltraSnipRecordingBar {
public:
    enum class Sound { Computer, Microphone };

    UltraSnipRecordingBar();
    ~UltraSnipRecordingBar();

    // Which sound this recording can be given, before Open: the bar has a
    // button for each
    void OfferSound(bool computer, bool microphone) { offersComputer_ = computer; offersMicrophone_ = microphone; }

    // Opens the bar beside `area` (screen pixels), on `screen` (the capture
    // the area was chosen from, in the same pixels); `pixelsPerUnit` is that
    // capture's scale (DesktopScreenImage::scale), which turns both into
    // the units the bar's window is placed in
    bool Open(const UltraCanvas::Rect2Di& area, const UltraCanvas::Rect2Di& screen, float pixelsPerUnit = 1.0f);
    void Close();
    bool IsOpen() const { return window_ != nullptr; }

    // The elapsed time shown, and whether the recording is paused
    void SetElapsed(double seconds, bool paused);
    // What the sound buttons show: whether each is in the recording now
    void SetSound(bool computer, bool microphone);
    // Why a sound could not be switched on, beside its button
    void ShowSoundProblem(Sound sound, const std::string& reason);

    std::function<void()> onPause;
    std::function<void()> onResume;
    std::function<void()> onStop;
    // A sound button was pressed: the sound is wanted in the recording or no
    // longer. SetSound says what came of it.
    std::function<void(Sound sound, bool on)> onSound;

private:
    // The width that holds the bar's content at its widest, in this language.
    int BarWidth() const;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> MakeSoundButton(Sound sound);
    void ShowSoundState(Sound sound);
    void Forget();

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> mark_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> time_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> computer_;      // null: not offered
    std::shared_ptr<UltraCanvas::UltraCanvasButton> microphone_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> pause_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> stop_;
    bool paused_ = false;
    bool offersComputer_ = false, offersMicrophone_ = false;
    bool computerOn_ = false, microphoneOn_ = false;
};

} // namespace UltraSnip
