// include/UltraCanvasScreenAreaPicker.h
// Choosing an area of the screen: the screen frozen in a borderless window
// the size of the screen, dimmed, with a rectangle dragged over it, or the
// window under the pointer lit and taken with a click. Escape or a right
// click gives up; Enter takes the window under the pointer (Window mode) or
// the whole screen. The answer is a rectangle in screen pixels; the pixels
// of it come from the capture the picker was opened on (ScreenArea::CropToRgba).
//
//   DesktopScreenImage shot;
//   if (UltraCanvasDesktopShell::CaptureScreenImage(shot, &error)) {
//       picker = std::make_unique<UltraCanvasScreenAreaPicker>();
//       picker->onSelected = [&](const Rect2Di& area) {
//           ClipboardDib::RgbaImage image;
//           ScreenArea::CropToRgba(shot, area, image);   // then EncodePng, ...
//       };
//       picker->Open(shot, ScreenAreaMode::Rectangle, ScreenArea::ListPickableWindows(), &error);
//   }
//
// Hide the program's own windows before the capture if they are not to be in
// it (UltraSnip and ChatCube wait a moment after hiding: the window system
// takes the window off the screen after the call returns).
//
// The picker is over everything and answers whatever had the keyboard. Its
// window is kept above every other (WindowConfig::alwaysOnTop): asked for by
// a key no window was given - Print Screen through a hook - the program has
// not had the last input, and Windows and many X11 window managers then
// leave a new window under the one in use, without the keyboard. For the
// same reason Escape and Enter are held for the whole desktop while the
// picker is open (UltraCanvasGlobalShortcut, on Windows and X11), so they
// reach it wherever the keyboard is. A window of the program's own that
// belongs over the picker (a bar) is kept above it with
// UltraCanvasWindowBase::SetAlwaysOnTop(true) and raised after Open.
//
// Screen pixels are the pixels of UltraCanvasDesktopShell::ListScreens and
// of the capture. On macOS windows are placed in points, which ListScreens
// counts there too, and the capture is one display in its own pixels - the
// one the mouse pointer is on; the picker turns one into the other with
// the capture's scale (DesktopScreenImage::scale) and opens on that
// display, above the menu bar and the Dock. GetPlacement says where the
// picker lies in the units of ListScreens on every platform.
//
// The mouse pointer magnification glass - UltraPaint's, for the same end: a
// square in a corner of the screen that shows the capture's pixels around
// the pointer enlarged, with a crosshair on the pointer's own pixel and the
// rectangle being dragged drawn over them, so a corner of the area can be
// put on a pixel. It shows while an area is chosen (Rectangle mode, and a
// drag in Window mode), takes no click - a drag passes beneath it - and
// moves to another corner when the pointer comes near. On by default, four
// times the screen's size, 180 logical pixels across; SetMagnifier changes
// that or turns it off. It lies in the very corner; a caller with a window
// of its own over the picker (a bar) says where that is (SetCoveredArea),
// and a corner the window reaches gives way to it.
//
// One monitor at a time: with several monitors a drag stays on the one it
// began on - the rectangle stops at that monitor's edges, wherever the
// pointer goes on - and the size label beside the rectangle keeps to that
// monitor too: under the rectangle, or over it when the rectangle comes
// near the monitor's bottom, or just inside its bottom edge when it fills
// the monitor's height. The monitors are ListScreens', read at Open; a
// lit window in Window mode places its label on the monitor its middle is on.
// The hint line lies across the top of the monitor the pointer is on (or
// centred under a point the caller gives, SetHintCentreX: its bar), and the
// magnification glass in a corner of that monitor.
//
// Screen marks: SetScreenMarks puts a large label in the middle of each
// rectangle it is given - a monitor's, numbered 1, 2, 3 - over the dimmed
// screen, so a choice of monitor made in a window of the caller's beside the
// picker can be matched with the screens. Under the rectangle being dragged
// and the hint; none unless set.
//
// Moved here from UltraSnip (Apps/UltraSnip/ui/UltraSnipOverlay.*,
// UltraSnipCapture.*), which it serves along with ChatCube's screenshot
// button. Docs: Docs/UltraCanvas/UltraCanvasScreenAreaPicker.md
// Version: 1.6.0 - the hint and the glass on one monitor: the hint centred on the pointer's
//                  monitor, or under a point the caller gives (SetHintCentreX - a bar over the
//                  picker), the glass in a corner of the pointer's monitor; both went by the
//                  whole desktop, across two monitors' seam or in a corner off any monitor
// Version: 1.5.0 - a drag stays on the monitor it began on; the size label keeps to that
//                  monitor, over the rectangle near its bottom (ScreenIndexAt, KeepInRect,
//                  PlaceSizeLabel); it went by the whole desktop, off a shorter monitor's foot
// Version: 1.4.0 - SetScreenMarks: a large number (or any short text) drawn in the middle of each
//                  monitor of the dimmed screen, as display settings identify them - for a choice
//                  of monitor made beside the picker (UltraSnip's Full screen with several)
// Version: 1.3.1 - SetCoveredArea: the glass lies in the very corner and gives way only to what
//                  the caller keeps over the picker (it started where the hint starts)
// Version: 1.3.0 - the mouse pointer magnification glass (SetMagnifier), as UltraPaint has it
// Version: 1.2.2 - X11, Windows: at a display scale above 1 (125 %, 150 %, 200 %) the picker is
//                  the size of the capture and shows it one pixel to one; it was that many
//                  times too large, and a drag chose other pixels than it showed
// Version: 1.2.1 - macOS: the picker opens on the display the capture shows (any of them)
// Version: 1.2.0 - GetPlacement: the screen rectangle the picker covers, in the units windows
//                  are placed in (a bar kept above it goes onto a monitor it covers)
// Version: 1.1.0 - the picker's window is kept above every other, and Escape and Enter are held
//                  for it while it is open: it answers after a key that no window had (the
//                  Print Screen key through a hook), when the system leaves the keyboard elsewhere
// Version: 1.0.0 - from UltraSnip's overlay 0.4.0 and its capture helpers
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASSCREENAREAPICKER_H
#define ULTRACANVASSCREENAREAPICKER_H

