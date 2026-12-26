// OS/MacOS/UltraCanvasMacOSTrayIcon.mm
// UltraCanvasTrayIcon on macOS: an NSStatusItem in the menu bar. A click on
// it opens its menu, as every menu bar item's does, so the icon's own click
// (onActivate) is never reported here; a program puts its "Open" entry first
// in the menu instead.
//
//   - The picture is the file drawn 18 points high, at twice that in pixels
//     for a Retina display, in its own colours (not a template image).
//   - The menu is built again from the entries whenever they change; each
//     entry's tag is its place in the list, and a choice is reported through
//     one target object of the icon's own.
//   - All of it runs on the main thread, which is the UI thread here, so the
//     choice arrives where the shared core wants it.
//
// Written to be correct with and without ARC, for the reason
// UltraCanvasMacOSVolumeMonitor.mm explains: this directory is in fact built
// with manual retain/release.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasTrayIconBackend.h"
#include "UltraCanvasImage.h"

#import <Cocoa/Cocoa.h>

#if __has_feature(objc_arc)
#define ULTRACANVAS_TRAY_RELEASE(object) ((void)0)
#else
#define ULTRACANVAS_TRAY_RELEASE(object) [(object) release]
#endif

#include <string>
#include <utility>

// Reports a chosen entry (its tag) to the icon's callback.
@interface UCTrayIconMenuTarget : NSObject {
@public
    UltraCanvas::TrayIconBackend::EventCallback* callback;
}
- (void)entryChosen:(NSMenuItem*)sender;
@end

@implementation UCTrayIconMenuTarget
- (void)entryChosen:(NSMenuItem*)sender {
    if (callback && *callback) (*callback)(static_cast<int>([sender tag]));
}
@end

namespace UltraCanvas {
namespace TrayIconBackend {

struct Native {
    Description description;
    EventCallback onEvent;
    NSStatusItem* item = nil;
    UCTrayIconMenuTarget* target = nil;
};

namespace {

    constexpr CGFloat kPoints = 18.0;

    NSImage* PictureOf(const std::string& iconFile) {
        if (iconFile.empty()) return nil;
        auto image = UCImageRaster::Load(iconFile, false);
        if (!image || !image->IsValid()) return nil;
        const int pixels = static_cast<int>(kPoints * 2);
        auto pixmap = image->GetPixmap(pixels, pixels);
        if (!pixmap || !pixmap->IsValid()) return nil;
        const int width = pixmap->GetWidth();
        const int height = pixmap->GetHeight();
        uint32_t* data = pixmap->GetPixelData();
        if (!data || width <= 0 || height <= 0) return nil;
        NSImage* picture = nil;
        CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
        CGContextRef context = CGBitmapContextCreate(data, width, height, 8, width * 4, colorSpace,
                                                     kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host);
        if (context) {
            CGImageRef cgImage = CGBitmapContextCreateImage(context);
            if (cgImage) {
                const CGFloat aspect = static_cast<CGFloat>(width) / static_cast<CGFloat>(height);
                picture = [[NSImage alloc] initWithCGImage:cgImage size:NSMakeSize(kPoints * aspect, kPoints)];
                CGImageRelease(cgImage);
            }
            CGContextRelease(context);
        }
        CGColorSpaceRelease(colorSpace);
        return picture;   // owned by the caller
    }

    NSString* Text(const std::string& text) {
        NSString* string = [NSString stringWithUTF8String:text.c_str()];
        return string ? string : @"";
    }

    void ApplyPicture(Native* native) {
        NSImage* picture = PictureOf(native->description.iconFile);
        NSStatusBarButton* button = [native->item button];
        if (picture) {
            [button setImage:picture];
            [button setTitle:@""];
            ULTRACANVAS_TRAY_RELEASE(picture);
        } else {
            // No picture to draw: the program's name, as a menu bar item may be.
            [button setImage:nil];
            [button setTitle:Text(native->description.id)];
        }
    }

    void ApplyMenu(Native* native) {
        NSMenu* menu = [[NSMenu alloc] initWithTitle:@""];
        [menu setAutoenablesItems:NO];
        for (size_t i = 0; i < native->description.menu.size(); ++i) {
            const MenuLine& line = native->description.menu[i];
            if (line.separator) {
                [menu addItem:[NSMenuItem separatorItem]];
                continue;
            }
            NSMenuItem* entry = [[NSMenuItem alloc] initWithTitle:Text(line.label)
                                                           action:@selector(entryChosen:)
                                                    keyEquivalent:@""];
            [entry setTarget:native->target];
            [entry setTag:static_cast<NSInteger>(i)];
            [entry setEnabled:line.enabled ? YES : NO];
            if (line.checkable) [entry setState:line.checked ? NSControlStateValueOn : NSControlStateValueOff];
            [menu addItem:entry];
            ULTRACANVAS_TRAY_RELEASE(entry);
        }
        [native->item setMenu:menu];
        ULTRACANVAS_TRAY_RELEASE(menu);
    }

} // namespace

Native* Create(const Description& description, EventCallback onEvent, std::string& error) {
    if (![NSThread isMainThread]) {
        error = "The menu bar icon must be shown from the main thread.";
        return nullptr;
    }
    @autoreleasepool {
        auto* native = new Native();
        native->description = description;
        native->onEvent = std::move(onEvent);
        NSStatusItem* item = [[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength];
        if (!item) {
            error = "The menu bar did not take the icon.";
            delete native;
            return nullptr;
        }
#if !__has_feature(objc_arc)
        [item retain];
#endif
        native->item = item;
        native->target = [[UCTrayIconMenuTarget alloc] init];
        native->target->callback = &native->onEvent;
        [[item button] setToolTip:Text(description.tooltip)];
        ApplyPicture(native);
        ApplyMenu(native);
        return native;
    }
}

void Update(Native* native, const Description& description, bool iconChanged) {
    if (!native) return;
    @autoreleasepool {
        native->description = description;
        [[native->item button] setToolTip:Text(description.tooltip)];
        if (iconChanged) ApplyPicture(native);
        ApplyMenu(native);
    }
}

void Destroy(Native* native) {
    if (!native) return;
    @autoreleasepool {
        native->onEvent = nullptr;
        if (native->target) native->target->callback = nullptr;
        if (native->item) {
            [native->item setMenu:nil];
            [[NSStatusBar systemStatusBar] removeStatusItem:native->item];
            ULTRACANVAS_TRAY_RELEASE(native->item);
            native->item = nil;
        }
        ULTRACANVAS_TRAY_RELEASE(native->target);
        native->target = nil;
    }
    delete native;
}

bool Available(std::string& reason) {
    reason.clear();
    return true;
}

} // namespace TrayIconBackend
} // namespace UltraCanvas
