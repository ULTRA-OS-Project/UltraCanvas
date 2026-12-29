// OS/iOS/UltraCanvasiOSMain.mm
// The process entry for UltraCanvas applications on iOS.
//
// UIKit must own the main thread (UIApplicationMain never returns), while an
// UltraCanvas program's main() creates its windows and then blocks in
// Run(). So, as on Android, an application targeting iOS renames its main():
//
//     extern "C" int ultracanvas_app_main(int argc, char** argv);
//
// (a thin #if around the existing main body), and the framework provides
// main() here. When the app's scene connects, the scene delegate puts the
// root view in its window and schedules ultracanvas_app_main()
// with performSelector:afterDelay: - a run-loop timer, not a dispatch block,
// so the nested run loop Run() pumps (CollectAndProcessNativeEvents) still
// services the main dispatch queue, and the launch callback itself returns,
// as iOS requires. By then (the application delegate's launch callback ran
// first) HOME/XDG_* point into the app's container and the
// resources are the bundle's share/ (core/UltraCanvasConfig.cpp's
// exeDir + "/share/"), so path-based resource, settings and font code works
// unchanged. See Docs/UltraCanvas/iOSPortInvestigation.md 3.2 (option A).
// Version: 1.9.0 - files another app opens with this one ("Open in", the share sheet's row of apps): copied
//                  into the sandbox and handed to the application (DeliverOpenFiles)
// Version: 1.8.0 - Apple's edit menu (UIEditMenuInteraction) and the standard edit actions; Command with X, C, V
//                  or A goes to the text system while a field is edited
// Version: 1.7.0 - resizable on iPad (no UIRequiresFullScreen): the scene's smallest size is the smallest iPhone's
// Version: 1.6.1 - a size change reaches every window, not only the one on screen
// Version: 1.6.0 - autocorrection: the focused text before the caret is the keyboard's document; field kinds pick the keyboard
// Version: 1.5.0 - the safe area and the keyboard: the frame inside them, the status bar and home indicator shown
// Version: 1.4.0 - an iPad's trackpad or mouse (indirect-pointer touches, hover, scrolling) and the pointer's shape
// Version: 1.3.0 - UITextInput: composition (marked text) and the hardware keyboard through the text system while editing
// Version: 1.2.0 - the UIScene lifecycle: a scene delegate owns the window and the foreground events
// Version: 1.1.0 - the view takes the software keyboard (UIKeyInput) and hardware keys
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasiOSApplication.h"
#include "UltraCanvasiOSWindow.h"
#include "UltraCanvasDebug.h"

#import <UIKit/UIKit.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <sys/stat.h>
#include <unordered_map>
#include <utility>
#include <vector>

// Provided by the application (its main() under a different name).
extern "C" int ultracanvas_app_main(int argc, char** argv);

namespace {
    int g_argc = 0;
    char** g_argv = nullptr;

    // Where settings, caches and data go: the container's Library, which iOS
    // keeps (Caches may be purged), set only where nothing set them already.
    void ExportSandboxEnvironment() {
        const char* home = std::getenv("HOME");
        if (!home || !*home) return;
        const std::string library = std::string(home) + "/Library";
        const std::string support = library + "/Application Support";
        const std::string caches = library + "/Caches";
        mkdir(library.c_str(), 0700);
        mkdir(support.c_str(), 0700);
        mkdir(caches.c_str(), 0700);
        setenv("XDG_CONFIG_HOME", support.c_str(), 0);
        setenv("XDG_DATA_HOME", support.c_str(), 0);
        setenv("XDG_CACHE_HOME", caches.c_str(), 0);
    }

    UltraCanvas::UltraCanvasiOSApplication* App() {
        return UltraCanvas::UltraCanvasiOSApplication::GetInstance();
    }

    std::string ToUtf8(NSString* text) {
        const char* utf8 = text.UTF8String;
        return utf8 ? std::string(utf8) : std::string();
    }

    // A hardware key (its USB HID usage, UIKeyboardHIDUsage) as a UCKeys.
    UltraCanvas::UCKeys KeyForHidUsage(long usage) {
        using UltraCanvas::UCKeys;
        if (usage >= 0x04 && usage <= 0x1D) return static_cast<UCKeys>(UCKeys::A + (usage - 0x04));
        if (usage >= 0x1E && usage <= 0x26) return static_cast<UCKeys>(UCKeys::Key1 + (usage - 0x1E));
        if (usage >= 0x3A && usage <= 0x45) return static_cast<UCKeys>(UCKeys::F1 + (usage - 0x3A));
        switch (usage) {
            case 0x27: return UCKeys::Key0;
            case 0x28: return UCKeys::Return;
            case 0x29: return UCKeys::Escape;
            case 0x2A: return UCKeys::Backspace;
            case 0x2B: return UCKeys::Tab;
            case 0x2C: return UCKeys::Space;
            case 0x2D: return UCKeys::Minus;
            case 0x2E: return UCKeys::Equal;
            case 0x2F: return UCKeys::LeftBracket;
            case 0x30: return UCKeys::RightBracket;
            case 0x31: return UCKeys::Backslash;
            case 0x33: return UCKeys::Semicolon;
            case 0x34: return UCKeys::Quote;
            case 0x35: return UCKeys::Grave;
            case 0x36: return UCKeys::Comma;
            case 0x37: return UCKeys::Period;
            case 0x38: return UCKeys::Slash;
            case 0x39: return UCKeys::CapsLock;
            case 0x46: return UCKeys::PrintScreen;
            case 0x47: return UCKeys::ScrollLock;
            case 0x48: return UCKeys::Pause;
            case 0x49: return UCKeys::Insert;
            case 0x4A: return UCKeys::Home;
            case 0x4B: return UCKeys::PageUp;
            case 0x4C: return UCKeys::Delete;
            case 0x4D: return UCKeys::End;
            case 0x4E: return UCKeys::PageDown;
            case 0x4F: return UCKeys::Right;
            case 0x50: return UCKeys::Left;
            case 0x51: return UCKeys::Down;
            case 0x52: return UCKeys::Up;
            case 0xE0: return UCKeys::LeftCtrl;
            case 0xE1: return UCKeys::LeftShift;
            case 0xE2: return UCKeys::LeftAlt;
            case 0xE3: return UCKeys::LeftMeta;
            case 0xE4: return UCKeys::RightCtrl;
            case 0xE5: return UCKeys::RightShift;
            case 0xE6: return UCKeys::RightAlt;
            case 0xE7: return UCKeys::RightMeta;
            default:   return UCKeys::Unknown;
        }
    }
}

// ===== TEXT POSITIONS =====
// UITextInput speaks in positions and ranges of its own classes. The view's
// "document" is only the text being composed (the marked text); everything
// already typed lives in the framework's widget, which edits it itself. So a
// position is an offset in UTF-16 units into the marked text.

