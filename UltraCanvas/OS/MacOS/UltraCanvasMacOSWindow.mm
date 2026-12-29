// OS/MacOS/UltraCanvasMacOSWindow.mm
// Complete macOS window implementation with Cocoa and Cairo
// Version: 2.16.0 - RequestAttention: the Dock icon bounces once (requestUserAttention, ended by
//                   cancelUserAttentionRequest); SetBadgeCount: the Dock tile's badge label
// Version: 2.15.0 - a window moved (SetWindowPosition) or shown asks for its display's backing
//                   scale itself and makes its surface anew when it differs, not only when AppKit
//                   says so: a window placed on another display before it is shown (the
//                   screen-area picker on a second display) draws at that display's scale
// Version: 2.14.0 - SetAlwaysOnTop: the floating level, or the normal one again, while the window lives;
//                   one level above this application's screen overlay (WindowType::Overlay, the
//                   screen-area picker) while that is on screen - a bar meant to lie over the
//                   picker was behind it at the floating level
// Version: 2.13.0 - a popup's own window with a parent is its child window at its level, not above every
//                   window: a window put over the parent covers the menu too
// Version: 2.12.0 - a move closes an open menu (ClosePopupsIfWindowMoved): the title bar's press never
//                   reaches the program
// Version: 2.11.0 - WindowType::Overlay: borderless and above the menu bar and the Dock (the
//                   screen saver's level), on every Space, and it takes the keyboard (a
//                   borderless NSWindow is never key otherwise) - the screen-area picker
// Version: 2.10.0 - the destructor releases the native half, so a window never closed
//                   does not leave its NSWindow and delegate behind
// Version: 2.9.0 - a dialog is a child window of its parent's NSWindow while both are shown
//                  (SetTransientParent, Show, Hide, DestroyNative): kept above its own
//                  window, and no longer above every application's at the floating level
// Version: 2.8.0 - screen positions are top-left (y down from the top of the primary screen),
//                  as on X11 and Windows: SetWindowPosition, GetWindowPosition,
//                  GetContentScreenOrigin, GetScreenBounds, a window's create-time
//                  position and its moves; a resize keeps the top-left corner.
//                  WindowType::Popup and WindowType::Tooltip: borderless, never key, at
//                  the pop-up menu level, transparent where they draw nothing, with
//                  the system's shadow; a tooltip lets the pointer through
// Version: 2.7.0 - WindowType::SessionLock: borderless at the floating level (not enforced)
// Version: 2.6.0 - WindowConfig::alwaysOnTop (and a notification) at the floating window level
// Version: 2.5.0 - the content view is an NSTextInputClient: an element that
//   draws compositions gets the input method's pre-edit as TextComposition
//   events, its candidate window at the caret
// Version: 2.4.0 - the content view hands VoiceOver the window's elements (children, hit test, focus)
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasMacOSWindow.h"
#include "UltraCanvasMacOSAccessibility.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasUtils.h"

#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>

#include <iostream>
#include <cstring>
#include <algorithm>
#include <vector>
#include <cmath>
#include <memory>
#include <mutex>
#include "UltraCanvasDebug.h"

// The plain string of what an input method hands NSTextInputClient: an
// NSString or an NSAttributedString.
static NSString* UCPlainString(id string) {
    if ([string isKindOfClass:[NSAttributedString class]]) return [(NSAttributedString*)string string];
    if ([string isKindOfClass:[NSString class]]) return (NSString*)string;
    return @"";
}

static std::string UCUtf8(NSString* string) {
    const char* utf8 = string ? [string UTF8String] : nullptr;
    return utf8 ? std::string(utf8) : std::string();
}

// The framework's screen coordinates are top-left: x right, y DOWN from the
// top of the primary screen (the one whose bottom-left corner is Cocoa's
// origin), in points - as X11's and Windows' are, in their pixels. Cocoa's
// run up from that screen's bottom edge; converting one into the other is
// a flip about its height.
static CGFloat UCPrimaryScreenHeight() {
    NSArray<NSScreen*>* screens = [NSScreen screens];
    if ([screens count] > 0) return [[screens objectAtIndex:0] frame].size.height;
    NSScreen* main = [NSScreen mainScreen];
    return main ? [main frame].size.height : 0.0;
}

// The top edge of a Cocoa rectangle, as a top-left y
static int UCTopLeftY(NSRect rect) {
    return static_cast<int>(std::lround(UCPrimaryScreenHeight() - NSMaxY(rect)));
}

// ===== FILES DRAGGED IN FROM ANOTHER PROGRAM =====
// What a drag holds that a window takes: file URLs on its pasteboard (the
// Finder, any program that drags files), or file promises - a program that
// has no file yet and writes one where it is told to when the drop comes: a
// picture dragged out of Safari or Photos, an attachment out of Mail. A
// drag of text or of a picture's bytes alone holds neither and is not taken.
static NSDictionary* UCFileUrlsOnly() {
    return @{NSPasteboardURLReadingFileURLsOnlyKey: @YES};
}

static BOOL UCDragHoldsFiles(id<NSDraggingInfo> sender) {
    NSPasteboard* pasteboard = sender ? [sender draggingPasteboard] : nil;
    if (!pasteboard) return NO;
    return [pasteboard canReadObjectForClasses:@[[NSURL class]] options:UCFileUrlsOnly()] ||
           [pasteboard canReadObjectForClasses:@[[NSFilePromiseReceiver class]] options:nil];
}

// The queue promised files are received on: their source writes them, and
// that is not the main thread's to wait for.
static NSOperationQueue* UCFilePromiseQueue() {
    static NSOperationQueue* queue = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        queue = [[NSOperationQueue alloc] init];
        [queue setQualityOfService:NSQualityOfServiceUserInitiated];
    });
    return queue;
}

// A folder of its own for one drop's promised files, in the user's temporary
// folder (which the system empties): two drops of "image.png" keep both.
static NSURL* UCNewFilePromiseFolder() {
    NSString* name = [NSString stringWithFormat:@"UltraCanvasDrop-%@", [[NSUUID UUID] UUIDString]];
    NSURL* folder = [[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES]
                        URLByAppendingPathComponent:name isDirectory:YES];
    if (!folder) return nil;
    if (![[NSFileManager defaultManager] createDirectoryAtURL:folder
                                  withIntermediateDirectories:YES
                                                   attributes:nil
                                                        error:nil]) {
        return nil;
    }
    return folder;
}

// One drop whose files are still being written by the program they were
// dragged from. The window gets its Drop once, with every file there is:
// when the last promised file has arrived, or - should the source never
// write one - after kPromisedDropPatience seconds with those that did.
struct UCPromisedDrop {
    std::mutex mutex;
    std::vector<std::string> paths;          // the promised files, as they arrive
    long outstanding = 0;                    // promised files not yet arrived
    bool allAsked = false;                   // every receiver has been asked for its files
    bool delivered = false;
    UltraCanvas::Point2Di point;
    std::weak_ptr<UltraCanvas::UltraCanvasWindowBase> window;
};
static const int64_t kPromisedDropPatience = 30;

// Hands the drop to its window, on the main thread, if the window is still
// there. The caller has set `delivered` under the lock, so this runs once.
// (By value: a block keeps a reference parameter as a reference.)
static void UCDeliverPromisedDrop(std::shared_ptr<UCPromisedDrop> drop) {
    dispatch_async(dispatch_get_main_queue(), ^{
        std::vector<std::string> paths;
        {
            std::lock_guard<std::mutex> lock(drop->mutex);
            paths = drop->paths;
        }
        const std::shared_ptr<UltraCanvas::UltraCanvasWindowBase> window = drop->window.lock();
        if (!window || paths.empty()) return;
        static_cast<UltraCanvas::UltraCanvasMacOSWindow*>(window.get())->OnFilesDropped(paths, drop->point);
    });
}

// The dragged files as UTF-8 paths, in the order they were dragged.
static std::vector<std::string> UCDraggedFilePaths(id<NSDraggingInfo> sender) {
    std::vector<std::string> paths;
    NSPasteboard* pasteboard = sender ? [sender draggingPasteboard] : nil;
    if (!pasteboard) return paths;
    NSArray* urls = [pasteboard readObjectsForClasses:@[[NSURL class]] options:UCFileUrlsOnly()];
    for (NSURL* url in urls) {
        if (![url isFileURL]) continue;
        // The Finder hands out file-reference URLs (file:///.file/id=...);
        // the path is what the application opens.
        NSURL* byPath = [url filePathURL];
        NSString* path = byPath ? [byPath path] : [url path];
        const std::string utf8 = UCUtf8(path);
        if (!utf8.empty()) paths.push_back(utf8);
    }
    return paths;
}

// What the source is told the drop will be: a copy - the files stay where
// they are, the window opens or inserts them - when the source allows one.
static NSDragOperation UCFileDragOperation(id<NSDraggingInfo> sender) {
    const NSDragOperation allowed = [sender draggingSourceOperationMask];
    if (allowed & NSDragOperationCopy) return NSDragOperationCopy;
    if (allowed & NSDragOperationGeneric) return NSDragOperationGeneric;
    return NSDragOperationNone;
}