#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

class UltraCanvasImageElement;

// What a press of Enter takes, and what a click takes: a dragged rectangle
// (Enter: the whole screen), a window (a click on it; Enter: the one under
// the pointer), or the whole screen (the caller takes it without the picker)
enum class ScreenAreaMode { Rectangle, Window, FullScreen };

// A window the picker can light and take: its outer rectangle in screen pixels
struct ScreenAreaWindow {
    uint64_t id = 0;
    std::string title;
    Rect2Di bounds;
};

// A label drawn large in the middle of a rectangle of the screen (screen
// pixels, the capture's): a monitor and its number
struct ScreenAreaMark {
    Rect2Di bounds;
    std::string text;
};

namespace ScreenArea {

// The rectangle between two corners of a drag, either way round, both
// corners inside it (a click without a drag is a 1 x 1 rectangle)
Rect2Di RectBetween(const Point2Di& a, const Point2Di& b);

// `rect` cut down to `bounds`; empty (width or height 0) when they do not meet
Rect2Di ClipRect(const Rect2Di& rect, const Rect2Di& bounds);

// The screen area `area` (screen pixels) out of `shot` - whose own x / y say
// where it lies - as straight RGBA, opaque: what ClipboardDib::EncodePng,
// the clipboard and the image element take. The area is clipped to the
// shot; false when nothing of it is in the shot.
bool CropToRgba(const DesktopScreenImage& shot, const Rect2Di& area, ClipboardDib::RgbaImage& out,
                Rect2Di* taken = nullptr);

// The index in `windows` (bottom first, as ListWindows lists them) of the
// topmost window under `point`; -1 when none is
int TopmostWindowAt(const std::vector<ScreenAreaWindow>& windows, const Point2Di& point);

// The index in `screens` of the monitor `point` is on; where it is on
// none of them (the gap between two monitors of different sizes, which the
// picker covers too), the nearest one. -1 when `screens` is empty.
int ScreenIndexAt(const std::vector<Rect2Di>& screens, const Point2Di& point);

// `point` moved the least way into `rect`: onto its last column or row
// where it lies past it. As it is when `rect` is empty.
Point2Di KeepInRect(const Point2Di& point, const Rect2Di& rect);

// Where the size label (`width` x `height`) of the rectangle `hole` goes
// on `screen`: centred under it with `gap` between; above it with the same
// gap where there is no room under it before the screen's bottom; just
// inside its bottom edge where there is room neither under nor over it.
// Kept on the screen from side to side.
Rect2Df PlaceSizeLabel(const Rect2Df& hole, float width, float height, const Rect2Df& screen, float gap);

// The mouse pointer magnification glass: how large the square may be
// (logical pixels) and how many times the screen's size it shows. The sizes
// are UltraPaint's; the factor goes further (UltraPaint's ends at four, on
// top of a view that zooms itself) and starts at four times, a pixel being
// all a corner of a snip is placed by.
constexpr int kMinMagnifierSize = 100;
constexpr int kMaxMagnifierSize = 400;
constexpr int kDefaultMagnifierSize = 180;
constexpr int kMinMagnifierFactor = 2;
constexpr int kMaxMagnifierFactor = 6;
constexpr int kDefaultMagnifierFactor = 4;

// The windows Window mode offers: every window of
// UltraCanvasDesktopShell::ListWindows that is not minimized and not kept
// out of the taskbar, with its bounds, bottom first. Empty where the
// platform lists no windows (the picker then offers rectangles only).
std::vector<ScreenAreaWindow> ListPickableWindows();

} // namespace ScreenArea

