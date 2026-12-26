// OS/MacOS/UltraCanvasMacOSOpenURL.mm
// OpenURL's half in the macOS App Sandbox (UltraCanvasUtils.h): the address
// goes to NSWorkspace, which opens it in the program the system has for it -
// the browser, the mail program. A program from the Mac App Store starts no
// program of its own, so the /usr/bin/open OpenURL starts everywhere else on
// macOS is not for it.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#include "UltraCanvasUtils.h"
#include "UltraCanvasDebug.h"

#import <AppKit/AppKit.h>

namespace UltraCanvas {

void OpenURLMacOS(const std::string& url) {
    @autoreleasepool {
        NSString* text = [NSString stringWithUTF8String:url.c_str()];
        if (!text) {
            debugOutput << "UltraCanvas: OpenURL: the address is not UTF-8" << std::endl;
            return;
        }
        NSURL* address = [NSURL URLWithString:text];
        if (!address) {
            // An address with a space or a letter beyond ASCII in it, which
            // NSURL takes only percent-encoded before macOS 14. '%' and '#'
            // stay: what is encoded already, and the fragment.
            NSMutableCharacterSet* keep = [NSMutableCharacterSet characterSetWithCharactersInString:@"%#"];
            [keep formUnionWithCharacterSet:[NSCharacterSet URLFragmentAllowedCharacterSet]];
            NSString* encoded = [text stringByAddingPercentEncodingWithAllowedCharacters:keep];
            if (encoded) address = [NSURL URLWithString:encoded];
        }
        if (!address || address.scheme.length == 0) {
            debugOutput << "UltraCanvas: OpenURL: macOS does not read it as an address" << std::endl;
            return;
        }
        if (![[NSWorkspace sharedWorkspace] openURL:address])
            debugOutput << "UltraCanvas: OpenURL: macOS has no program to open the address" << std::endl;
    }
}

} // namespace UltraCanvas
