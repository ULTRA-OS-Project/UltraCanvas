// Apps/UltraVerify/main.cpp
// UltraVerify: what is proven of a person or an organisation, and the check
// of what somebody else shows (ui/VerifyWindow.h). The service is the
// UltraStore portal's (Server/UltraStorePortal, under /v1/verify); the person
// signs in with their UltraAccount (Apps/UltraAccount).
//
//   UltraVerify [--service URL] [--account URL]
//
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/VerifyWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasThumbnailDiskCache.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#ifndef ULTRAVERIFY_VERSION
#error "ULTRAVERIFY_VERSION is set by Apps/UltraVerify/CMakeLists.txt from Docs/UltraVerify/CHANGELOG.md"
#endif

int main(int argc, char* argv[]) {
    std::string service = UltraCanvas::GetEnvUtf8("ULTRAVERIFY_SERVICE");
    std::string account;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            std::cout << "UltraVerify - prove who you are, once, and check a code somebody shows you.\n"
                      << "Usage: " << argv[0] << " [--service URL] [--account URL]\n"
                      << "  --service  the service (" << UltraVerify::kDefaultServiceUrl << ")\n"
                      << "  --account  where you sign in (" << UltraAccount::kDefaultServiceUrl << ")\n";
            return 0;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "UltraVerify " ULTRAVERIFY_VERSION "\n";
            return 0;
        }
        if (i + 1 >= argc) continue;
        if (a == "--service") service = argv[++i];
        else if (a == "--account") account = argv[++i];
    }
    if (service.empty()) service = UltraVerify::kDefaultServiceUrl;
    if (account.empty()) account = UltraAccount::kDefaultServiceUrl;

    UltraCanvas::UltraCanvasSingleInstance instance("org.ultraos.ultraverify", "UltraVerify");
    const auto start = instance.Claim();
    if (start == UltraCanvas::UltraCanvasSingleInstance::Start::HandedOff) return EXIT_SUCCESS;

    // What the sign-in answers (UltraAccountCore) and what the elements say
    // (AffiliateUi) are in those applications' own catalogues.
    UltraCanvas::UltraLocalisation::AddSet("UltraAccount");
    UltraCanvas::UltraLocalisation::AddSet("UltraAffiliates");
    // A file dialog shows small pictures of what is in a folder and keeps them
    // on the disk. Here somebody opens the picture of their passport: none of
    // it is kept (core/DocumentPicture.h is made with the same care).
    UltraCanvas::ThumbnailDiskCache::SetEnabled(false);
    UltraCanvas::UltraCanvasApplication app;
    if (!app.Initialize("UltraVerify")) {
        std::cerr << "Failed to initialize UltraCanvas application\n";
        return EXIT_FAILURE;
    }
    if (start == UltraCanvas::UltraCanvasSingleInstance::Start::AlreadyRunning) {
        return UltraCanvas::UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "UltraVerify");
    }
    app.SetDefaultWindowIcon(UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/appicon/UltraVerify.png"));

    auto window = std::make_unique<UltraVerify::VerifyWindow>(app, service, account);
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