// ui-reuse-exempt: the marquee itself - a self-rendered view of the dimmed
// screen, the rectangle being dragged, its size and the hint; the frozen
// screen is the image element beneath it.
class UltraCanvasScreenAreaSelection : public UltraCanvasUIElement {
public:
    // A window the marquee can light, in the element's (logical) coordinates
    struct Window {
        Rect2Df bounds;
        std::string title;
    };

    explicit UltraCanvasScreenAreaSelection(const std::string& identifier);

    // Changed while open: switched to Window, the window under the pointer
    // is lit at once
    void SetMode(ScreenAreaMode mode);
    void SetWindows(std::vector<Window> windows) { windows_ = std::move(windows); }
    // A label drawn large in the middle of each rectangle (logical
    // coordinates): a monitor's number. Empty for none.
    struct Mark {
        Rect2Df bounds;
        std::string text;
    };
    void SetMarks(std::vector<Mark> marks) { marks_ = std::move(marks); RequestRedraw(); }
    // The monitors (logical coordinates): a drag stays on the one it began
    // on, and the size label keeps to it. Empty: the whole element is one.
    void SetScreens(std::vector<Rect2Di> screens) { screens_ = std::move(screens); }
    // Logical to physical pixels, for the size label
    void SetScale(float scale) { scale_ = scale; }
    // Where the hint line starts from the top (logical)
    void SetHintTop(float top) { hintTop_ = top; RequestRedraw(); }
    // Where the hint line is centred from side to side (logical); below 0,
    // on the monitor the pointer is on
    void SetHintCentreX(float x) { hintCentreX_ = x; RequestRedraw(); }
    // What the caller keeps over the marquee - a bar - in the element's
    // (logical) coordinates; empty for nothing. A corner of the glass that
    // would lie under it lies below it (a top corner) or above it.
    void SetCoveredArea(const Rect2Df& area);
    // The capture, one pixel of it `scale` to a logical pixel: what the
    // magnification glass enlarges. Without it there is no glass.
    void SetPicture(std::shared_ptr<UCImage> picture) { picture_ = std::move(picture); RequestRedraw(); }
    // The magnification glass: whether it shows, how many times the
    // screen's size (2 to 6) and how large the square is (100 to 400
    // logical pixels); out-of-range values are brought into range
    void SetMagnifier(bool enabled, int factor = ScreenArea::kDefaultMagnifierFactor,
                      int size = ScreenArea::kDefaultMagnifierSize);

