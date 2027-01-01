# UltraCanvas/OS/Linux/UltraCanvasLinuxClipboard.cpp

- **1.3.0** (2026-12-23) GetClipboardImage reads WebP, TIFF and GIF as well, and asks only for what is offered
- **1.2.2** a picture is no answer to a request for text, HTML or a file list: an owner that answers every target with its one flavour (xclip -t image/png) no longer pastes as text
- **1.2.1** the file URI helpers moved to UltraCanvasLinuxUriList (shared with Wayland)
- **1.2.0**
