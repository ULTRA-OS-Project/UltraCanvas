# UltraScanner — a scanning application for ULTRA OS (Investigation and Proposal)

**Date:** 2027-01-02
**Status:** Step 1 of §8 is done (2027-01-02); the application itself is not
begun. Decisions 1 and 2 of §9 are made, 3 is open
**Scope:** a new application, `Apps/UltraScanner`, that scans pages with the
devices IODeviceManager finds, puts them in order, cleans them up, and saves
them as PDF, pictures or text. Editing a page's picture is UltraPaint's job.

What is said here about the repository was read in the tree on this date
(`main` at `a33bf618`), before step 1: §3.2, §4 and §5.3 describe what was found
then, and say so where it has been repaired since. What is said about other programs comes from the
sources named in §3; what could not be checked from this environment is marked
**[unverified]**. Nothing here, step 1 included, was tried on a physical scanner.

---

## 1. Recommendation

**Build UltraScanner as a document scanner first: scan, arrange, correct, save
as a searchable PDF. Keep only page-level corrections in it (rotate, crop,
straighten, brightness) and hand every pixel-level edit to UltraPaint, which
opens the page and gives it back when it is saved.**

| Decision | Reason |
|---|---|
| Documents before photos and film | Every comparable program starts there, and it is what office multifunction devices do. Film scanning needs hardware features (infrared, multi-exposure) no backend exposes (§3.3) |
| UltraPaint runs as its own program, on one page file at a time | It works today (UltraSnip, UltraClipboard, ChatCube, UltraFiler all do it), and UltraPaint opens several pages as tabs of one window (§5) |
| Repair the scanner layer before the window is drawn | No application has scanned with it yet: DeviceExplorer only lists devices. Reading the code found four faults that real devices will hit (§4.2) |
| Windows and macOS USB scanners before the first public release | Today those two systems see network scanners only. Most people with a USB scanner would open the program and find an empty list (§4.1) |
| Put the reusable parts into the framework | Straightening, page detection, PDF text layer and the scan dialog are needed by other applications too (§7) |

---

## 2. What the application does

One window, three areas:

```
┌──────────────────────────────────────────────────────────────────────┐
│ [Scan ▾] [Add pages] [Stop]   Profile: Documents, duplex ▾    Save ▾ │
├───────────┬──────────────────────────────────────┬───────────────────┤
│ Pages     │                                      │ Scanner           │
│ ┌───┐ 1   │                                      │  Brother …      ▾ │
│ └───┘     │                                      │  Feeder, duplex   │
│ ┌───┐ 2   │          the page, zoomable          │  300 dpi, colour  │
│ └───┘     │     with the crop frame over it      │ Page              │
│ ┌───┐ 3   │                                      │  Rotate           │
│ └───┘     │                                      │  Crop             │
│           │                                      │  Straighten       │
│           │                                      │  Edit in          │
│           │                                      │  UltraPaint       │
├───────────┴──────────────────────────────────────┴───────────────────┤
│ 3 pages, A4 · scanning page 4 …                                      │
└──────────────────────────────────────────────────────────────────────┘
```

Every part has an element already: `UltraCanvasAlbum` (tiles the user selects
and drags into order, `onItemsReordered`), `UltraCanvasZoomPanImage`,
`UltraCanvasToolPanelStack`, `UltraCanvasToolbar`, `UltraCanvasSplitPane`. Only
the crop frame over the page is new, as a subclass of the zoom / pan element.

---

## 3. Features

### 3.1 Where the list comes from

