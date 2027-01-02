// OS/MacOS/UltraCanvasMacOSApplication.mm
// Complete macOS application implementation with Cocoa/Cairo support
// Author: UltraCanvas Framework

#include "UltraCanvasMacOSAccessibility.h"
#include "UltraCanvasMacOSApplication.h"

#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <CoreText/CoreText.h>

#include <cmath>
#include <iostream>
#include <thread>
#include <chrono>
#include <filesystem>
#include "UltraCanvasDebug.h"

// Minimal NSApplicationDelegate. It answers a request to quit, and opts the
// app into the secure-coding code path of AppKit's window state restoration
// system. Without the latter, macOS 14+ falls back to a legacy archiving path that has
// crashed on macOS 26.x inside __CFBinaryPlistWriteOrPresize (see report
// from 2026-05-07: bus error during NSPersistentUIManager flushAllChanges).
@interface UltraCanvasAppDelegate : NSObject <NSApplicationDelegate>
@end

// Whether the quit under way is the end of the session: the system's "quit"
// Apple event then carries a reason (all quit, restart, shutdown or logout).
// From the Dock or a script it has none, and the menu sends no event. The
// keyword is AERegistry.h's kAEQuitReason, written out because Carbon's
// headers bring their own Rect and Point.
static bool UltraCanvasSessionIsEnding() {
    NSAppleEventDescriptor* event = [[NSAppleEventManager sharedAppleEventManager] currentAppleEvent];
    return [event attributeDescriptorForKeyword:'why?'] != nil;
}

@implementation UltraCanvasAppDelegate
// Files for this application from Finder or the Dock: dropped on its icon,
// double-clicked, "Open With". They come as an event, never on the command
// line, at the start as well as while the application runs, and for the kinds
// of file the bundle's Info.plist names (CFBundleDocumentTypes). They wait
// for the application's handler (SetOpenFilesHandler).
- (void)application:(NSApplication *)app openURLs:(NSArray<NSURL *> *)urls {
    std::vector<std::string> paths;
    for (NSURL* url in urls) {
        if (!url.isFileURL) continue;
        // A drop may name the file by its number ("file:///.file/id=...").
        NSURL* file = url.filePathURL ?: url;
        if (const char* path = file.path.UTF8String) paths.emplace_back(path);
    }
    UltraCanvas::UltraCanvasApplicationBase::DeliverOpenFiles(std::move(paths));
}

- (BOOL)applicationSupportsSecureRestorableState:(NSApplication *)app {
    return YES;
}

// At the end of the session AppKit ends the process after this answer, whether
// our main loop has returned by then or not, and nobody may be there for a
// question; an application that refuses calls the logout off. Quit in the Dock or in the
// application menu asks about unsaved work instead, from the main loop, which
// then ends in its usual way: for AppKit that quit is over.
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender {
    auto* app = UltraCanvas::UltraCanvasMacOSApplication::GetInstance();
    if (!app) return NSTerminateNow;
    if (UltraCanvasSessionIsEnding()) {
        if (!app->onApplicationExitRequest) return NSTerminateNow;
        return app->RequestExit() ? NSTerminateNow : NSTerminateCancel;
    }
    if (!app->IsRunning()) return NSTerminateNow;
    app->PostToUIThread([app] {
        app->RequestQuit();
        // Asked from the Dock, the question may be behind another program.
        if (app->IsRunning()) [NSApp activateIgnoringOtherApps:YES];
    });
    return NSTerminateCancel;
}
@end

namespace UltraCanvas {

// Strong reference to the delegate; NSApplication holds a weak delegate ref.
static UltraCanvasAppDelegate* g_appDelegate = nil;

// The points of a trackpad's scroll that count as one notch of a wheel
// (UCEvent::wheelNotches): the figure the browsers take for a wheel tick
// here, so a two-finger swipe zooms about as far as it does in them.
static constexpr CGFloat kTrackpadPointsPerNotch = 40.0;

// ===== STATIC INSTANCE =====
    UltraCanvasMacOSApplication* UltraCanvasMacOSApplication::instance = nullptr;

// ===== CONSTRUCTOR & DESTRUCTOR =====
    UltraCanvasMacOSApplication::UltraCanvasMacOSApplication()
            : nsApplication(nullptr)
            , mainRunLoop(nullptr)
            , cairoSupported(false)
            , retinaSupported(false)
            , displayScaleFactor(1.0f)
            , mainThreadId(std::this_thread::get_id())
    {
        instance = this;
        debugOutput << "UltraCanvas: macOS Application created" << std::endl;
    }