@interface UltraCanvasView : NSView <NSTextInputClient, NSDraggingSource> {
    UltraCanvas::UltraCanvasMacOSWindow* ultraCanvasWindow;
    cairo_surface_t* nativeSurface;
}

@property (nonatomic, assign) UltraCanvas::UltraCanvasMacOSWindow* ultraCanvasWindow;
@property (nonatomic, assign) cairo_surface_t* nativeSurface;

@end

@implementation UltraCanvasView

@synthesize ultraCanvasWindow;
@synthesize nativeSurface;

- (instancetype)initWithFrame:(NSRect)frameRect window:(UltraCanvas::UltraCanvasMacOSWindow*)window {
    self = [super initWithFrame:frameRect];
    if (self) {
        ultraCanvasWindow = window;
        nativeSurface = nullptr;
        [self setWantsLayer:YES];
        // Make the layer hold backing-resolution pixels so the offscreen Cairo
        // bitmap (which we render at backing dims) maps 1:1 to screen pixels.
        // The actual scale is applied per-window in CreateNativeCairoSurface
        // and OnWindowDidChangeBackingProperties; this just primes the layer
        // before the view is attached to a window.
        if (self.layer) {
            self.layer.contentsScale = self.window ? [self.window backingScaleFactor] : 1.0;
        }
        // Files dragged in from the Finder, and files another program
        // promises to write (the dragging methods below).
        [self registerForDraggedTypes:[[NSFilePromiseReceiver readableDraggedTypes]
                                          arrayByAddingObject:NSPasteboardTypeFileURL]];
    }
    return self;
}

- (void)drawRect:(NSRect)dirtyRect {
    if (!nativeSurface) return;

    // Get view's CGContext
    CGContextRef viewCtx = [[NSGraphicsContext currentContext] CGContext];
    if (!viewCtx) return;

    // Flush pending Cairo operations
    cairo_surface_flush(nativeSurface);

    // Bypass Cairo for the final blit: the view's CGContext already has a
    // device-scale CTM applied by Cocoa, and wrapping it as a Cairo surface
    // would force Cairo to rasterize at point grain (losing Retina detail).
    // Pulling the underlying CGBitmapContext from the offscreen Cairo Quartz
    // surface and CGContextDrawImage'ing it gives a 1:1 backing-pixel blit.
    CGContextRef offCtx = cairo_quartz_surface_get_cg_context(nativeSurface);
    if (!offCtx) return;

    CGImageRef img = CGBitmapContextCreateImage(offCtx);
    if (!img) return;

    NSRect bounds = [self bounds]; // logical points
    CGContextSaveGState(viewCtx);
    // No interpolation — source pixels and destination backing pixels match
    // exactly when the offscreen is created at backingScaleFactor.
    CGContextSetInterpolationQuality(viewCtx, kCGInterpolationNone);
    // The view is flipped (isFlipped == YES) so AppKit gave us a CGContext
    // whose Y-axis grows downward. CGContextDrawImage assumes Y-up, which
    // would render the bitmap upside down. Locally invert before drawing.
    CGContextTranslateCTM(viewCtx, NSMinX(bounds), NSMaxY(bounds));
    CGContextScaleCTM(viewCtx, 1.0, -1.0);
    CGContextDrawImage(viewCtx, CGRectMake(0, 0, NSWidth(bounds), NSHeight(bounds)), img);
    CGContextRestoreGState(viewCtx);
    CGImageRelease(img);
}

- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)isFlipped { return YES; }

// A popup's own window is never the key window: the click that picks an item
// of a menu in it is the click, not one that only brings the window forward.
- (BOOL)acceptsFirstMouse:(NSEvent*)event {
    (void)event;
    if (ultraCanvasWindow && ultraCanvasWindow->GetConfig().type == UltraCanvas::WindowType::Popup) return YES;
    return [super acceptsFirstMouse:event];
}

// ===== ACCESSIBILITY =====
// VoiceOver reads the window's elements through this view: they are its
// children (UltraCanvasMacOSAccessibility.mm), the view itself is only
// their container.
- (BOOL)isAccessibilityElement { return NO; }

- (NSArray*)accessibilityChildren {
    NSArray* children = UltraCanvas::MacOSAccessibility::WindowChildren(ultraCanvasWindow);
    return children ? children : [super accessibilityChildren];
}

- (id)accessibilityHitTest:(NSPoint)point {
    id hit = UltraCanvas::MacOSAccessibility::HitTest(ultraCanvasWindow, point);
    return hit ? hit : [super accessibilityHitTest:point];
}

- (id)accessibilityFocusedUIElement {
    id focused = UltraCanvas::MacOSAccessibility::FocusedElement(ultraCanvasWindow);
    return focused ? focused : [super accessibilityFocusedUIElement];
}

// Override to prevent default NSView behavior (system beep) for unhandled keys.
// Key events are handled through the UltraCanvas event system at the application level.
// (Keys for an element that draws input method compositions go to the input
// method from there too, UltraCanvasMacOSWindow::InterpretKeyDown, not here.)
- (void)keyDown:(NSEvent *)event {}

// ===== INPUT METHOD (NSTextInputClient) =====
// AppKit's input methods talk to this view while UltraCanvasMacOSWindow::
// InterpretKeyDown runs interpretKeyEvents:. The "document" they see is only
// the text being composed: no surrounding text is offered, so ranges are
// within the marked text.

- (void)insertText:(id)string replacementRange:(NSRange)replacementRange {
    (void)replacementRange;
    if (ultraCanvasWindow) ultraCanvasWindow->ImeInsertText(UCUtf8(UCPlainString(string)));
}

- (void)doCommandBySelector:(SEL)selector {
    (void)selector;
    // A key the input method did not turn into text (Return, Delete, the
    // arrows ...): delivered as the KeyDown it is. No beep.
    if (ultraCanvasWindow) ultraCanvasWindow->ImeDoCommand();
}

- (void)setMarkedText:(id)string selectedRange:(NSRange)selectedRange replacementRange:(NSRange)replacementRange {
    (void)replacementRange;
    if (!ultraCanvasWindow) return;
    NSString* text = UCPlainString(string);
    const NSUInteger length = [text length];
    const NSUInteger location = std::min<NSUInteger>(selectedRange.location == NSNotFound ? length : selectedRange.location, length);
    const NSUInteger selected = std::min<NSUInteger>(selectedRange.length, length - location);
    // The composition's caret: the end of what the input method selected
    // (a converting clause), as a UTF-8 byte offset - never inside a
    // surrogate pair.
    NSUInteger caret = location + selected;
    if (caret > 0 && caret < length) {
        const unichar unit = [text characterAtIndex:caret];
        if (unit >= 0xDC00 && unit <= 0xDFFF) caret++;
    }
    const int cursorBytes = static_cast<int>(UCUtf8([text substringToIndex:caret]).size());
    ultraCanvasWindow->ImeSetMarkedText(UCUtf8(text), static_cast<unsigned long>(length),
                                        static_cast<unsigned long>(location), static_cast<unsigned long>(selected),
                                        cursorBytes);
}

- (void)unmarkText {
    if (ultraCanvasWindow) ultraCanvasWindow->ImeUnmarkText();
}

- (NSRange)selectedRange {
    if (!ultraCanvasWindow || !ultraCanvasWindow->ImeHasMarkedText()) return NSMakeRange(0, 0);
    return NSMakeRange(ultraCanvasWindow->ImeSelectionLocation16(), ultraCanvasWindow->ImeSelectionLength16());
}

- (NSRange)markedRange {
    if (!ultraCanvasWindow || !ultraCanvasWindow->ImeHasMarkedText()) return NSMakeRange(NSNotFound, 0);
    return NSMakeRange(0, ultraCanvasWindow->ImeMarkedLength16());
}

- (BOOL)hasMarkedText {
    return (ultraCanvasWindow && ultraCanvasWindow->ImeHasMarkedText()) ? YES : NO;
}

- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    (void)range;
    (void)actualRange;
    return nil;
}

- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText {
    return @[];
}

// The candidate window is placed under this rectangle: the focused
// element's caret, in screen coordinates.
- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    if (actualRange) *actualRange = range;
    if (!ultraCanvasWindow || !self.window) return NSZeroRect;
    const UltraCanvas::Rect2Df caret = ultraCanvasWindow->ImeCaretRectInWindow();
    // The view is flipped: window coordinates are its own.
    const NSRect inView = NSMakeRect(caret.x, caret.y, std::max(1.0f, caret.width), std::max(1.0f, caret.height));
    return [self.window convertRectToScreen:[self convertRect:inView toView:nil]];
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point {
    (void)point;
    return NSNotFound;
}

