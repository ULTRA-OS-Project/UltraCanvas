// Tests/PDFViewWheelZoomTest.cpp
// What the mouse wheel and the zoom calls do to a PDF page, in the PDF view
// on its own and in the media viewer that hosts it (UltraFiler's preview).
//
// The rules this guards:
//  - Ctrl+wheel zooms whatever the plain wheel is set to do. It is the
//    gesture a document viewer zooms with, and under WheelAction::Zoom it
//    used to scroll - which on a page that fits its view does nothing.
//  - Where the plain wheel zooms, Shift+wheel is the one that scrolls.
//  - A touchpad's scroll arrives as a dense stream of wheel events, each as
//    large as a notch. Events closer together than a notch's interval count
//    for their share of it, a third at the least (UltraCanvasWheelZoomStep),
//    so a swipe no longer zooms several times further than a wheel.
//  - Where the platform measures how far the wheel or the touchpad moved
//    (UCEvent::wheelNotches: Windows, macOS), the step is exactly that share
//    of a notch, however the events are timed.
//  - Zoom steps that arrive between two frames add up: each starts from the
//    zoom asked for last (GetPendingZoom), not from the last frame's.
//  - The media viewer's ZoomIn / ZoomOut / ZoomToFit reach the PDF view, for
//    a host that gives the zoom its own keys.
//  - The viewer's info bar is dark in either theme, so its text stays light:
//    left following a light theme, the label took the theme's dark ink. The
//    zoom is a label of its own (MV_InfoZoom) that does not shrink, so a
//    narrow pane no longer cuts it off the end of the info text. The Details
//    panel's text and the note view stay dark the same way.
//
// Runs headless: nothing is drawn, so the zoom read back is the pending one.
// Version: 1.2.0 - OnWheelTravel, and a touch surface's third
// Version: 1.1.0 - the measured travel (UCEvent::wheelNotches); the info bar's look and zoom label
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework

#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasPathUtf8.h"
#ifdef ULTRACANVAS_PLUGIN_PDF
#include "Plugins/Documents/UltraCanvasPDFView.h"
#endif

#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

bool Near(double value, double expected, double tolerance = 0.002) {
    return std::abs(value - expected) <= tolerance;
}

using Clock = std::chrono::steady_clock;

Clock::time_point After(Clock::time_point start, int ms) {
    return start + std::chrono::milliseconds(ms);
}

void TestWheelZoomStep() {
    std::cout << "UltraCanvasWheelZoomStep\n";
    const Clock::time_point t0 = Clock::now();

    UltraCanvasWheelZoomStep step;
    Check(Near(step.Weight(t0), 1.0), "the first event is a notch");
    Check(Near(step.Weight(After(t0, 200)), 1.0), "200 ms later: a notch");
    Check(Near(step.Weight(After(t0, 260)), 1.0), "a notch's interval later: a notch");
    Check(Near(step.Weight(After(t0, 270)), 1.0 / 3.0),
          "10 ms later: a stream, a third of a notch");
    Check(Near(step.Weight(After(t0, 270)), 1.0 / 3.0),
          "at the same instant (several to a frame): a third, never nothing");
    Check(Near(step.Weight(After(t0, 300)), 0.5), "30 ms later: half a notch");
    Check(Near(step.Weight(After(t0, 500)), 1.0), "after a pause: a notch again");

    UltraCanvasWheelZoomStep factor;
    Check(Near(factor.Factor(1.1, t0), 1.1), "a notch zooms by the notch factor");
    Check(Near(factor.Factor(1.1, After(t0, 8)), std::pow(1.1, 1.0 / 3.0)),
          "an event of a stream by its cube root");

    // An event that measured its travel counts for exactly that, whatever
    // its timing; one that did not goes by the timing.
    auto wheel = [&](int delta, float measured, int ms) {
        UCEvent event;
        event.type = UCEventType::MouseWheel;
        event.wheelDelta = delta;
        event.wheelNotches = measured;
        event.timestamp = After(t0, ms);
        return event;
    };
    UltraCanvasWheelZoomStep measured;
    Check(Near(measured.Weight(wheel(1, 0.125f, 1000)), 0.125),
          "a touchpad's eighth of a notch: an eighth");
    Check(Near(measured.Weight(wheel(1, 0.125f, 1004)), 0.125),
          "4 ms later: still an eighth, not the stream's third");
    Check(Near(measured.Weight(wheel(-2, -2.5f, 1008)), 2.5),
          "a wheel spun fast, two and a half notches down: all of them");
    Check(Near(measured.Weight(wheel(1, 1.0f, 2000)), 1.0), "a wheel's detent: a notch");
    Check(Near(measured.Weight(wheel(1, 0.0f, 2010)), 1.0 / 3.0),
          "no measure, 10 ms later: the timing's third");
    Check(Near(measured.Weight(wheel(1, 0.0f, 3000)), 1.0), "no measure, after a pause: a notch");
    Check(Near(measured.Factor(1.1, wheel(1, 0.5f, 4000)), std::sqrt(1.1)),
          "half a notch zooms by the notch factor's square root");
    Check(UltraCanvasWheelZoomStep::ZoomsIn(wheel(1, 0.2f, 0)), "measured travel up zooms in");
    Check(!UltraCanvasWheelZoomStep::ZoomsIn(wheel(-1, -0.2f, 0)), "measured travel down zooms out");
    Check(UltraCanvasWheelZoomStep::ZoomsIn(wheel(1, 0.0f, 0)), "no measure: wheelDelta up zooms in");
    Check(!UltraCanvasWheelZoomStep::ZoomsIn(wheel(-1, 0.0f, 0)), "no measure: wheelDelta down zooms out");
}