    UltraCanvasMacOSApplication::~UltraCanvasMacOSApplication() {
        // Destroy the windows while this application is still whole: their
        // destructors reach back for the display / the native application.
        DestroyWindows();
        // Clear the singleton pointer so GetInstance() returns nullptr once the
        // app is gone; widget destructors that run later (e.g. at static exit)
        // then skip CleanupElementReferences instead of locking a dead mutex.
        if (instance == this) instance = nullptr;
    }

// ===== INITIALIZATION =====
    bool UltraCanvasMacOSApplication::InitializeNative() {
        if (initialized) {
            debugOutput << "UltraCanvas: Already initialized" << std::endl;
            return true;
        }

        debugOutput << "UltraCanvas: Initializing macOS Application..." << std::endl;

        @autoreleasepool {
            // STEP 1: Initialize Cocoa
            if (!InitializeCocoa()) {
                debugOutput << "UltraCanvas: Failed to initialize Cocoa" << std::endl;
                return false;
            }

            // STEP 2: Initialize Cairo
            if (!InitializeCairo()) {
                debugOutput << "UltraCanvas: Failed to initialize Cairo" << std::endl;
                return false;
            }

            // STEP 3: Initialize display settings
            InitializeDisplaySettings();

            // STEP 4: Initialize menu bar
            InitializeMenuBar();

            // STEP 5: Start event thread
            //StartEventThread();

            // STEP 6: Initialize wakeup mechanism for cross-thread signaling
            InitializeWakeUp();

            // STEP 7: hear the host's look change (dark, accent, contrast)
            InstallHostAppearanceObservers();

            initialized = true;

            debugOutput << "UltraCanvas: macOS Application initialized successfully" << std::endl;
            return true;
        }
    }

    bool UltraCanvasMacOSApplication::InitializeCocoa() {
        debugOutput << "UltraCanvas: Initializing Cocoa..." << std::endl;

        @autoreleasepool {
            // Create autorelease pool
            // Get shared application instance
            nsApplication = [NSApplication sharedApplication];
            if (!nsApplication) {
                debugOutput << "UltraCanvas: Failed to get NSApplication instance" << std::endl;
                return false;
            }

            // Set activation policy to regular app
            [nsApplication setActivationPolicy:NSApplicationActivationPolicyRegular];

            // Install our NSApplicationDelegate before AppKit's run loop starts
            // scheduling persistent-UI flushes. The delegate opts into secure
            // coding for restorable state (required since macOS 14).
            if (![nsApplication delegate]) {
                g_appDelegate = [[UltraCanvasAppDelegate alloc] init];
                [nsApplication setDelegate:g_appDelegate];
            }

            // Holding a key repeats it, as it always has here, rather than
            // opening the accent menu: that menu replaces text already typed
            // (NSTextInputClient's replacementRange), which an element's
            // input method composition cannot do. Only a default - a user
            // who set ApplePressAndHoldEnabled keeps their setting.
            [[NSUserDefaults standardUserDefaults] registerDefaults:@{ @"ApplePressAndHoldEnabled": @NO }];
            // The command line is the application's to read. AppKit would
            // take what it does not know there for files to open and hand
            // them to application:openURLs: as well: each opened twice, an
            // option's value opened as a file. Set as a string and not as a
            // registered default, the way wxWidgets and Firefox do it.
            [[NSUserDefaults standardUserDefaults] setObject:@"NO" forKey:@"NSTreatUnknownArgumentsAsOpen"];

            // Get main run loop
            mainRunLoop = [NSRunLoop mainRunLoop];

            debugOutput << "UltraCanvas: Cocoa initialized successfully" << std::endl;
            return true;
        }
    }

    bool UltraCanvasMacOSApplication::InitializeCairo() {
        debugOutput << "UltraCanvas: Initializing Cairo..." << std::endl;

        // Test if Cairo Quartz backend is available
        cairo_surface_t* test_surface = cairo_quartz_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
        if (test_surface) {
            cairo_status_t status = cairo_surface_status(test_surface);
            if (status == CAIRO_STATUS_SUCCESS) {
                cairoSupported = true;
                debugOutput << "UltraCanvas: Cairo Quartz backend available" << std::endl;
            } else {
                debugOutput << "UltraCanvas: Cairo surface creation failed: "
                          << cairo_status_to_string(status) << std::endl;
                cairoSupported = false;
            }
            cairo_surface_destroy(test_surface);
        } else {
            debugOutput << "UltraCanvas: Cairo Quartz backend not available" << std::endl;
            cairoSupported = false;
        }

        return cairoSupported;
    }

    void UltraCanvasMacOSApplication::InitializeMenuBar() {
        debugOutput << "UltraCanvas: Initializing menu bar..." << std::endl;

        @autoreleasepool {
            // Create main menu
            NSMenu* mainMenu = [[NSMenu alloc] initWithTitle:@""];

            // Application menu
            NSMenuItem* appMenuItem = [[NSMenuItem alloc] init];
            NSMenu* appMenu = [[NSMenu alloc] initWithTitle:@""];

            // About item
            NSString* appName = [[NSProcessInfo processInfo] processName];
            NSString* aboutTitle = [@"About " stringByAppendingString:appName];
            NSMenuItem* aboutItem = [[NSMenuItem alloc] initWithTitle:aboutTitle
                                                               action:@selector(orderFrontStandardAboutPanel:)
                                                        keyEquivalent:@""];
            [appMenu addItem:aboutItem];

            [appMenu addItem:[NSMenuItem separatorItem]];

            // Quit item
            NSString* quitTitle = [@"Quit " stringByAppendingString:appName];
            NSMenuItem* quitItem = [[NSMenuItem alloc] initWithTitle:quitTitle
                                                              action:@selector(terminate:)
                                                       keyEquivalent:@"q"];
            [appMenu addItem:quitItem];

            [appMenuItem setSubmenu:appMenu];
            [mainMenu addItem:appMenuItem];

            // Set as main menu
            [nsApplication setMainMenu:mainMenu];

            debugOutput << "UltraCanvas: Menu bar initialized" << std::endl;
        }
    }

