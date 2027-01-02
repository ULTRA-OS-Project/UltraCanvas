# Apps/UltraCanvasStart/ui/UltraCanvasStartWindow.cpp

- **0.8.0** the Framework step warns where the prebuilt SDK is not for this system (a Linux other than Ubuntu 22.04), and Download asks first
- **0.7.2** the checks' scrollbar is the theme's
- **0.7.1** "Newest SDK" offers the newest version that has this machine's archive while the newest of all lacks it (a Mac's, mostly)
- **0.7.0** a dark look: the window, the panes, the stepper, the dialogs and the Tools step's rows take the look in force (UltraCanvasStartTheme.h) and follow a change of it
- **0.6.0** a Theme button in the header: System, Light or Dark for UltraCanvasStart alone
- **0.5.0** the Framework step's "Newest SDK" row: the server's pub/LATEST against the SDK in use, Download <version> for a newer one, the matching UltraCanvasStart linked; Move a project... points an existing project at the SDK in the prefix field
- **0.4.6** Download fetches the SDK from start.ultraos.eu into a chosen folder, checks it against SHA256SUMS and unpacks it there; the download page row is the archive's address
- **0.4.5** the install and build output reach the console in batches, one UI update per 100 ms drain, not one per line
- **0.4.4** Windows without MSYS2: Install sets it up with winget, updates it and installs the missing with its pacman, then finds it again; any stage of the stepper can be clicked; the install and build output as it comes
- **0.4.3** the Tools step: a missing row's switch can be flipped, off leaves that package out of the install
- **0.4.2** the SDK from the UltraOS download page: Download page opens it in the browser, Unpack... unpacks the archive the user fetched
- **0.4.1** None (a local IDE or compiler) first among the AI assistants, in red; it turns the instruction file and the cloud option off
- **0.4.0** step 6, Build: the skeleton compiled from the window (StartBuild), the first prompt and the report after it
- **0.3.1** the Tools step: a row per check with a switch for whether it is there, and what Install will do above them
- **0.3.0** the stepper: five steps, Back / Next, the Guide and the Report as dialogs (the workflow proposal, implemented)
- **0.2.0** UltraMail's look: theme header, cards, Markdown views
- **0.1.0**
