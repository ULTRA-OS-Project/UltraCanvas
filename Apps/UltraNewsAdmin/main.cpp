// Apps/UltraNewsAdmin/main.cpp
// ULTRA OS News Admin - where the team writes the posts the desktop's ULTRA
// OS News widget shows: written, scheduled, pinned, published and withdrawn.
// The window is ui/NewsAdminWindow.h; the client of the news service (the
// UltraStore portal's /news/v1/admin/) is core/NewsAdminClient.h.
//
// An operator signs in with their account at the UltraStore portal; the
// session is kept in this application's data folder, the user's alone.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/NewsAdminWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#ifndef ULTRANEWSADMIN_VERSION
#error "ULTRANEWSADMIN_VERSION is set by Apps/UltraNewsAdmin/CMakeLists.txt from Docs/UltraNewsAdmin/CHANGELOG.md"
#endif

int main(int argc, char* argv[]) {
    std::string service, signIn;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            std::cout << "ULTRA OS News Admin - write the posts of ULTRA OS News.\n"
                      << "Usage: " << argv[0] << " [--service URL] [--signin-service URL]\n"
                      << "Environment: ULTRANEWS_ADMIN_URL, ULTRANEWS_ADMIN_SIGNIN_URL, ULTRANEWS_ADMIN_TOKEN\n";
            return 0;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "ULTRA OS News Admin " ULTRANEWSADMIN_VERSION "\n";
            return 0;
        }
        if (i + 1 >= argc) continue;
        if (a == "--service") service = argv[++i];
        else if (a == "--signin-service") signIn = argv[++i];
    }

    UltraCanvas::UltraCanvasApplication app;
    if (!app.Initialize("UltraNewsAdmin")) {
        std::cerr << "Failed to initialize UltraCanvas application\n";
        return EXIT_FAILURE;
    }
    app.SetDefaultWindowIcon(UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/appicon/UltraNewsAdmin.png"));

    UltraNewsAdmin::NewsAdminSettings settings = UltraNewsAdmin::NewsAdminSettings::Load().WithEnvironment();
    if (!service.empty()) settings.url = service;
    if (!signIn.empty()) settings.signInUrl = signIn;

    auto window = std::make_unique<UltraNewsAdmin::NewsAdminWindow>(app, settings);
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