@interface UltraCanvasiOSTextPosition : UITextPosition
@property (nonatomic, readonly) NSInteger index;
+ (instancetype)at:(NSInteger)index;
@end

@implementation UltraCanvasiOSTextPosition
+ (instancetype)at:(NSInteger)index {
    UltraCanvasiOSTextPosition* position = [[self alloc] init];
    position->_index = index;
    return position;
}
@end

@interface UltraCanvasiOSTextRange : UITextRange
@property (nonatomic, readonly) NSRange range;
+ (instancetype)with:(NSRange)range;
@end

@implementation UltraCanvasiOSTextRange
+ (instancetype)with:(NSRange)range {
    UltraCanvasiOSTextRange* textRange = [[self alloc] init];
    textRange->_range = range;
    return textRange;
}
- (UITextPosition*)start { return [UltraCanvasiOSTextPosition at:_range.location]; }
- (UITextPosition*)end { return [UltraCanvasiOSTextPosition at:NSMaxRange(_range)]; }
- (BOOL)isEmpty { return _range.length == 0; }
@end

// ===== THE VIEW: touches, size changes, the keyboards =====

// The view is also the keyboard's editor (UITextInput): it is first
// responder - which is what raises the software keyboard - only while a text
// widget holds the caret. Typed text is committed to the widget at once;
// what an input method is still composing is the view's marked text, which
// the widget sees as TextComposition events when it draws compositions
// (CJK input methods, the hardware keyboard's dead keys).
//
// The keyboard's document is the focused widget's text before its caret, in
// its paragraph (the context), followed by the marked text: what the
// keyboard reads to correct a word, complete it or capitalise a sentence.
// The view keeps its own copy as it sends text, and after each loop turn
// that had input compares it with the widget's (RefreshiOSTextContext),
// telling the keyboard when the two parted - a tap moved the caret, a field
// refused a character. A correction (replaceRange:withText:) is sent as
// Backspaces back to the word's start, then the new word and whatever
// followed it. The field's kind picks the keyboard (an email address, a
// number, a phone number) and whether it corrects; a password field shows
// no text and corrects nothing.
@interface UltraCanvasiOSView : UIView <UITextInput, UIPointerInteractionDelegate, UIEditMenuInteractionDelegate>
@property (nonatomic) BOOL wantsKeyboard;
// The pointer's shape over the view, an UCMouseCursor (SetiOSPointerCursor).
@property (nonatomic) int pointerCursor;
@property (nonatomic, strong) UIPointerInteraction* pointerInteraction;
// Apple's edit menu, shown when the application asks (PresentiOSEditMenu).
@property (nonatomic, strong) UIEditMenuInteraction* editMenu;
- (BOOL)presentEditMenu;
// The layer the window's frames are shown in: the view less the safe area
// and the keyboard (contentFrame). The view's own background fills the rest.
@property (nonatomic, readonly) CALayer* contentLayer;
- (CGRect)contentFrame;
// Whether the margins around the content are dark (the status bar's text
// is then light).
@property (nonatomic) BOOL marginIsDark;
// The keyboard follows the focused field (RefreshiOSTextContext).
- (void)applyTraits;
- (void)refreshContext;
@property (nonatomic) UITextAutocorrectionType autocorrectionType;
@property (nonatomic) UITextAutocapitalizationType autocapitalizationType;
@property (nonatomic) UITextSpellCheckingType spellCheckingType;
@property (nonatomic) UITextSmartQuotesType smartQuotesType;
@property (nonatomic) UITextSmartDashesType smartDashesType;
@property (nonatomic, getter=isSecureTextEntry) BOOL secureTextEntry;
@property (nonatomic) UIKeyboardType keyboardType;
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id>* markedTextStyle;
@property (nonatomic, weak) id<UITextInputDelegate> inputDelegate;
@end

@implementation UltraCanvasiOSView {
    // Each finger on the screen and the small id it keeps for its touch
    // (the lowest free one, like Android's pointer ids).
    std::unordered_map<void*, int> _fingerIds;
    CGSize _lastSize;
    // The composition: the marked text and the selection in it.
    NSString* _marked;
    NSRange _selected;
    // The focused text before the caret, in its paragraph: the document's
    // first part, the marked text its second.
    NSString* _context;
    UITextInputStringTokenizer* _tokenizer;
    // The scroll gesture's translation at its last report.
    CGPoint _lastScroll;
    // Where the frames are shown, and the top of the docked keyboard in the
    // view's coordinates (CGFLOAT_MAX while none covers the view).
    CALayer* _content;
    CGFloat _keyboardTop;
}

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.multipleTouchEnabled = YES;
        self.opaque = YES;
        self.backgroundColor = [UIColor blackColor];
        _lastSize = CGSizeZero;
        _marked = @"";
        _selected = NSMakeRange(0, 0);
        _context = @"";
        // Until a field has the focus (applyTraits): no corrections.
        self.secureTextEntry = NO;
        self.autocorrectionType = UITextAutocorrectionTypeNo;
        self.autocapitalizationType = UITextAutocapitalizationTypeNone;
        self.spellCheckingType = UITextSpellCheckingTypeNo;
        self.smartQuotesType = UITextSmartQuotesTypeNo;
        self.smartDashesType = UITextSmartDashesTypeNo;
        self.keyboardType = UIKeyboardTypeDefault;

        // An iPad's trackpad or mouse. Its presses come as touches of
        // their own kind (Info.plist: UIApplicationSupportsIndirectInputEvents);
        // these three give what has no touch: moving with nothing pressed
        // (a Pencil above the screen too), scrolling - from the trackpad's
        // two fingers or a wheel only, so fingers on the screen stay
        // touches - and the pointer's shape.
        UIHoverGestureRecognizer* hover =
                [[UIHoverGestureRecognizer alloc] initWithTarget:self action:@selector(pointerHovered:)];
        hover.cancelsTouchesInView = NO;
        [self addGestureRecognizer:hover];
        UIPanGestureRecognizer* scroll =
                [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(pointerScrolled:)];
        scroll.allowedScrollTypesMask = UIScrollTypeMaskAll;
        scroll.allowedTouchTypes = @[];
        scroll.cancelsTouchesInView = NO;
        [self addGestureRecognizer:scroll];
        _lastScroll = CGPointZero;
        self.pointerCursor = static_cast<int>(UltraCanvas::UCMouseCursor::Default);
        self.pointerInteraction = [[UIPointerInteraction alloc] initWithDelegate:self];
        [self addInteraction:self.pointerInteraction];
        self.editMenu = [[UIEditMenuInteraction alloc] initWithDelegate:self];
        [self addInteraction:self.editMenu];

        // The frames go into a layer of their own, inside the safe area -
        // clear of the status bar, the notch or Dynamic Island, the home
        // indicator - and above the keyboard while it is up, so a field near
        // the bottom stays visible while it is typed in. No implicit
        // animations: a frame is shown where and when it is set.
        _content = [CALayer layer];
        _content.contentsGravity = kCAGravityTopLeft;
        _content.actions = @{ @"bounds": [NSNull null], @"position": [NSNull null],
                              @"contents": [NSNull null], @"frame": [NSNull null] };
        [self.layer addSublayer:_content];
        _keyboardTop = CGFLOAT_MAX;
        [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(keyboardChanging:)
                                                     name:UIKeyboardWillChangeFrameNotification object:nil];
        [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(keyboardHiding:)
                                                     name:UIKeyboardWillHideNotification object:nil];
    }
    return self;
}

