- **A video that will not play says why, and Repair writes a copy that does.**
  A damaged MP4 or MOV now shows *DAMAGED: cut short* (or *no movie header*,
  *unfinished recording*, *index out of reach*) in the preview's info bar.
  Before, it showed only "no audio". The Details pane explains what happened
  under *File structure*: how many bytes are missing, the file's boxes, and
  what to do, for example "a download or a copy stopped early, so download it
  again in full".
  - Where the damage leaves something to work from, a *Repair* button writes
    `<name> (repaired).mp4` beside the original, which is kept. A movie
    header hidden behind a box of the wrong size is fixed in place. A file cut
    short after its movie header is rewrapped by FFmpeg, keeping what arrived.
  - UltraFiler now links VideoFX, so that FFmpeg is built in: no `ffmpeg`
    program has to be installed or on the PATH. A video also gets *Save as* in
    every type VideoFX writes, as in UltraViewer.
  - A file with no movie header at all gets no button. No tool can rebuild an
    index that is not in the file, and the Details say so.
