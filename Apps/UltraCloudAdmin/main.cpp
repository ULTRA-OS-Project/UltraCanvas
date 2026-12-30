// Apps/UltraCloudAdmin/main.cpp
// UltraCloud Admin - what ULTRA OS Cloud earns and what it costs, for the
// team. The window is ui/CloudAdminWindow.h; the client of the store's
// figures (the UltraStore portal's /v1/storage/admin/) is
// core/CloudAdminClient.h.
//
// An operator signs in with their account at the UltraStore portal; the
// session is kept in this application's data folder, the user's alone.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/CloudAdminWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasUtils.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#ifndef ULTRACLOUDADMIN_VERSION
#error "ULTRACLOUDADMIN_VERSION is set by Apps/UltraCloudAdmin/CMakeLists.txt from Docs/UltraCloudAdmin/CHANGELOG.md"
#endif

int main(int argc, char* argv[]) {
    std::string service;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            std::cout << "UltraCloud Admin - what the cloud storage earns and what it costs.\n"
                      << "Usage: " << argv[0] << " [--service URL]\n"
                      << "Environment: ULTRACLOUD_ADMIN_URL, ULTRACLOUD_ADMIN_TOKEN\n";
            return 0;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "UltraCloud Admin " ULTRACLOUDADMIN_VERSION "\n";
            return 0;
        }
        if (a == "--service" && i + 1 < argc) service = argv[++i];
    }

    UltraCanvas::UltraCanvasApplication app;
    if (!app.Initialize("UltraCloudAdmin")) {
        std::cerr << "Failed to initialize UltraCanvas application\n";
        return EXIT_FAILURE;
    }
    app.SetDefaultWindowIcon(UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/appicon/UltraCloudAdmin.png"));

    UltraCloudAdmin::CloudAdminSettings settings = UltraCloudAdmin::CloudAdminSettings::Load().WithEnvironment();
    if (!service.empty()) settings.url = service;

    auto window = std::make_unique<UltraCloudAdmin::CloudAdminWindow>(app, settings);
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