- (void)dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
}

// ===== The safe area and the keyboard =====

- (CALayer*)contentLayer {
    return _content;
}

- (CGRect)contentFrame {
    CGRect frame = UIEdgeInsetsInsetRect(self.bounds, self.safeAreaInsets);
    if (_keyboardTop < CGRectGetMaxY(frame)) {
        frame.size.height = std::max<CGFloat>(0, _keyboardTop - frame.origin.y);
    }
    // Whole points: the window's size is in whole logical units.
    const CGFloat x = std::ceil(frame.origin.x), y = std::ceil(frame.origin.y);
    return CGRectMake(x, y, std::floor(CGRectGetMaxX(frame) - x), std::floor(CGRectGetMaxY(frame) - y));
}

// A point in the view as the window's: relative to the content.
- (CGPoint)contentPoint:(CGPoint)p {
    const CGPoint origin = _content.frame.origin;
    return CGPointMake(p.x - origin.x, p.y - origin.y);
}

- (void)safeAreaInsetsDidChange {
    [super safeAreaInsetsDidChange];
    [self setNeedsLayout];
}

- (void)keyboardChanging:(NSNotification*)note {
    const CGRect screenFrame = [note.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue];
    UIWindow* window = self.window;
    if (!window) return;
    const CGRect frame = [self convertRect:screenFrame fromCoordinateSpace:window.screen.coordinateSpace];
    // Only a keyboard docked at the bottom covers the content; a floating or
    // split one on an iPad, or one off screen, is left over it.
    const bool docked = CGRectGetHeight(frame) > 0 && CGRectIntersectsRect(frame, self.bounds) &&
                        CGRectGetMaxY(frame) >= CGRectGetMaxY(self.bounds) - 1;
    const CGFloat top = docked ? CGRectGetMinY(frame) : CGFLOAT_MAX;
    if (top == _keyboardTop) return;
    _keyboardTop = top;
    [self setNeedsLayout];
}

- (void)keyboardHiding:(NSNotification*)note {
    if (_keyboardTop == CGFLOAT_MAX) return;
    _keyboardTop = CGFLOAT_MAX;
    [self setNeedsLayout];
}

// ===== An iPad's trackpad or mouse =====

- (void)pointerHovered:(UIHoverGestureRecognizer*)recognizer {
    auto* app = App();
    if (!app) return;
    const CGPoint p = [self contentPoint:[recognizer locationInView:self]];
    const UIGestureRecognizerState state = recognizer.state;
    const bool inside = state == UIGestureRecognizerStateBegan || state == UIGestureRecognizerStateChanged;
    app->HandlePointerHover(static_cast<float>(p.x), static_cast<float>(p.y), inside);
    app->WakeUpEventLoopFromView();
}

- (void)pointerScrolled:(UIPanGestureRecognizer*)recognizer {
    auto* app = App();
    if (!app) return;
    const UIGestureRecognizerState state = recognizer.state;
    if (state == UIGestureRecognizerStateBegan) _lastScroll = CGPointZero;
    const CGPoint moved = [recognizer translationInView:self];
    const CGPoint p = [self contentPoint:[recognizer locationInView:self]];
    const bool ended = state == UIGestureRecognizerStateEnded ||
                       state == UIGestureRecognizerStateCancelled ||
                       state == UIGestureRecognizerStateFailed;
    app->HandlePointerScroll(static_cast<float>(p.x), static_cast<float>(p.y),
                             static_cast<float>(moved.x - _lastScroll.x),
                             static_cast<float>(moved.y - _lastScroll.y), ended);
    _lastScroll = ended ? CGPointZero : moved;
    app->WakeUpEventLoopFromView();
}

- (UIPointerRegion*)pointerInteraction:(UIPointerInteraction*)interaction
                      regionForRequest:(UIPointerRegionRequest*)request
                         defaultRegion:(UIPointerRegion*)defaultRegion {
    return defaultRegion;   // one region, the whole view; its style follows the cursor
}

- (UIPointerStyle*)pointerInteraction:(UIPointerInteraction*)interaction
                       styleForRegion:(UIPointerRegion*)region {
    using UltraCanvas::UCMouseCursor;
    switch (static_cast<UCMouseCursor>(self.pointerCursor)) {
        case UCMouseCursor::NoCursor:
            return [UIPointerStyle hiddenPointerStyle];
        case UCMouseCursor::Text:
            return [UIPointerStyle styleWithShape:[UIPointerShape beamWithPreferredLength:20
                                                                                     axis:UIAxisVertical]
                                  constrainedAxes:UIAxisNeither];
        default:
            return nil;   // the system's round pointer
    }
}

// ===== The keyboard: committing and deleting =====

- (BOOL)canBecomeFirstResponder {
    return self.wantsKeyboard;
}

- (BOOL)hasText {
    // Always: the backspace must reach the widget, which knows whether it
    // has anything to delete.
    return YES;
}

- (void)clearComposition {
    _marked = @"";
    _selected = NSMakeRange(0, 0);
}

// The context after `text` was typed at the caret: a new line starts a new
// paragraph, and with it a context of its own.
- (void)appendToContext:(NSString*)text {
    const NSRange newline = [text rangeOfCharacterFromSet:[NSCharacterSet newlineCharacterSet]
                                                  options:NSBackwardsSearch];
    _context = newline.location == NSNotFound ? [_context stringByAppendingString:text]
                                              : [text substringFromIndex:NSMaxRange(newline)];
}

- (void)insertText:(NSString*)text {
    [self clearComposition];   // what was composed is replaced by the text
    [self appendToContext:text];
    if (auto* app = App()) {
        app->HandleInsertText(ToUtf8(text));
        app->WakeUpEventLoopFromView();
    }
}