// Sent by AppKit when the view's backing scale changes (window dragged to a
// different display, or the system reports a scale change). Forward to the
// C++ window so the offscreen Cairo surface is recreated at the new size.
- (void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    if (self.layer && self.window) {
        self.layer.contentsScale = [self.window backingScaleFactor];
    }
    if (ultraCanvasWindow) {
        ultraCanvasWindow->OnWindowDidChangeBackingProperties();
    }
}

// ===== FILES DRAGGED IN FROM ANOTHER PROGRAM =====
// NSDraggingDestination, which every NSView answers informally once it has
// registered for dragged types (initWithFrame:). The window gets DragEnter,
// DragOver and DragLeave while files are dragged over it and Drop with
// their paths when they are let go, as on X11, Wayland and Windows.

// Where the drag is, in the window's coordinates: this view's, which is
// flipped and fills the content (points, y down).
- (UltraCanvas::Point2Di)ucDragPoint:(id<NSDraggingInfo>)sender {
    const NSPoint point = [self convertPoint:[sender draggingLocation] fromView:nil];
    return UltraCanvas::Point2Di(static_cast<int>(std::floor(point.x)), static_cast<int>(std::floor(point.y)));
}

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    if (!ultraCanvasWindow || !UCDragHoldsFiles(sender)) return NSDragOperationNone;
    const NSDragOperation operation = UCFileDragOperation(sender);
    if (operation == NSDragOperationNone) return operation;
    ultraCanvasWindow->OnFileDrag(UltraCanvas::UCEventType::DragEnter, [self ucDragPoint:sender]);
    return operation;
}

- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender {
    if (!ultraCanvasWindow || !UCDragHoldsFiles(sender)) return NSDragOperationNone;
    const NSDragOperation operation = UCFileDragOperation(sender);
    if (operation == NSDragOperationNone) return operation;
    ultraCanvasWindow->OnFileDrag(UltraCanvas::UCEventType::DragOver, [self ucDragPoint:sender]);
    return operation;
}

// DragOver when the pointer moves, not on a timer while it rests.
- (BOOL)wantsPeriodicDraggingUpdates { return NO; }

// `sender` may be nil here: the drag left, or its source ended it.
- (void)draggingExited:(id<NSDraggingInfo>)sender {
    (void)sender;
    if (ultraCanvasWindow) ultraCanvasWindow->OnFileDragLeft();
}

- (BOOL)prepareForDragOperation:(id<NSDraggingInfo>)sender {
    return ultraCanvasWindow && UCDragHoldsFiles(sender);
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    if (!ultraCanvasWindow) return NO;
    const UltraCanvas::Point2Di point = [self ucDragPoint:sender];
    // Files that are there: the Drop at once. A source that offers a file
    // and a promise of the same file is taken at its file.
    const std::vector<std::string> paths = UCDraggedFilePaths(sender);
    if (!paths.empty()) {
        ultraCanvasWindow->OnFilesDropped(paths, point);
        return YES;
    }

    // Files that are promised: their source writes them into a folder of
    // this drop's own, and the Drop follows when they are there.
    NSArray* receivers = [[sender draggingPasteboard] readObjectsForClasses:@[[NSFilePromiseReceiver class]]
                                                                   options:nil];
    if ([receivers count] == 0) return NO;
    NSURL* folder = UCNewFilePromiseFolder();
    if (!folder) return NO;

    auto drop = std::make_shared<UCPromisedDrop>();
    drop->point = point;
    drop->window = ultraCanvasWindow->GetWindowWeakPtr();
    for (NSFilePromiseReceiver* receiver in receivers) {
        [receiver receivePromisedFilesAtDestination:folder
                                            options:@{}
                                     operationQueue:UCFilePromiseQueue()
                                             reader:^(NSURL* fileURL, NSError* error) {
            // Once for each promised file, on the queue.
            const std::string path = (!error && fileURL) ? UCUtf8([fileURL path]) : std::string();
            bool deliver = false;
            {
                std::lock_guard<std::mutex> lock(drop->mutex);
                if (!path.empty()) drop->paths.push_back(path);
                --drop->outstanding;
                deliver = drop->allAsked && drop->outstanding <= 0 && !drop->delivered;
                if (deliver) drop->delivered = true;
            }
            if (deliver) UCDeliverPromisedDrop(drop);
        }];
        // How many files this one promised is known once it was asked. A
        // file that arrived before this line has counted itself off already,
        // which is why the count may pass through below zero.
        const NSUInteger named = [[receiver fileNames] count];
        const NSUInteger promised = named > 0 ? named : std::max<NSUInteger>(1, [[receiver fileTypes] count]);
        std::lock_guard<std::mutex> lock(drop->mutex);
        drop->outstanding += static_cast<long>(promised);
    }
    bool deliver = false;
    {
        std::lock_guard<std::mutex> lock(drop->mutex);
        drop->allAsked = true;
        deliver = drop->outstanding <= 0 && !drop->delivered;
        if (deliver) drop->delivered = true;
    }
    if (deliver) {
        UCDeliverPromisedDrop(drop);
    } else {
        // A source that never writes what it promised must not keep the
        // files that did arrive from the window for ever.
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(kPromisedDropPatience * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{
            bool late = false;
            {
                std::lock_guard<std::mutex> lock(drop->mutex);
                late = !drop->delivered;
                if (late) drop->delivered = true;
            }
            if (late) UCDeliverPromisedDrop(drop);
        });
    }
    return YES;
}

// ===== FILES DRAGGED OUT TO ANOTHER PROGRAM =====
// NSDraggingSource, for the session UltraCanvasMacOSWindow::StartNativeFileDrag
// begins with this view as its source.

// What the target may do with the files: copy them, move them (the Finder
// does on the same volume, as Explorer does on Windows - the target moves,
// the window only hears of it), or link to them.
- (NSDragOperation)draggingSession:(NSDraggingSession*)session
    sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
    (void)session;
    (void)context;
    return NSDragOperationCopy | NSDragOperationMove | NSDragOperationGeneric | NSDragOperationLink;
}

- (void)draggingSession:(NSDraggingSession*)session
           endedAtPoint:(NSPoint)screenPoint
              operation:(NSDragOperation)operation {
    (void)session;
    (void)screenPoint;
    if (ultraCanvasWindow) {
        ultraCanvasWindow->OnFileDragSourceEnded(operation != NSDragOperationNone,
                                                 (operation & NSDragOperationMove) != 0);
    }
}


@end


// ===== A BORDERLESS WINDOW THAT TAKES THE KEYBOARD =====
// NSWindow answers NO to canBecomeKeyWindow for a window without a title
// bar, so a borderless window never has the keys. WindowType::Overlay - the
// screen-area picker over the whole screen - needs them (Escape, Enter).
@interface UltraCanvasKeyableWindow : NSWindow
@end

@implementation UltraCanvasKeyableWindow
- (BOOL)canBecomeKeyWindow { return YES; }
- (BOOL)canBecomeMainWindow { return YES; }
@end


// ===== WINDOW DELEGATE =====
@interface UltraCanvasWindowDelegate : NSObject <NSWindowDelegate> {
    UltraCanvas::UltraCanvasMacOSWindow* ultraCanvasWindow;
}

@property (nonatomic, assign) UltraCanvas::UltraCanvasMacOSWindow* ultraCanvasWindow;

- (instancetype)initWithWindow:(UltraCanvas::UltraCanvasMacOSWindow*)window;
- (BOOL)windowShouldClose:(NSWindow*)sender;
- (void)windowWillClose:(NSNotification*)notification;
- (void)windowDidResize:(NSNotification*)notification;
- (void)windowDidMove:(NSNotification*)notification;
- (void)windowDidBecomeKey:(NSNotification*)notification;
- (void)windowDidResignKey:(NSNotification*)notification;
- (void)windowDidMiniaturize:(NSNotification*)notification;
- (void)windowDidDeminiaturize:(NSNotification*)notification;
- (void)windowDidChangeBackingProperties:(NSNotification*)notification;

@end

@implementation UltraCanvasWindowDelegate

@synthesize ultraCanvasWindow;

- (instancetype)initWithWindow:(UltraCanvas::UltraCanvasMacOSWindow*)window {
    self = [super init];
    if (self) {
        ultraCanvasWindow = window;
    }
    return self;
}

- (BOOL)windowShouldClose:(NSWindow*)sender {
    if (ultraCanvasWindow) {
        ultraCanvasWindow->OnWindowWillClose();
    }
    return NO; // We handle closing ourselves via Close() -> DestroyNative()
}

- (void)windowWillClose:(NSNotification*)notification {
    // Do NOT call OnWindowWillClose() here - it is already called in windowShouldClose:.
    // This also fires when DestroyNative() calls [nsWindow close], at which point
    // the window is already being destroyed.
}

- (void)windowDidResize:(NSNotification*)notification {
    if (ultraCanvasWindow) {
        ultraCanvasWindow->OnWindowDidResize();
    }
}

- (void)windowDidMove:(NSNotification*)notification {
    if (ultraCanvasWindow) {
        ultraCanvasWindow->OnWindowDidMove();
    }
}

