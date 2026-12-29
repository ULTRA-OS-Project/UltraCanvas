// Apps/QRreader/ui/QRreaderWindow.h
// QRreader's window, which has two pages.
//
// The start page, on which nothing needs explaining: a place to drop a
// picture, and in it a QR code in a scanner's frame.
//
//   +--------------------------------------------------------------+
//   |  - - - - - - - - - - - - - - - - - - - - - - - - - - - - -   |
//   | |                       __         __                      | |
//   |                        |  +-------+  |                       |
//   | |                         |QR code|                       | |
//   |                        |__+-------+__|                       |
//   | |           Drop a picture of a QR code here              | |
//   |        or open a file, or paste a picture you copied         |
//   | |             [ Open picture ]  [ Paste ]                 | |
//   |  - - - - - - - - - - - - - - - - - - - - - - - - - - - - -   |
//   |      You see the link before it opens in your browser. ...   |
//   +--------------------------------------------------------------+
//
// And the picture, with what its codes say beside it:
//
//   +--------------------------------------------------------------+
//   | [<]  poster.jpg                       [Paste] [Open picture] |
//   | +-----------------------------------+  1 QR code found       |
//   | |  __                           __  |  +-------------------+ |
//   | | |                               | |  | www.example.com   | |
//   | |        the picture, the code      |  | Web address       | |
//   | |        in it outlined             |  | https://www....   | |
//   | | |__                           __| |  | [Copy][Open link] | |
//   | +-----------------------------------+  +-------------------+ |
//   +--------------------------------------------------------------+
//
// A picture can be dropped anywhere on the window and pasted with the
// keyboard on both pages. Nothing opens by itself: a code is a link nobody
// can read, so the site it goes to is shown first and a click - or Return,
// as the button has the focus - opens it.
//
// On a phone (QRreaderForm::Phone: Android, iOS, and `QRreader --phone`)
// nothing is dropped, and most codes are not in a picture yet. The start
// page scans, and there is a third page for that, the camera's:
//
//   +------------------+  +------------------+  +------------------+
//   |     __    __     |  | [<] Scan a QR .. |  | [<] name  [Scan] |
//   |    | +----+ |    |  | +--------------+ |  | +--------------+ |
//   |      |code|      |  | |__          __| |  | | the picture, | |
//   |    |_+----+_|    |  | |              | |  | | outlined     | |
//   |                  |  | |  what the    | |  | +--------------+ |
//   |  Scan a QR code  |  | |  camera sees | |  | 1 QR code found  |
//   | [ with the     ] |  | |__          __| |  | +--------------+ |
//   | [ camera       ] |  | +--------------+ |  | | www.examp... | |
//   | [Open] [Paste]   |  | Hold the camera..|  | | [Copy][Open] | |
//   | You see the ...  |  | [1x|2x|4x]  [L]  |  | +--------------+ |
//   +------------------+  +------------------+  +------------------+
//
// The first frame with a code in it is the picture, and the camera is off
// again. A code far away is brought nearer with the zoom - its steps, or two
// fingers on the picture - and one in the dark is lit with the light, [L];
// each is there where the phone's camera has it. Android's back key goes from the other two pages to the start page.
// Held sideways, what was one below the other is side by side. A picture
// another app opens with QRreader or shares with it is read like any other.
// Version: 0.3.0 - the camera's light and zoom; held sideways, what belongs to the camera is beside its picture
// Version: 0.2.0 - the phone's form: the camera, the layouts, pictures from other apps
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "PictureReader.h"
#include "core/QRContent.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasVideo.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasCard;
    class UltraCanvasContainer;
    class UltraCanvasLabel;
    class UltraCanvasQRCode;
    class UltraCanvasSegmentedControl;
    class UltraCanvasVideoRecorderElement;
}

namespace QRreader {

class QRViewfinder;
class QRPictureView;

enum class QRreaderForm { Desktop, Phone };

class QRreaderWindow {
public:
    explicit QRreaderWindow(UltraCanvas::UltraCanvasApplication& app, QRreaderForm form = QRreaderForm::Desktop);
    ~QRreaderWindow();

    bool Create();
    void Show();

    // Pictures given on the command line, or by another app of the phone:
    // read as dropped ones are.
    void OpenFiles(const std::vector<std::string>& paths);

