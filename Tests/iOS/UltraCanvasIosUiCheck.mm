// Tests/iOS/UltraCanvasIosUiCheck.mm
// The iOS backend's user-facing paths, driven inside the simulator by
// UltraCanvasIosCheck: a real application, window and widgets, fed through the
// same entry points UIKit uses.
//
//   - The window is the safe area: its size is the root view's content frame,
//     which lies inside the safe-area insets.
//   - A tap (HandleTouch, what touchesBegan/Ended call) clicks a button and
//     gives a text field the focus, which makes the root view the first
//     responder - the software keyboard's owner - with the field's traits.
//   - A second window, modal over the first as a dialog is, takes the screen
//     and the taps - also where a button of the first window lies under its
//     own - and closing it gives both back to the first. (Until 2026-12-06
//     every tap went to the first window made, and the core discarded it as
//     not aimed at the modal one: a dialog could be seen and not pressed.)
//   - Typing goes through the root view's UITextInput methods exactly as the
//     iOS keyboard sends it: insertText:, an autocorrection's
//     replaceRange:withText:, a composition (setMarkedText: / unmarkText) and
//     deleteBackward. The field's text is checked after each, and the
//     keyboard's document (the text before the caret) after the loop has
//     compared it with the field's.
//   - A password field turns secure entry on; an email field asks for the
//     email keyboard and no corrections.
//   - Scrolling: a trackpad's two-finger scroll (HandlePointerScroll, what the
//     scroll recognizer calls) moves a container's content, and so does a
//     finger dragged over it (HandleTouch, the core's finger-drag scrolling).
//   - The document picker: the real UIDocumentPickerViewController for opening
//     and for saving (export) is presented, found on screen and cancelled as a
//     user would; the calls then answer "nothing picked". Opening a picture
//     asks for the photo library first, whose picker is cancelled too.
//
// What this does not do is touch the screen through UIKit itself (an XCUITest
// would): the gesture and keyboard objects that call these entry points are
// iOS's own and are not exercised here. A docked software keyboard appears
// only where the simulator has no hardware keyboard connected; the check of
// the window above it is a skip otherwise.
// Version: 0.5.0 - a picture is asked for in the photo library
// Version: 0.4.0 - the edit menu: a finger resting on a selection keeps it; Copy, Paste, Select All and Cut
// Version: 0.3.0 - a second window takes the screen and the taps, and gives them back when it closes
// Version: 0.2.1 - the drag waits for the trackpad's scroll to end, and must move the list as far as the finger
// Version: 0.2.0 - a finger's drag scrolls the list
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

#import <PhotosUI/PhotosUI.h>
#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// The root view's content frame (OS/iOS/UltraCanvasiOSMain.mm): declared here
// so the call compiles; the root view implements it.
@interface UIView (UltraCanvasIosUiCheck)
- (CGRect)contentFrame;
@end

using namespace UltraCanvas;

namespace {

    using CheckFn = std::function<void(bool, const std::string&, const std::string&)>;
    using SkipFn = std::function<void(const std::string&, const std::string&)>;

    std::string Utf8(NSString* text) {
        return text.UTF8String ? std::string(text.UTF8String) : std::string();
    }