    void UltraCanvasMacOSApplication::InitializeDisplaySettings() {
        debugOutput << "UltraCanvas: Initializing display settings..." << std::endl;

        @autoreleasepool {
            NSScreen* mainScreen = [NSScreen mainScreen];
            if (mainScreen) {
                displayScaleFactor = [mainScreen backingScaleFactor];
                retinaSupported = (displayScaleFactor > 1.0f);

                debugOutput << "UltraCanvas: Display scale factor: " << displayScaleFactor << std::endl;
                debugOutput << "UltraCanvas: Retina display: " << (retinaSupported ? "Yes" : "No") << std::endl;
            }
        }
    }

    void UltraCanvasMacOSApplication::ShutdownNative() {
        debugOutput << "UltraCanvas: Shutting down macOS Application..." << std::endl;

        RemoveHostAppearanceObservers();
        MacOSAccessibility::Shutdown();

        ShutdownWakeUp();

        vips_shutdown();

        //StopEventThread();
        @autoreleasepool {
            if (nsApplication && [nsApplication delegate] == g_appDelegate) {
                [nsApplication setDelegate:nil];
            }
            g_appDelegate = nil;
            nsApplication = nullptr;
            mainRunLoop = nullptr;
        }

        running = false;

        debugOutput << "UltraCanvas: macOS Application shut down" << std::endl;
    }


// ===== MAIN LOOP =====
    void UltraCanvasMacOSApplication::CollectAndProcessNativeEvents() {
        @autoreleasepool {
            // 1. Drain all pending Cocoa events (non-blocking)
            NSEvent *event;
            while ((event = [nsApplication nextEventMatchingMask:NSEventMaskAny
                                                       untilDate:[NSDate distantPast]
                                                          inMode:NSDefaultRunLoopMode
                                                         dequeue:YES]) != nil) {
                ProcessCocoaEvent(event);
                [nsApplication sendEvent:event];
            }
            [nsApplication updateWindows];

            // 2. Compute wait timeout from timer system
            auto timeout = GetTimeUntilNextTimer();

            // 3. Block until next event, wakeup signal, or timer expiry
            CFTimeInterval waitSeconds;
            if (timeout == std::chrono::milliseconds::max()) {
                waitSeconds = 1e10;  // Effectively infinite (CFRunLoop treats very large values as indefinite)
            } else {
                waitSeconds = timeout.count() / 1000.0;
                if (waitSeconds < 0) waitSeconds = 0;
            }

            // CFRunLoopRunInMode returns when: event arrives, wakeup source fires, or timeout
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, waitSeconds, true);

            // 4. Drain any new events that arrived during wait
            while ((event = [nsApplication nextEventMatchingMask:NSEventMaskAny
                                                       untilDate:[NSDate distantPast]
                                                          inMode:NSDefaultRunLoopMode
                                                         dequeue:YES]) != nil) {
                ProcessCocoaEvent(event);
                [nsApplication sendEvent:event];
            }
            [nsApplication updateWindows];
        }
    }

    // Runs at the tail of every main-loop iteration, after all windows have
    // rendered and invalidated themselves.
    //
    // Our content views are layer-backed: what they drew lands on screen only
    // when the implicit CoreAnimation transaction commits. AppKit commits it at
    // the end of its own event cycle, which this app does not run — the loop
    // blocks in CFRunLoopRunInMode(..., returnAfterSourceHandled: true), so a
    // wake-up from a worker thread returns before the run-loop observers that
    // would flush CA ever fire. Without this flush, any frame that was not
    // provoked by a Cocoa event stays invisible until the next one arrives:
    // exactly why folder thumbnails and video poster frames appeared only once
    // the mouse was moved.
    //
    // Flushing when nothing is pending is cheap, and this runs at the tail of
    // the loop iteration — outside any AppKit display or layout callback, which
    // is the one context where flushing would be wrong.
    void UltraCanvasMacOSApplication::RunInEventLoop() {
        @autoreleasepool {
            [CATransaction flush];
        }
    }

    // ===== WAKEUP MECHANISM =====
    static void WakeUpSourceCallback(void* /*info*/) {
        // No-op: the purpose is just to wake CFRunLoopRunInMode
    }

    void UltraCanvasMacOSApplication::InitializeWakeUp() {
        CFRunLoopSourceContext ctx = {};
        ctx.perform = WakeUpSourceCallback;
        CFRunLoopSourceRef source = CFRunLoopSourceCreate(kCFAllocatorDefault, 0, &ctx);
        if (source) {
            CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
            wakeupSource = source;
        } else {
            debugOutput << "UltraCanvas: Failed to create CFRunLoopSource for wakeup" << std::endl;
        }
    }

    void UltraCanvasMacOSApplication::ShutdownWakeUp() {
        if (wakeupSource) {
            CFRunLoopSourceRef source = (CFRunLoopSourceRef)wakeupSource;
            CFRunLoopRemoveSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
            CFRelease(source);
            wakeupSource = nullptr;
        }
    }

    void UltraCanvasMacOSApplication::WakeUpEventLoop() {
        if (wakeupSource) {
            CFRunLoopSourceSignal((CFRunLoopSourceRef)wakeupSource);
            CFRunLoopWakeUp(CFRunLoopGetMain());
        }
    }

    void UltraCanvasMacOSApplication::RunBeforeMainLoop() {
        @autoreleasepool {
            // Activate the application
            [nsApplication setActivationPolicy:NSApplicationActivationPolicyRegular];
            [nsApplication finishLaunching];
            [nsApplication activateIgnoringOtherApps:YES];

            dispatch_async(dispatch_get_main_queue(), ^{
                debugOutput << "UltraCanvas: Showing pending windows from dispatch..." << std::endl;
                for (auto &window: windows) {
                    auto win = ((UltraCanvasMacOSWindow *) window.get());
                    if (win->pendingShow) {
                        win->Show();
                    }
                }
            });
        }
    }