- (void)windowDidBecomeKey:(NSNotification*)notification {
    if (ultraCanvasWindow) {
        ultraCanvasWindow->OnWindowDidBecomeKey();
    }
}

- (void)windowDidResignKey:(NSNotification*)notification {
    if (ultraCanvasWindow) {
        ultraCanvasWindow->OnWindowDidResignKey();
    }
}

- (void)windowDidMiniaturize:(NSNotification*)notification {
    if (ultraCanvasWindow) {
        ultraCanvasWindow->OnWindowDidMiniaturize();
    }
}

- (void)windowDidDeminiaturize:(NSNotification*)notification {
    if (ultraCanvasWindow) {
        ultraCanvasWindow->OnWindowDidDeminiaturize();
    }
}

- (void)windowDidChangeBackingProperties:(NSNotification*)notification {
    if (ultraCanvasWindow) {
        ultraCanvasWindow->OnWindowDidChangeBackingProperties();
    }
}

- (void)dealloc {
    ultraCanvasWindow = nullptr;
}

@end

namespace UltraCanvas {

// ===== CONSTRUCTOR & DESTRUCTOR =====
    UltraCanvasMacOSWindow::UltraCanvasMacOSWindow()
            :  nsWindow(nullptr)
            , contentView(nullptr)
            , windowDelegate(nullptr) {
        debugOutput << "UltraCanvas macOS: Window constructor started" << std::endl;
    }

    UltraCanvasMacOSWindow::~UltraCanvasMacOSWindow() {
        // The native half, released however the window dies. Without this,
        // a window destroyed without Close() first - the application's
        // DestroyWindows() at shutdown, the last shared_ptr going away -
        // left its OS window and surfaces behind, because
        // ~UltraCanvasWindowBase cannot reach a virtual override.
        if (_created) DestroyNative();
    }


    void UltraCanvasMacOSWindow::DestroyNative() {
        if (!_created) {
            return;
        }
        @autoreleasepool {
            // Cleanup render context
            renderContext.reset();

            // Destroy Cairo surface
            DestroyNativeCairoSurface();

            // Detach delegate from window BEFORE closing or releasing it,
            // otherwise [nsWindow close] fires windowWillClose: on a freed delegate
            if (nsWindow) {
                [nsWindow setDelegate:nil];
            }

            // Release delegate
            if (windowDelegate) {
                (void)CFBridgingRelease(windowDelegate);
                windowDelegate = nullptr;
            }

            // The content view can outlive this object while AppKit holds it
            // (a drag it is the source of): it calls nothing here any more.
            if (contentView) {
                ((UltraCanvasView*)contentView).ultraCanvasWindow = nullptr;
            }
            fileDragSourceActive = false;
            fileDragFinished = nullptr;

            // Close and release window - out of its parent's child windows
            // first, and with none of its own: a closed window neither holds
            // another nor is held by one
            if (nsWindow) {
                DetachFromParentWindow();
                NSArray<NSWindow*>* children = [[nsWindow childWindows] copy];
                for (NSWindow* child in children) {
                    [nsWindow removeChildWindow:child];
                }
                [nsWindow close];
                nsWindow = nullptr;
            }
            debugOutput << "UltraCanvas macOS: Native Window destroyed" << std::endl;
        }
    }

    // ===== WINDOW CREATION =====
    bool UltraCanvasMacOSWindow::CreateNative() {
        if (_created) {
            debugOutput << "UltraCanvas macOS: Window already created" << std::endl;
            return true;
        }

        auto application = UltraCanvasApplication::GetInstance();
        if (!application || !application->IsInitialized()) {
            debugOutput << "UltraCanvas macOS: Cannot create window - application not ready" << std::endl;
            return false;
        }

        debugOutput << "UltraCanvas macOS: Creating NSWindow..." << std::endl;

        @autoreleasepool {
            if (!CreateNSWindow()) {
                debugOutput << "UltraCanvas macOS: Failed to create NSWindow" << std::endl;
                return false;
            }

            if (!CreateNativeCairoSurface()) {
                debugOutput << "UltraCanvas macOS: Failed to create Cairo surface" << std::endl;
                nsWindow = nullptr;
                return false;
            }

//            try {
//                renderContext = std::make_unique<RenderContextCairo>(
//                    cairoSurface, config_.width, config_.height, false);
//                debugOutput << "UltraCanvas macOS: Render context created successfully" << std::endl;
//            } catch (const std::exception& e) {
//                debugOutput << "UltraCanvas macOS: Failed to create render context: " << e.what() << std::endl;
//                DestroyCairoSurface();
//                nsWindow = nullptr;
//                return false;
//            }

            // Apply window icon
            std::string iconToUse = config_.iconPath;
            if (iconToUse.empty()) {
                iconToUse = application->GetDefaultWindowIcon();
            }
            if (!iconToUse.empty()) {
                SetWindowIcon(iconToUse);
            }

            debugOutput << "UltraCanvas macOS: CreateNative Native Window created successfully!" << std::endl;
            return true;
        }
    }

    bool UltraCanvasMacOSWindow::CreateNSWindow() {
        @autoreleasepool {
            // Calculate window frame. A position asked for is the frame's
            // top-left corner (top-left screen coordinates), set once the
            // window exists; without one the window opens where it always has.
            const bool placed = config_.x >= 0 && config_.y >= 0;
            NSRect windowFrame = NSMakeRect(
                100,
                100,
                config_.width > 0 ? config_.width : 800,
                config_.height > 0 ? config_.height : 600
            );

            // A popup's and the tooltip's own window: no frame, never key
            const bool overlay = config_.type == WindowType::Popup || config_.type == WindowType::Tooltip;

            // Window style mask
            NSWindowStyleMask styleMask;
            // Over the whole screen, the menu bar and the Dock included, with the keys
            const bool screenOverlay = config_.type == WindowType::Overlay;
            if (config_.type == WindowType::Borderless || config_.type == WindowType::Notification ||
                config_.type == WindowType::SessionLock || overlay || screenOverlay) {
                styleMask = NSWindowStyleMaskBorderless;
            } else {
                styleMask = NSWindowStyleMaskTitled |
                            NSWindowStyleMaskClosable |
                            NSWindowStyleMaskMiniaturizable;
                if (config_.resizable) {
                    styleMask |= NSWindowStyleMaskResizable;
                }
            }

            // Create window
            Class windowClass = screenOverlay ? [UltraCanvasKeyableWindow class] : [NSWindow class];
            nsWindow = [[windowClass alloc] initWithContentRect:windowFrame
                                                   styleMask:styleMask
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];

            if (!nsWindow) {
                debugOutput << "UltraCanvas macOS: Failed to create NSWindow" << std::endl;
                return false;
            }

            // Set window properties
            [nsWindow setTitle:[NSString stringWithUTF8String:config_.title.c_str()]];
            [nsWindow setReleasedWhenClosed:NO];
            [nsWindow setAcceptsMouseMovedEvents:YES];

            // Opt out of AppKit's automatic window state restoration. The framework
            // owns its own window/UI state, and AppKit's NSPersistentUIManager
            // periodically archives restorable windows via NSKeyedArchiver — that
            // path crashes on macOS 26.x while encoding our custom Cairo NSView
            // (CFRelease alignment fault inside __CFBinaryPlistWriteOrPresize).
            [nsWindow setRestorable:NO];

            // Kept above the other windows (WindowConfig::alwaysOnTop): the
            // floating level, where palettes and a recording bar live.
            if (config_.alwaysOnTop || config_.type == WindowType::Notification ||
                config_.type == WindowType::SessionLock) {
                [nsWindow setLevel:NSFloatingWindowLevel];
            }

            // A popup's and the tooltip's own window: above every other
            // window, a pop-up menu's level; transparent where nothing is
            // drawn, so a menu's rounded corners show what is beneath, with
            // the shadow the system draws under such a window; out of the
            // window cycle and Mission Control, and shown over a full-screen
            // window. The pointer goes through a tooltip.
            // A popup with a parent stays at the parent's level, as the
            // parent's child window (AttachToParentWindow): a window put over
            // the parent covers it too. Without one (a desktop's menus) the
            // pop-up menu's level, above every window.
            if (overlay) {
                if (!(config_.type == WindowType::Popup && config_.parentWindow)) {
                    [nsWindow setLevel:NSPopUpMenuWindowLevel];
                }
                [nsWindow setOpaque:NO];
                [nsWindow setBackgroundColor:[NSColor clearColor]];
                [nsWindow setHasShadow:YES];
                [nsWindow setCollectionBehavior:NSWindowCollectionBehaviorTransient |
                                                NSWindowCollectionBehaviorIgnoresCycle |
                                                NSWindowCollectionBehaviorFullScreenAuxiliary];
                if (config_.type == WindowType::Tooltip) [nsWindow setIgnoresMouseEvents:YES];
            }

            // The screen-area picker: above the menu bar and the Dock (the
            // level screenshot tools use), on the Space in front even when it
            // is a full-screen application's, out of the window cycle
            if (screenOverlay) {
                [nsWindow setLevel:NSScreenSaverWindowLevel];
                [nsWindow setHasShadow:NO];
                [nsWindow setCollectionBehavior:NSWindowCollectionBehaviorCanJoinAllSpaces |
                                                NSWindowCollectionBehaviorIgnoresCycle |
                                                NSWindowCollectionBehaviorFullScreenAuxiliary];
            }

            if (placed) {
                [nsWindow setFrameTopLeftPoint:NSMakePoint(config_.x, UCPrimaryScreenHeight() - config_.y)];
            }

            // Create custom view for Cairo rendering
            NSRect contentFrame = [[nsWindow contentView] frame];
            contentView = [[UltraCanvasView alloc] initWithFrame:contentFrame window:this];
            [nsWindow setContentView:contentView];
            // The view takes the keys: the input method serves the first
            // responder's text input context (NSTextInputClient above).
            [nsWindow makeFirstResponder:contentView];

            // Create and set delegate
            UltraCanvasWindowDelegate* delegate = [[UltraCanvasWindowDelegate alloc] initWithWindow:this];
            windowDelegate = (__bridge_retained void*)delegate;
            [nsWindow setDelegate:delegate];

            debugOutput << "UltraCanvas macOS: NSWindow created successfully" << std::endl;
            return true;
        }
    }