    // Turns of the framework's loop for up to `seconds`, or until `done`.
    bool Pump(UltraCanvasApplication& app, double seconds, const std::function<bool()>& done = {}) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (std::chrono::steady_clock::now() < end) {
            app.RunOnce();
            if (done && done()) return true;
        }
        return done ? done() : true;
    }

    // A finger down and up on `element`'s centre, as touchesBegan/Ended
    // deliver it.
    void Tap(UltraCanvasApplication& app, UltraCanvasUIElement* element) {
        const Rect2Df bounds = element->GetBoundsInWindow();
        const float x = bounds.x + bounds.width / 2.0f;
        const float y = bounds.y + bounds.height / 2.0f;
        const double now = CACurrentMediaTime();
        app.HandleTouch(0, 0, x, y, 1.0f, 1, now);
        Pump(app, 0.1);
        app.HandleTouch(2, 0, x, y, 1.0f, 0, now + 0.08);
        // Apart from the next tap by more than a double tap's time.
        Pump(app, 0.45);
    }

    // What a watch for the document picker saw. Shared with the blocks that
    // look for it, which can outlive the call it watched.
    struct PickerWatch {
        bool shown = false;   // found on screen, and cancelled
        bool over = false;    // the call returned: stop looking
    };

    // The presented document picker, cancelled as a user would cancel it -
    // after `delay` seconds, looked for again until it is on screen. Ends the
    // process with a FAIL line when it never is while the call still waits:
    // the call that presented it would otherwise wait for an answer for ever.
    void CancelPickerWhenShown(UIView* root, double delay, std::shared_ptr<PickerWatch> watch,
                               int attempts = 20) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(delay * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{
            if (watch->over) return;
            UIViewController* top = root.window.rootViewController;
            while (top.presentedViewController) top = top.presentedViewController;
            if ([top isKindOfClass:[UIDocumentPickerViewController class]]) {
                watch->shown = true;
                UIDocumentPickerViewController* picker = (UIDocumentPickerViewController*)top;
                id<UIDocumentPickerDelegate> delegate = picker.delegate;
                // As the picker's Cancel does it: gone, then the delegate told.
                [picker dismissViewControllerAnimated:NO completion:^{
                    [delegate documentPickerWasCancelled:picker];
                }];
                return;
            }
            if (attempts <= 1) {
                std::printf("FAIL UI: the document picker: never on screen, and the call still waits\n"
                            "UltraCanvasIosCheck: FAILED (the document picker did not appear)\n");
                std::fflush(stdout);
                std::exit(1);
            }
            CancelPickerWhenShown(root, 0.5, watch, attempts - 1);
        });
    }

    // Opening a picture: the question where it is, answered with its first
    // button ("Photo library"), and the photo picker then cancelled. A
    // block's own handler is run in place of a tap, which nothing public
    // makes: UIAlertAction keeps it under the key "handler".
    void AnswerPhotoLibraryAndCancel(UIView* root, double delay, std::shared_ptr<PickerWatch> watch,
                                     int attempts = 24) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(delay * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{
            if (watch->over) return;
            UIViewController* top = root.window.rootViewController;
            while (top.presentedViewController) top = top.presentedViewController;
            if ([top isKindOfClass:[UIAlertController class]] && !top.isBeingPresented && !top.isBeingDismissed) {
                UIAlertAction* photos = ((UIAlertController*)top).actions.firstObject;
                void (^chosen)(UIAlertAction*) = [photos valueForKey:@"handler"];
                [top dismissViewControllerAnimated:NO completion:^{ if (chosen) chosen(photos); }];
            } else if ([top isKindOfClass:[PHPickerViewController class]] && !top.isBeingPresented) {
                watch->shown = true;
                PHPickerViewController* picker = (PHPickerViewController*)top;
                [picker.delegate picker:picker didFinishPicking:@[]];
                return;
            }
            if (attempts <= 1) {
                std::printf("FAIL UI: the photo picker: never on screen, and the call still waits\n"
                            "UltraCanvasIosCheck: FAILED (the photo picker did not appear)\n");
                std::fflush(stdout);
                std::exit(1);
            }
            AnswerPhotoLibraryAndCancel(root, 0.5, watch, attempts - 1);
        });
    }

    // The application, driven a turn at a time (RunOnce) rather than by
    // Run(): marked running as Run() would mark it, since ProcessEvents()
    // discards the queue of an application that is not - every tap, key and
    // scroll queued below would be dropped (Tests/FilerPaneDragTest.cpp does
    // the same).
    class CheckApplication : public UltraCanvasApplication {
    public:
        void MarkRunning() { running = true; }
    };

} // namespace

