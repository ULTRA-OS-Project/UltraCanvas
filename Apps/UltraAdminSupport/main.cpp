// Apps/UltraAdminSupport/main.cpp
// UltraAdminSupport - where the team of ULTRA OS helps people: what waits for
// a decision, the conversations, a person's page, orders and refunds, reports
// (ui/SupportWindow.h). An operator signs in with their account at the
// UltraStore portal (Server/UltraStorePortal); its roles say which parts open.
// The session is kept in this application's data folder, the user's alone.
//
//   UltraAdminSupport [--store URL]
//
// Author: UltraCanvas Framework / ULTRA OS
#include "ui/SupportWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#ifndef ULTRAADMINSUPPORT_VERSION
#error "ULTRAADMINSUPPORT_VERSION is set by Apps/UltraAdminSupport/CMakeLists.txt from Docs/UltraAdminSupport/CHANGELOG.md"
#endif

int main(int argc, char* argv[]) {
    std::string store = UltraCanvas::GetEnvUtf8("ULTRAADMINSUPPORT_STORE");
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            std::cout << "UltraAdminSupport - where the team helps people.\n"
                      << "Usage: " << argv[0] << " [--store URL]\n"
                      << "  --store  the UltraStore portal (" << UltraAdmin::kDefaultPortalUrl << ")\n"
                      << "Environment: ULTRAADMINSUPPORT_STORE\n";
            return 0;
        }
        if (a == "-v" || a == "--version") {
            std::cout << "UltraAdminSupport " ULTRAADMINSUPPORT_VERSION "\n";
            return 0;
        }
        if (a == "--store" && i + 1 < argc) store = argv[++i];
    }

    UltraCanvas::UltraCanvasSingleInstance instance("org.ultraos.ultraadminsupport", "UltraAdminSupport");
    const auto start = instance.Claim();
    if (start == UltraCanvas::UltraCanvasSingleInstance::Start::HandedOff) return EXIT_SUCCESS;

    // What this window shares with the other applications is in their
    // catalogues: the conversation and the sign-in (UltraAdminShared), the
    // kinds and statuses (UltraFeedback), the dialogs of the triage.
    UltraCanvas::UltraLocalisation::AddSet("UltraAdminShared");
    UltraCanvas::UltraLocalisation::AddSet("UltraFeedback");
    UltraCanvas::UltraLocalisation::AddSet("UltraFeedbackAdmin");
    UltraCanvas::UltraCanvasApplication app;
    if (!app.Initialize("UltraAdminSupport")) {
        std::cerr << "Failed to initialize UltraCanvas application\n";
        return EXIT_FAILURE;
    }
    if (start == UltraCanvas::UltraCanvasSingleInstance::Start::AlreadyRunning)
        return UltraCanvas::UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "UltraAdminSupport");
    app.SetDefaultWindowIcon(UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/appicon/UltraAdminSupport.png"));

    UltraFeedback::AdminSettings settings = UltraFeedback::AdminSettings::Load(UltraFeedback::AdminSettings::DefaultPath("UltraAdminSupport"));
    store = UltraFeedback::FullAddress(store);
    if (!store.empty() && store != settings.signInUrl) {
        // A session is good at the portal it is from, and is sent to no other.
        settings.signInUrl = store;
        settings.token.clear();
    }
    settings.url = UltraAdmin::Portal::FeedbackUrl(settings.signInUrl);

    auto window = std::make_unique<UltraAdminSupport::SupportWindow>(app, settings);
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