    // A selection: the rectangle in the element's (logical) coordinates
    std::function<void(const Rect2Df&)> onSelected;
    std::function<void()> onCancelled;

    // Enter: the window under the pointer (Window mode) or the whole screen
    void SelectCurrent();
    // Where the pointer is, in the element's coordinates, before it has
    // moved: the picker opens under a resting pointer, and the window under
    // it is lit at once rather than at the first movement
    void SetPointer(const Point2Di& point);

    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    bool OnEvent(const UCEvent& event) override;

private:
    void DrawDim(IRenderContext* ctx, const Rect2Df& hole);
    // Kept within `area` (logical); the whole element where it is empty
    void DrawPill(IRenderContext* ctx, const std::string& text, float centreX, float y, bool below,
                  const Rect2Df& area = Rect2Df());
    // The monitor the hint and the glass are on: the drag's, else the pointer's
    Rect2Di ActiveScreen() const;
    // The size label of `hole`, on the monitor `screen` (logical)
    void DrawSizeLabel(IRenderContext* ctx, const std::string& text, const Rect2Df& hole, const Rect2Df& screen);
    // The monitor `point` is on, or the whole element where none are known
    Rect2Di ScreenRectAt(const Point2Di& point) const;
    void DrawMarks(IRenderContext* ctx);
    int WindowUnder(const Point2Di& point) const;
    bool Finish(const Rect2Df& rect);
    // The glass: whether it shows now, where it lies in `corner` (0 top
    // left, 1 top right, 2 bottom left, 3 bottom right), the move out of
    // the pointer's way, and its picture with `hole` (the rectangle being
    // dragged, logical; empty for none) over it
    bool ShowsMagnifier() const;
    Rect2Df MagnifierRectForCorner(int corner) const;
    void KeepMagnifierClear();
    void DrawMagnifier(IRenderContext* ctx, const Rect2Df& hole);

    ScreenAreaMode mode_ = ScreenAreaMode::Rectangle;
    std::vector<Window> windows_;
    std::vector<Mark> marks_;
    std::vector<Rect2Di> screens_;
    Rect2Di dragScreen_;                // the monitor the drag began on
    float scale_ = 1.0f;
    float hintTop_ = 16.0f;
    float hintCentreX_ = -1.0f;         // below 0: the middle of the pointer's monitor
    bool dragging_ = false;
    bool pointerKnown_ = false;
    Point2Di anchor_;
    Point2Di current_;
    int hoverWindow_ = -1;
    bool done_ = false;
    std::shared_ptr<UCImage> picture_;
    bool magnifierEnabled_ = true;
    int magnifierFactor_ = ScreenArea::kDefaultMagnifierFactor;
    int magnifierSize_ = ScreenArea::kDefaultMagnifierSize;
    int magnifierCorner_ = 1;
    Rect2Df covered_;
};

class UltraCanvasScreenAreaPicker {
public:
    UltraCanvasScreenAreaPicker();
    ~UltraCanvasScreenAreaPicker();
    UltraCanvasScreenAreaPicker(const UltraCanvasScreenAreaPicker&) = delete;
    UltraCanvasScreenAreaPicker& operator=(const UltraCanvasScreenAreaPicker&) = delete;

    // The picker window's title, where the window system shows one (a task
    // switcher): the program's name. Before Open.
    void SetTitle(const std::string& title) { title_ = title; }

