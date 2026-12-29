// OS/MacOS/UltraCanvasMacOSLoginItem.mm
// The application itself as the system's login item (UltraCanvasMacOSLoginItem.h):
// SMAppService.mainAppService, macOS 13 and later. In the App Sandbox it is
// the one way to start at sign-in: a sandboxed program's HOME is its
// container, whose Library/LaunchAgents launchd never reads, and a program
// from the Mac App Store may start at sign-in only with the person's say,
// which System Settings > General > Login Items gives. macOS starts the
// bundle as it is, without arguments.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#include "UltraCanvasMacOSLoginItem.h"
#include "UltraLocalisation/UltraLocalisation.h"

#import <Foundation/Foundation.h>
#if __has_include(<ServiceManagement/SMAppService.h>)
#import <ServiceManagement/ServiceManagement.h>
#define UC_HAS_SMAPPSERVICE 1
#endif

namespace UltraCanvas {
namespace MacOSLoginItem {

bool Available() {
#if defined(UC_HAS_SMAPPSERVICE)
    if (@available(macOS 13.0, *)) return true;
#endif
    return false;
}

bool IsEnabled() {
#if defined(UC_HAS_SMAPPSERVICE)
    if (@available(macOS 13.0, *)) {
        @autoreleasepool {
            return [SMAppService mainAppService].status == SMAppServiceStatusEnabled;
        }
    }
#endif
    return false;
}

bool Set(bool enabled, std::string& error) {
#if defined(UC_HAS_SMAPPSERVICE)
    if (@available(macOS 13.0, *)) {
        @autoreleasepool {
            SMAppService* service = [SMAppService mainAppService];
            NSError* failure = nil;
            const BOOL done = enabled ? [service registerAndReturnError:&failure]
                                      : [service unregisterAndReturnError:&failure];
            if (!done && !(enabled == NO && service.status == SMAppServiceStatusNotRegistered)) {
                NSString* reason = failure.localizedDescription ?: @"";
                error = TrF("The startup list could not be changed: {0}", std::string(reason.UTF8String ?: ""));
                return false;
            }
            // Switched off in System Settings before: the person allows it there.
            if (enabled && service.status == SMAppServiceStatusRequiresApproval)
                [SMAppService openSystemSettingsLoginItems];
            return true;
        }
    }
#endif
    (void)enabled;
    error = Tr("This computer cannot start programs when you sign in.");
    return false;
}

} // namespace MacOSLoginItem
} // namespace UltraCanvas
