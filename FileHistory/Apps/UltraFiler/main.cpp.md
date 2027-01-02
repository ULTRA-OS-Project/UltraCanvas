# Apps/UltraFiler/main.cpp

- **0.18.1** (2027-01-02) a signal to quit is answered by the main loop (RequestExitFromSignal); leaving from inside the handler could crash or hang
- **0.18.0** (2026-12-24) a file opens its folder with the file selected
- **0.17.0** several folders on the command line open in a tab each (UltraFiler.desktop's %F)
- **0.16.0** iOS: the body is ultracanvas_app_main, called by the framework's main() once UIKit has launched (OS/iOS/UltraCanvasiOSMain.mm)
- **0.15.0** VideoFX registered with FileLoader where it is built: the preview's Repair of a damaged MP4 / MOV and a video's Save as, on FFmpeg
- **0.14.0** --ram-disc: the RAM disc is shown, or the New RAM disc dialog when there is none - also handed to a running copy
- **0.13.0** one UltraFiler per user: a second start's folder opens in a new tab of the running copy; the elevated helper never claims
- **0.12.1**
