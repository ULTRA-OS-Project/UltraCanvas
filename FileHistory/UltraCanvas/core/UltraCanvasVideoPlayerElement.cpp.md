# UltraCanvas/core/UltraCanvasVideoPlayerElement.cpp

- **0.2.4** (2027-01-02) the media dialogs in the person's language, and a file type's pattern in them once
- **0.2.3** (2026-12-31) what the player reports from its own threads reaches the element and its listeners on the UI thread: a media viewer that moved on at a clip's end changed its window and closed the decoder from inside that decoder's own callback
- **0.2.2** the placeholder text is centred in the stage: at a fixed offset only the English sat in the middle
- **0.2.1** the placeholder texts ("Buffering...", "No video loaded") and the open dialog's title and filter names go through Tr
- **0.2.0** full screen: the button at the bar's end, a double click on the picture, the keys of a player that has the whole screen
- **0.1.10** The title-safe guide (VideoPlayerStyle::showSafeArea), dashed over the picture; a Pixels zoom relative to zoomReferenceHeight.
- **0.1.9** The picture is placed by VideoPlayerStyle::videoFit (Contain, Cover, Pixels with zoomPercent) inside videoInset; Cover and Pixels are clipped to the element.
- **0.1.8** A seek or volume drag captures the mouse, so its release arrives even off the player (the scrub stayed on before), and that release is reported as the player's.
- **0.1.7** Loading a source resets the per-file frame state (shown frame, scrub throttle, time readout). The surface previously kept displaying the last frame of the previous file until the new one delivered a frame — which, with a paused still preview, could be never — so switching files in the UltraFiler preview appeared to do nothing.
- **0.1.6** The transport bar is greyed out and non-interactive when no media is loaded — controls draw in VideoPlayerStyle::disabledColor with no seek knob, and OnEvent ignores control clicks/hover in that state.
- **0.1.5** A replay after end-of-stream shows video again: the frame timer is no longer stopped on EOS (Play also re-arms it), so frame uploads resume when playback restarts instead of leaving a frozen surface with audio only.