| Mark | Program | Source |
|---|---|---|
| **N** | NAPS2 (Windows, macOS, Linux) | its changelog, [github.com/cyanfish/naps2](https://github.com/cyanfish/naps2/blob/master/CHANGELOG.md) |
| **S** | scantpaper, the successor of gscan2pdf (Linux) | its README, [github.com/carygravel/scantpaper](https://github.com/carygravel/scantpaper) |
| **A** | Apple Image Capture | [Apple's guide](https://support.apple.com/guide/image-capture/scan-images-and-documents-imgcp1003/mac) |
| **V** | VueScan | search results only, among them [Hamrick's page on film scanning](https://www.hamrick.com/film-slide-scanning-software.html) **[unverified]** |

### 3.2 Document features

*Here* says what the repository has: **yes**, **part**, or **no**. The step is
the one of §8.

| Feature | Seen in | Here | Step |
|---|---|---|---|
| **Scanning** | | | |
| Choose scanner, source, resolution, colour, paper size | N S | yes — `ScannerDevice`, `ScanConfiguration` | 2 |
| Feeder run until empty, stop in mid-run | N S A | yes — `ScanPages`, `CancelScan` | 2 |
| Both sides from a duplex feeder | N S | part — fault 1 in §4.2 | 1 |
| Both sides from a one-sided feeder (fronts, turn the stack, backs; put in order) | N S | no — page order only | 2 |
| Scan more pages into the same document, replace or insert one | N S | no — application work | 2 |
| Preview scan, then mark the area | — | part — the capability is read, not offered | 2 |
| Brightness, contrast, threshold at the scanner | S (the driver's own options) | no — not in `ScanConfiguration` | 1 |
| Profiles ("Documents", "Receipts", "Photo") | N S | no — application work | 2 |
| Profile that saves by itself into a folder, name with date and number | N V | no | 4 |
| Batch: a run per stack, divided by a separator sheet or every *n* pages | N | part — QR codes are read and made, so the sheet can be our own | 4 |
| **Pages** | | | |
| Thumbnails, drag into order, delete, rotate | N S | yes — `UltraCanvasAlbum` | 2 |
| Undo | N S | no — application work | 2 |
| Crop; split a book's two pages; put both sides of a card on one page | N S | part — PixelFX crops and inserts | 2 |
| Straighten | N V | **no** — `FindAngle` is empty, §4.3 | 1 |
| Find the edges of a receipt or photo and crop to them | N V | no | 1 |
| Leave out blank pages | N S V | no | 4 |
| White background, remove specks | N S | part — the filters exist, no one-click result | 4 |
| Upside-down pages turned by their text | S | no — Tesseract can tell | 4 |
| **Edit in another program** | N ("Edit with") | yes, as a pattern — **UltraPaint**, §5 | 2 |
| **Result** | | | |
| PDF of many pages, small files | N S A | part — §4.4 | 2 |
| Searchable PDF (text recognition) | N S | part — recognition yes, text in the PDF no | 4 |
| PDF/A for archives | N S | no | 4 |
| Password on the PDF | N | no | 5 |
| Add to an existing PDF | N S | part — MuPDF merges pages | 4 |
| Pictures (PNG, JPEG, WebP, …), one a page | N S A | yes — FileLoader | 2 |
| TIFF with many pages | N S | no — FileLoader writes one picture to a file | 2 |
| Text, or a Word document, from the recognised words | S (text) | part — `ExtractText`, rich documents | 4 |
| Print; copy a sheet at its own size | N (print) | part — prints fitted to the page, not at 1:1 | 4 |
| Send by e-mail | N S | no — UltraMail takes no attachment on its command line | 5 |
| Save to a cloud account | — | part — UltraCloud has the accounts | 5 |
| Pages survive a crash | S | no — application work, §6 | 2 |
| Command line (`--scan profile out.pdf`) | N | no — cheap if the engine has no window | 4 |
| **Further** | | | |
| A phone's camera as scanner (find the sheet, correct the perspective) | — | part — camera and `Mapim` exist, no edge finder | 5 |
| Share a USB scanner on the network | N | no | 5 |
| The scanner's own Scan button | — | no — needs each backend's events | 5 |

### 3.3 Left out on purpose

Infrared dust removal, multi-exposure, IT8 calibration, raw scan files and
film holders are what VueScan sells to photographers. They need options each
scanner names differently, and a colour-managed 16-bit path; `UCRasterLayer`,
and so UltraPaint, works in 8 bits. Worth a later look once the document side
is used.

---

## 4. What the repository provides, and its gaps

### 4.1 Which scanners are reached

| Scanner | Linux | Windows | macOS |
|---|---|---|---|
| Network, driverless (eSCL / AirScan / Mopria) | yes | yes | yes |
| Network, older or vendor protocol | yes, through SANE | no | no |
| USB, with a vendor or SANE driver | yes, through SANE | **no** | **no** |
| USB, driverless (IPP over USB) | through the `ipp-usb` service, which offers the device on the machine as a network scanner **[unverified with ours]** | no | no |
| Feeder with separate sheets, duplex | yes, after fault 1 | network only | network only |
| New scanner seen when plugged in | yes (udev) | no — a *Search again* button | no — the same |

The three backends still to write:

| Backend | What it brings | Cost |
|---|---|---|
| **WIA 2.0** (Windows) | Nearly every USB scanner with a Windows driver, flatbed and feeder. Part of Windows, no library to ship | medium |
| **ImageCaptureCore** (macOS) | The scanners macOS has a driver for. Part of macOS | medium |
| **TWAIN** (Windows) | Older and production scanners without a good WIA driver. A 64-bit program sees only 64-bit TWAIN drivers ([TWAIN forum](https://twain.org/forums/topic/64-bit-twain-only-sees-64-bit-twain-drivers/)), and many are 32-bit, so it needs a small 32-bit helper program, as NAPS2 has | high |

WIA and ImageCaptureCore are enough for a release; TWAIN can follow.

### 4.2 Faults in the scanner layer

Found by reading, because no application had run it on a device. **All of
them are repaired**, the smaller points too, with tests that fail without the
repair (`IODeviceScannerSaneTest`, `IODeviceScannerESCLTroubleTest`). How it
works now is in
[`Architecture.md`](../Modules/IODeviceManager/Architecture.md#scanners). One
more came up while doing it: with no area set, SANE scanned its driver's default
area, or that of the scan before, and not the whole glass.

1. **Duplex through SANE loses the backs.** The backend calls `sane_cancel`
   after every page (`UltraCanvasLinuxIODeviceScanner.cpp:300`). In SANE that
   ends the whole batch. scantpaper had the same fault: on a Brother DS-740D
   the back, already in the driver's buffer, was thrown away
   ([its README](https://github.com/carygravel/scantpaper), *ADF / duplex
   scanning*). The Fujitsu / ScanSnap driver resets the run as well
   ([`fujitsu.c`](https://gitlab.com/sane-project/backends/-/blob/master/backend/fujitsu.c),
   `check_for_cancel`), and its next `sane_start` begins with the front of the
   next sheet. The call belongs at the end of the run.
2. **A colour mode the driver names differently is ignored without a word.**
   Modes are compared with SANE's four standard names (`:75`), and a refused
   setting is not reported (`:459`). Brother's driver says "24bit Color", "True
   Gray" and "Black & White"
   ([forum listings](https://www.linuxquestions.org/questions/slackware-14/unable-to-scan-with-xsane-4175500812/page2.html)).
   Asked for colour, such a scanner keeps its default mode and the program
   says it scanned in colour. SANE's own test device does answer "Invalid
   argument" to a name it does not know (tried here).
3. **A network scanner that needs a moment is treated as broken.** Devices
   answer HTTP 503 to "next page" while the page is still coming; the
   reference client `sane-airscan` asks again up to 30 times, a second apart
   ([`airscan-escl.c`](https://github.com/alexpevzner/sane-airscan/blob/master/airscan-escl.c)).
   Ours ends the run at the first one (`UltraCanvasIODeviceScannerESCL.cpp:409`).
4. **The reason is missing.** `ScannerStatus`, which says "feeder empty",
   "jam" or "cover open", is never asked for, so an empty feeder reads "The
   scanner produced no pages for this job".

Smaller points, same place:

- Stopping a network scan waits for the page being fetched, up to the
  180-second limit, and a run ended by its page limit leaves the job open at
  the scanner until the next one is set up.
- One `maxArea` is kept for flatbed and feeder together, though a feeder takes
  longer sheets than the glass.
- On Linux a network scanner can be listed twice, once by SANE
  (`sane:airscan:…`) and once by us (`escl:http://…`): the manager compares
  ids, and these differ. The module's README says it is listed once.
- `ScannedImage` does not say whether a 1-bit pixel of 1 is black or white,
  and nothing turns a `ScannedImage` into a picture the framework can show.
- A page that arrives as JPEG is unpacked and its original bytes dropped, so
  saving it as PDF compresses it a second time.

### 4.3 Page correction

**`FindAngle` and page bounds are done** (`PixelFX::Page`), and
`OCRConfig::preprocess` straightens, evens out a shadow and removes specks. Blank
pages, the one-click clean-up and perspective are not begun. What was found:

`PixelFX::Resample::Deskew` exists and does nothing: the function that should
find the angle is `return 0.0;` (`PixelFX.cpp:1153`). The text recognition
plug-in has the same hole — `OCRConfig::preprocess` says "deskew / binarize /
denoise" and nothing reads it. Needed in PixelFX, where UltraPaint and the
recognition profit as well:

| Function | How |
|---|---|
| `FindAngle` | On a reduced grey copy, the angle at which the rows of text separate best; ±15°, answered with a confidence so a photo is left alone |
| Page bounds | The background's brightness and the largest region that differs from it |
| Blank page | The share of ink after the background is evened out, with a slider, since paper shows through |
| Document clean-up | Divide by the blurred background, then white and black points |
| Perspective | `Mapim` with a map from four corners — for the phone camera |

### 4.4 PDF

Two writers exist. `UltraCanvasPdfSurface` (Cairo) has no way to pass a JPEG
through, so every scan would be stored losslessly, many times larger.
`PDFVectorConverter` (Vector plug-in) already writes several pages and puts a
JPEG in as it is. **Extend the second; do not write a third.** It lacks:

- **invisible text** under the picture, at the recognised words' boxes — what
  makes a PDF searchable. Its fonts cover Western Latin only and everything
  else becomes `?`, so this needs a small embedded font without glyphs and a
  character map, or Greek, Russian, Arabic and Chinese pages cannot be searched;
- **one-bit pages** (CCITT Group 4) and grey pages as grey. Today anything but
  a JPEG is stored as 24-bit colour;
- **PDF/A** (embedded fonts, colour profile, XMP metadata). UltraFIBU's
  ZUGFeRD invoices wait for the same pieces
  ([`UltraFIBUDesignProposal.md`](UltraFIBUDesignProposal.md) §3.2).

---

## 5. Editing in UltraPaint

### 5.1 The round trip

1. **Edit in UltraPaint** on a page, or on several selected ones: each is
   written as a PNG into the document's working folder, with the corrections
   made so far, and UltraPaint is started with the files. It opens them as
   tabs of its one window.
2. The page's tile shows *open in UltraPaint*. Scanning and arranging go on.
3. **Save in UltraPaint** (Ctrl+S) is noticed, and the page is replaced. The
   file has its name and format already; UltraPaint asks one question, and
   only when layers were added, since a PNG cannot hold them. One undo step
   brings the page back as it was scanned.
4. Saving the document while a page is still open there asks: use the last
   saved state, or wait.

ChatCube does 1–3 for pictures (`ChatCubeWindow::WatchPaintEdit`: it looks
every two seconds and takes a file that was the same at two looks in a row).
That belongs in the framework, for both.

**Why not build UltraPaint into the window?** MobilePC does compile
UltraPaint's sources in, because a phone cannot start a second program. On the
desktop it would still be UltraPaint's own window, in a second copy that is
updated separately. Started as a program, it is the one the user has.

### 5.2 Who does what

| UltraScanner — the page | UltraPaint — the picture |
|---|---|
| Rotate by 90°, straighten, crop, split, join | Retouch, clone, erase, paint |
| Brightness, contrast, black-and-white threshold | Curves, levels, filters, colour |
| Clean-up in one click, for all pages | Text, arrows, shapes, a signature pasted in |
| Kept as settings of the page, changed at any time | Changes pixels; the scan itself is kept |

### 5.3 What UltraPaint needs for it

The first two are done; straightening by any angle is not.

- **Keep the resolution.** A saved picture carries no dpi: the raster document
  has no such field. Cropping is harmless, since UltraScanner remembers the
  page's dpi. After *Scale Image* it cannot tell a smaller sheet from a
  coarser picture, and the page would come out in the wrong size on paper.
- **Keep the colour profile**, dropped on the same path.
- **Straighten** by any angle: today it turns by 90° and 180° only. With
  `FindAngle` in place this is one command.

Pull request
[#1792](https://github.com/ULTRA-OS-Project/UltraCanvas/pull/1792) is changing
UltraPaint's window now; the command for the third waits until it has merged. It
also rewrites how a `*.ucd` is saved, so that format alone does not hold the
resolution and the profile yet.

### 5.4 Blacked-out text must really be gone

Once a page has recognised text, painting over a name in UltraPaint leaves the
name in the PDF's hidden text. **A page that comes back from UltraPaint loses
its text, and is recognised again before the PDF is written.** This is a rule
of the engine with a test, not a setting.

---

## 6. Structure

```
Apps/UltraScanner/
  main.cpp                 window, or --scan / --list on the command line
  engine/                  no window: tested without a display
    ScanSession            a run on a worker thread; pages arrive one by one
    ScanDocument           pages in order, undo
    ScanPage               the scan's file + its corrections + its text
    ScanProfile            settings a user named
    ScanExport             PDF, pictures, TIFF, text
  ui/                      the window of §2
```

- **Pages live on the disk.** A4 in colour is 26 MB at 300 dpi and 104 MB at
  600, so fifty sheets do not fit in memory. The engine keeps the page on
  screen and the thumbnails.
- **The working folder** is the application's own data folder, readable by
  this user alone. It is what brings pages back after a crash. It is deleted
  when the document is saved and closed, or thrown away.
- **Corrections are settings, not pixels**, worked out for the view and for
  the export. The first scan is never overwritten.
- **Everything a user saves goes through FileLoader**, as the repository's
  rule says; the multi-page PDF and TIFF go in there.
- **No waiting on the window's thread.** Searching for scanners takes seconds,
  a page up to a minute. Network scanners report no progress within a page,
  so the page is counted instead of a bar that stands still.

---

## 7. What goes into the framework

| Part | Also wanted by |
|---|---|
| The faults of §4.2, brightness / contrast / threshold, an area per source | DeviceExplorer, every later scanning program |
| `ScannedImage` to picture, with its dpi and its original JPEG | the same |
| Straighten, page bounds, blank page, clean-up (PixelFX) | UltraPaint, text recognition |
| PDF: hidden text, one-bit and grey pages, PDF/A | UltraFIBU, UltraOffice |
| TIFF with many pages (FileLoader) | UltraViewer, UltraFiler |
| Watching a file open in another program | ChatCube, UltraClipboard, UltraMail |
| A **scan dialog**: choose a scanner, get pages back | UltraPaint (*From scanner*), UltraOffice, UltraFIBU's receipts. `IODeviceManager/Gaps.md` lists the missing device picker |

---

## 8. Steps

| Step | Contents | Tested with |
|---|---|---|
| **1 — The layer** ✅ | §4.2, the new settings, `ScannedImage` to picture, straighten and page bounds | SANE's test device (a feeder of ten sheets, no hardware) and the eSCL scanner in `Tests/IODeviceScannerESCLLiveScanner.py`, taught to answer 503, "empty" and "jam" |
| **2 — UltraScanner** | Window, profiles, page work, UltraPaint, PDF / pictures / TIFF, undo, crash recovery | the same two, and a window test |
| **3 — USB on Windows and macOS** | WIA, ImageCaptureCore, plugging in noticed | **a person with a scanner** — no build machine has one |
| **4 — Searchable and automatic** | Hidden text, PDF/A, clean-up, blank pages, separator sheets, auto save, copy, command line | a round trip: recognise, write, read the PDF's text again |
| **5 — Further** | Scan dialog for other programs, phone camera, TWAIN, sharing a scanner, e-mail, cloud, PDF password | |

Steps 1, 2 and 3 make the first release. Following rule 11 of *Branch and
pull-request rules* in `AGENTS.md`, the parts of a step are commits on one
branch, with one pull request when it is complete. Step 1 is worth merging by
itself, since it repairs what is there; step 3 touches only the platform
layers and can run beside step 2.

**A new application is registered in** `CMakeLists.txt`,
`cmake/UltraCanvasVersion.cmake`, `package-linux.sh`, `package-macos.sh` (with
`mdns` in `ultranet_plugins_of`, or it finds no network scanner there),
`Distro/packages/ultracanvas/programs.txt`, `.github/workflows/build.yml`,
`scripts/generate_llms_txt.py`, the changelog table in `AGENTS.md` and
`Docs/UltraOSApplicationOverview.md`. It brings its icon, desktop entry and
every text in all languages.

---

## 9. Decisions for the user

1. **Documents first, photos and film later?** Decided: yes. It decides
   the whole window.
2. **Is the first release held back until USB scanners work on Windows and
   macOS?** Decided: yes. The other way was to release for Linux and
   network scanners first and say so.
3. **Who tries it on real scanners?** Open. One USB flatbed, one duplex feeder and
   one network multifunction device would cover most of it.