- (void)deleteBackward {
    auto* app = App();
    if (!app) return;
    if (_marked.length > 0) {
        // Inside a composition the input method deletes in its own text.
        NSRange last = [_marked rangeOfComposedCharacterSequenceAtIndex:_marked.length - 1];
        [self setMarkedText:[_marked substringToIndex:last.location]
              selectedRange:NSMakeRange(last.location, 0)];
        return;
    }
    if (_context.length > 0) {
        const NSRange last = [_context rangeOfComposedCharacterSequenceAtIndex:_context.length - 1];
        _context = [_context substringToIndex:last.location];
    }
    app->HandleDeleteBackward();
    app->WakeUpEventLoopFromView();
}

// ===== The keyboard: composing =====

- (UITextRange*)markedTextRange {
    if (_marked.length == 0) return nil;
    return [UltraCanvasiOSTextRange with:NSMakeRange(_context.length, _marked.length)];
}

- (void)setMarkedText:(NSString*)markedText selectedRange:(NSRange)selectedRange {
    _marked = markedText ? [markedText copy] : @"";
    const NSUInteger at = std::min<NSUInteger>(selectedRange.location, _marked.length);
    _selected = NSMakeRange(at, std::min<NSUInteger>(selectedRange.length, _marked.length - at));
    // The caret as a byte offset into the UTF-8 text the widget gets.
    const int caretBytes = static_cast<int>(
            [[_marked substringToIndex:at] lengthOfBytesUsingEncoding:NSUTF8StringEncoding]);
    if (auto* app = App()) {
        app->HandleSetMarkedText(ToUtf8(_marked), caretBytes);
        app->WakeUpEventLoopFromView();
    }
}

- (void)unmarkText {
    if (_marked.length == 0) return;
    [self appendToContext:_marked];   // the widget types it (HandleUnmarkText)
    [self clearComposition];
    if (auto* app = App()) {
        app->HandleUnmarkText();
        app->WakeUpEventLoopFromView();
    }
}

// ===== The document: the context, then the marked text =====

- (NSString*)documentText {
    return [_context stringByAppendingString:_marked];
}

- (NSUInteger)documentLength {
    return _context.length + _marked.length;
}

- (NSString*)textInRange:(UITextRange*)range {
    if (![range isKindOfClass:[UltraCanvasiOSTextRange class]]) return @"";
    const NSRange r = ((UltraCanvasiOSTextRange*)range).range;
    NSString* document = [self documentText];
    if (r.location > document.length) return @"";
    return [document substringWithRange:NSMakeRange(r.location,
            std::min<NSUInteger>(r.length, document.length - r.location))];
}

- (void)replaceRange:(UITextRange*)range withText:(NSString*)text {
    auto* app = App();
    const NSUInteger contextLength = _context.length;
    if (![range isKindOfClass:[UltraCanvasiOSTextRange class]] || !app || _marked.length > 0 ||
        ((UltraCanvasiOSTextRange*)range).range.location >= contextLength) {
        // The composition, or nothing typed yet: the text as typed.
        [self insertText:text];
        return;
    }
    // Text already typed, before the caret - a correction. The widget edits
    // at its caret only, so: Backspace back to the range's start (one per
    // character as the user sees it), then the new text and what followed
    // the range.
    const NSRange r = ((UltraCanvasiOSTextRange*)range).range;
    const NSUInteger end = std::min(NSMaxRange(r), contextLength);
    NSString* typed = [text stringByAppendingString:[_context substringFromIndex:end]];
    __block int backspaces = 0;
    [_context enumerateSubstringsInRange:NSMakeRange(r.location, contextLength - r.location)
                                 options:NSStringEnumerationByComposedCharacterSequences |
                                         NSStringEnumerationSubstringNotRequired
                              usingBlock:^(NSString*, NSRange, NSRange, BOOL*) { ++backspaces; }];
    for (int i = 0; i < backspaces; ++i) app->HandleDeleteBackward();
    if (typed.length > 0) app->HandleInsertText(ToUtf8(typed));
    _context = [_context substringToIndex:r.location];
    [self appendToContext:typed];
    app->WakeUpEventLoopFromView();
}

- (UITextRange*)selectedTextRange {
    return [UltraCanvasiOSTextRange with:NSMakeRange(_context.length + _selected.location, _selected.length)];
}

- (void)setSelectedTextRange:(UITextRange*)selectedTextRange {
    // Only inside the composition: the widget's caret is the widget's.
    if ([selectedTextRange isKindOfClass:[UltraCanvasiOSTextRange class]]) {
        const NSRange r = ((UltraCanvasiOSTextRange*)selectedTextRange).range;
        if (r.location >= _context.length && NSMaxRange(r) <= [self documentLength]) {
            _selected = NSMakeRange(r.location - _context.length, r.length);
        }
    }
}

- (UITextPosition*)beginningOfDocument {
    return [UltraCanvasiOSTextPosition at:0];
}

- (UITextPosition*)endOfDocument {
    return [UltraCanvasiOSTextPosition at:[self documentLength]];
}

- (UITextRange*)textRangeFromPosition:(UITextPosition*)fromPosition toPosition:(UITextPosition*)toPosition {
    const NSInteger a = ((UltraCanvasiOSTextPosition*)fromPosition).index;
    const NSInteger b = ((UltraCanvasiOSTextPosition*)toPosition).index;
    return [UltraCanvasiOSTextRange with:NSMakeRange(std::min(a, b), std::labs(b - a))];
}

- (UITextPosition*)positionFromPosition:(UITextPosition*)position offset:(NSInteger)offset {
    const NSInteger at = ((UltraCanvasiOSTextPosition*)position).index + offset;
    if (at < 0 || at > static_cast<NSInteger>([self documentLength])) return nil;
    return [UltraCanvasiOSTextPosition at:at];
}

- (UITextPosition*)positionFromPosition:(UITextPosition*)position
                            inDirection:(UITextLayoutDirection)direction offset:(NSInteger)offset {
    const bool back = direction == UITextLayoutDirectionLeft || direction == UITextLayoutDirectionUp;
    return [self positionFromPosition:position offset:(back ? -offset : offset)];
}

- (NSComparisonResult)comparePosition:(UITextPosition*)position toPosition:(UITextPosition*)other {
    const NSInteger a = ((UltraCanvasiOSTextPosition*)position).index;
    const NSInteger b = ((UltraCanvasiOSTextPosition*)other).index;
    return a < b ? NSOrderedAscending : (a > b ? NSOrderedDescending : NSOrderedSame);
}

- (NSInteger)offsetFromPosition:(UITextPosition*)from toPosition:(UITextPosition*)toPosition {
    return ((UltraCanvasiOSTextPosition*)toPosition).index - ((UltraCanvasiOSTextPosition*)from).index;
}

