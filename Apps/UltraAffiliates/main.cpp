// Apps/UltraAffiliates/main.cpp
// UltraAffiliates: the affiliate programme of the ULTRA OS store, for the
// people who take part in it (ui/AffiliateWindow.h). The service is the
// UltraStore portal's (Server/UltraStorePortal, under /v1/affiliates); the
// person signs in with their UltraAccount (Apps/UltraAccount).
//
//   UltraAffiliates [--service URL] [--account URL]
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/AffiliateWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#ifndef ULTRAAFFILIATES_VERSION
#error "ULTRAAFFILIATES_VERSION is set by Apps/UltraAffiliates/CMakeLists.txt from Docs/UltraAffiliates/CHANGELOG.md"
#endif

int main(int argc, char* argv[]) {
    std::string service = UltraCanvas::GetEnvUtf8("ULTRAAFFILIATES_SERVICE");
    std::string account;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            std::cout << "UltraAffiliates - the affiliate programme of the ULTRA OS store.\n"
                      << "Usage: " << argv[0] << " [--service URL] [--account URL]\n"
                      << "  --service  the store (" << UltraAffiliates::kDefaultStoreUrl << ")\n"
                      << "  --account  where you sign in (" << UltraAccount::kDefaultServiceUrl << ")\n";
            return 0;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "UltraAffiliates " ULTRAAFFILIATES_VERSION "\n";
            return 0;
        }
        if (i + 1 >= argc) continue;
        if (a == "--service") service = argv[++i];
        else if (a == "--account") account = argv[++i];
    }
    if (service.empty()) service = UltraAffiliates::kDefaultStoreUrl;
    if (account.empty()) account = UltraAccount::kDefaultServiceUrl;

    UltraCanvas::UltraCanvasSingleInstance instance("org.ultraos.ultraaffiliates", "UltraAffiliates");
    const auto start = instance.Claim();
    if (start == UltraCanvas::UltraCanvasSingleInstance::Start::HandedOff) return EXIT_SUCCESS;

    // What the sign-in answers (UltraAccountCore) is in UltraAccount's own catalogue.
    UltraCanvas::UltraLocalisation::AddSet("UltraAccount");
    UltraCanvas::UltraCanvasApplication app;
    if (!app.Initialize("UltraAffiliates")) {
        std::cerr << "Failed to initialize UltraCanvas application\n";
        return EXIT_FAILURE;
    }
    if (start == UltraCanvas::UltraCanvasSingleInstance::Start::AlreadyRunning) {
        return UltraCanvas::UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "UltraAffiliates");
    }
    app.SetDefaultWindowIcon(UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/appicon/UltraAffiliates.png"));

    auto window = std::make_unique<UltraAffiliates::AffiliateWindow>(app, service, account);
    if (!window->Create()) {
        std::cerr << "Failed to create the main window\n";
        return EXIT_FAILURE;
    }
    window->Show();
    instance.ListenRaise();
    app.Run();
    instance.Close();
    window.reset();
    return EXIT_SUCCESS;
}

#ifdef _WIN32
#include <windows.h>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return main(__argc, __argv);
}
#endif