#ifdef ULTRACANVAS_PLUGIN_PDF

UCEvent Wheel(int delta, Clock::time_point when, bool ctrl = false, bool shift = false,
              float measured = 0.0f) {
    UCEvent event;
    event.type = UCEventType::MouseWheel;
    event.wheelDelta = delta;
    event.wheelNotches = measured;
    // Over the page area, right of where a thumbnail strip would be.
    event.pointer = Point2Di(300, 300);
    event.pointerWindow = event.pointer;
    event.pointerGlobal = event.pointer;
    event.ctrl = ctrl;
    event.shift = shift;
    event.timestamp = when;
    return event;
}

using ZoomMode = UltraCanvasPDFView::ZoomMode;
using WheelAction = UltraCanvasPDFView::WheelAction;

void TestPDFViewWheel(const std::string& pdf) {
    std::cout << "UltraCanvasPDFView: the wheel\n";
    const Clock::time_point t0 = Clock::now();

    UltraCanvasPDFView view("pdf", 0, 0, 600, 600);
    Check(view.LoadFromPath(pdf), "the fixture opens");
    Check(view.GetZoomMode() == ZoomMode::FitPage, "a document opens fitted to the page");

    // The view's own default: the plain wheel scrolls, Ctrl+wheel zooms.
    Check(view.GetWheelAction() == WheelAction::Scroll, "the plain wheel scrolls by default");
    view.OnEvent(Wheel(1, t0));
    Check(view.GetZoomMode() == ZoomMode::FitPage, "Scroll: the plain wheel does not zoom");
    view.OnEvent(Wheel(1, After(t0, 1000), true));
    Check(view.GetZoomMode() == ZoomMode::Custom, "Scroll: Ctrl+wheel zooms");

    // What the media viewer asks for: the plain wheel zooms.
    view.SetWheelAction(WheelAction::Zoom);
    view.SetZoomMode(ZoomMode::FitPage);
    view.OnEvent(Wheel(1, After(t0, 2000)));
    Check(view.GetZoomMode() == ZoomMode::Custom, "Zoom: the plain wheel zooms");
    view.SetZoomMode(ZoomMode::FitPage);
    view.OnEvent(Wheel(1, After(t0, 3000), true));
    Check(view.GetZoomMode() == ZoomMode::Custom, "Zoom: Ctrl+wheel zooms too (it used to scroll)");
    view.SetZoomMode(ZoomMode::FitPage);
    view.OnEvent(Wheel(-1, After(t0, 4000), false, true));
    Check(view.GetZoomMode() == ZoomMode::FitPage, "Zoom: Shift+wheel scrolls");
    view.OnEvent(Wheel(1, After(t0, 5000), true, true));
    Check(view.GetZoomMode() == ZoomMode::Custom, "Zoom: Ctrl wins over Shift");

    // Twelve notches of a wheel, a notch's interval and more apart.
    const Clock::time_point t1 = After(t0, 10000);
    view.SetZoom(1.0f);
    for (int i = 0; i < 12; ++i) view.OnEvent(Wheel(1, After(t1, i * 150)));
    const double notches = view.GetPendingZoom();
    Check(Near(notches, std::pow(1.1, 12), 0.01),
          "twelve notches: twelve steps of 1.1 (" + std::to_string(notches) + ")");

    // The same twelve events 8 ms apart, as a touchpad sends them.
    const Clock::time_point t2 = After(t0, 20000);
    view.SetZoom(1.0f);
    for (int i = 0; i < 12; ++i) view.OnEvent(Wheel(1, After(t2, i * 8)));
    const double stream = view.GetPendingZoom();
    Check(Near(stream, 1.1 * std::pow(1.1, 11.0 / 3.0), 0.01),
          "twelve events of a touchpad's stream: a notch and eleven thirds (" +
          std::to_string(stream) + ")");
    Check(stream < notches / 1.8, "the stream zooms much less far than the notches");

    // And back out the same way.
    const Clock::time_point t3 = After(t0, 30000);
    for (int i = 0; i < 12; ++i) view.OnEvent(Wheel(-1, After(t3, i * 8)));
    Check(Near(view.GetPendingZoom(), 1.0, 0.01), "the same stream the other way: back at 100 %");

    // A platform that measures the travel (Windows, macOS): the same dense
    // stream, each event a tenth of a notch - twelve make 1.2 notches,
    // whatever the timing says.
    const Clock::time_point t4 = After(t0, 40000);
    view.SetZoom(1.0f);
    for (int i = 0; i < 12; ++i) view.OnEvent(Wheel(1, After(t4, i * 8), false, false, 0.1f));
    const double travelled = view.GetPendingZoom();
    Check(Near(travelled, std::pow(1.1, 1.2), 0.01),
          "twelve measured tenths of a notch: 1.2 notches (" + std::to_string(travelled) + ")");
    for (int i = 0; i < 12; ++i) view.OnEvent(Wheel(-1, After(t4, 500 + i * 8), false, false, -0.1f));
    Check(Near(view.GetPendingZoom(), 1.0, 0.01), "and back by the same travel: at 100 %");
    // A wheel spun fast reports several notches in one event.
    view.OnEvent(Wheel(3, After(t4, 2000), false, false, 3.0f));
    Check(Near(view.GetPendingZoom(), std::pow(1.1, 3), 0.01), "three notches in one event: three steps");

    // The application hands a measured event to OnWheelTravel (the view
    // takes travel): the zoom as it comes, a third of it from a touch
    // surface whose notches the platform counts for scrolling (Wayland).
    view.SetZoom(1.0f);
    Check(view.OnWheelTravel(Wheel(1, After(t4, 3000), false, false, 0.5f)), "OnWheelTravel takes the travel");
    Check(Near(view.GetPendingZoom(), std::sqrt(1.1), 0.01), "half a notch of travel: half a step");
    view.SetZoom(1.0f);
    UCEvent fingers = Wheel(1, After(t4, 3100), false, false, 0.9f);
    fingers.wheelTouchpad = true;
    view.OnWheelTravel(fingers);
    Check(Near(view.GetPendingZoom(), std::pow(1.1, 0.3), 0.01),
          "nine tenths of a notch from a touch surface: three tenths of a step");
    // Shift scrolls where the plain wheel zooms: by whole steps, so the
    // travel in between changes nothing - and never the zoom.
    view.SetZoom(1.0f);
    for (int i = 0; i < 9; ++i)
        Check(view.OnWheelTravel(Wheel(-1, After(t4, 4000 + i * 8), false, true, -0.1f)),
              "Shift + a tenth of a notch: taken");
    Check(Near(view.GetPendingZoom(), 1.0, 0.001), "... and the zoom is where it was");

    // Steps between two frames add up - nothing is drawn here at all.
    view.SetZoom(1.0f);
    view.ZoomIn();
    view.ZoomIn();
    Check(Near(view.GetPendingZoom(), 1.25 * 1.25, 0.01), "ZoomIn twice: two steps, not one");
    view.ZoomOut();
    Check(Near(view.GetPendingZoom(), 1.25, 0.01), "ZoomOut: one step back");
}

