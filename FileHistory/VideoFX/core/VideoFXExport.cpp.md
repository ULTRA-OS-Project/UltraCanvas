# VideoFX/core/VideoFXExport.cpp

- **0.18.0** (2026-10-16) VideoFX_Export and VideoFXPreview::Open draw the text overlays the host renders first
- **0.16.2** the face cache keyed by the file's size and write time too: a clip re-exported under the same name is looked at afresh
- **0.16.1** a clip's faces from three frames of its range, the union kept; a photo scaled to RGBA no longer overruns its buffer (kSwsSlack)
- **0.16.0** an image or video overlay's effects, its alpha kept round them
- **0.15.1** encoders through FindEncoderByName; none opened as experimental
- **0.15.0** a video segment's keepInView / keepFacesInView place the Fill crop
- **0.14.1** every frame reaches a filter graph through FeedBufferSource (FFmpeg 9 refuses frames past a trim)
- **0.14.0** VideoFX_GetFileFormats: the containers and pictures this build reads (the host's picture types too), and the ones an export writes
- **0.13.0**