    float UltraCanvasMacOSWindow::QueryNativeDeviceScale() const {
        @autoreleasepool {
            if (nsWindow) {
                return static_cast<float>([nsWindow backingScaleFactor]);
            }
            NSScreen* screen = [NSScreen mainScreen];
            if (screen) return static_cast<float>([screen backingScaleFactor]);
        }
        return 1.0f;
    }

    bool UltraCanvasMacOSWindow::CreateNativeCairoSurface() {
        //std::lock_guard<std::mutex> lock(cairoMutex);

        debugOutput << "UltraCanvas macOS: Creating Cairo surface..." << std::endl;

        // Get logical (point) window dimensions
        int width = config_.width;
        int height = config_.height;

        if (width <= 0 || height <= 0) {
            debugOutput << "UltraCanvas macOS: Invalid surface dimensions" << std::endl;
            return false;
        }

        // Pull current per-window backing scale (queries [nsWindow backingScaleFactor]).
        // 1.0 on standard displays, 2.0 on Retina, etc.
        RefreshDeviceScale();
        const float scale = deviceScale;
        const int pixW = static_cast<int>(width * scale);
        const int pixH = static_cast<int>(height * scale);

        // Create Quartz surface at *backing pixel* dimensions so font/vector
        // rasterization runs at full Retina detail.
        nativeSurface = cairo_quartz_surface_create(CAIRO_FORMAT_ARGB32, pixW, pixH);

        if (!nativeSurface) {
            debugOutput << "UltraCanvas macOS: Failed to create Cairo Quartz surface" << std::endl;
            return false;
        }

        cairo_status_t status = cairo_surface_status(static_cast<cairo_surface_t*>(nativeSurface));
        if (status != CAIRO_STATUS_SUCCESS) {
            debugOutput << "UltraCanvas macOS: Cairo surface error: "
                      << cairo_status_to_string(status) << std::endl;
            cairo_surface_destroy(static_cast<cairo_surface_t*>(nativeSurface));
            nativeSurface = nullptr;
            return false;
        }

        // Tell Cairo that 1 user-space unit = `scale` device pixels on this
        // surface. All higher-level UI drawing keeps using logical coordinates;
        // Cairo internally rasterizes onto the larger pixel grid.
        cairo_surface_set_device_scale(static_cast<cairo_surface_t*>(nativeSurface), scale, scale);

        // Update custom view
        if (contentView) {
            ((UltraCanvasView*)contentView).nativeSurface = (cairo_surface_t*)nativeSurface;
            // Keep the view's CALayer at backing resolution so the final blit
            // is presented without additional Cocoa scaling.
            if (((NSView*)contentView).layer) {
                ((NSView*)contentView).layer.contentsScale = scale;
            }
        }

        debugOutput << "UltraCanvas macOS: Cairo surface created successfully ("
                    << pixW << "x" << pixH << " px @ " << scale << "x)" << std::endl;
        return true;
    }

    void UltraCanvasMacOSWindow::DestroyNativeCairoSurface() {
        std::lock_guard<std::mutex> lock(cairoMutex);

        if (nativeSurface) {
            debugOutput << "UltraCanvas macOS: Destroying Cairo surface..." << std::endl;
            cairo_surface_destroy(static_cast<cairo_surface_t*>(nativeSurface));
            nativeSurface = nullptr;
        }

        //cgContext = nullptr;
    }

    bool UltraCanvasMacOSWindow::RecreateNativeSurface() {
        std::lock_guard<std::mutex> lock(cairoMutex);

        debugOutput << "UltraCanvasMacOSWindow::RecreateNativeSurface: Rebuilding Cairo surface for "
                    << config_.width << "x" << config_.height << " @ " << deviceScale << "x" << std::endl;

        auto oldCairoSurface = nativeSurface;

        if (!CreateNativeCairoSurface()) {
            return false;
        }

        // Destroy old surface
        if (oldCairoSurface) {
            cairo_surface_destroy(static_cast<cairo_surface_t*>(oldCairoSurface));
        }
        return true;
    }

    void UltraCanvasMacOSWindow::DoResizeNative() {
        RecreateNativeSurface();
    }