// ===== EVENT PROCESSING =====
    void UltraCanvasMacOSApplication::ProcessCocoaEvent(NSEvent* nsEvent) {
        if (!nsEvent) return;

        // Input method composition (see UltraCanvasMacOSWindow::
        // InterpretKeyDown): a key for an element that draws compositions
        // goes to the input method, which hands it back as text, as a
        // composition or as the plain KeyDown - so it is not pushed here too.
        // A click ends a composition first, keeping what was composed, so
        // the text lands in the element that had it.
        const NSEventType type = [nsEvent type];
        if (type == NSEventTypeKeyDown || type == NSEventTypeLeftMouseDown ||
            type == NSEventTypeRightMouseDown || type == NSEventTypeOtherMouseDown) {
            NSWindow* nsWindow = [nsEvent window];
            auto* window = nsWindow ? static_cast<UltraCanvasMacOSWindow*>(FindWindow((__bridge void*)nsWindow)) : nullptr;
            if (window) {
                if (type == NSEventTypeKeyDown) {
                    if (window->InterpretKeyDown(nsEvent)) return;
                } else {
                    window->CommitComposition();
                }
            }
        }

        // Convert to UCEvent
        UCEvent ucEvent = ConvertNSEventToUCEvent(nsEvent);

        if (ucEvent.type != UCEventType::NoneEvent) {
            PushEvent(ucEvent);
        }
    }

    UCEvent UltraCanvasMacOSApplication::ConvertNSEventToUCEvent(NSEvent* nsEvent) {
        UCEvent event;
        event.timestamp = std::chrono::steady_clock::now();
        NSEventType eventType = [nsEvent type];

        // Find target window
        NSWindow* nsWindow = [nsEvent window];
        UltraCanvasMacOSWindow* targetWindow = nullptr;
        event.nativeWindowHandle = (__bridge void*)nsWindow;

        if (nsWindow) {
            targetWindow = static_cast<UltraCanvasMacOSWindow*>(FindWindow((__bridge void*)nsWindow));
        }

        if (targetWindow) {
            event.targetWindow = targetWindow->GetWindowWeakPtr();
        }

        // Get window content height for Y-coordinate flipping
        // macOS uses bottom-left origin, UltraCanvas uses top-left origin
        CGFloat windowHeight = 0;
        if (nsWindow) {
            windowHeight = [[nsWindow contentView] bounds].size.height;
        }

        // Helper: set mouse coordinates and modifiers for all mouse events
        // macOS uses bottom-left origin; UltraCanvas uses top-left origin
        auto setMouseFields = [&](NSEvent* ev) {
            NSPoint locInWindow = [ev locationInWindow];
            event.pointerWindow = { (int)locInWindow.x, (int)(windowHeight - locInWindow.y) };
            event.pointer = event.pointerWindow;
            if (nsWindow) {
                // Top-left screen coordinates, as the windows' positions are:
                // flipped about the primary screen (Cocoa's origin is its
                // bottom-left corner), not the one with the key window
                NSPoint screenPoint = [nsWindow convertPointToScreen:locInWindow];
                NSArray<NSScreen*>* screens = [NSScreen screens];
                NSRect primaryFrame = [screens count] > 0 ? [[screens objectAtIndex:0] frame]
                                                          : [[NSScreen mainScreen] frame];
                event.pointerGlobal = { (int)screenPoint.x, (int)(primaryFrame.size.height - screenPoint.y) };
            }
            NSUInteger flags = [ev modifierFlags];
            event.ctrl = (flags & NSEventModifierFlagControl) != 0;
            event.shift = (flags & NSEventModifierFlagShift) != 0;
            event.alt = (flags & NSEventModifierFlagOption) != 0;
            event.meta = (flags & NSEventModifierFlagCommand) != 0;
        };

        // Convert event based on type
        switch (eventType) {
            case NSEventTypeLeftMouseDown:
            case NSEventTypeRightMouseDown:
            case NSEventTypeOtherMouseDown: {
                // AppKit already counts consecutive clicks for us, honouring
                // the double-click interval from System Settings, so the second
                // press of a double-click arrives with clickCount == 2.
                //
                // Deliver that press as MouseDoubleClick *instead of*
                // MouseDown, which is exactly what the other two backends do
                // (Win32's WM_LBUTTONDBLCLK replaces the second WM_LBUTTONDOWN;
                // the X11 backend retypes the ButtonPress) and what widgets
                // expect: the first click already selected the item, the second
                // activates it. Without this macOS never produced the event at
                // all, so double-click did nothing anywhere in the framework —
                // opening a folder or file in the Filer, and every other
                // MouseDoubleClick handler.
                //
                // Counting in pairs (2, 4, 6 …) matches those backends too:
                // they reset after firing, so a triple click's third press is
                // an ordinary MouseDown and the fourth doubles again.
                const NSInteger clicks = [nsEvent clickCount];
                event.type = (clicks >= 2 && (clicks % 2) == 0)
                                     ? UCEventType::MouseDoubleClick
                                     : UCEventType::MouseDown;
                event.button = ConvertNSEventMouseButton([nsEvent buttonNumber]);
                setMouseFields(nsEvent);
                break;
            }

            case NSEventTypeLeftMouseUp:
            case NSEventTypeRightMouseUp:
            case NSEventTypeOtherMouseUp:
                event.type = UCEventType::MouseUp;
                event.button = ConvertNSEventMouseButton([nsEvent buttonNumber]);
                setMouseFields(nsEvent);
                break;

            case NSEventTypeMouseMoved:
            case NSEventTypeLeftMouseDragged:
            case NSEventTypeRightMouseDragged:
            case NSEventTypeOtherMouseDragged:
                event.type = UCEventType::MouseMove;
                setMouseFields(nsEvent);
                break;

            case NSEventTypeScrollWheel: {
                // UCEvent::wheelDelta is an integer NOTCH count, not a pixel
                // amount: the X11 backend emits ±1 per button-4/5 press and the
                // Win32 one divides WM_MOUSEWHEEL's delta by WHEEL_DELTA. macOS
                // reports two different units here, so both are mapped onto that
                // scale — and, just as importantly, a wheel event is never
                // delivered with a delta of 0. Zero is not "no scroll" to the
                // widgets: most read `wheelDelta > 0 ? up : down`, so a zero
                // lands in the down branch (in the 3D charts, a zoom out).
                const CGFloat dy = [nsEvent scrollingDeltaY];
                int notches;
                // The travel a trackpad measured, in notches (wheelNotches);
                // 0 for a classic wheel, whose accelerated lines are no
                // measure of it.
                float travel = 0.0f;
                if ([nsEvent hasPreciseScrollingDeltas]) {
                    // Trackpad / Magic Mouse: points, tens of them per gesture
                    // spread over many events. Keep that scale as it was, and
                    // simply drop the events that carry less than a whole unit
                    // — including the zero-delta ones AppKit sends to mark
                    // gesture and momentum phase changes.
                    notches = static_cast<int>(dy);
                    if (notches == 0) break;   // NoneEvent: nothing is pushed
                    travel = static_cast<float>(dy / kTrackpadPointsPerNotch);
                } else {
                    // Classic mouse wheel: lines. macOS applies scroll
                    // acceleration here, so a single slow notch arrives as a
                    // fraction (~0.1) which truncated to 0 — the notch was
                    // dropped, and worse, delivered as a zero-delta event that
                    // read as a scroll down. That is why a USB wheel felt
                    // unresponsive (and zoomed out whichever way it was turned)
                    // while a trackpad, with its far larger deltas, worked.
                    // Round, and never let a real notch vanish — the Win32
                    // backend guards its division the same way.
                    notches = static_cast<int>(std::lround(dy));
                    if (notches == 0) {
                        if (dy == 0.0) break;
                        notches = (dy > 0) ? 1 : -1;
                    }
                }
                event.type = UCEventType::MouseWheel;
                event.wheelDelta = notches;
                event.wheelNotches = travel;
                setMouseFields(nsEvent);
                break;
            }

            case NSEventTypeKeyDown: {
                event.type = UCEventType::KeyDown;
                event.nativeKeyCode = [nsEvent keyCode];
                event.virtualKey = ConvertNSEventKeyCode([nsEvent keyCode]);
                NSString* chars = [nsEvent characters];
                if (chars && [chars length] > 0) {
                    event.text = [chars UTF8String];
                    unichar ch = [chars characterAtIndex:0];
                    event.character = (ch < 128) ? (char)ch : 0;
                }
                event.ctrl = ([nsEvent modifierFlags] & NSEventModifierFlagControl) != 0;
                event.shift = ([nsEvent modifierFlags] & NSEventModifierFlagShift) != 0;
                event.alt = ([nsEvent modifierFlags] & NSEventModifierFlagOption) != 0;
                event.meta = ([nsEvent modifierFlags] & NSEventModifierFlagCommand) != 0;
                break;
            }

            case NSEventTypeKeyUp: {
                event.type = UCEventType::KeyUp;
                event.nativeKeyCode = [nsEvent keyCode];
                event.virtualKey = ConvertNSEventKeyCode([nsEvent keyCode]);
                NSString* chars = [nsEvent characters];
                if (chars && [chars length] > 0) {
                    event.text = [chars UTF8String];
                    unichar ch = [chars characterAtIndex:0];
                    event.character = (ch < 128) ? (char)ch : 0;
                }
                event.ctrl = ([nsEvent modifierFlags] & NSEventModifierFlagControl) != 0;
                event.shift = ([nsEvent modifierFlags] & NSEventModifierFlagShift) != 0;
                event.alt = ([nsEvent modifierFlags] & NSEventModifierFlagOption) != 0;
                event.meta = ([nsEvent modifierFlags] & NSEventModifierFlagCommand) != 0;
                break;
            }

            case NSEventTypeFlagsChanged: {
                // Handle modifier-only key presses (Shift, Ctrl, Alt, Cmd)
                NSUInteger flags = [nsEvent modifierFlags];
                unsigned short keyCode = [nsEvent keyCode];
                bool isDown = false;
                switch (keyCode) {
                    case 0x38: case 0x3C: // Left/Right Shift
                        isDown = (flags & NSEventModifierFlagShift) != 0; break;
                    case 0x3B: case 0x3E: // Left/Right Control
                        isDown = (flags & NSEventModifierFlagControl) != 0; break;
                    case 0x3A: case 0x3D: // Left/Right Option
                        isDown = (flags & NSEventModifierFlagOption) != 0; break;
                    case 0x37: case 0x36: // Left/Right Command
                        isDown = (flags & NSEventModifierFlagCommand) != 0; break;
                    default:
                        event.type = UCEventType::NoneEvent;
                        return event;
                }
                event.type = isDown ? UCEventType::KeyDown : UCEventType::KeyUp;
                event.nativeKeyCode = keyCode;
                event.virtualKey = ConvertNSEventKeyCode(keyCode);
                event.ctrl = (flags & NSEventModifierFlagControl) != 0;
                event.shift = (flags & NSEventModifierFlagShift) != 0;
                event.alt = (flags & NSEventModifierFlagOption) != 0;
                event.meta = (flags & NSEventModifierFlagCommand) != 0;
                break;
            }

            default:
                event.type = UCEventType::NoneEvent;
                break;
        }

        return event;
    }

