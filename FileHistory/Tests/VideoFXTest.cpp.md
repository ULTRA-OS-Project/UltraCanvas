# Tests/VideoFXTest.cpp

- **0.19.1** (2027-01-02) VideoFXFrameRecorder's sound track: samples land at their time, a gap is silent, an overlap is left out, the track is as long as the picture
- **0.19.0** (2026-11-03) VideoFX_Rewrap: a file rewrapped, one cut short after its index repaired, one without refused
- **0.18.0** a text overlay's formatting in project files, a host's text renderer (VideoFX_SetTextRenderer / VideoFX_DrawTextOverlays), a program's file around the project
- **0.17.0** VideoFXFrameRecorder: frames pushed with their time land on the file's ticks, BGRA as RGBA, an odd size made even, duplicates dropped
- **0.16.2** a clip re-exported over an old file of the same name has its faces looked for afresh
- **0.16.1** a face only in a clip's last third still places the Fill crop
- **0.16.0** overlay effects (filter text, the export, the preview, project files); blur radii scaled on proxies
- **0.15.0** the Fill crop around a video segment's keepInView
- **0.14.1** a frame that failed to extract reads as black, not a crash; the project tests run on Windows (drive-rooted paths, compared as paths)
- **0.14.0** VideoFX_GetFileFormats: every type it writes written and read back; VideoFX_SetPictureReader: picture types the application reads
- **0.13.0**