    // Shows `shot` the size of the screen and lets the user choose. The
    // windows (screen pixels, bottom first) are what Window mode offers.
    // False with the reason when the picture could not be shown.
    bool Open(const DesktopScreenImage& shot, ScreenAreaMode mode, const std::vector<ScreenAreaWindow>& windows,
              std::string* error = nullptr);
    void Close();
    // The shape the marquee takes while it is open
    void SetMode(ScreenAreaMode mode);
    void SetHintTop(float top);
    // Where the hint line is centred from side to side, in the units of
    // GetPlacement (what a window is placed in): under a window the caller
    // keeps over the picker (a bar). Without it, or with an x left of the
    // picker (GetPlacement's), the middle of the monitor the pointer is
    // on. While open.
    void SetHintCentre(int x);
    // The mouse pointer magnification glass (see the top of this file):
    // shown or not, how many times the screen's size (2 to 6, 4 unless
    // set) and the square's size in logical pixels (100 to 400, 180 unless
    // set). Before Open or while open.
    void SetMagnifier(bool enabled, int factor = ScreenArea::kDefaultMagnifierFactor,
                      int size = ScreenArea::kDefaultMagnifierSize);
    // The rectangle of the screen a window of the caller's covers over the
    // open picker (a bar), in the units of GetPlacement - what a window is
    // placed in; with its frame, if the system gave it one. The glass keeps
    // out from under it. An empty rectangle: nothing is over the picker.
    // While open; again whenever that window moves.
    void SetCoveredArea(const Rect2Di& area);
    // Labels drawn large in the middle of rectangles of the screen (screen
    // pixels, the capture's) - each monitor's number, so a choice of
    // monitor beside the picker can be told apart on the screen. Before
    // Open or while open; empty for none.
    void SetScreenMarks(const std::vector<ScreenAreaMark>& marks);
    bool IsOpen() const { return window_ != nullptr && open_; }
    // The rectangle of the screen the open picker covers, in the units a
    // window is placed in and UltraCanvasDesktopShell::ListScreens counts:
    // the capture's pixels on X11 and Windows, points on macOS, where the
    // capture is one display. A window kept above the picker
    // belongs on a monitor this touches. False while the picker is closed.
    bool GetPlacement(Rect2Di& area) const;

    // The chosen rectangle in screen pixels (the capture's).
    // Called after the picker window has closed; the picker may be destroyed
    // from a task posted to the UI thread, not from inside the callback.
    std::function<void(const Rect2Di&)> onSelected;
    std::function<void()> onCancelled;
    // A button went up over the picker and it is still open: a window kept
    // above it (UltraSnip's bar) raises itself again, as the click raised
    // the picker
    std::function<void()> onReleased;

private:
    void Finish(bool selected, const Rect2Di& area);
    // Escape and Enter for the whole desktop while the picker is open
    void HoldKeys();
    void ReleaseKeys();

    std::string title_ = "Screenshot";
    std::shared_ptr<UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvasImageElement> picture_;
    std::shared_ptr<UltraCanvasScreenAreaSelection> marquee_;
    bool open_ = false;
    int shotX_ = 0, shotY_ = 0;
    float scale_ = 1.0f;
    bool magnifierEnabled_ = true;
    int magnifierFactor_ = ScreenArea::kDefaultMagnifierFactor;
    int magnifierSize_ = ScreenArea::kDefaultMagnifierSize;
    std::vector<ScreenAreaMark> marks_;
    void PassMarks();   // marks_ to the marquee, in its coordinates
    UltraCanvasGlobalShortcut escapeKey_;
    UltraCanvasGlobalShortcut enterKey_;
    // Gone with the picker: what a key press handed to the UI thread asks
    // before it touches the picker
    std::shared_ptr<int> alive_ = std::make_shared<int>(0);
};

} // namespace UltraCanvas

#endif // ULTRACANVASSCREENAREAPICKER_H