- (id<UITextInputTokenizer>)tokenizer {
    if (!_tokenizer) _tokenizer = [[UITextInputStringTokenizer alloc] initWithTextInput:self];
    return _tokenizer;
}

- (UITextPosition*)positionWithinRange:(UITextRange*)range farthestInDirection:(UITextLayoutDirection)direction {
    const bool back = direction == UITextLayoutDirectionLeft || direction == UITextLayoutDirectionUp;
    return back ? range.start : range.end;
}

- (UITextRange*)characterRangeByExtendingPosition:(UITextPosition*)position
                                      inDirection:(UITextLayoutDirection)direction {
    const NSInteger at = ((UltraCanvasiOSTextPosition*)position).index;
    const bool back = direction == UITextLayoutDirectionLeft || direction == UITextLayoutDirectionUp;
    const NSInteger other = std::clamp<NSInteger>(back ? at - 1 : at + 1, 0,
                                                  static_cast<NSInteger>([self documentLength]));
    return [UltraCanvasiOSTextRange with:NSMakeRange(std::min(at, other), std::labs(other - at))];
}

- (NSWritingDirection)baseWritingDirectionForPosition:(UITextPosition*)position
                                          inDirection:(UITextStorageDirection)direction {
    return NSWritingDirectionNatural;
}

- (void)setBaseWritingDirection:(NSWritingDirection)writingDirection forRange:(UITextRange*)range {}

// ===== Geometry: where the input method puts its candidates =====
// The focused widget's caret, which is where the composition is drawn.

- (CGRect)caretRect {
    auto* app = App();
    if (!app) return CGRectZero;
    const UltraCanvas::Rect2Df caret = app->CaretRectInWindow();
    const CGPoint origin = _content.frame.origin;   // the window's (0,0) in the view
    return CGRectMake(origin.x + caret.x, origin.y + caret.y,
                      std::max(1.0f, caret.width), std::max(1.0f, caret.height));
}

- (CGRect)firstRectForRange:(UITextRange*)range {
    return [self caretRect];
}

- (CGRect)caretRectForPosition:(UITextPosition*)position {
    return [self caretRect];
}

- (NSArray<UITextSelectionRect*>*)selectionRectsForRange:(UITextRange*)range {
    return @[];
}

- (UITextPosition*)closestPositionToPoint:(CGPoint)point {
    return [self endOfDocument];
}

- (UITextPosition*)closestPositionToPoint:(CGPoint)point withinRange:(UITextRange*)range {
    return range.end;
}

- (UITextRange*)characterRangeAtPoint:(CGPoint)point {
    return [UltraCanvasiOSTextRange with:NSMakeRange([self documentLength], 0)];
}

// ===== The keyboard's copy of the focused text, and its traits =====

// The field's kind picks the keyboard and whether it corrects; reloaded
// while it is up, when focus moved to another kind of field.
- (void)applyTraits {
    auto* app = App();
    if (!app) return;
    using UltraCanvas::iOSTextKind;
    UIKeyboardType keyboard = UIKeyboardTypeDefault;
    BOOL secure = NO;
    BOOL corrects = YES;
    switch (app->FocusedTextKind()) {
        case iOSTextKind::Password: secure = YES; corrects = NO; break;
        case iOSTextKind::Email:    keyboard = UIKeyboardTypeEmailAddress; corrects = NO; break;
        case iOSTextKind::Url:      keyboard = UIKeyboardTypeURL; corrects = NO; break;
        case iOSTextKind::Number:   keyboard = UIKeyboardTypeNumberPad; corrects = NO; break;
        case iOSTextKind::Decimal:  keyboard = UIKeyboardTypeDecimalPad; corrects = NO; break;
        case iOSTextKind::Phone:    keyboard = UIKeyboardTypePhonePad; corrects = NO; break;
        case iOSTextKind::Search:   keyboard = UIKeyboardTypeWebSearch; break;
        case iOSTextKind::Text:     break;
    }
    const UITextAutocorrectionType correction = corrects ? UITextAutocorrectionTypeDefault
                                                         : UITextAutocorrectionTypeNo;
    const UITextAutocapitalizationType capitals = corrects ? UITextAutocapitalizationTypeSentences
                                                           : UITextAutocapitalizationTypeNone;
    const UITextSpellCheckingType spelling = corrects ? UITextSpellCheckingTypeDefault
                                                      : UITextSpellCheckingTypeNo;
    if (self.keyboardType == keyboard && self.secureTextEntry == secure &&
        self.autocorrectionType == correction && self.autocapitalizationType == capitals &&
        self.spellCheckingType == spelling) {
        return;
    }
    self.keyboardType = keyboard;
    self.secureTextEntry = secure;
    self.autocorrectionType = correction;
    self.autocapitalizationType = capitals;
    self.spellCheckingType = spelling;
    if (self.isFirstResponder) [self reloadInputViews];
}

// Take the widget's text before its caret when it is not what the view
// sent: the keyboard is told the document changed under it, so it does not
// correct a word that is no longer there. Never under a composition.
- (void)refreshContext {
    auto* app = App();
    if (!app || _marked.length > 0) return;
    std::string before;
    bool truncated = false;
    NSString* text = @"";
    if (self.wantsKeyboard && app->TextBeforeCaret(1000, before, truncated)) {
        text = [NSString stringWithUTF8String:before.c_str()] ?: @"";
    }
    if ([text isEqualToString:_context]) return;
    // A long paragraph is read back to its last 1000 characters only, while
    // the view's copy kept growing as it was typed: the same text.
    if (truncated && [_context hasSuffix:text]) return;
    [self.inputDelegate selectionWillChange:self];
    [self.inputDelegate textWillChange:self];
    _context = text;
    [self.inputDelegate textDidChange:self];
    [self.inputDelegate selectionDidChange:self];
}

// ===== The edit menu =====
// The framework says when: a finger resting on a field, or a secondary click
// on it, reaches the field as a right press, and its menu here is Apple's
// (UltraCanvasiOSApplication::ShowEditMenuNative). UIKit fills it with the
// standard edit actions below that canPerformAction: allows, and choosing its
// Paste is the user's consent to read the pasteboard.

static NSString* const kEditMenuIdentifier = @"UltraCanvasEditMenu";

- (CGRect)editMenuTarget {
    auto* app = App();
    if (!app) return CGRectZero;
    const UltraCanvas::Rect2Df target = app->EditMenuTargetInWindow();
    const CGPoint origin = _content.frame.origin;
    return CGRectMake(origin.x + target.x, origin.y + target.y,
                      std::max(1.0f, target.width), std::max(1.0f, target.height));
}

