// Apps/UltraFeedback/main.cpp
// UltraFeedback: tell the ULTRA OS Project what goes wrong, what is missing,
// what should exist and what you need programmed - and read what others said
// (ui/FeedbackWindow.h). The service is the UltraStore portal's
// (Server/UltraStorePortal, under /feedback/); the person
// signs in with UltraAccount (Apps/UltraAccount).
//
//   UltraFeedback [--service URL] [--kind error|feature|proposal|inquiry|help]
//                 [--product app.<name>|lib.<name>|other] [--app-version X]
//                 [--about account|storage|order:<number>|app:<id>|decision:<what>:<id>]
//
// With --kind, --product or --about the form opens at once, filled in that
// far: what another application's "Report a problem" and "Get help" start.
// --about alone makes it a question to the team; a caller gives no --kind
// beside it, so that a version from before questions, which skips --about,
// opens its window and not the form of a public report.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/FeedbackWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasNotificationActivation.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#ifndef ULTRAFEEDBACK_VERSION
#error "ULTRAFEEDBACK_VERSION is set by Apps/UltraFeedback/CMakeLists.txt from Docs/UltraFeedback/CHANGELOG.md"
#endif

int main(int argc, char* argv[]) {
    std::string service = UltraCanvas::GetEnvUtf8("ULTRAFEEDBACK_SERVICE");
    UltraFeedback::NewItemPreset preset;
    bool openForm = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            std::cout << "UltraFeedback - error reports, feature wishes, proposals and programming inquiries for ULTRA OS.\n"
                      << "Usage: " << argv[0] << " [--service URL] [--kind error|feature|proposal|inquiry|help]\n"
                      << "       [--product app.<name>|lib.<name>|other] [--app-version X]\n"
                      << "       [--about account|storage|order:<number>|app:<id>|decision:<what>:<id>]\n";
            return 0;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "UltraFeedback " ULTRAFEEDBACK_VERSION "\n";
            return 0;
        }
        if (UltraCanvas::IsNotificationActivationArgument(a)) continue;   // a click on one of its notifications started it
        if (i + 1 >= argc) continue;
        if (a == "--service") service = argv[++i];
        else if (a == "--kind") { preset.kind = argv[++i]; openForm = true; }
        else if (a == "--about") { preset.about = argv[++i]; openForm = true; }
        else if (a == "--product") { preset.product = argv[++i]; openForm = true; }
        else if (a == "--app-version") preset.appVersion = argv[++i];
    }
    if (preset.kind == "help" || !preset.about.empty()) preset.kind = UltraFeedback::kHelp;
    if (service.empty()) service = UltraFeedback::kDefaultServiceUrl;

    UltraCanvas::UltraCanvasApplication app;
    if (!app.Initialize("UltraFeedback")) {
        std::cerr << "Failed to initialize UltraCanvas application\n";
        return EXIT_FAILURE;
    }
    app.SetDefaultWindowIcon(UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/appicon/UltraFeedback.png"));

    auto window = std::make_unique<UltraFeedback::FeedbackWindow>(app, service);
    if (!window->Create()) {
        std::cerr << "Failed to create the main window\n";
        return EXIT_FAILURE;
    }
    window->Show();
    if (openForm) window->OpenForm(preset);
    app.Run();
    window.reset();
    return EXIT_SUCCESS;
}

#ifdef _WIN32
#include <windows.h>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return main(__argc, __argv);
}
#endif
