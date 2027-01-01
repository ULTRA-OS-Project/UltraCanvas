// Apps/UltraFeedbackAdmin/main.cpp
// UltraFeedback Admin - the team's side of UltraFeedback: what came in
// triaged, answered and merged, the numbers, and the list of apps and
// libraries the form offers. The window is ui/AdminWindow.h; the client of
// the feedback service is UltraFeedbackCore (Apps/UltraFeedback/core).
//
// An operator signs in with their account at the UltraStore portal; the
// session is kept in this application's data folder, the user's alone.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/AdminWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#ifndef ULTRAFEEDBACKADMIN_VERSION
#error "ULTRAFEEDBACKADMIN_VERSION is set by Apps/UltraFeedbackAdmin/CMakeLists.txt from Docs/UltraFeedbackAdmin/CHANGELOG.md"
#endif

int main(int argc, char* argv[]) {
    std::string service, signIn;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            std::cout << "UltraFeedback Admin - the team's side of UltraFeedback.\n"
                      << "Usage: " << argv[0] << " [--service URL] [--signin-service URL]\n"
                      << "Environment: ULTRAFEEDBACK_ADMIN_URL, ULTRAFEEDBACK_ADMIN_SIGNIN_URL, ULTRAFEEDBACK_ADMIN_TOKEN\n";
            return 0;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "UltraFeedback Admin " ULTRAFEEDBACKADMIN_VERSION "\n";
            return 0;
        }
        if (i + 1 >= argc) continue;
        if (a == "--service") service = argv[++i];
        else if (a == "--signin-service") signIn = argv[++i];
    }

    // The kinds, statuses and field names this window shares with
    // UltraFeedback (FeedbackUi.cpp, FeedbackFiles.cpp) are in that
    // application's catalogue: read as a set of this one's, so they are
    // translated here too.
    UltraCanvas::UltraLocalisation::AddSet("UltraFeedback");
    // And those it shares with UltraAdminSupport.
    UltraCanvas::UltraLocalisation::AddSet("UltraAdminShared");
    UltraCanvas::UltraCanvasApplication app;
    if (!app.Initialize("UltraFeedbackAdmin")) {
        std::cerr << "Failed to initialize UltraCanvas application\n";
        return EXIT_FAILURE;
    }
    app.SetDefaultWindowIcon(UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/appicon/UltraFeedbackAdmin.png"));

    UltraFeedback::AdminSettings settings = UltraFeedback::AdminSettings::Load().WithEnvironment();
    if (!service.empty()) settings.url = service;
    if (!signIn.empty()) settings.signInUrl = signIn;

    auto window = std::make_unique<UltraFeedback::AdminWindow>(app, settings);
    if (!window->Create()) {
        std::cerr << "Failed to create the main window\n";
        return EXIT_FAILURE;
    }
    window->Show();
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