- (BOOL)presentEditMenu {
    if (!self.isFirstResponder || !self.window) return NO;
    const CGRect target = [self editMenuTarget];
    [self.editMenu presentEditMenuWithConfiguration:
            [UIEditMenuConfiguration configurationWithIdentifier:kEditMenuIdentifier
                                                     sourcePoint:CGPointMake(CGRectGetMidX(target),
                                                                             CGRectGetMinY(target))]];
    return YES;
}

- (CGRect)editMenuInteraction:(UIEditMenuInteraction*)interaction
   targetRectForConfiguration:(UIEditMenuConfiguration*)configuration {
    return [self editMenuTarget];
}

// The interaction also answers a secondary click anywhere in the view by
// itself; there the element under the pointer opens its own menu, so only
// the menu asked for above has entries.
- (UIMenu*)editMenuInteraction:(UIEditMenuInteraction*)interaction
          menuForConfiguration:(UIEditMenuConfiguration*)configuration
              suggestedActions:(NSArray<UIMenuElement*>*)suggestedActions {
    const bool asked = [(NSObject*)configuration.identifier isEqual:kEditMenuIdentifier];
    return [UIMenu menuWithChildren:(asked ? suggestedActions : @[])];
}

- (BOOL)canPerformAction:(SEL)action withSender:(id)sender {
    using UltraCanvas::UCKeys;
    const UCKeys key = action == @selector(cut:)       ? UCKeys::X
                     : action == @selector(copy:)      ? UCKeys::C
                     : action == @selector(paste:)     ? UCKeys::V
                     : action == @selector(selectAll:) ? UCKeys::A
                                                       : UCKeys::Unknown;
    if (key == UCKeys::Unknown) return [super canPerformAction:action withSender:sender];
    // Not inside a composition: its text is the input method's still.
    auto* app = App();
    return app && self.wantsKeyboard && _marked.length == 0 && app->CanRunEditCommand(key);
}

- (void)runEditCommand:(UltraCanvas::UCKeys)key {
    if (auto* app = App()) {
        app->RunEditCommand(key);
        app->WakeUpEventLoopFromView();
    }
}

- (void)cut:(id)sender       { [self runEditCommand:UltraCanvas::UCKeys::X]; }
- (void)copy:(id)sender      { [self runEditCommand:UltraCanvas::UCKeys::C]; }
- (void)paste:(id)sender     { [self runEditCommand:UltraCanvas::UCKeys::V]; }
- (void)selectAll:(id)sender { [self runEditCommand:UltraCanvas::UCKeys::A]; }

// ===== A hardware keyboard =====
// Outside text editing every press is the framework's: a key event with the
// key's own text. While a widget edits text, a press that types (no Control
// or Command), Return and Backspace go to the text system instead (super),
// which hands them back as insertText: / deleteBackward / marked text - so an
// input method composes from a hardware keyboard too, and nothing types
// twice. So do Command with X, C, V and A, which the system turns into the
// standard edit actions above. Arrows, Escape, Tab, function keys and the
// other shortcuts stay key events.

- (BOOL)deliverPresses:(NSSet<UIPress*>*)presses down:(BOOL)down {
    auto* app = App();
    BOOL handled = NO;
    for (UIPress* press in presses) {
        UIKey* key = press.key;
        if (!key) continue;
        const UltraCanvas::UCKeys ucKey = KeyForHidUsage(static_cast<long>(key.keyCode));
        const UIKeyModifierFlags flags = key.modifierFlags;
        const bool ctrl = (flags & UIKeyModifierControl) != 0;
        const bool meta = (flags & UIKeyModifierCommand) != 0;
        std::string text;
        // The key's text as the layout makes it; the keys that type
        // nothing (arrows, F-keys) give the private-use characters UIKit
        // names them with, which are not text.
        NSString* characters = key.characters;
        if (characters.length > 0 && [characters characterAtIndex:0] >= 0x20 &&
            !([characters characterAtIndex:0] >= 0xF700 && [characters characterAtIndex:0] <= 0xF8FF)) {
            text = ToUtf8(characters);
        }
        if (ucKey == UltraCanvas::UCKeys::Unknown && text.empty()) continue;
        if (self.wantsKeyboard && !ctrl && !meta &&
            (!text.empty() || ucKey == UltraCanvas::UCKeys::Return ||
             ucKey == UltraCanvas::UCKeys::Backspace)) {
            continue;   // the text system's (see above)
        }
        if (self.wantsKeyboard && meta && !ctrl && (flags & UIKeyModifierAlternate) == 0 &&
            (flags & UIKeyModifierShift) == 0 &&
            (ucKey == UltraCanvas::UCKeys::X || ucKey == UltraCanvas::UCKeys::C ||
             ucKey == UltraCanvas::UCKeys::V || ucKey == UltraCanvas::UCKeys::A)) {
            continue;   // the standard edit actions'
        }
        if (app) {
            app->HandleKey(down, ucKey, static_cast<int>(key.keyCode),
                           (flags & UIKeyModifierShift) != 0, ctrl,
                           (flags & UIKeyModifierAlternate) != 0, meta, text);
        }
        handled = YES;
    }
    if (handled && app) app->WakeUpEventLoopFromView();
    return handled;
}

- (void)pressesBegan:(NSSet<UIPress*>*)presses withEvent:(UIPressesEvent*)event {
    if (![self deliverPresses:presses down:YES]) [super pressesBegan:presses withEvent:event];
}

- (void)pressesEnded:(NSSet<UIPress*>*)presses withEvent:(UIPressesEvent*)event {
    if (![self deliverPresses:presses down:NO]) [super pressesEnded:presses withEvent:event];
}

- (void)pressesCancelled:(NSSet<UIPress*>*)presses withEvent:(UIPressesEvent*)event {
    if (![self deliverPresses:presses down:NO]) [super pressesCancelled:presses withEvent:event];
}

// ===== Appearance =====

- (void)traitCollectionDidChange:(UITraitCollection*)previous {
    [super traitCollectionDidChange:previous];
    if (auto* app = App()) app->HandleTraitsChanged();
}

- (int)idForTouch:(UITouch*)touch create:(BOOL)create {
    void* key = (__bridge void*)touch;
    auto it = _fingerIds.find(key);
    if (it != _fingerIds.end()) return it->second;
    if (!create) return -1;
    int candidate = 0;
    for (bool taken = true; taken; ) {
        taken = false;
        for (const auto& entry : _fingerIds) {
            if (entry.second == candidate) { taken = true; ++candidate; break; }
        }
    }
    _fingerIds[key] = candidate;
    return candidate;
}

