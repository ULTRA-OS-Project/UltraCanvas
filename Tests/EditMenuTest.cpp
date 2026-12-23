// Tests/EditMenuTest.cpp
// Cut, Copy, Paste and Select All where a text field is right-clicked, or a
// finger rests on it (UltraCanvasEditMenu.h).
//
// On a phone there is no Ctrl key: before this menu a text input had none at
// all and an editable text area only its spelling suggestions, so nothing
// could be pasted into a field, and a word selected with a double tap could
// not be copied - the press that rested on it even dropped the selection.
// Every press, move and release here goes through the application's own
// dispatch, marked as a finger's where it is one, as a backend delivers them:
//   - a hold on the selection opens the menu and keeps the selection, and
//     Copy puts it on the clipboard; Paste goes in where the press was;
//   - the tremor of a resting finger selects nothing, a drag does, a tap on
//     the selection drops it;
//   - a hold reaches a field that moved after it was pressed (the keyboard
//     its press raised pushes it up);
//   - a read-only field offers no Cut and no Paste, a password no Copy;
//   - the platform's own menu, where it has one, is shown instead;
//   - a text area's host still comes first (onContextMenu), and hears the
//     menu's Paste as the key it is (onBeforeKeyDown);
//   - in a list whose cell keeps a finger's drag (ChatCube's Select text) a
//     finger that rests before it drags still selects.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasEditMenu.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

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

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

class TestApplication : public UltraCanvasApplication {
public:
    // The timers (a hold waits on one), which Run() would fire.
    using UltraCanvasApplicationBase::ProcessTimers;

    // A platform with an edit menu of its own, when `ownMenu`.
    bool ownMenu = false;
    int ownMenusShown = 0;
    bool ShowEditMenuNative(UltraCanvasUIElement&, const Point2Di&) override {
        if (ownMenu) ++ownMenusShown;
        return ownMenu;
    }
};

struct Harness {
    TestApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;

    void Send(UCEventType type, Point2Di at, bool finger = true, UCMouseButton button = UCMouseButton::Left) {
        UCEvent e;
        e.type = type;
        e.button = button;
        e.fromTouch = finger;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = at;
        e.pointer = at;
        e.pointerGlobal = at;
        app.DispatchEvent(e);
    }
    void RunTimers(int ms) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (std::chrono::steady_clock::now() < end) {
            app.ProcessTimers();
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
    }
    void Frame() {
        for (int i = 0; i < 2; ++i) window->UpdateAndRender();
    }
    // Apart from the next tap by more than a multi-click's time.
    void Tap(Point2Di at) {
        Send(UCEventType::MouseDown, at);
        Send(UCEventType::MouseUp, at);
        Frame();
        RunTimers(450);
    }
    void DoubleTap(Point2Di at) {
        Send(UCEventType::MouseDown, at);
        Send(UCEventType::MouseUp, at);
        Send(UCEventType::MouseDoubleClick, at);
        Send(UCEventType::MouseUp, at);
        Frame();
        RunTimers(450);
    }
    void Hold(Point2Di at) {
        Send(UCEventType::MouseDown, at);
        // The tremor of a resting finger.
        Send(UCEventType::MouseMove, Point2Di(at.x + 5, at.y + 1));
        RunTimers(650);
        Send(UCEventType::MouseUp, Point2Di(at.x + 5, at.y + 1));
        Frame();
    }
    void Drag(Point2Di from, int dx) {
        Send(UCEventType::MouseDown, from);
        for (int x = 4; x <= dx; x += 4) Send(UCEventType::MouseMove, Point2Di(from.x + x, from.y));
        Send(UCEventType::MouseUp, Point2Di(from.x + dx, from.y));
        Frame();
    }

    UltraCanvasMenu* Menu() {
        PopupElement* popup = window->GetActivePopupElement();
        return popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
    }
    // The entry's state in the open menu: "on", "off", or "" when missing.
    // Compared by its place, which is the same in every language.
    std::string Entry(size_t index) {
        UltraCanvasMenu* menu = Menu();
        if (!menu || index >= menu->GetItems().size()) return "";
        return menu->GetItems()[index].enabled ? "on" : "off";
    }
    // Chosen with a tap on it, as a finger does.
    void Choose(size_t index) {
        UltraCanvasMenu* menu = Menu();
        if (!menu) return;
        Frame();
        const Rect2Df box = menu->GetBoundsInWindow();
        const float row = box.height / static_cast<float>(menu->GetItems().size());
        const Point2Di at(static_cast<int>(box.x + box.width / 2),
                          static_cast<int>(box.y + row * (static_cast<float>(index) + 0.5f)));
        Send(UCEventType::MouseDown, at);
        Send(UCEventType::MouseUp, at);
        app.ProcessEvents();
        Frame();
        RunTimers(450);
    }
    void CloseMenu() {
        if (UltraCanvasMenu* menu = Menu()) menu->CloseMenu();
        Frame();
    }
};