void RunUiChecks(const CheckFn& check, const SkipFn& skip) {
    CheckApplication app;
    if (!app.Initialize("UltraCanvasIosCheck")) {
        check(false, "UI: application", "did not initialise");
        return;
    }
    app.MarkRunning();
    // Every turn of the loop ends within 20 ms (RunOnce waits for the next
    // timer when nothing else is due).
    const TimerId tick = app.StartTimer(20, true, [](TimerId) {});

    WindowConfig config;
    config.title = "UltraCanvasIosCheck";
    auto window = CreateWindow(config);
    if (!window) {
        check(false, "UI: window", "could not be created");
        return;
    }
    window->Show();
    // The window's size in whole points (an element's geometry is float).
    auto width = [&] { return static_cast<int>(std::lround(window->GetWidth())); };
    auto height = [&] { return static_cast<int>(std::lround(window->GetHeight())); };

    auto button = std::make_shared<UltraCanvasButton>("check-button", 16, 16, 160, 44, "Tap");
    auto text = std::make_shared<UltraCanvasTextInput>("check-text", 16, 76, 280, 40);
    auto password = std::make_shared<UltraCanvasTextInput>("check-password", 16, 128, 280, 40);
    password->SetInputType(TextInputType::Password);
    auto email = std::make_shared<UltraCanvasTextInput>("check-email", 16, 180, 280, 40);
    email->SetInputType(TextInputType::Email);
    // A scroll view: a plain container clips, and does not scroll.
    auto list = CreateScrollableContainer("check-list", 16, 236, 280, 240);
    for (int i = 0; i < 40; ++i) {
        list->AddChild(std::make_shared<UltraCanvasLabel>("row-" + std::to_string(i), 0,
                                                          static_cast<float>(i * 40), 260, 36,
                                                          "Row " + std::to_string(i)));
    }
    window->AddChild(button);
    window->AddChild(text);
    window->AddChild(password);
    window->AddChild(email);
    window->AddChild(list);
    Pump(app, 0.5);

    UIView* root = (__bridge UIView*)GetiOSRootView();
    id<UITextInput> keyboardInput = (id<UITextInput>)root;

    // ===== The window is the safe area =====
    {
        const CGRect content = [root contentFrame];
        const CGRect safe = UIEdgeInsetsInsetRect(root.bounds, root.safeAreaInsets);
        const bool sized = width() == static_cast<int>(std::lround(content.size.width)) &&
                           height() == static_cast<int>(std::lround(content.size.height));
        const bool inside = CGRectContainsRect(CGRectInset(safe, -1, -1), content);
        check(sized && inside, "UI: the window is the safe area",
              std::to_string(width()) + "x" + std::to_string(height()) + " of " +
                  std::to_string(static_cast<int>(root.bounds.size.width)) + "x" +
                  std::to_string(static_cast<int>(root.bounds.size.height)) + ", insets top " +
                  std::to_string(static_cast<int>(root.safeAreaInsets.top)) + " bottom " +
                  std::to_string(static_cast<int>(root.safeAreaInsets.bottom)));
    }

    // ===== A tap clicks =====
    {
        bool clicked = false;
        button->SetOnClick([&clicked] { clicked = true; });
        Tap(app, button.get());
        check(clicked, "UI: a tap clicks a button", clicked ? "" : "onClick did not fire");
        button->SetOnClick(nullptr);   // `clicked` ends here
    }

    // ===== A second window takes the screen and the taps =====
    {
        int beneath = 0;   // clicks of the first window's button
        int onTop = 0;     // clicks of the dialog's, which lies over it
        button->SetOnClick([&beneath] { ++beneath; });

        WindowConfig dialogConfig;
        dialogConfig.title = "UltraCanvasIosCheck dialog";
        dialogConfig.modal = true;
        auto dialog = CreateWindow(dialogConfig);
        if (dialog) {
            auto ok = std::make_shared<UltraCanvasButton>("dialog-ok", 16, 16, 160, 44, "OK");
            ok->SetOnClick([&onTop] { ++onTop; });
            dialog->AddChild(ok);
            dialog->Show();
            Pump(app, 0.5);
            check(app.HasScreen(dialog.get()) && !app.HasScreen(window.get()),
                  "UI: a window shown over another has the screen",
                  app.HasScreen(window.get()) ? "the first window still has it" : "");

            Tap(app, ok.get());
            check(onTop == 1 && beneath == 0, "UI: a tap goes to the window on top",
                  "its button " + std::to_string(onTop) + " click(s), the one beneath " +
                      std::to_string(beneath));

            ok->SetOnClick(nullptr);   // `onTop` ends here
            dialog->Close();
            Pump(app, 0.5);
            check(app.HasScreen(window.get()), "UI: closing it gives the screen back",
                  app.HasScreen(window.get()) ? "" : "the first window does not have it");

            Tap(app, button.get());
            check(beneath == 1, "UI: and the taps",
                  "the first window's button " + std::to_string(beneath) + " click(s)");
        } else {
            check(false, "UI: a second window", "could not be created");
        }
        button->SetOnClick(nullptr);   // `beneath` ends here
    }

    // ===== A tap on a field raises the keyboard =====
    __block bool keyboardShown = false;
    id observer = [[NSNotificationCenter defaultCenter] addObserverForName:UIKeyboardDidShowNotification
                                                                    object:nil
                                                                     queue:nil
                                                                usingBlock:^(NSNotification*) {
        keyboardShown = true;
    }];
    const int heightBefore = height();
    Tap(app, text.get());
    const bool responder = Pump(app, 2.0, [&] { return root.isFirstResponder; });
    check(text->IsFocused() && responder, "UI: a tap on a text field makes the view the keyboard's",
          std::string(text->IsFocused() ? "focused" : "NOT focused") + ", " +
              (responder ? "first responder" : "NOT first responder"));
    check(keyboardInput.autocorrectionType == UITextAutocorrectionTypeDefault &&
              !keyboardInput.secureTextEntry,
          "UI: a text field's keyboard corrects", "");

    // ===== Typing, as the keyboard sends it =====
    auto textIs = [&](const std::string& want) {
        Pump(app, 1.0, [&] { return text->GetText() == want; });
        return text->GetText() == want;
    };
    [keyboardInput insertText:@"Helo wor"];
    check(textIs("Helo wor"), "UI: typed text reaches the field", "\"" + text->GetText() + "\"");

    UITextPosition* start = keyboardInput.beginningOfDocument;
    UITextRange* word = [keyboardInput textRangeFromPosition:start
                                                  toPosition:[keyboardInput positionFromPosition:start offset:4]];
    const std::string seen = Utf8([keyboardInput textInRange:word]);
    [keyboardInput replaceRange:word withText:@"Hello"];
    check(seen == "Helo" && textIs("Hello wor"), "UI: an autocorrection replaces the word",
          "the keyboard read \"" + seen + "\", the field holds \"" + text->GetText() + "\"");

    [keyboardInput setMarkedText:@"ld" selectedRange:NSMakeRange(2, 0)];
    Pump(app, 0.3);
    [keyboardInput unmarkText];
    check(textIs("Hello world"), "UI: a composition is typed when it ends", "\"" + text->GetText() + "\"");

    [keyboardInput deleteBackward];
    check(textIs("Hello worl"), "UI: the keyboard's backspace deletes", "\"" + text->GetText() + "\"");

    Pump(app, 0.3);
    UITextRange* whole = [keyboardInput textRangeFromPosition:keyboardInput.beginningOfDocument
                                                   toPosition:keyboardInput.endOfDocument];
    const std::string document = Utf8([keyboardInput textInRange:whole]);
    check(document == "Hello worl", "UI: the keyboard's document is the text before the caret",
          "\"" + document + "\"");

    // ===== The edit menu and its commands =====
    // The commands as UIKit runs them from its menu or for Command with a
    // key; the menu itself is UIKit's and is not tapped here.
    {
        auto can = [&](SEL action) { return [root canPerformAction:action withSender:nil] == YES; };
        text->SetSelection(0, 5);
        Pump(app, 0.3);
        // The field hides its caret now, which once lowered the keyboard -
        // and with it went the menu, which only the keyboard's editor has.
        check(root.isFirstResponder, "UI: the keyboard stays while text is selected",
              root.isFirstResponder ? "" : "the view is no longer first responder");
        const Rect2Df bounds = text->GetBoundsInWindow();
        const float x = bounds.x + 20.0f, y = bounds.y + bounds.height / 2.0f;
        const double now = CACurrentMediaTime();
        app.HandleTouch(0, 0, x, y, 1.0f, 1, now);
        Pump(app, 0.8);
        app.HandleTouch(2, 0, x, y, 1.0f, 0, now + 0.8);
        Pump(app, 0.3);
        check(text->GetSelectedText() == "Hello" && root.isFirstResponder && !window->GetActivePopupElement(),
              "UI: a finger resting on the selection keeps it, and Apple's menu is asked for",
              "\"" + text->GetSelectedText() + "\"" +
                  (window->GetActivePopupElement() ? ", the framework's menu opened" : ""));
        check(can(@selector(cut:)) && can(@selector(copy:)) && can(@selector(selectAll:)),
              "UI: Cut, Copy and Select All can be chosen", "");
        [root copy:nil];
        const std::string copied = Utf8([UIPasteboard generalPasteboard].string ?: @"");
        check(copied == "Hello", "UI: Copy puts the selection on the pasteboard", "\"" + copied + "\"");
        text->SetCaretPosition(text->GetText().size());
        Pump(app, 0.1);
        check(!can(@selector(copy:)) && can(@selector(paste:)), "UI: with nothing selected, Paste but no Copy", "");
        [root paste:nil];
        check(textIs("Hello worlHello"), "UI: Paste inserts it", "\"" + text->GetText() + "\"");
        [root selectAll:nil];
        Pump(app, 0.1);
        [root cut:nil];
        check(textIs(""), "UI: Select All, then Cut empties the field", "\"" + text->GetText() + "\"");
        Pump(app, 0.3);
    }

    if (keyboardShown) {
        const bool shrank = Pump(app, 1.0, [&] { return height() < heightBefore; });
        check(shrank, "UI: the window gives way to the keyboard",
              std::to_string(heightBefore) + " -> " + std::to_string(height()) + " points");
    } else {
        skip("UI: the window gives way to the keyboard",
             "no software keyboard shown (the simulator has a hardware keyboard connected)");
    }
    [[NSNotificationCenter defaultCenter] removeObserver:observer];

    // ===== The kind of field picks the keyboard =====
    Tap(app, password.get());
    Pump(app, 0.5);
    check(password->IsFocused() && keyboardInput.secureTextEntry &&
              keyboardInput.autocorrectionType == UITextAutocorrectionTypeNo,
          "UI: a password field is secure entry, uncorrected", "");
    Tap(app, email.get());
    Pump(app, 0.5);
    check(email->IsFocused() && keyboardInput.keyboardType == UIKeyboardTypeEmailAddress &&
              keyboardInput.autocorrectionType == UITextAutocorrectionTypeNo,
          "UI: an email field asks for the email keyboard", "");

    // ===== A trackpad's scroll moves a list =====
    {
        const Rect2Df bounds = list->GetBoundsInWindow();
        const float x = bounds.x + bounds.width / 2.0f;
        const float y = bounds.y + bounds.height / 2.0f;
        // Fingers moving up: the content follows them up, showing what is
        // below - as far down as 30 points over five reports.
        for (int i = 0; i < 5; ++i) app.HandlePointerScroll(x, y, 0.0f, -30.0f, false);
        app.HandlePointerScroll(x, y, 0.0f, 0.0f, true);
        const bool moved = Pump(app, 1.0, [&] { return list->GetVerticalScrollPosition() > 0; });
        check(moved, "UI: a trackpad's scroll moves a list",
              "scroll position " + std::to_string(list->GetVerticalScrollPosition()));
    }

    // ===== A finger's drag scrolls the list =====
    {
        const Rect2Df bounds = list->GetBoundsInWindow();
        const float x = bounds.x + bounds.width / 2.0f;
        const float y = bounds.y + bounds.height * 0.75f;
        // The trackpad's scroll animates: let it end, so what moves the list
        // now is the finger alone.
        Pump(app, 2.0, [&] { return !list->GetVerticalScrollBar().IsScrollAnimating(); });
        const int before = list->GetVerticalScrollPosition();
        // Up 100 points over 200 ms, then a rest before lifting: no fling.
        const double t = CACurrentMediaTime();
        app.HandleTouch(0, 0, x, y, 1.0f, 1, t);
        Pump(app, 0.03);
        for (int i = 1; i <= 10; ++i) {
            app.HandleTouch(1, 0, x, y - static_cast<float>(i) * 10.0f, 1.0f, 1, t + i * 0.02);
            Pump(app, 0.02);
        }
        Pump(app, 0.15);
        app.HandleTouch(2, 0, x, y - 100.0f, 1.0f, 0, t + 0.4);
        // As far as the finger went past the 10-point slop, and no further:
        // it rested before lifting, so nothing flings.
        Pump(app, 0.5);
        const int moved = list->GetVerticalScrollPosition() - before;
        check(moved >= 80 && moved <= 100, "UI: a finger's drag scrolls a list as far as it moved",
              "scroll position " + std::to_string(before) + " -> " +
                  std::to_string(list->GetVerticalScrollPosition()));
    }

    // ===== The document picker opens and cancels =====
    {
        auto watch = std::make_shared<PickerWatch>();
        CancelPickerWhenShown(root, 1.5, watch);
        FileDialogOptions options;
        options.title = "Open";
        const std::string picked = UltraCanvasNativeDialogs::OpenFile(options);
        watch->over = true;
        check(watch->shown && picked.empty(), "UI: the document picker opens, and cancelling picks nothing",
              watch->shown ? (picked.empty() ? "" : "picked \"" + picked + "\"") : "never shown");
    }
    Pump(app, 0.5);
    // ===== A picture: the photo library is offered, and opens =====
    {
        auto watch = std::make_shared<PickerWatch>();
        AnswerPhotoLibraryAndCancel(root, 1.5, watch);
        FileDialogOptions options;
        options.title = "Open picture";
        options.AddFilter("Pictures", std::vector<std::string>{"png", "jpg", "jpeg"});
        const std::string picked = UltraCanvasNativeDialogs::OpenFile(options);
        watch->over = true;
        check(watch->shown && picked.empty(), "UI: a picture is asked for in the photo library, and cancelling picks nothing",
              watch->shown ? (picked.empty() ? "" : "picked \"" + picked + "\"") : "never shown");
    }
    Pump(app, 0.5);
    {
        auto watch = std::make_shared<PickerWatch>();
        CancelPickerWhenShown(root, 1.5, watch);
        FileDialogOptions options;
        options.title = "Save";
        options.defaultFileName = "UltraCanvasIosCheck.txt";
        const std::string content = "UltraCanvasIosCheck";
        const bool saved = UltraCanvasNativeDialogs::SaveContent(content, options);
        watch->over = true;
        check(watch->shown && !saved, "UI: the save picker opens, and cancelling saves nothing",
              watch->shown ? (saved ? "saved" : "") : "never shown");
    }

    app.StopTimer(tick);
}