- (void)deliver:(NSSet<UITouch*>*)touches event:(UIEvent*)event phase:(int)phase {
    auto* app = App();
    for (UITouch* touch in touches) {
        if (touch.type == UITouchTypeIndirectPointer) {
            // A trackpad's or mouse's press: mouse events, no finger.
            if (app) {
                const CGPoint p = [self contentPoint:[touch locationInView:self]];
                const UIKeyModifierFlags flags = event.modifierFlags;
                app->HandlePointerButton(phase, static_cast<float>(p.x), static_cast<float>(p.y),
                                         static_cast<int>(event.buttonMask),
                                         static_cast<int>(touch.tapCount),
                                         (flags & UIKeyModifierShift) != 0,
                                         (flags & UIKeyModifierControl) != 0,
                                         (flags & UIKeyModifierAlternate) != 0,
                                         (flags & UIKeyModifierCommand) != 0);
            }
            continue;
        }
        const int fingerId = [self idForTouch:touch create:(phase == 0)];
        if (fingerId < 0) continue;
        if (phase >= 2) _fingerIds.erase((__bridge void*)touch);
        const CGPoint p = [self contentPoint:[touch locationInView:self]];
        float pressure = 1.0f;
        if (touch.maximumPossibleForce > 0) {
            pressure = static_cast<float>(touch.force / touch.maximumPossibleForce);
        }
        if (app) {
            app->HandleTouch(phase, fingerId, static_cast<float>(p.x), static_cast<float>(p.y),
                             pressure, static_cast<int>(_fingerIds.size()), touch.timestamp);
        }
    }
    if (app) app->WakeUpEventLoopFromView();
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self deliver:touches event:event phase:0];
}

- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self deliver:touches event:event phase:1];
}

- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self deliver:touches event:event phase:2];
}

- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self deliver:touches event:event phase:3];
}

- (void)layoutSubviews {
    [super layoutSubviews];
    const CGRect frame = [self contentFrame];
    if (!CGRectEqualToRect(frame, _content.frame)) {
        [CATransaction begin];
        [CATransaction setDisableActions:YES];
        _content.frame = frame;
        [CATransaction commit];
    }
    // The window is the content: rotation, split view, the keyboard coming
    // or going and the safe area changing all resize it.
    const CGSize size = frame.size;
    if (CGSizeEqualToSize(size, _lastSize)) return;
    _lastSize = size;
    // Every window, the covered ones too (UltraCanvasiOSApplication).
    if (auto* app = App()) {
        app->HandleViewResized(static_cast<int>(size.width), static_cast<int>(size.height));
    }
}

- (void)setMarginIsDark:(BOOL)dark {
    if (_marginIsDark == dark) return;
    _marginIsDark = dark;
    // The view controller picks the status bar's style from it.
    if ([self.nextResponder isKindOfClass:[UIViewController class]]) {
        [(UIViewController*)self.nextResponder setNeedsStatusBarAppearanceUpdate];
    }
}

@end

// ===== THE VIEW CONTROLLER =====

@interface UltraCanvasiOSViewController : UIViewController
@end

@implementation UltraCanvasiOSViewController

- (void)loadView {
    self.view = [[UltraCanvasiOSView alloc] initWithFrame:[UIScreen mainScreen].bounds];
}

// The status bar and the home indicator show: the window is laid out in
// the safe area between them (the view's contentFrame). The status bar's
// text contrasts with the margin colour, the colour of the frame's edge.
- (BOOL)prefersStatusBarHidden {
    return NO;
}

- (BOOL)prefersHomeIndicatorAutoHidden {
    return NO;
}

- (UIStatusBarStyle)preferredStatusBarStyle {
    UltraCanvasiOSView* view = (UltraCanvasiOSView*)self.view;
    return view.marginIsDark ? UIStatusBarStyleLightContent : UIStatusBarStyleDarkContent;
}

@end

// ===== THE APPLICATION DELEGATE =====

// ===== THE SCENE DELEGATE: the window, and the app's foreground life =====
// iOS 13 moved the window and the foreground/background events from the
// application delegate to the scene, and from iOS 26 an app without the
// scene lifecycle is warned that it "will soon be required" (an assert later).
// UltraCanvas has one window, so one scene: UIApplicationSupportsMultipleScenes
// is false (OS/iOS/packaging/Info.plist.in), and the configuration that names
// this class comes from the application delegate below.

@interface UltraCanvasiOSAppDelegate : UIResponder <UIApplicationDelegate>
// Runs the application's main body (ultracanvas_app_main) and ends the
// process when it returns; scheduled once, by the first scene to connect.
- (void)runApplication;
@end

// ===== FILES FROM ANOTHER APP =====
//
// An app whose Info.plist names document types (CFBundleDocumentTypes) is
// offered for them in the Files app and in share sheets. The file is copied
// into the app's temporary folder, as the document picker's copies are: the
// right to read the original ends with this call, and iOS never empties the
// Documents/Inbox folder it puts copies of its own into.

namespace {
    std::string CopyOfOpenedFile(NSURL* url) {
        if (!url.isFileURL) return {};
        NSFileManager* files = [NSFileManager defaultManager];
        NSString* folder = [NSTemporaryDirectory() stringByAppendingPathComponent:
                [NSString stringWithFormat:@"UltraCanvasOpened-%@", [NSUUID UUID].UUIDString]];
        if (![files createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil]) {
            return {};
        }
        NSURL* target = [NSURL fileURLWithPath:
                [folder stringByAppendingPathComponent:url.lastPathComponent]];
        const BOOL scoped = [url startAccessingSecurityScopedResource];
        __block BOOL copied = NO;
        NSError* error = nil;
        // Coordinated: a file still in iCloud Drive is fetched first
        [[[NSFileCoordinator alloc] initWithFilePresenter:nil]
                coordinateReadingItemAtURL:url
                                   options:0
                                     error:&error
                                byAccessor:^(NSURL* readable) {
            copied = [files copyItemAtURL:readable toURL:target error:nil];
        }];
        if (scoped) [url stopAccessingSecurityScopedResource];
        if (!copied) {
            debugOutput << "UltraCanvas iOS: a file another app opened with this one could not be read"
                        << std::endl;
            return {};
        }
        if ([url.path containsString:@"/Documents/Inbox/"]) [files removeItemAtURL:url error:nil];
        const char* path = target.path.fileSystemRepresentation;
        return path ? std::string(path) : std::string();
    }

    void TakeOpenedFiles(NSSet<UIOpenURLContext*>* contexts) {
        std::vector<std::string> paths;
        for (UIOpenURLContext* context in contexts) {
            std::string path = CopyOfOpenedFile(context.URL);
            if (!path.empty()) paths.push_back(std::move(path));
        }
        UltraCanvas::UltraCanvasApplicationBase::DeliverOpenFiles(std::move(paths));
    }
}

@interface UltraCanvasiOSSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property (strong, nonatomic) UIWindow* window;
@end

@implementation UltraCanvasiOSSceneDelegate

- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session
      options:(UISceneConnectionOptions*)connectionOptions {
    if (![scene isKindOfClass:[UIWindowScene class]]) return;
    UIWindowScene* windowScene = (UIWindowScene*)scene;
    // On an iPad the scene is resizable - Split View, Slide Over, Stage
    // Manager and iPadOS 26's windows; the app no longer opts out with the
    // deprecated UIRequiresFullScreen (packaging/Info.plist.in). Every size
    // change reaches the windows as HandleViewResized, so any size works,
    // but none smaller than the smallest iPhone's (320 x 480 points), which
    // every application is already laid out for. An iPhone has no
    // restrictions object, and nothing to restrict.
    if (windowScene.sizeRestrictions) {
        windowScene.sizeRestrictions.minimumSize = CGSizeMake(320, 480);
    }
    self.window = [[UIWindow alloc] initWithWindowScene:windowScene];
    UltraCanvasiOSViewController* controller = [[UltraCanvasiOSViewController alloc] init];
    self.window.rootViewController = controller;
    [self.window makeKeyAndVisible];
    UltraCanvas::SetiOSRootView((__bridge void*)controller.view);

    // The application's main body, once: after this callback has returned
    // (see the head of the file). A scene that connects again later - after
    // the system discarded it - only gets a window; the body runs on.
    static bool started = false;
    if (!started) {
        started = true;
        auto* delegate = (UltraCanvasiOSAppDelegate*)[UIApplication sharedApplication].delegate;
        [delegate performSelector:@selector(runApplication) withObject:nil afterDelay:0];
    }
    // The file the app was started with; it waits for the application.
    TakeOpenedFiles(connectionOptions.URLContexts);
}

- (void)scene:(UIScene*)scene openURLContexts:(NSSet<UIOpenURLContext*>*)URLContexts {
    TakeOpenedFiles(URLContexts);
}

- (void)sceneDidEnterBackground:(UIScene*)scene {
    if (auto* app = App()) app->HandleDidEnterBackground();
}

- (void)sceneWillEnterForeground:(UIScene*)scene {
    if (auto* app = App()) app->HandleWillEnterForeground();
}

- (void)sceneDidBecomeActive:(UIScene*)scene {
    if (auto* app = App()) app->HandleDidBecomeActive();
}

- (void)sceneWillResignActive:(UIScene*)scene {
    if (auto* app = App()) app->HandleWillResignActive();
}

@end

// ===== THE APPLICATION DELEGATE =====

@implementation UltraCanvasiOSAppDelegate

- (BOOL)application:(UIApplication*)application
        didFinishLaunchingWithOptions:(NSDictionary*)launchOptions {
    ExportSandboxEnvironment();
    return YES;
}

// The one scene's configuration, in code: Info.plist only opts into scenes.
// Nameless: a named one is looked up in Info.plist first, and UIKit logs an
// error when it is not there ("contained no UIScene configuration
// dictionary"), though it then uses this one anyway.
- (UISceneConfiguration*)application:(UIApplication*)application
        configurationForConnectingSceneSession:(UISceneSession*)session
                                       options:(UISceneConnectionOptions*)options {
    UISceneConfiguration* configuration =
            [[UISceneConfiguration alloc] initWithName:nil sessionRole:session.role];
    configuration.delegateClass = [UltraCanvasiOSSceneDelegate class];
    return configuration;
}

- (void)runApplication {
    const int status = ultracanvas_app_main(g_argc, g_argv);
    debugOutput << "UltraCanvas iOS: the application's main returned " << status << std::endl;
    // An iOS app does not quit itself; when its main body is over there is
    // nothing left to show.
    std::exit(status);
}

@end

namespace UltraCanvas {

    void* GetiOSContentLayer() {
        UltraCanvasiOSView* view = (__bridge UltraCanvasiOSView*)GetiOSRootView();
        return view ? (__bridge void*)view.contentLayer : nullptr;
    }

    bool GetiOSContentSize(int& width, int& height) {
        UltraCanvasiOSView* view = (__bridge UltraCanvasiOSView*)GetiOSRootView();
        if (!view) return false;
        const CGRect frame = [view contentFrame];
        width = static_cast<int>(std::lround(frame.size.width));
        height = static_cast<int>(std::lround(frame.size.height));
        return width > 0 && height > 0;
    }

    void SetiOSMarginColor(uint8_t red, uint8_t green, uint8_t blue) {
        UltraCanvasiOSView* view = (__bridge UltraCanvasiOSView*)GetiOSRootView();
        if (!view) return;
        view.backgroundColor = [UIColor colorWithRed:red / 255.0 green:green / 255.0
                                                blue:blue / 255.0 alpha:1.0];
        // Rec. 601 luma: below the middle, the status bar's text goes light.
        view.marginIsDark = (red * 299 + green * 587 + blue * 114) / 1000 < 128;
    }

    void SetiOSPointerCursor(int cursor) {
        UltraCanvasiOSView* view = (__bridge UltraCanvasiOSView*)GetiOSRootView();
        if (!view || view.pointerCursor == cursor) return;
        view.pointerCursor = cursor;
        [view.pointerInteraction invalidate];   // asks styleForRegion: again
    }

    void RefreshiOSTextContext() {
        UltraCanvasiOSView* view = (__bridge UltraCanvasiOSView*)GetiOSRootView();
        if (!view) return;
        if (view.wantsKeyboard) [view applyTraits];
        [view refreshContext];
    }

    bool PresentiOSEditMenu() {
        UltraCanvasiOSView* view = (__bridge UltraCanvasiOSView*)GetiOSRootView();
        return view && [view presentEditMenu];
    }

    void MoveiOSEditMenu() {
        UltraCanvasiOSView* view = (__bridge UltraCanvasiOSView*)GetiOSRootView();
        [view.editMenu updateVisibleMenuPositionAnimated:NO];
    }

    void SetiOSKeyboardWanted(bool wanted) {
        UltraCanvasiOSView* view = (__bridge UltraCanvasiOSView*)GetiOSRootView();
        if (!view) return;
        if (view.wantsKeyboard == wanted) {
            // The caret moved to another field: its kind of keyboard.
            if (wanted) [view applyTraits];
            return;
        }
        view.wantsKeyboard = wanted;
        if (wanted) {
            [view applyTraits];   // before the keyboard comes up
            [view becomeFirstResponder];
        } else {
            // A composition still open when editing stops is kept as typed,
            // before the widget loses the caret it would go to.
            [view unmarkText];
            [view.editMenu dismissMenu];
            [view resignFirstResponder];
        }
    }

} // namespace UltraCanvas

int main(int argc, char* argv[]) {
    g_argc = argc;
    g_argv = argv;
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass([UltraCanvasiOSAppDelegate class]));
    }
}