constexpr size_t kCut = 0, kCopy = 1, kPaste = 2, kSelectAll = 3;

std::string Clipboard() {
    std::string text;
    GetClipboardText(text);
    return text;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Edit Menu Suite"                        << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("EditMenuTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "EditMenuTest";
    cfg.width = 700;
    cfg.height = 600;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);
    Harness h{app, window};

    auto input = std::make_shared<UltraCanvasTextInput>("field", 20, 20, 300, 32);
    auto password = std::make_shared<UltraCanvasTextInput>("password", 20, 60, 300, 32);
    password->SetInputType(TextInputType::Password);
    password->SetShowPasswordToggle(false);
    auto area = std::make_shared<UltraCanvasTextArea>("composer", 20, 100, 300, 80);
    area->SetEditingMode(TextAreaEditingMode::PlainText);
    area->SetWordWrap(true);
    area->SetShowLineNumbers(false);
    window->AddChild(input);
    window->AddChild(password);
    window->AddChild(area);
    h.Frame();

    const Point2Di onInput(50, 36), onPassword(50, 76), onArea(50, 112);

    // ===== A text input under a finger =====
    input->SetText("hello world");
    h.DoubleTap(onInput);
    TEST("a double tap selects a word", input->GetSelectedText() == "hello");
    h.Hold(onInput);
    TEST("a finger resting on the selection opens the menu", h.Menu() != nullptr);
    TEST("... and the selection stays", input->GetSelectedText() == "hello");
    TEST("... every entry can be chosen", h.Entry(kCut) == "on" && h.Entry(kCopy) == "on" &&
                                              h.Entry(kPaste) == "on" && h.Entry(kSelectAll) == "on");
    TEST("... and the field keeps the focus", input->IsFocused());
    SetClipboardText("before");
    h.Choose(kCopy);
    TEST("Copy puts the selected word on the clipboard", Clipboard() == "hello");
    TEST("... and closes the menu", h.Menu() == nullptr);
    TEST("... the text is as it was", input->GetText() == "hello world");
    h.Hold(onInput);
    h.Choose(kCut);
    TEST("Cut takes the word out", input->GetText() == " world" && Clipboard() == "hello");

    input->SetText("");
    SetClipboardText("PASTED");
    h.Hold(onInput);
    TEST("an empty field offers Paste alone", h.Entry(kCut) == "off" && h.Entry(kCopy) == "off" &&
                                                  h.Entry(kPaste) == "on" && h.Entry(kSelectAll) == "off");
    h.Choose(kPaste);
    TEST("Paste fills it", input->GetText() == "PASTED");

    input->SetText("hello world");
    h.Hold(Point2Di(300, 36));
    TEST("a resting finger's tremor selects nothing", !input->HasSelection());
    SetClipboardText("!");
    h.Choose(kPaste);
    TEST("... and Paste goes in where the finger was", input->GetText() == "hello world!");
    h.Hold(onInput);
    h.Choose(kSelectAll);
    TEST("Select All selects the text", input->GetSelectedText() == "hello world!");
    h.Tap(onInput);
    TEST("a tap on the selection drops it", !input->HasSelection());
    h.Drag(onInput, 60);
    TEST("a finger's drag selects", input->HasSelection());
    h.Drag(onInput, 40);
    TEST("... and one that starts on the selection selects anew",
         input->HasSelection() && input->GetSelectedText().size() < 12);

    // ===== A mouse =====
    input->SetText("hello world");
    input->SetSelection(0, 5);
    h.Send(UCEventType::MouseDown, onInput, false, UCMouseButton::Right);
    h.Send(UCEventType::MouseUp, onInput, false, UCMouseButton::Right);
    TEST("a right-click opens the menu and keeps the selection",
         h.Menu() && input->GetSelectedText() == "hello");
    TEST("... with the keys beside the entries", h.Menu() && !h.Menu()->GetItems()[kCopy].shortcut.empty());
    h.CloseMenu();
    input->SetEditContextMenu(false);
    h.Send(UCEventType::MouseDown, onInput, false, UCMouseButton::Right);
    h.Send(UCEventType::MouseUp, onInput, false, UCMouseButton::Right);
    TEST("SetEditContextMenu(false) opens none", h.Menu() == nullptr);
    input->SetEditContextMenu(true);

    // ===== What the field allows =====
    input->SetReadOnly(true);
    input->SetSelection(0, 5);
    h.Send(UCEventType::MouseDown, onInput, false, UCMouseButton::Right);
    TEST("a read-only field offers Copy, not Cut or Paste",
         h.Entry(kCut) == "off" && h.Entry(kCopy) == "on" && h.Entry(kPaste) == "off");
    h.CloseMenu();
    input->SetReadOnly(false);
    password->SetText("secret");
    password->SelectAll();
    h.Send(UCEventType::MouseDown, onPassword, false, UCMouseButton::Right);
    TEST("a password field offers Paste, not Cut or Copy",
         h.Entry(kCut) == "off" && h.Entry(kCopy) == "off" && h.Entry(kPaste) == "on");
    h.CloseMenu();

    // ===== The field moved under the finger =====
    input->SetText("");
    SetClipboardText("moved");
    h.Send(UCEventType::MouseDown, onInput);
    input->SetPosition(20, 300);
    h.Frame();
    h.RunTimers(650);
    h.Send(UCEventType::MouseUp, onInput);
    h.Frame();
    TEST("a hold reaches a field that moved after the press", h.Menu() != nullptr);
    TEST("... and the menu is by the field", h.Menu() && h.Menu()->GetBoundsInWindow().y > 280.0f);
    h.Choose(kPaste);
    TEST("... and pastes into it", input->GetText() == "moved");
    input->SetPosition(20, 20);
    h.Frame();

    // ===== The platform's own menu =====
    app.ownMenu = true;
    h.Hold(onInput);
    TEST("the platform's menu is shown where it has one", app.ownMenusShown == 1 && !h.Menu());
    app.ownMenu = false;

    // ===== A text area =====
    area->SetText("hello world");
    h.Frame();
    h.DoubleTap(onArea);
    const std::string word = area->GetSelectedText();
    TEST("a double tap in a text area selects a word", !word.empty() && word != "hello world");
    h.Hold(onArea);
    TEST("a finger resting on it opens the menu and keeps it",
         h.Menu() && area->GetSelectedText() == word);
    h.Choose(kCopy);
    TEST("Copy puts it on the clipboard", Clipboard() == word);
    h.Tap(onArea);
    TEST("a tap on the selection drops it in a text area", !area->HasSelection());

    area->SetText("");
    h.Frame();
    SetClipboardText("PASTED");
    int pastesHeard = 0;
    area->onBeforeKeyDown = [&pastesHeard](const UCEvent& e) {
        if (e.virtualKey == UCKeys::V && e.ctrl) ++pastesHeard;
        return false;
    };
    h.Hold(onArea);
    h.Choose(kPaste);
    TEST("Paste fills a text area", area->GetText() == "PASTED");
    TEST("... and its host heard the key first", pastesHeard == 1);
    h.Hold(onArea);
    h.Choose(kSelectAll);
    h.Hold(onArea);
    h.Choose(kCut);
    TEST("Select All, then Cut empties it", area->GetText().empty() && Clipboard() == "PASTED");

    int hostMenus = 0;
    area->onContextMenu = [&hostMenus](const UCEvent&) { ++hostMenus; return true; };
    h.Hold(onArea);
    TEST("a host's own menu comes first", hostMenus == 1 && !h.Menu());
    area->onContextMenu = nullptr;
    area->SetReadOnly(true);
    area->SetText("read me");
    h.Frame();
    h.Hold(onArea);
    TEST("a read-only area keeps its Copy / Select All menu", h.Menu() && h.Menu()->GetItems().size() == 2);
    h.CloseMenu();

    // ===== A list whose cell keeps the finger's drag =====
    auto list = std::make_shared<UltraCanvasListView>("messages", 20, 400, 300, 150);
    auto model = std::make_shared<UltraCanvasSimpleListModel>();
    model->AddItem("a message with some words");
    list->SetModel(model);
    int menus = 0, moves = 0;
    bool selecting = true;
    list->onContextMenu = [&menus](int, const UCEvent&) { ++menus; };
    list->onCellPressed = [](int, int, const Point2Di&, const UCEvent&) { return true; };
    list->onCellDragged = [&moves](int, int, const Point2Di&) { ++moves; };
    list->claimsTouchDragInCell = [&selecting](int, int, const Point2Di&) { return selecting; };
    window->AddChild(list);
    h.Frame();
    const Point2Di onRow(60, 412);
    auto restThenDrag = [&] {
        menus = moves = 0;
        h.Send(UCEventType::MouseDown, onRow);
        h.RunTimers(650);
        for (int x = 4; x <= 80; x += 4) h.Send(UCEventType::MouseMove, Point2Di(onRow.x + x, onRow.y));
        h.Send(UCEventType::MouseUp, Point2Di(onRow.x + 80, onRow.y));
    };
    restThenDrag();
    TEST("a finger that rests before it drags still selects", menus == 0 && moves > 0);
    selecting = false;
    restThenDrag();
    TEST("... and opens the row's menu where nothing is being selected", menus == 1 && moves == 0);

    std::cerr << "========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