    // ===== WINDOW MANAGEMENT =====
    // The application's windows whose parent is `parent` (its dialogs among them).
    static std::vector<UltraCanvasMacOSWindow*> ChildWindowsOf(const UltraCanvasWindowBase* parent) {
        std::vector<UltraCanvasMacOSWindow*> children;
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app || !parent) return children;
        for (const auto& window : app->GetWindows()) {
            if (!window || window.get() == parent || window->GetConfig().parentWindow != parent) continue;
            if (auto* child = dynamic_cast<UltraCanvasMacOSWindow*>(window.get())) children.push_back(child);
        }
        return children;
    }

    void UltraCanvasMacOSWindow::Show() {
        if (!_created || _windowVisible) return;

        debugOutput << "UltraCanvas macOS: Showing window..." << std::endl;
        FollowRequestedScreen(true);
        if (!UltraCanvasApplication::GetInstance()->IsRunning()) {
            debugOutput << "UltraCanvas Application is not running yet, delaying window show..." << std::endl;
            pendingShow = true;
            return;
        }

        pendingShow = false;
        @autoreleasepool {
            if (config_.type == WindowType::Popup || config_.type == WindowType::Tooltip) {
                // Above the others, but never the key window: the window the
                // popup or tooltip belongs to keeps the keys
                [nsWindow orderFrontRegardless];
            } else {
                [nsWindow makeKeyAndOrderFront:nil];
            }
            // On screen now, on the display it was placed on: at that
            // display's backing scale, should it have been made at another
            OnWindowDidChangeBackingProperties();

            // Ensure the window is not miniaturized
            if ([nsWindow isMiniaturized]) {
                [nsWindow deminiaturize:nil];
            }
            _windowVisible = true;

            // A dialog over its parent, as the parent's child window; and this
            // window's own dialogs, detached while it was hidden, back over it
            AttachToParentWindow();
            for (UltraCanvasMacOSWindow* child : ChildWindowsOf(this)) {
                if (child->IsWindowVisible()) child->AttachToParentWindow();
            }
        }
        HandleWindowShown();

        if (onWindowShow) {
            onWindowShow();
        }
        RequestRedraw();
    }

    void UltraCanvasMacOSWindow::Hide() {
        if (!_created || !_windowVisible) return;

        debugOutput << "UltraCanvas macOS: Hiding window..." << std::endl;

        @autoreleasepool {
            // Out of the parent link first, both ways: a child window goes
            // wherever its parent goes, so a dialog left attached to a window
            // being hidden would vanish with it while still counted as shown
            DetachFromParentWindow();
            for (UltraCanvasMacOSWindow* child : ChildWindowsOf(this)) {
                child->DetachFromParentWindow();
            }
            [nsWindow orderOut:nil];
            _windowVisible = false;
        }
        HandleWindowHidden();

        if (onWindowHide) {
            onWindowHide();
        }
    }

    void UltraCanvasMacOSWindow::Minimize() {
        if (!_created) return;

        @autoreleasepool {
            [nsWindow miniaturize:nil];
        }
        // windowDidResignKey will also fire, but notify now so the focused
        // element reacts immediately (deduplicated in the base class).
        HandleWindowHidden();
    }

    void UltraCanvasMacOSWindow::Maximize() {
        if (!_created) return;

        @autoreleasepool {
            [nsWindow zoom:nil];
        }
    }

    void UltraCanvasMacOSWindow::Restore() {
        if (!_created) return;

        @autoreleasepool {
            if ([nsWindow isMiniaturized]) {
                [nsWindow deminiaturize:nil];
            }
        }
    }

    void UltraCanvasMacOSWindow::Focus() {
        if (!_created) return;

        @autoreleasepool {
            [nsWindow makeKeyAndOrderFront:nil];
        }
    }

    void UltraCanvasMacOSWindow::RequestAttention(bool on) {
        @autoreleasepool {
            if (on) {
                if (!_created || [NSApp isActive]) return;
                attentionRequest = static_cast<long>([NSApp requestUserAttention:NSInformationalRequest]);
            } else if (attentionRequest != 0) {
                [NSApp cancelUserAttentionRequest:static_cast<NSInteger>(attentionRequest)];
                attentionRequest = 0;
            }
        }
    }

    void UltraCanvasMacOSWindow::SetBadgeCount(int count) {
        @autoreleasepool {
            NSString* label = nil;
            if (count > 99) label = @"99+";
            else if (count > 0) label = [NSString stringWithFormat:@"%d", count];
            [[NSApp dockTile] setBadgeLabel:label];
        }
    }

    void UltraCanvasMacOSWindow::RaiseAndFocus() {
        if (!_created) return;
        FollowRequestedScreen(false);

        @autoreleasepool {
            [nsWindow makeKeyAndOrderFront:nil];
            [NSApp activateIgnoringOtherApps:YES];
        }
    }

    // The level of a window kept on top: the floating level, where palettes
    // live - or, while a screen overlay of this application is on screen
    // (WindowType::Overlay, the screen-area picker, at the screen saver's
    // level), one above that. "Above every other window" includes the
    // picker, which is itself above everything: at the floating level a bar
    // meant to lie over it (UltraSnip's) was behind it, out of sight for as
    // long as the screen was dimmed.
    // An overlay counts from the moment it is made, not only once it is on
    // screen: a window shown before the application runs is shown when it
    // does (pendingShow), and UltraSnip opens the picker and its bar so. A
    // closed overlay has no NSWindow left and counts no more.
    static NSInteger UCAlwaysOnTopLevel(NSWindow* ownWindow) {
        NSInteger level = NSFloatingWindowLevel;
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return level;
        for (const auto& window : app->GetWindows()) {
            if (!window || window->GetConfig().type != WindowType::Overlay) continue;
            NSWindow* overlay = (__bridge NSWindow*)window->GetNativeHandle();
            if (overlay && overlay != ownWindow && [overlay level] >= level) level = [overlay level] + 1;
        }
        return level;
    }

    void UltraCanvasMacOSWindow::SetAlwaysOnTop(bool onTop) {
        config_.alwaysOnTop = onTop;
        if (!_created || !nsWindow) return;
        // A window whose type gives it a level of its own keeps it
        switch (config_.type) {
            case WindowType::Desktop:
            case WindowType::Notification:
            case WindowType::Tooltip:
            case WindowType::SessionLock:
            case WindowType::Popup:
            case WindowType::Overlay:
                return;
            default:
                break;
        }
        @autoreleasepool {
            // Over the picker only while the picker is there: the level is
            // read when this is called, so a bar for the picker is put on
            // top once the picker is open, and taken off when it has closed
            const NSInteger level = onTop ? UCAlwaysOnTopLevel(nsWindow) : NSNormalWindowLevel;
            [nsWindow setLevel:level];
        }
    }

    // ===== PARENT LINK =====
    void UltraCanvasMacOSWindow::SetTransientParent(UltraCanvasWindowBase* parent) {
        if (!parent || parent == this) return;
        UltraCanvasWindowBase::SetTransientParent(parent);
        // Already on screen: over the new parent now. Otherwise Show() does it
        // (ShowModal sets the parent before it shows the dialog).
        if (_created && _windowVisible) AttachToParentWindow();
    }

    void UltraCanvasMacOSWindow::AttachToParentWindow() {
        // Dialogs, and a popup's own window with a parent (kept above that
        // window only): a tooltip or the splash screen has a level of its
        // own, and a child window moves with its parent. Never a desktop
        // window, which is held below every other.
        if (!_created || !nsWindow ||
            (config_.type != WindowType::Dialog && config_.type != WindowType::Popup)) return;
        UltraCanvasWindowBase* parent = GetParentWindow();   // null once it is gone
        if (!parent || parent == this || parent->GetConfig().type == WindowType::Desktop) return;

        @autoreleasepool {
            NSWindow* parentNS = (__bridge NSWindow*)parent->GetNativeHandle();
            if (!parentNS || parentNS == nsWindow || [nsWindow parentWindow] == parentNS) return;
            // A hidden or minimised parent would take the dialog off screen
            if (![parentNS isVisible]) return;
            // Never under one of its own children: AppKit would loop
            for (NSWindow* up = parentNS; up; up = [up parentWindow]) {
                if (up == nsWindow) return;
            }
            DetachFromParentWindow();
            [parentNS addChildWindow:nsWindow ordered:NSWindowAbove];
        }
    }

    void UltraCanvasMacOSWindow::DetachFromParentWindow() {
        if (!nsWindow) return;
        @autoreleasepool {
            NSWindow* parentNS = [nsWindow parentWindow];
            if (parentNS) [parentNS removeChildWindow:nsWindow];
        }
    }

    // ===== WINDOW PROPERTIES =====
    void UltraCanvasMacOSWindow::SetWindowTitle(const std::string& title) {
        config_.title = title;

        if (_created) {
            @autoreleasepool {
                [nsWindow setTitle:[NSString stringWithUTF8String:title.c_str()]];
            }
        }
    }

    void UltraCanvasMacOSWindow::SetWindowIcon(const std::string& iconPath) {
        if (iconPath.empty()) return;

        // Load the icon image
        auto img = UCImageRaster::Load(iconPath, false);
        if (!img || !img->IsValid()) {
            debugOutput << "UltraCanvas macOS: Failed to load icon: " << iconPath << std::endl;
            return;
        }

        auto pixmap = img->GetPixmap();
        if (!pixmap || !pixmap->IsValid()) {
            debugOutput << "UltraCanvas macOS: Failed to create pixmap for icon" << std::endl;
            return;
        }

        int w = pixmap->GetWidth();
        int h = pixmap->GetHeight();
        uint32_t* pixels = pixmap->GetPixelData();
        if (!pixels || w <= 0 || h <= 0) return;

        @autoreleasepool {
            // Create CGImage from ARGB pixel data
            CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
            CGContextRef ctx = CGBitmapContextCreate(
                pixels, w, h, 8, w * 4,
                colorSpace,
                kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host
            );

            if (ctx) {
                CGImageRef cgImage = CGBitmapContextCreateImage(ctx);
                if (cgImage) {
                    NSImage* nsImage = [[NSImage alloc] initWithCGImage:cgImage
                                                                  size:NSMakeSize(w, h)];
                    if (nsImage) {
                        // macOS sets icon at the application level (Dock icon)
                        [NSApp setApplicationIconImage:nsImage];
                        debugOutput << "UltraCanvas macOS: Application icon set (" << w << "x" << h
                                  << ") from: " << iconPath << std::endl;
                    }
                    CGImageRelease(cgImage);
                }
                CGContextRelease(ctx);
            }
            CGColorSpaceRelease(colorSpace);
        }
    }

    void UltraCanvasMacOSWindow::SetWindowPosition(int x, int y) {
        config_.x = x;
        config_.y = y;

        if (_created) {
            @autoreleasepool {
                // (x, y) is the frame's top-left corner, y down from the top
                // of the primary screen
                [nsWindow setFrameTopLeftPoint:NSMakePoint(x, UCPrimaryScreenHeight() - y)];
            }
            // Onto a display of another backing scale, perhaps: the surface
            // is made anew for it now. AppKit says so itself
            // (windowDidChangeBackingProperties) for a window on screen; one
            // not shown yet - the screen-area picker, placed on the display
            // it was captured from before it is shown - is not left waiting
            // for that. Nothing happens when the scale is the same.
            OnWindowDidChangeBackingProperties();
        }
    }

    void UltraCanvasMacOSWindow::GetWindowPosition(int& x, int& y) const {
        if (!_created || !nsWindow) {
            x = config_.x;
            y = config_.y;
            return;
        }
        @autoreleasepool {
            const NSRect frame = [nsWindow frame];
            x = static_cast<int>(std::lround(frame.origin.x));
            y = UCTopLeftY(frame);
        }
    }

    void UltraCanvasMacOSWindow::GetContentScreenOrigin(int& x, int& y) const {
        if (!_created || !nsWindow) {
            GetWindowPosition(x, y);
            return;
        }
        @autoreleasepool {
            // Below the title bar: where window coordinate (0, 0) is drawn
            const NSRect content = [nsWindow contentRectForFrameRect:[nsWindow frame]];
            x = static_cast<int>(std::lround(content.origin.x));
            y = UCTopLeftY(content);
        }
    }

    void UltraCanvasMacOSWindow::SetResizable(bool resizable) {

    }

    void UltraCanvasMacOSWindow::SetWindowSize(int width, int height) {
        config_.width = width;
        config_.height = height;

        if (_created) {
            @autoreleasepool {
                // Cocoa keeps the bottom-left corner; the framework, as on
                // every other platform, the top-left one
                const NSRect before = [nsWindow frame];
                NSSize size = NSMakeSize(width, height);
                [nsWindow setContentSize:size];
                [nsWindow setFrameTopLeftPoint:NSMakePoint(before.origin.x, NSMaxY(before))];
                _needsResize = true;
            }
        } else {
            UltraCanvasWindowBase::SetSize(width, height);
        }
    }

    void UltraCanvasMacOSWindow::SetFullscreen(bool fullscreen) {
        if (!_created) return;

        @autoreleasepool {
            BOOL isFullscreen = ([nsWindow styleMask] & NSWindowStyleMaskFullScreen) != 0;

            if (fullscreen && !isFullscreen) {
                [nsWindow toggleFullScreen:nil];
            } else if (!fullscreen && isFullscreen) {
                [nsWindow toggleFullScreen:nil];
            }
        }
    }

    // ===== RENDERING =====
    void UltraCanvasMacOSWindow::InvalidateWindowNative() {
        if (!_created || !contentView) return;

        @autoreleasepool {
            [contentView setNeedsDisplay:YES];
            // The view is layer-backed, so marking it dirty only *queues* a
            // layer display — drawRect: (the blit of our Cairo surface) runs
            // when AppKit next services the view, and the result reaches the
            // screen when the CoreAnimation transaction commits. AppKit does
            // both at the end of ITS event cycle, but this app drives its own
            // loop (CFRunLoopRunInMode returns as soon as the wake-up source is
            // handled, so the run-loop observers AppKit relies on need not
            // fire). A frame produced without any Cocoa event — a thumbnail or
            // video poster finishing on a worker thread, a timer — would then
            // stay invisible until the next mouse move generated events.
            //
            // Draw it now; UltraCanvasMacOSApplication::RunInEventLoop() flushes
            // the transaction once per loop iteration to put it on screen.
            [contentView displayIfNeeded];
            // A window transparent where nothing is drawn (a popup's, the
            // tooltip's): its shadow follows what is drawn now
            if (config_.type == WindowType::Popup || config_.type == WindowType::Tooltip) {
                [nsWindow invalidateShadow];
            }
        }
    }

    NativeWindowHandle UltraCanvasMacOSWindow::GetNativeHandle() const  {
        return (__bridge void*)nsWindow;
    };

    NSWindow* UltraCanvasMacOSWindow::GetNSWindowHandle() const {
        return (NSWindow*)nsWindow;
    };

    void UltraCanvasMacOSWindow::GetScreenSize(int& width, int& height) const {
        @autoreleasepool {
            NSRect screenFrame = [[NSScreen mainScreen] frame];
            width = static_cast<int>(screenFrame.size.width);
            height = static_cast<int>(screenFrame.size.height);
        }
    }

    void UltraCanvasMacOSWindow::GetScreenBounds(int& x, int& y, int& width, int& height) const {
        @autoreleasepool {
            NSScreen* screen = nil;
            if (nsWindow) {
                screen = [nsWindow screen];  // Screen the window currently resides on
            }
            if (!screen) {
                screen = [NSScreen mainScreen];
            }
            NSRect frame = [screen frame];
            // In top-left screen coordinates, as SetWindowPosition takes them:
            // a screen above the primary one has a negative y
            x = static_cast<int>(std::lround(frame.origin.x));
            y = UCTopLeftY(frame);
            width = static_cast<int>(frame.size.width);
            height = static_cast<int>(frame.size.height);
        }
    }

    // ===== WINDOW DELEGATE CALLBACKS =====
    void UltraCanvasMacOSWindow::OnWindowWillClose() {
        debugOutput << "UltraCanvas macOS: Window will close callback" << std::endl;
        Close();
    }

    void UltraCanvasMacOSWindow::OnWindowDidResize() {
        if (!_created) return;

        @autoreleasepool {
            NSSize size = [[nsWindow contentView] frame].size;
            int newWidth = static_cast<int>(size.width);
            int newHeight = static_cast<int>(size.height);

            if (newWidth != config_.width || newHeight != config_.height) {
                config_.width = newWidth;
                config_.height = newHeight;

                DoResize();
                RequestWindowComposition();
                UpdateAndRender();
                InvalidateWindowNative();
            }
        }
    }

    void UltraCanvasMacOSWindow::OnWindowDidMove() {
        if (!_created) return;

        @autoreleasepool {
            const NSRect frame = [nsWindow frame];
            config_.x = static_cast<int>(std::lround(frame.origin.x));
            config_.y = UCTopLeftY(frame);
            // Dragged by its title bar, which the program never sees pressed:
            // an open menu closes. The windows of the popups that stay open
            // follow it.
            ClosePopupsIfWindowMoved();
            _needsPopupHostSync = true;
            RequestRedraw();

            if (onWindowMove) {
                onWindowMove(config_.x, config_.y);
            }
        }
    }

    void UltraCanvasMacOSWindow::OnWindowDidBecomeKey() {
        UCEvent event;
        event.type = UCEventType::WindowFocus;
        event.targetWindow = GetWindowWeakPtr();
        event.nativeWindowHandle = GetNativeHandle();
        UltraCanvasApplication::GetInstance()->PushEvent(event);
    }

    void UltraCanvasMacOSWindow::OnWindowDidResignKey() {
        // A composition does not outlive the window losing the keyboard:
        // what was composed stays, as typed.
        CommitComposition();
        UCEvent event;
        event.type = UCEventType::WindowBlur;
        event.targetWindow = GetWindowWeakPtr();
        event.nativeWindowHandle = GetNativeHandle();
        UltraCanvasApplication::GetInstance()->PushEvent(event);
    }

    void UltraCanvasMacOSWindow::OnWindowDidMiniaturize() {
        debugOutput << "UltraCanvas macOS: Window minimized" << std::endl;
    }

    void UltraCanvasMacOSWindow::OnWindowDidDeminiaturize() {
        debugOutput << "UltraCanvas macOS: Window restored from minimized" << std::endl;
    }

    void UltraCanvasMacOSWindow::OnWindowDidChangeBackingProperties() {
        if (!_created) return;

        const float oldScale = deviceScale;
        if (!RefreshDeviceScale()) {
            // No actual change (e.g. a redundant notification).
            return;
        }
        debugOutput << "UltraCanvas macOS: Backing scale changed " << oldScale
                    << " -> " << deviceScale << ", recreating Cairo surface" << std::endl;

        // Shared flow: recreates nativeSurface at the new backing size, rebuilds
        // renderContext + popup/tooltip contexts, re-lays-out and repaints.
        HandleDeviceScaleChange();
    }

