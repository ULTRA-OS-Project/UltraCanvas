- **A damaged MP4 says how it is damaged, and one that can be put right is
  repaired.** An MP4 / MOV that no player would open, such as a download that
  stopped early, used to show "No picture track was found in the file's
  header" and "No sound track" in the media viewer's Details. That read as if
  the clip were empty. The real cause is nearly always a missing or unreachable
  movie header (the `moov` box, the index of every frame).
  - `ReadVideoFileInfo` lists an MP4's top-level boxes (`VideoFileInfo::boxes`)
    and sets `damage` (`VideoFileDamage`): `CutShort` (a box runs past the end
    of the file, with `missingBytes`), `UnfinishedRecording` (an mdat sized 0
    and no moov), `NoMovieHeader`, or `MovieHeaderUnreachable`. That last one
    is a moov behind a box of the wrong size, found by a bounded search of the
    file's last 32 MB and first 8 MB and read, so its tracks are listed.
    `DescribeVideoFileDamage` says what happened and what to do in plain
    words. `RepairVideoFileStructure` corrects the hiding box's size in a copy
    with plain file I/O, and no byte of picture or sound moves.
  - `UltraCanvasFileLoader::RepairVideoFile` / `CanRepairVideoFile` write a
    repaired copy beside the target, then move it in place. They first try the
    in-place size fix. Where the moov is there but the data is cut short or
    the sample table is broken, they fall back to the type's new
    `MediaCodecRegistration::rewrapVideo`.
  - VideoFX: `VideoFX_Rewrap` copies every readable packet into a new file
    with nothing re-encoded. It drops corrupt packets, generates missing
    timestamps, skips one that runs backwards, and writes an MP4's index at the
    front. `VideoFX_RegisterWithFileLoader()` registers it as the rewrapper of
    every type it writes (`VideoFX_RewrapVideoFile`).
  - Media viewer: a damaged video shows *DAMAGED: <what>* on the info bar. The
    Details open with a *File structure* section listing the damage, the movie
    header's place, the missing bytes, whether Repair can help, the boxes, and
    the explanation. A file with no moov lists no Video / Audio sections.
    Where a repair can help, a *Repair* button appears in the info bar and the
    toolbar (`tools.repair`). `RepairVideo()` asks for the copy's name
    (`<name> (repaired).mp4` beside the original, which is kept) and writes it
    on the Save as job's thread behind its progress window with Cancel.
