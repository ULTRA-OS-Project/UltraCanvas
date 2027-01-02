- **Scanners: a feeder is read to its last page, and a scan that stops says
  why.** No application had scanned with IODeviceManager yet; reading and testing
  it found faults that real devices would have hit.
  - SANE: a duplex sheet lost its back, and some scanners began each page at the
    next sheet, because the run was ended after every page.
  - SANE: what drivers call their modes is known now ("24bit Color", "True Gray").
    Such a scanner stayed in its default mode, and the page was described as
    colour. A setting the driver refuses is an error.
  - SANE: with no area set the whole glass is scanned, not the driver's default or
    the area of the scan before.
  - eSCL: a scanner that answers "not yet" (HTTP 503) is asked again instead of
    given up, stopping reaches a page that is being fetched, and the job is closed
    when a run ends.
  - New: `GetLastScanProblem()` (empty feeder, jam, open cover, two sheets at once,
    busy); brightness, contrast and threshold; the largest area of each source
    (`MaxAreaFor`); the scanner's own JPEG (`ScannedImage::encoded`);
    `ScannedImageToPixmap` / `ScannedImageToPixelFX`.
  - On Linux a network scanner that SANE and eSCL both find is listed once
    (`IODeviceManager::SetDuplicateFilter`).
- **PixelFX straightens a page.** `Resample::FindAngle` returned 0 and `Deskew` did
  nothing. `PixelFX::Page` finds how far a page is turned - and says when it cannot
  tell, as with a photo -, turns it back, and finds the sheet, receipt or photo on
  a plain background and cuts it out.
- **Text recognition prepares a page, as `OCRConfig::preprocess` said it did.**
  Nothing read the setting. A page that lies askew is straightened, a shadow evened
  out and specks removed, each only where it is found; a clean page is read exactly
  as before. Boxes are in the picture passed in, and
  `OCRLine::baselineAngleDeg` is filled.
- **`UCRasterDocument` keeps a file's resolution and ICC profile** from opening to
  saving, in pictures and in `*.ucraster` (`GetDpiX`, `GetDpiY`, `SetDpi`,
  `GetColourProfile`).
