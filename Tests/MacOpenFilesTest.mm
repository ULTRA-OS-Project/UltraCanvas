// Tests/MacOpenFilesTest.mm
// macOS: files from Finder and the Dock reach an application through its
// NSApplicationDelegate (application:openURLs:), and only files: they arrive
// in the handler of UltraCanvasApplicationBase::SetOpenFilesHandler with the
// event loop running, an address does not. And what is on the command line
// stays the application's own: AppKit, which takes unknown arguments for
// files to open, hands over none (NSTreatUnknownArgumentsAsOpen).
//
// The test starts itself once more with a file on the command line. It opens
// a window, so it needs the desktop session a macOS runner has.
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasWindow.h"

#import <Cocoa/Cocoa.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

static int failures = 0;

static void Check(bool good, const std::string& what) {
    std::printf("  %s  %s\n", good ? "PASS" : "FAIL", what.c_str());
    std::fflush(stdout);
    if (!good) ++failures;
}

// A file name in one spelling: the file system may return an umlaut in two
// characters.
static std::string Composed(const std::string& path) {
    NSString* text = [NSString stringWithUTF8String:path.c_str()];
    return text ? std::string(text.precomposedStringWithCanonicalMapping.UTF8String) : std::string();
}

int main(int argc, char* argv[]) {
    @autoreleasepool {
        const fs::path root = fs::temp_directory_path() / "ultracanvas-macopenfiles-test";
        std::error_code ec;
        fs::create_directories(root, ec);
        const std::string dropped = PathToUtf8(root / PathFromUtf8("Übersicht 1.txt"));
        const std::string argument = PathToUtf8(root / "argument.txt");
        std::ofstream(PathFromUtf8(dropped)) << "dropped";
        std::ofstream(PathFromUtf8(argument)) << "argument";

        if (argc < 2) {
            // Once more, with a file on the command line
            NSTask* again = [[NSTask alloc] init];
            again.executableURL = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[0]]];
            again.arguments = @[ [NSString stringWithUTF8String:argument.c_str()] ];
            NSError* error = nil;
            if (![again launchAndReturnError:&error]) {
                std::printf("  FAIL  the test could not start itself: %s\n", error.localizedDescription.UTF8String);
                return 1;
            }
            [again waitUntilExit];
            fs::remove_all(root, ec);
            return again.terminationStatus;
        }

        UltraCanvasApplication app;
        if (!app.Initialize("MacOpenFilesTest")) {
            std::printf("  FAIL  no application\n");
            return 1;
        }
        std::vector<std::string> opened;
        app.SetOpenFilesHandler([&](const std::vector<std::string>& paths) {
            opened.insert(opened.end(), paths.begin(), paths.end());
        });
        WindowConfig config;
        config.title = "MacOpenFilesTest";
        config.width = 320;
        config.height = 200;
        auto window = CreateWindow(config);
        window->Show();

        app.StartTimer(1500, false, [&](TimerId) {
            Check(opened.empty(), "a file on the command line is not handed over as well");
            opened.clear();
            id<NSApplicationDelegate> delegate = NSApp.delegate;
            const bool takes = [delegate respondsToSelector:@selector(application:openURLs:)];
            Check(takes, "the application takes files from Finder and the Dock");
            if (!takes) return;
            [delegate application:NSApp openURLs:@[
                [NSURL URLWithString:@"https://www.ultraos.eu/"],
                [NSURL fileURLWithPath:[NSString stringWithUTF8String:dropped.c_str()]]
            ]];
        });
        app.StartTimer(3000, false, [&](TimerId) {
            Check(opened.size() == 1 && Composed(opened.front()) == Composed(dropped),
                  "the file arrives, the address does not" +
                          (opened.empty() ? std::string() : " -> \"" + opened.front() + "\""));
            app.RequestExit();
        });
        app.Run();
        std::printf(failures ? "%d check(s) failed\n" : "all checks passed\n", failures);
        return failures ? 1 : 0;
    }
}