    UltraCanvas::UltraCanvasWindow* Window() const { return window_.get(); }   // for its test

private:
    enum class Page { Start, Camera, Picture };

    // ----- The pages -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildStartPage();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildPhoneStartPage();
    std::shared_ptr<QRViewfinder> BuildSymbol();
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> BuildHeadline(const std::string& text);
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> BuildStartNote();
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> BuildPromise();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildCameraPage();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildReadPage();
    std::shared_ptr<UltraCanvas::UltraCanvasCard> BuildCard(const QRContent& content, int number);
    void ShowPage(Page page);
    // The phone's pages for a window of this size.
    void ArrangeForSize(int width, int height);

    // ----- A picture -----
    void ChooseFile();
    void Paste();
    void ShowPicture(const PictureSource& source, const std::shared_ptr<UltraCanvas::UCImage>& picture,
                     const std::string& name);
    void PutOnReadPage(const std::shared_ptr<UltraCanvas::UCImage>& picture, const std::string& name,
                       bool sharpPixels);
    void ShowCodes(const PictureReader::Codes& codes);

    // ----- The camera -----
    void Scan();                       // its page, and the system's question
    void OpenCamera();
    void CloseCamera();
    void LookAtFrame();
    void ShowFrame(const UltraCanvas::UCVideoFrame& frame, const PictureReader::Codes& codes);
    void ShowCameraProblem(const std::string& text, bool settingsHelp);
    // The light and the zoom the open camera has, none while it is closed.
    void OfferCameraTools();
    void SetZoom(double factor);
    void ShowZoom();                   // the camera's, on the steps
    void SetLight(bool on);

    // ----- What the person does -----
    bool OnWindowEvent(const UltraCanvas::UCEvent& event);
    void SetTargeted(bool targeted);
    void OpenContent(const QRContent& content);
    void CopyContent(const QRContent& content);

    // A line under what is shown: a problem in the danger colour, or news.
    void Say(const std::string& text, bool problem);
    void ApplyLook();
    // For scripts/android-emulator-qrreader.sh: with the debug log on, which
    // page is shown and where what it taps is.
    void LogTestPlaces() const;

    UltraCanvas::UltraCanvasApplication& app_;
    const bool phone_;
    const float controlHeight_;        // a finger wants more than a mouse
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> startPage_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> dropZone_;   // on a phone, all but the promise
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> startWords_;     // phone: what is under the symbol
    std::shared_ptr<QRViewfinder> codeFrame_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> codeTile_;
    std::shared_ptr<UltraCanvas::UltraCanvasQRCode> code_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> headline_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> startNote_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> openButton_;

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> cameraPage_;     // phone only, as all of these
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> cameraBody_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> cameraSide_;     // under the picture, or beside it
    std::shared_ptr<QRViewfinder> cameraFrame_;
    std::shared_ptr<UltraCanvas::UltraCanvasVideoRecorderElement> camera_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> cameraNote_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> cameraTools_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> zoomSteps_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> lightButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> scanButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> settingsButton_;

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> readPage_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> pictureName_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> readBody_;
    std::shared_ptr<QRViewfinder> pictureFrame_;
    std::shared_ptr<QRPictureView> pictureView_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> panel_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> found_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> advice_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> cards_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> readNote_;

    Page page_ = Page::Start;
    bool targeted_ = false;            // a file is held over the window
    bool noteIsProblem_ = false;
    bool onWhite_ = false;             // the picture can be seen through
    std::uint64_t pictureSerial_ = 0;  // the picture shown now: a late answer is for another
    UltraCanvas::TimerId scanTimer_ = UltraCanvas::InvalidTimerId;
    UltraCanvas::UCVideoFramePtr lookedAt_;    // the last frame given to the reader
    bool looking_ = false;             // and it has not answered yet
    bool cameraProblem_ = false;
    double zoom_ = 1.0;                // as set since "Scan": a camera opened again, after another
    bool light_ = false;               // app was in front, gets them back
    int themeHandler_ = 0;
    // What is posted from the camera's thread asks whether the window is there
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);

    // Last, so it goes first: its thread ends before what it answers to.
    PictureReader reader_;
};

} // namespace QRreader
