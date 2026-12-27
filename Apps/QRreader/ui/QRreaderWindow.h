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
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "PictureReader.h"
#include "core/QRContent.h"

#include "UltraCanvasApplication.h"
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
}

namespace QRreader {

class QRViewfinder;
class QRPictureView;

class QRreaderWindow {
public:
    explicit QRreaderWindow(UltraCanvas::UltraCanvasApplication& app);
    ~QRreaderWindow();

    bool Create();
    void Show();

    // Pictures given on the command line, read as dropped ones are.
    void OpenFiles(const std::vector<std::string>& paths);

private:
    // ----- The pages -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildStartPage();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildReadPage();
    std::shared_ptr<UltraCanvas::UltraCanvasCard> BuildCard(const QRContent& content, int number);
    void ShowPage(bool reading);

    // ----- A picture -----
    void ChooseFile();
    void Paste();
    void ShowPicture(const PictureSource& source, const std::shared_ptr<UltraCanvas::UCImage>& picture,
                     const std::string& name);
    void ShowCodes(const PictureReader::Codes& codes);

    // ----- What the person does -----
    bool OnWindowEvent(const UltraCanvas::UCEvent& event);
    void SetTargeted(bool targeted);
    void OpenContent(const QRContent& content);
    void CopyContent(const QRContent& content);

    // A line under what is shown: a problem in the danger colour, or news.
    void Say(const std::string& text, bool problem);
    void ApplyLook();

    UltraCanvas::UltraCanvasApplication& app_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> startPage_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> dropZone_;
    std::shared_ptr<QRViewfinder> codeFrame_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> headline_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> startNote_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> openButton_;

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> readPage_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> pictureName_;
    std::shared_ptr<QRViewfinder> pictureFrame_;
    std::shared_ptr<QRPictureView> pictureView_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> found_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> advice_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> cards_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> readNote_;

    bool reading_ = false;             // the read page is the one shown
    bool targeted_ = false;            // a file is held over the window
    bool noteIsProblem_ = false;
    bool onWhite_ = false;             // the picture can be seen through
    std::uint64_t pictureSerial_ = 0;  // the picture shown now: a late answer is for another
    int themeHandler_ = 0;

    // Last, so it goes first: its thread ends before what it answers to.
    PictureReader reader_;
};

} // namespace QRreader