void TestViewerZoom(const std::string& pdf) {
    std::cout << "UltraCanvasMediaViewer: ZoomIn / ZoomOut / ZoomToFit\n";
    auto viewer = CreateMediaViewer("viewer", 0, 0, 800, 600);
    // As UltraFiler's preview pane has it: no toolbar, no focus of its own.
    viewer->SetGrabFocusOnAttach(false);
    viewer->SetTopBarsVisible(false);
    viewer->OpenFile(pdf);

    auto* view = dynamic_cast<UltraCanvasPDFView*>(viewer->FindChildById("MV_PDFView"));
    Check(view != nullptr && view->GetPageCount() == 1, "the PDF is in the PDF view");
    if (!view) return;
    Check(viewer->GetAvailableTools().zoom, "a PDF zooms");
    Check(view->GetWheelAction() == WheelAction::Zoom, "the viewer's plain wheel zooms the page");
    Check(view->GetZoomMode() == ZoomMode::FitPage, "it opens fitted to the page");

    viewer->ZoomIn();
    Check(view->GetZoomMode() == ZoomMode::Custom, "ZoomIn leaves the fit");
    const double in = view->GetPendingZoom();
    viewer->ZoomIn();
    Check(Near(view->GetPendingZoom(), in * 1.25, 0.01), "ZoomIn again: one step further");
    viewer->ZoomOut();
    Check(Near(view->GetPendingZoom(), in, 0.01), "ZoomOut: one step back");
    viewer->ZoomToFit();
    Check(view->GetZoomMode() == ZoomMode::FitPage, "ZoomToFit: the whole page again");
}

