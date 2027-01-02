# Apps/UltraViewer/main.cpp

- **1.2.1** (2027-01-02) a signal to quit is answered by the main loop (RequestExitFromSignal); leaving from inside the handler could crash or hang
- **1.2.0** (2026-11-15) a video's Save as: VideoFX's converter is registered with FileLoader (VideoFX_RegisterWithFileLoader) where VideoFX is built
- **1.1.1** the drawing and 3D format plugins are linked and registered: a CDR, XAR, DXF or DWG shows the drawing, not its stored preview
- **1.1.0** one UltraViewer per user: a second start's files are shown in the running viewer, a start without files brings it forward
- **1.0.1**