// ===== INPUT METHOD COMPOSITION =====
    bool UltraCanvasMacOSWindow::InterpretKeyDown(NSEvent* event) {
        if (!_created || !event || !contentView || !nsWindow) return false;
        if ([nsWindow firstResponder] != contentView) return false;
        if (!ImeHasMarkedText()) {
            // Only an element that draws compositions has its keys go
            // through the input method; everything else keeps the plain
            // path it always had (and with it the shortcuts).
            UltraCanvasUIElement* focused = GetFocusedElement();
            if (!focused || !focused->DrawsTextComposition()) return false;
            const NSEventModifierFlags flags = [event modifierFlags];
            if (flags & (NSEventModifierFlagCommand | NSEventModifierFlagControl)) return false;
        }
        const bool wasComposing = ImeHasMarkedText();
        imeKeyEvent = (__bridge void*)event;
        imeKeyDelivered = false;
        [contentView interpretKeyEvents:@[event]];
        imeKeyEvent = nullptr;
        // A key nothing came back for, outside any composition (a function
        // key with no binding): the plain KeyDown it always was.
        if (!imeKeyDelivered && !wasComposing && !ImeHasMarkedText()) {
            if (auto* application = UltraCanvasMacOSApplication::GetInstance()) {
                UCEvent plain = application->ConvertNSEventToUCEvent(event);
                if (plain.type != UCEventType::NoneEvent) application->PushEvent(plain);
            }
        }
        return true;
    }

    void UltraCanvasMacOSWindow::CommitComposition() {
        if (!ImeHasMarkedText()) return;
        const std::string text = imeMarkedText;
        imeMarkedText.clear();
        imeMarkedLength16 = imeSelectionLocation16 = imeSelectionLength16 = 0;
        PushImeComposition("", 0);
        PushImeCommit(text, false);
        // The input method forgets it too.
        if (contentView) [[contentView inputContext] discardMarkedText];
    }

    void UltraCanvasMacOSWindow::ImeInsertText(const std::string& text) {
        const bool composing = ImeHasMarkedText();
        if (composing) {
            imeMarkedText.clear();
            imeMarkedLength16 = imeSelectionLocation16 = imeSelectionLength16 = 0;
            PushImeComposition("", 0);
        }
        // Text straight from a key press keeps that key's code and
        // modifiers, as it had without the input method; a composition's
        // result (or the character palette's) is text alone.
        PushImeCommit(text, !composing && imeKeyEvent != nullptr);
    }

    void UltraCanvasMacOSWindow::ImeSetMarkedText(const std::string& text, unsigned long length16,
                                                  unsigned long selectionLocation16, unsigned long selectionLength16,
                                                  int cursorBytes) {
        if (length16 == 0) {
            // Composed away to nothing (deleted, cancelled): the composition ends.
            const bool wasComposing = ImeHasMarkedText();
            imeMarkedText.clear();
            imeMarkedLength16 = imeSelectionLocation16 = imeSelectionLength16 = 0;
            if (wasComposing) PushImeComposition("", 0);
            return;
        }
        imeMarkedText = text;
        imeMarkedLength16 = length16;
        imeSelectionLocation16 = selectionLocation16;
        imeSelectionLength16 = selectionLength16;
        PushImeComposition(text, cursorBytes);
    }

    void UltraCanvasMacOSWindow::ImeUnmarkText() {
        // The input method keeps what was composed: it is typed.
        if (!ImeHasMarkedText()) return;
        const std::string text = imeMarkedText;
        imeMarkedText.clear();
        imeMarkedLength16 = imeSelectionLocation16 = imeSelectionLength16 = 0;
        PushImeComposition("", 0);
        PushImeCommit(text, false);
    }

    void UltraCanvasMacOSWindow::ImeDoCommand() {
        if (!imeKeyEvent) return;
        imeKeyDelivered = true;
        auto* application = UltraCanvasMacOSApplication::GetInstance();
        if (!application) return;
        UCEvent event = application->ConvertNSEventToUCEvent((__bridge NSEvent*)imeKeyEvent);
        if (event.type != UCEventType::NoneEvent) application->PushEvent(event);
    }

    void UltraCanvasMacOSWindow::PushImeComposition(const std::string& text, int cursorBytes) {
        imeKeyDelivered = true;
        UCEvent event;
        event.type = UCEventType::TextComposition;
        event.timestamp = std::chrono::steady_clock::now();
        event.targetWindow = GetWindowWeakPtr();
        event.nativeWindowHandle = GetNativeHandle();
        event.text = text;
        event.compositionCursor = std::clamp(cursorBytes, 0, static_cast<int>(text.size()));
        if (auto* application = UltraCanvasApplication::GetInstance()) application->PushEvent(event);
    }

    void UltraCanvasMacOSWindow::PushImeCommit(const std::string& text, bool fromKey) {
        if (text.empty()) return;
        imeKeyDelivered = true;
        auto* application = UltraCanvasMacOSApplication::GetInstance();
        if (!application) return;
        UCEvent event;
        if (fromKey && imeKeyEvent) {
            event = application->ConvertNSEventToUCEvent((__bridge NSEvent*)imeKeyEvent);
        } else {
            event.timestamp = std::chrono::steady_clock::now();
            event.targetWindow = GetWindowWeakPtr();
            event.nativeWindowHandle = GetNativeHandle();
            event.virtualKey = UCKeys::Unknown;
        }
        event.type = UCEventType::KeyDown;
        event.text = text;
        event.character = (text.size() == 1 && static_cast<unsigned char>(text[0]) < 128) ? text[0] : 0;
        application->PushEvent(event);
    }

    Rect2Df UltraCanvasMacOSWindow::ImeCaretRectInWindow() {
        UltraCanvasUIElement* focused = GetFocusedElement();
        if (!focused) return Rect2Df(0, 0, 0, 0);
        if (IAccessibleText* text = focused->GetAccessibleTextInterface()) {
            const Rect2Df caret = text->GetCharacterBounds(text->GetCaretOffset());
            if (caret.height > 0.0f) return caret;
        }
        // No caret to be had: the whole element.
        return focused->GetBoundsInWindow();
    }

    // ===== FILES DRAGGED IN FROM ANOTHER PROGRAM =====
    void UltraCanvasMacOSWindow::OnFileDrag(UCEventType type, const Point2Di& pointer) {
        auto* application = UltraCanvasApplication::GetInstance();
        if (!_created || !application) return;
        fileDragPoint = pointer;
        UCEvent event;
        event.type = type;
        event.targetWindow = GetWindowWeakPtr();
        event.nativeWindowHandle = GetNativeHandle();
        event.pointerWindow = pointer;
        event.pointer = pointer;
        application->PushEvent(event);
    }

    void UltraCanvasMacOSWindow::OnFileDragLeft() {
        // Where the drag was last seen: AppKit says that it left, not where.
        OnFileDrag(UCEventType::DragLeave, fileDragPoint);
    }

    void UltraCanvasMacOSWindow::OnFilesDropped(const std::vector<std::string>& paths, const Point2Di& pointer) {
        auto* application = UltraCanvasApplication::GetInstance();
        if (!_created || !application || paths.empty()) return;
        fileDragPoint = pointer;
        UCEvent event;
        event.type = UCEventType::Drop;
        event.targetWindow = GetWindowWeakPtr();
        event.nativeWindowHandle = GetNativeHandle();
        event.pointerWindow = pointer;
        event.pointer = pointer;
        event.droppedFiles = paths;
        event.dragMimeType = "text/uri-list";
        // The paths a line each, for a handler that reads dragData.
        std::string joined;
        for (const std::string& path : paths) {
            if (!joined.empty()) joined += "\n";
            joined += path;
        }
        event.dragData = joined;
        application->PushEvent(event);
    }

    // ===== FILES DRAGGED OUT TO ANOTHER PROGRAM =====
    bool UltraCanvasMacOSWindow::StartNativeFileDrag(const std::vector<std::string>& filePaths,
                                                     std::function<void(bool accepted, bool moved)> onFinished) {
        if (!_created || !nsWindow || !contentView || filePaths.empty() || fileDragSourceActive) return false;
        @autoreleasepool {
            // A drag belongs to a held button: AppKit follows the pointer
            // until that button is let go.
            if (([NSEvent pressedMouseButtons] & 1u) == 0) return false;

            // The session starts from a mouse event of this window. The one
            // being handled is that when the gesture's own press or move is;
            // when something else came after it, one is made for where the
            // pointer is now.
            NSEvent* event = [NSApp currentEvent];
            const bool usable = event && [event window] == nsWindow &&
                                ([event type] == NSEventTypeLeftMouseDown || [event type] == NSEventTypeLeftMouseDragged);
            if (!usable) {
                event = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDragged
                                           location:[nsWindow mouseLocationOutsideOfEventStream]
                                      modifierFlags:[NSEvent modifierFlags]
                                          timestamp:[[NSProcessInfo processInfo] systemUptime]
                                       windowNumber:[nsWindow windowNumber]
                                            context:nil
                                        eventNumber:0
                                         clickCount:1
                                           pressure:1.0f];
            }
            if (!event) return false;

            // Each file an item of the drag, its icon under the pointer -
            // the first few a little apart, as a pile; the rest ride along
            // without a picture of their own.
            const NSPoint at = [contentView convertPoint:[event locationInWindow] fromView:nil];
            constexpr NSUInteger kIconsShown = 8;
            constexpr CGFloat kIconSize = 32.0;
            NSMutableArray<NSDraggingItem*>* items = [NSMutableArray arrayWithCapacity:filePaths.size()];
            for (const std::string& path : filePaths) {
                NSString* nsPath = path.empty() ? nil : [NSString stringWithUTF8String:path.c_str()];
                if (!nsPath || [nsPath length] == 0) continue;
                NSURL* url = [NSURL fileURLWithPath:nsPath];
                if (!url) continue;
                NSDraggingItem* item = [[NSDraggingItem alloc] initWithPasteboardWriter:url];
                const NSUInteger index = [items count];
                const CGFloat step = 3.0 * static_cast<CGFloat>(std::min<NSUInteger>(index, kIconsShown));
                NSImage* icon = index < kIconsShown ? [[NSWorkspace sharedWorkspace] iconForFile:nsPath] : nil;
                [item setDraggingFrame:NSMakeRect(at.x - kIconSize / 2 + step, at.y - kIconSize / 2 + step,
                                                  kIconSize, kIconSize)
                              contents:icon];
                [items addObject:item];
            }
            if ([items count] == 0) return false;

            fileDragFinished = std::move(onFinished);
            fileDragSourceActive = true;
            NSDraggingSession* session = [contentView beginDraggingSessionWithItems:items
                                                                              event:event
                                                                             source:(UltraCanvasView*)contentView];
            if (!session) {
                fileDragSourceActive = false;
                fileDragFinished = nullptr;
                return false;
            }
            // Let go over nothing that takes them, the icons go back.
            [session setAnimatesToStartingPositionsOnCancelOrFail:YES];
        }
        return true;
    }

    void UltraCanvasMacOSWindow::OnFileDragSourceEnded(bool accepted, bool moved) {
        if (!fileDragSourceActive) return;
        fileDragSourceActive = false;
        // Out of the member first: the callback may start the next drag.
        std::function<void(bool, bool)> finished = std::move(fileDragFinished);
        fileDragFinished = nullptr;
        if (finished) finished(accepted, moved);
    }
} // namespace UltraCanvas

