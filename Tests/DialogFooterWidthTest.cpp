// Tests/DialogFooterWidthTest.cpp
// A dialog is as wide as its row of buttons needs.
//
// The footer is one row that does not wrap, and its buttons are as wide as
// their labels. A caller gives the width its message reads well at - 520 or
// 620 - and five buttons, or four in German or Finnish, need more than that.
// ShowModal widens the dialog to the row (AutoSizeToContent), so callers do
// not estimate the width of their own labels.
//
// The widening did not stick: the dialog's GetWidth() follows a
// SetWindowSize() only at the next render, so the height step that came
// after it read the old width back and narrowed the dialog again, and the
// last buttons ran off its right edge. Without the fix the "as wide as the
// row" checks fail.
//
// Needs a display: the buttons measure their labels with the window's
// render context. Skips without one, unless a display was required.
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasWindow.h"
#include "DisplayRequired.h"

#include <X11/Xlib.h>

#include <cmath>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

namespace {

// Every button in the element tree under `element`.
void CollectButtons(const std::shared_ptr<UltraCanvasUIElement>& element,
                    std::vector<std::shared_ptr<UltraCanvasButton>>& out) {
    if (!element) return;
    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(element)) out.push_back(button);
    if (auto container = std::dynamic_pointer_cast<UltraCanvasContainer>(element))
        for (const auto& child : container->GetChildren()) CollectButtons(child, out);
}

std::vector<std::shared_ptr<UltraCanvasButton>> ButtonsOf(UltraCanvasModalDialog& dialog) {
    std::vector<std::shared_ptr<UltraCanvasButton>> buttons;
    for (const auto& child : dialog.GetChildren()) CollectButtons(child, buttons);
    return buttons;
}

// The right edge of the rightmost button, in the window.
float RightmostButtonEdge(UltraCanvasModalDialog& dialog) {
    float right = 0.0f;
    for (const auto& button : ButtonsOf(dialog)) {
        if (!button->IsVisible()) continue;
        const Rect2Df b = button->GetBoundsInWindow();
        right = std::max(right, b.x + b.width);
    }
    return right;
}

// The X window's own width, in logical pixels.
int NativeWidth(Display* display, UltraCanvasModalDialog& dialog) {
    XSync(display, False);
    XWindowAttributes attributes{};
    if (!XGetWindowAttributes(display, static_cast<Window>(dialog.GetNativeHandle()), &attributes))
        return -1;
    return static_cast<int>(std::lround(attributes.width / dialog.GetDeviceScale()));
}

struct Shown {
    int configured = 0;      // the width the caller gave
    int requested = 0;       // the width ShowModal settled on (GetConfig())
    int laidOut = 0;         // the root's width after the next render
    int native = 0;          // the X window's width
    float rightmost = 0.0f;  // the right edge of the last button after that render
    int buttons = 0;
};

Shown ShowWithButtons(Display* display, UltraCanvasWindowBase* parent, int width,
                      const std::vector<std::string>& labels, const std::string& message) {
    DialogConfig config;
    config.title = "Safely remove";
    config.dialogType = DialogType::Warning;
    config.message = message;
    config.buttons = DialogButtons::NoButtons;
    config.width = width;
    config.height = 240;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    Shown shown;
    shown.configured = width;
    if (!dialog) return shown;
    for (std::size_t i = 0; i < labels.size(); ++i)
        dialog->AddCustomButton(labels[i], i + 1 == labels.size() ? DialogResult::Cancel : DialogResult::Yes,
                                i + 1 == labels.size() ? DialogButtonRole::Cancel : DialogButtonRole::Normal);
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, parent);
    shown.requested = dialog->GetConfig().width;
    // The render that follows a resize: the surface and the root take the
    // new size, and the footer is laid out at it.
    XSync(display, False);
    dialog->UpdateAndRender();
    shown.laidOut = static_cast<int>(dialog->GetWidth());
    shown.native = NativeWidth(display, *dialog);
    shown.rightmost = RightmostButtonEdge(*dialog);
    shown.buttons = static_cast<int>(ButtonsOf(*dialog).size());
    UltraCanvasDialogManager::CloseAllDialogs();
    return shown;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Dialog Footer Width Suite"              << std::endl;
    std::cerr << "========================================" << std::endl;

    UltraCanvasApplication app;
    Display* display = nullptr;
    if (std::getenv("DISPLAY") && app.Initialize("DialogFooterWidthTest")) display = app.GetDisplay();

    if (!display) {
        if (DisplayTest::DisplayRequired())
            TEST("the window checks: a display was required, and there is no X11 display", false);
        else
            std::cerr << "SKIP: the window checks (no X11 display)" << std::endl;
    } else {
        UltraCanvasDialogManager::SetUseNativeDialogs(false);

        WindowConfig mainConfig;
        mainConfig.title = "DialogFooterWidthTest main";
        mainConfig.width = 1000;
        mainConfig.height = 600;
        auto mainWindow = CreateWindow(mainConfig);
        mainWindow->Show();

        const std::string message = "USB DISK (E:) is still in use and cannot be removed yet. "
                                    "Close the programs that have a file open on it, then try again.";

        std::cerr << "\n--- Five buttons in German, at 520 ---" << std::endl;
        {
            const Shown s = ShowWithButtons(display, mainWindow.get(), 520,
                {"Erneut versuchen", "Programme schließen", "Als Administrator schließen",
                 "Entfernen erzwingen", "Abbrechen"}, message);
            std::cerr << "  configured " << s.configured << ", requested " << s.requested
                      << ", laid out " << s.laidOut << ", native " << s.native
                      << ", last button ends at " << s.rightmost << std::endl;
            TEST("The dialog has its five buttons", s.buttons == 5);
            TEST("It asks for more than the configured width", s.requested > s.configured);
            TEST("and keeps it: the root is laid out at that width", s.laidOut == s.requested);
            TEST("and so is the X window", s.native == s.requested);
            TEST("Every button lies inside the dialog", s.rightmost > 0.0f && s.rightmost <= s.laidOut);
        }

        std::cerr << "\n--- Four buttons in Finnish, at 460 ---" << std::endl;
        {
            const Shown s = ShowWithButtons(display, mainWindow.get(), 460,
                {"Yritä uudelleen", "Ohita", "Ohita kaikki", "Pysäytä lataus"}, message);
            std::cerr << "  configured " << s.configured << ", requested " << s.requested
                      << ", laid out " << s.laidOut << ", native " << s.native
                      << ", last button ends at " << s.rightmost << std::endl;
            TEST("Four buttons", s.buttons == 4);
            TEST("It is widened past 460", s.requested > s.configured);
            TEST("and laid out at that width", s.laidOut == s.requested);
            TEST("Every button lies inside the dialog", s.rightmost > 0.0f && s.rightmost <= s.laidOut);
        }

        std::cerr << "\n--- Two buttons that fit ---" << std::endl;
        {
            const Shown s = ShowWithButtons(display, mainWindow.get(), 520, {"Eject", "Cancel"}, message);
            std::cerr << "  configured " << s.configured << ", requested " << s.requested
                      << ", laid out " << s.laidOut << std::endl;
            TEST("The configured width is kept", s.requested == s.configured && s.laidOut == s.configured);
            TEST("and the buttons lie inside it", s.rightmost > 0.0f && s.rightmost <= s.laidOut);
        }

        mainWindow->Close();
    }

    std::cerr << "\n========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
