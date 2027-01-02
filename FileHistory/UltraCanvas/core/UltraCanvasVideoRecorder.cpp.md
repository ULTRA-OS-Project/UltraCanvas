# UltraCanvas/core/UltraCanvasVideoRecorder.cpp

- **0.2.2** (2026-12-31) a camera that fails while it opens is reported once, by Open on its caller's thread; the backend's thread reported it as well, meanwhile.
- **0.2.1** a recorder destroyed with its camera open closes it first, so a frame callback that asks the recorder something meanwhile gets an answer instead of ending the program.
- **0.2.0** the light and the zoom of the open camera; a session reopened for a recording keeps them.
- **0.1.2** the state and the last error may be written from the backend's thread and the caller's at the same time, as when a camera fails to open.
- **0.1.1** Start() reopens the capture session when the chosen output path differs from the one the session was built with, so recording a file after a path-less preview no longer reuses a stale pipeline (0-byte output / hang on Stop()).
