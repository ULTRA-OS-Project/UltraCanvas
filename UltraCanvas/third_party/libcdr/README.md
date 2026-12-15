# libcdr (vendored, patched)

CorelDRAW (`.cdr`, `.cmx`) parser from The Document Liberation Project — the
same engine LibreOffice uses — carried here so UltraCanvas can fix what it
gets wrong instead of working around it.

- **Upstream:** https://git.libreoffice.org/libcdr (GitHub mirror
  `LibreOffice/libcdr`)
- **Base:** commit `4401de4df11e68ba84dd0e594dcfa6daf7ef9ffa` (2026-09-25),
  newer than the last release (0.1.7)
- **License:** MPL 2.0 (`COPYING.MPL`); contributors in `AUTHORS`. The
  modified files stay available in source form right here, which is what the
  MPL asks of a modified copy.
- **Layout:** `inc/libcdr/` = upstream `inc/libcdr/`, `src/` = upstream
  `src/lib/`. The autotools files and the command-line converters are not
  carried.
- **Built by:** `UltraCanvas/Plugins/Vector/CDR/CMakeLists.txt` as the static
  library `ultracanvas_libcdr`, when librevenge, lcms2, ICU, zlib and the
  Boost headers are present; otherwise the CDR plugin falls back to the
  system libcdr.

## UltraCanvas patches

The full diff against the base commit is `ultracanvas.patch`; every changed
place is marked `UltraCanvas:` in the source. The first two fixes were found
on `media/vector/CDR/detailed.cdr`, where CorelDRAW's own preview shows four
business cards and libcdr (and LibreOffice) showed an empty white sheet; the
third makes that file open three times as fast. The fourth and the fifth
were found by the fuzzer (`Tests/Fuzz/CDRReaderFuzz.cpp`).

1. **Bitmap transparency** (`CDRParser::readBmp`,
   `CDRStylesCollector::collectBmpAlpha`, `CDRContentCollector::_bitmapMimeType`).
   CorelDRAW stores a transparent bitmap as its colour image followed by an
   8-bit alpha mask — an image record of its own with colour model 99, rows
   bottom-up like the colour data. libcdr read the colour image only, so
   drop shadows became solid black boxes and cut-out overlays opaque sheets
   covering everything under them. The mask is now read and the bitmap
   re-encoded as RGBA PNG (zlib, already a dependency); images with an
   opaque mask stay BMP. The output's MIME type follows the bytes.
2. **PowerClip** (`CDRParser::readLoda` argument `0x1f45`,
   `CDRContentCollector::collectPowerClip` / `_addPowerClipContent`,
   `CDRParserState::m_vectBoxes`). An object with this argument is a
   PowerClip frame; the argument's first word names the `vect` holding the
   artwork clipped into it. libcdr parsed that vect but never drew it, so
   all PowerClipped artwork went missing (the sample's leaves, waves and
   the shield's gloss). The frame is now followed by an image of MIME type
   `image/svg+xml` over the contents' box: a small SVG whose `clipPath` is
   the frame's outline, around the vect's own SVG — clipped exactly as
   CorelDRAW draws it, for any SVG consumer.
3. **Bitmap colour conversion cached** (`CDRParserState::getBMPColor`,
   `m_bmpColorCache`). Every pixel of an embedded bitmap was converted
   through one lcms `cmsDoTransform` call - about 70% of the time
   `detailed.cdr` (six bitmaps) took to parse. The result depends only on
   the colour model, the value and the transforms, so it is kept: the last
   colour for runs of equal pixels, a hash map for the rest, emptied when
   `setColorTransform` installs new transforms and at a million entries.
   The output is byte for byte the same (the SVG export of all three
   samples compared with the cache off); the parse of `detailed.cdr` went
   from 2.3 s to 0.7 s in a debug build.
4. **A bitmap whose data cannot cover its size** (`CDRStylesCollector::collectBmp`).
   The conversion loops over every pixel the header claims, whether the
   file holds data for it or not, so an 840-byte file claiming a huge bitmap
   took a second to read (over ten under the sanitizers;
   `Tests/Fuzz/CDRReaderFuzz.cpp` found it). A bitmap whose data is smaller
   than one bit a pixel is now skipped; no colour model stores less, so a
   real file never is. Not yet in `upstream/`.
5. **A path's points bounded by its record** (`CDRParser::readLoda`,
   `_remainingInRecord`, `m_recordEnd`; used by `readLineAndCurve`,
   `readPath`, `readBitmap` and `readPolygonCoords`). A point count was
   limited by what was left of the whole stream. From X6 on an object record
   is a 16-byte reference into one stream shared by all objects, so in a
   damaged file a path took everything up to the end of that stream as its
   points, and so did every record after it: `dubai-atlantis.cdr` (98 KB)
   with two bytes changed gave dozens of paths of some 75,000 points each
   and took a minute and a half, nearly all of it writing those paths out.
   `readLoda` knows where its record ends and now keeps that while the
   record's arguments are read; the point counts are limited to it. The
   damaged file parses in 0.05 s, and the SVG export of all three samples is
   byte for byte what it was. Readers called from outside `readLoda` (the
   WLD path) keep the stream as their limit.

## Offering the patches upstream

`upstream/` holds the fixes as `git format-patch` files against the base
commit, one per fix. They contain the same code as `ultracanvas.patch`, but
with upstream-style commit messages and without the `UltraCanvas:` markers:

- `0001-read-the-alpha-mask-stored-after-a-transparent-bitma.patch`: bitmap
  transparency.
- `0002-draw-the-contents-of-PowerClip-frames.patch`: PowerClip. It builds
  on 0001.
- `0003-cache-the-colour-conversion-of-bitmap-pixels.patch`: the colour
  cache. It builds on 0002 (it touches the same header) but does not depend
  on it otherwise.
- `0004-limit-a-path-s-point-count-by-its-loda-record.patch`: the point
  bound. It builds on 0003 (the same files) but does not depend on it
  otherwise.

They apply in order with `git am` on commit `4401de4`, and each step
compiles on its own. They are authored as "Claude"; the person submitting takes authorship.

libcdr takes changes through LibreOffice's Gerrit, not GitHub pull requests.
To submit:

1. Set up Gerrit for `libcdr`
   (https://wiki.documentfoundation.org/Development/gerrit/setup) and send the
   license statement to the LibreOffice developer list, once.
2. Run `git clone https://git.libreoffice.org/libcdr`, then `cd libcdr`.
3. Install the Change-Id hook from the Gerrit setup page.
4. Run `git am /path/to/upstream/*.patch`. Then run
   `git rebase -x "git commit --amend --no-edit --reset-author" origin/master`
   to take authorship and add the Change-Ids.
5. Run `git push origin HEAD:refs/for/master`.

Attach `media/vector/CDR/detailed.cdr` to the review if its licence allows,
or describe the case: CorelDRAW's preview shows four business cards, but
libcdr's SVG output is an empty white sheet.

When upstream merges the patches, move the base commit forward and drop
`ultracanvas.patch` and the `UltraCanvas:` markers.