// ===== KEY CODE CONVERSION =====
    UCKeys UltraCanvasMacOSApplication::ConvertNSEventKeyCode(unsigned short keyCode) {
        // macOS virtual key codes to UCKeys
        switch (keyCode) {
            // Letters
            case 0x00: return UCKeys::A;
            case 0x0B: return UCKeys::B;
            case 0x08: return UCKeys::C;
            case 0x02: return UCKeys::D;
            case 0x0E: return UCKeys::E;
            case 0x03: return UCKeys::F;
            case 0x05: return UCKeys::G;
            case 0x04: return UCKeys::H;
            case 0x22: return UCKeys::I;
            case 0x26: return UCKeys::J;
            case 0x28: return UCKeys::K;
            case 0x25: return UCKeys::L;
            case 0x2E: return UCKeys::M;
            case 0x2D: return UCKeys::N;
            case 0x1F: return UCKeys::O;
            case 0x23: return UCKeys::P;
            case 0x0C: return UCKeys::Q;
            case 0x0F: return UCKeys::R;
            case 0x01: return UCKeys::S;
            case 0x11: return UCKeys::T;
            case 0x20: return UCKeys::U;
            case 0x09: return UCKeys::V;
            case 0x0D: return UCKeys::W;
            case 0x07: return UCKeys::X;
            case 0x10: return UCKeys::Y;
            case 0x06: return UCKeys::Z;

                // Main-row number keys (kVK_ANSI_0..9)
            case 0x1D: return UCKeys::Key0;
            case 0x12: return UCKeys::Key1;
            case 0x13: return UCKeys::Key2;
            case 0x14: return UCKeys::Key3;
            case 0x15: return UCKeys::Key4;
            case 0x17: return UCKeys::Key5;
            case 0x16: return UCKeys::Key6;
            case 0x1A: return UCKeys::Key7;
            case 0x1C: return UCKeys::Key8;
            case 0x19: return UCKeys::Key9;

                // Main-row punctuation / symbols
            case 0x18: return UCKeys::Equal;          // kVK_ANSI_Equal
            case 0x1B: return UCKeys::Minus;          // kVK_ANSI_Minus
            case 0x1E: return UCKeys::RightBracket;   // kVK_ANSI_RightBracket
            case 0x21: return UCKeys::LeftBracket;    // kVK_ANSI_LeftBracket
            case 0x27: return UCKeys::Quote;          // kVK_ANSI_Quote
            case 0x29: return UCKeys::Semicolon;      // kVK_ANSI_Semicolon
            case 0x2A: return UCKeys::Backslash;      // kVK_ANSI_Backslash
            case 0x2B: return UCKeys::Comma;          // kVK_ANSI_Comma
            case 0x2C: return UCKeys::Slash;          // kVK_ANSI_Slash
            case 0x2F: return UCKeys::Period;         // kVK_ANSI_Period
            case 0x32: return UCKeys::Grave;          // kVK_ANSI_Grave

                // Numeric keypad (kVK_ANSI_Keypad*)
            case 0x52: return UCKeys::NumPad0;
            case 0x53: return UCKeys::NumPad1;
            case 0x54: return UCKeys::NumPad2;
            case 0x55: return UCKeys::NumPad3;
            case 0x56: return UCKeys::NumPad4;
            case 0x57: return UCKeys::NumPad5;
            case 0x58: return UCKeys::NumPad6;
            case 0x59: return UCKeys::NumPad7;
            case 0x5B: return UCKeys::NumPad8;
            case 0x5C: return UCKeys::NumPad9;
            case 0x41: return UCKeys::NumPadDecimal;
            case 0x43: return UCKeys::NumPadMultiply;
            case 0x45: return UCKeys::NumPadPlus;
            case 0x4B: return UCKeys::NumPadDivide;
            case 0x4C: return UCKeys::NumPadEnter;
            case 0x4E: return UCKeys::NumPadMinus;
            case 0x47: return UCKeys::NumLock;        // kVK_ANSI_KeypadClear

                // Function keys
            case 0x7A: return UCKeys::F1;
            case 0x78: return UCKeys::F2;
            case 0x63: return UCKeys::F3;
            case 0x76: return UCKeys::F4;
            case 0x60: return UCKeys::F5;
            case 0x61: return UCKeys::F6;
            case 0x62: return UCKeys::F7;
            case 0x64: return UCKeys::F8;
            case 0x65: return UCKeys::F9;
            case 0x6D: return UCKeys::F10;
            case 0x67: return UCKeys::F11;
            case 0x6F: return UCKeys::F12;

                // Special keys
            case 0x33: return UCKeys::Backspace;
            case 0x30: return UCKeys::Tab;
            case 0x24: return UCKeys::Enter;
            case 0x35: return UCKeys::Escape;
            case 0x31: return UCKeys::Space;

                // Arrow keys
            case 0x7B: return UCKeys::Left;
            case 0x7C: return UCKeys::Right;
            case 0x7E: return UCKeys::Up;
            case 0x7D: return UCKeys::Down;

                // Navigation
            case 0x73: return UCKeys::Home;
            case 0x77: return UCKeys::End;
            case 0x74: return UCKeys::PageUp;
            case 0x79: return UCKeys::PageDown;
            case 0x75: return UCKeys::Delete;

                // Modifier keys
            case 0x38: return UCKeys::LeftShift;
            case 0x3C: return UCKeys::RightShift;
            case 0x3B: return UCKeys::LeftCtrl;
            case 0x3E: return UCKeys::RightCtrl;
            case 0x3A: return UCKeys::LeftAlt;
            case 0x3D: return UCKeys::RightAlt;
            case 0x37: return UCKeys::LeftMeta;
            case 0x36: return UCKeys::RightMeta;

            default: return UCKeys::Unknown;
        }
    }

    UCMouseButton UltraCanvasMacOSApplication::ConvertNSEventMouseButton(int buttonNumber) {
        switch (buttonNumber) {
            case 0: return UCMouseButton::Left;
            case 1: return UCMouseButton::Right;
            case 2: return UCMouseButton::Middle;
            default: return UCMouseButton::Unknown;
        }
    }

    // ===== MOUSE CAPTURE SUPPORT =====
    void UltraCanvasMacOSApplication::CaptureMouseNative() {
        // macOS doesn't require explicit pointer grabbing like X11
        // Mouse events are automatically routed to the key window during mouse drag operations
        // The Cocoa event system handles this automatically via NSTrackingArea and event routing

        // However, we can ensure the window becomes key and main to receive all events
        @autoreleasepool {
            if (auto* fw = GetFocusedWindow()) {
                auto* macWindow = dynamic_cast<UltraCanvasMacOSWindow*>(fw);
                if (macWindow && macWindow->GetNSWindow()) {
                    NSWindow* nsWin = macWindow->GetNSWindow();
                    if (![nsWin isKeyWindow]) {
                        [nsWin makeKeyAndOrderFront:nil];
                    }
                }
            }
            debugOutput << "UltraCanvas macOS: Mouse capture activated" << std::endl;
        }
    }

    void UltraCanvasMacOSApplication::ReleaseMouseNative() {
        // macOS automatically releases mouse tracking when mouse button is released
        // No explicit ungrab operation is needed
        debugOutput << "UltraCanvas macOS: Mouse capture released" << std::endl;
    }