#endif // ULTRACANVAS_PLUGIN_PDF

// The info bar under a light theme the elements follow, as in UltraFiler.
void TestInfoBarLook(const std::string& file) {
    std::cout << "UltraCanvasMediaViewer: the info bar under a light theme\n";
    const UltraCanvasTheme before = UltraCanvasTheme::Current();
    const bool followed = UltraCanvasUIElement::FollowThemeByDefault();
    UltraCanvasUIElement::SetFollowThemeByDefault(true);
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    {
        auto viewer = CreateMediaViewer("viewer", 0, 0, 330, 600);
        viewer->SetGrabFocusOnAttach(false);
        viewer->SetTopBarsVisible(false);
        if (!file.empty()) viewer->OpenFile(file);

        auto* bar = viewer->FindChildById("MV_Bottom");
        auto* info = dynamic_cast<UltraCanvasLabel*>(viewer->FindChildById("MV_InfoLabel"));
        auto* zoom = dynamic_cast<UltraCanvasLabel*>(viewer->FindChildById("MV_InfoZoom"));
        Check(bar && info && zoom, "the bar, its info text and its zoom label are there");
        if (bar && info && zoom) {
            auto readable = [&](UltraCanvasLabel* label) {
                return UltraCanvasTheme::Contrast(label->GetStyle().textColor,
                                                  bar->GetBackgroundColor()) >= 4.5;
            };
            Check(readable(info), "the info text reads on the dark bar");
            Check(readable(zoom), "the zoom reads on the dark bar");
            Check(!info->GetFollowTheme() && !zoom->GetFollowTheme(),
                  "neither follows the application's theme");
            // The theme comes round again (a host change, the settings).
            viewer->OnThemeChanged(UltraCanvasTheme::Light());
            Check(readable(info) && readable(zoom), "they still read after a theme change");

            // The Details panel's text and the note view are dark like the
            // frame around them: following the light theme, they came back
            // as a white page.
            for (const char* id : {"MV_Details_Text", "MV_Note"}) {
                auto* text = dynamic_cast<UltraCanvasTextArea*>(viewer->FindChildById(id));
                Check(text != nullptr, std::string(id) + " is there");
                if (!text) continue;
                Check(!text->GetFollowTheme(), std::string(id) + " does not follow the application's theme");
                Check(UltraCanvasTheme::Contrast(text->GetBackgroundColor(), Colors::White) >= 7.0,
                      std::string(id) + " is dark after the light theme came round");
            }

            Check(info->GetText().find('%') == std::string::npos,
                  "the info text carries no zoom of its own (\"" + info->GetText() + "\")");
            if (!file.empty()) {
                Check(zoom->IsVisible() && !zoom->GetText().empty() && zoom->GetText().back() == '%',
                      "a PDF's zoom is in the zoom label (\"" + zoom->GetText() + "\")");
            } else {
                Check(!zoom->IsVisible(), "nothing shown: the zoom label is down");
            }
        }
    }
    UltraCanvasTheme::SetCurrent(before);
    UltraCanvasUIElement::SetFollowThemeByDefault(followed);
}

} // namespace

int main() {
    std::cout << "PDFViewWheelZoomTest\n";
    // An application does this on start; a headless test has to.
    UCImage::InitializeImageSubsysterm("PDFViewWheelZoomTest");

    TestWheelZoomStep();
#ifdef ULTRACANVAS_PLUGIN_PDF
    const std::string pdf = PathToUtf8(
            std::filesystem::path(PathFromUtf8(UC_FIXTURE_DIR)) / "pdf-blue-square.pdf");
    TestPDFViewWheel(pdf);
    TestViewerZoom(pdf);
    TestInfoBarLook(pdf);
    TestInfoBarLook(std::string());
#else
    TestInfoBarLook(std::string());
    std::cout << "  (built without the PDF view: only the step weighting is checked)\n";
#endif

    std::cout << (g_failures == 0 ? "ALL PASSED\n" : "FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
