// Apps/MobilePC/MobilePCHostedApps.h
// The applications MobilePC carries: registered with UltraCanvasHostedApps,
// so UltraDesktop's Apps window lists them and starts them in this process.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

namespace MobilePC {

    // Registers every application this build carries (each one only when
    // its sources were compiled in: MOBILEPC_WITH_<APP>).
    void RegisterHostedApps();

    // After the loop has ended, while the application is still there: what
    // the applications' own main()s tear down after app.Run() (UltraFiler's
    // settings dialog, its windows).
    void ShutdownHostedApps();

} // namespace MobilePC