// ===== THREAD SAFETY =====
    bool UltraCanvasMacOSApplication::IsMainThread() const {
        return std::this_thread::get_id() == mainThreadId;
    }
// ===== SYSTEM FONT DETECTION =====
    FontStyle UltraCanvasMacOSApplication::DetectSystemFontStyleNative() {
        FontStyle result;

        @autoreleasepool {
            NSFont* sysFont = [NSFont systemFontOfSize:0];
            if (sysFont) {
                result.fontFamily = [[sysFont familyName] UTF8String];
                result.fontSize = static_cast<float>([sysFont pointSize]);
                if (result.fontSize <= 0) result.fontSize = 12.0f;
            }

            // Private system font names (e.g. ".AppleSystemUIFont", ".SF NS")
            // cannot be resolved by Pango/Cairo - fall back to Helvetica Neue
            if (result.fontFamily.empty() || result.fontFamily[0] == '.') {
                result.fontFamily = "Helvetica Neue";
                if (result.fontSize <= 0) result.fontSize = 12.0f;
            }
        }

        return result;
    }

    FontStyle UltraCanvasMacOSApplication::DetectMonospacedFontStyleNative() {
        // The system's monospace at the interface size: SF Mono where AppKit
        // offers it (10.15), which Pango cannot resolve by its private name,
        // so Menlo - the face Terminal and Xcode showed before SF Mono - at
        // that size. Ubuntu Mono 12 only when the system font is unknown.
        FontStyle result;
        result.fontFamily = "Ubuntu Mono";
        result.fontSize = 12.0f;
        @autoreleasepool {
            const FontStyle ui = DetectSystemFontStyleNative();
            if (ui.fontSize > 0) result.fontSize = ui.fontSize;
            std::string family;
            if (@available(macOS 10.15, *)) {
                NSFont* mono = [NSFont monospacedSystemFontOfSize:0 weight:NSFontWeightRegular];
                if (mono) family = [[mono familyName] UTF8String];
            }
            if (family.empty() || family[0] == '.') family = "Menlo";
            result.fontFamily = family;
        }
        return result;
    }

    // The bundled fonts for Pango, the macOS way: registered with CoreText
    // for this process only (Pango's font map on macOS is CoreText's) - the
    // one registration an application's start (LoadBundledFontsNative) and a
    // tool without one (RegisterBundledFontsWithoutApplication) both make.
    // macOS keeps its own interface font; the bundled families are there for
    // what names them (a title in Ubuntu, the monospace family).
    int RegisterPlatformBundledFonts(int systemFontsWaitMs) {
        (void)systemFontsWaitMs;   // no system font scan on macOS
        int registered = 0;
        @autoreleasepool {
            const std::string dir = GetBundledFontsDir();
            for (size_t i = 0; i < kEmbeddedAllFontsCount; ++i) {
                std::string path = dir + kEmbeddedAllFonts[i];
                if (!std::filesystem::exists(path)) {
                    debugOutput << "UltraCanvas: bundled font missing: " << path << std::endl;
                    continue;
                }
                NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
                CFErrorRef err = nullptr;
                if (!CTFontManagerRegisterFontsForURL(
                        (__bridge CFURLRef)url,
                        kCTFontManagerScopeProcess,
                        &err)) {
                    // kCTFontManagerErrorAlreadyRegistered is benign on re-init.
                    if (err) {
                        CFIndex code = CFErrorGetCode(err);
                        if (code != kCTFontManagerErrorAlreadyRegistered) {
                            debugOutput << "UltraCanvas: CTFontManagerRegisterFontsForURL failed for "
                                        << path << " (code " << (long)code << ")" << std::endl;
                        } else {
                            ++registered;   // there already
                        }
                    }
                } else {
                    ++registered;
                }
                if (err) CFRelease(err);
            }
        }
        return registered;
    }

    void UltraCanvasMacOSApplication::LoadBundledFontsNative() {
        RegisterPlatformBundledFonts(0);
    }

    bool UltraCanvasMacOSApplication::RegisterFontFileNative(const std::string& fontFilePath) {
        @autoreleasepool {
            NSURL* url = [NSURL fileURLWithPath:
                    [NSString stringWithUTF8String:fontFilePath.c_str()]];
            if (!url) return false;
            CFErrorRef err = nullptr;
            if (CTFontManagerRegisterFontsForURL((__bridge CFURLRef)url,
                                                 kCTFontManagerScopeProcess,
                                                 &err)) {
                return true;
            }
            // Registering a file this process already registered is a
            // success as far as the caller is concerned - the faces are
            // there either way.
            bool alreadyRegistered = false;
            if (err) {
                alreadyRegistered =
                        CFErrorGetCode(err) == kCTFontManagerErrorAlreadyRegistered;
                if (!alreadyRegistered) {
                    debugOutput << "UltraCanvas: CTFontManagerRegisterFontsForURL "
                                   "failed for " << fontFilePath << " (code "
                                << (long)CFErrorGetCode(err) << ")" << std::endl;
                }
                CFRelease(err);
            }
            return alreadyRegistered;
        }
    }

} // namespace UltraCanvas