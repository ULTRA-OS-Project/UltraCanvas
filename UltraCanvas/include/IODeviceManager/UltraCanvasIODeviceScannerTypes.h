// include/IODeviceManager/UltraCanvasIODeviceScannerTypes.h
// Scanner vocabulary: scan area, colour mode, paper source, capabilities and
// the image a scan produces.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasIODeviceTypes.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace UltraCanvas {

// ============================================================================
// COLOUR MODE
// ============================================================================

enum class ScanColorMode {
    Unknown,
    Lineart,        // 1 bit per pixel, black or white
    Halftone,       // 1 bit, dithered
    Grayscale,
    Color
};

const char* ScanColorModeToString(ScanColorMode mode);

// Channels per pixel for a mode: 1 for everything but colour.
int ScanColorModeChannels(ScanColorMode mode);

// ============================================================================
// PAPER SOURCE
// ============================================================================

enum class ScanSource {
    Auto,
    Flatbed,
    ADF,                // automatic document feeder, one side
    ADFDuplex,          // feeder scanning both sides
    TransparencyUnit    // slide and negative adapter
};

const char* ScanSourceToString(ScanSource source);

// Whether a source feeds pages one after another, so a scan continues until
// the tray empties rather than producing exactly one image.
bool ScanSourceIsFeeder(ScanSource source);

// ============================================================================
// WHAT STOPPED A SCAN
// ============================================================================

// Why a scanner would not scan, or would not go on, where it says so: the
// things a person can put right at the device. IODeviceResult::code says what
// kind of failure it was and its message says it in English; this is for a
// program that shows its own, translated text or a picture of what to do.
enum class ScanProblem {
    NoProblem,      // nothing wrong, or the scanner did not say
    FeederEmpty,
    PaperJam,
    CoverOpen,
    MultiplePages,  // two sheets went in together
    Busy            // warming up, or working for somebody else
};

const char* ScanProblemToString(ScanProblem problem);

// The sentence a result carries for it: "The document feeder is empty". Empty
// for NoProblem.
std::string ScanProblemMessage(ScanProblem problem);

// The result code every backend answers with for it. FeederEmpty is
// DeviceNotFound, which is what ends a feeder run normally (see
// ScannerDevice::DoScanPage).
IODeviceResultCode ScanProblemResultCode(ScanProblem problem);

// ============================================================================
// SCAN AREA
// ============================================================================

// Hundredths of a millimetre from the scanner's origin, the same unit
// IOPaperDimensions uses, so a scan area and a paper size are directly
// comparable without a conversion at every call site.
struct ScanArea {
    int leftHundredthsMM = 0;
    int topHundredthsMM = 0;
    int rightHundredthsMM = 0;
    int bottomHundredthsMM = 0;

    bool IsValid() const {
        return rightHundredthsMM > leftHundredthsMM &&
               bottomHundredthsMM > topHundredthsMM;
    }

    int WidthHundredthsMM() const { return rightHundredthsMM - leftHundredthsMM; }
    int HeightHundredthsMM() const { return bottomHundredthsMM - topHundredthsMM; }

    // The whole of a paper size, measured from the origin.
    static ScanArea FromPaperSize(int widthHundredthsMM, int heightHundredthsMM) {
        ScanArea area;
        area.rightHundredthsMM = widthHundredthsMM;
        area.bottomHundredthsMM = heightHundredthsMM;
        return area;
    }
};

// ============================================================================
// CONFIGURATION
// ============================================================================

struct ScanConfiguration {
    int resolutionDpi = 0;              // 0 asks for the scanner's default
    ScanColorMode colorMode = ScanColorMode::Color;
    ScanSource source = ScanSource::Auto;

    // An invalid area means the whole scannable bed.
    ScanArea area;

    // Bits per sample per channel: 8 normally, 16 on scanners that offer it,
    // 1 for Lineart. 0 asks for the scanner's default.
    int bitDepth = 0;

    // Feeder scans only: 0 means keep going until the tray is empty.
    int maxPages = 0;

    // Done by the scanner while it scans, before the page is reduced to the
    // depth asked for. Not set leaves the scanner's own setting alone.
    // Brightness and contrast run from -100 to 100 with 0 in the middle;
    // threshold, the grey at which Lineart turns black into white, from 0 to
    // 100. What a scanner lacks (ScanCapabilities) is refused by
    // SetConfiguration() and left out by ResolveConfiguration(): the same can
    // be done to the page afterwards, and the caller should know it has to.
    std::optional<int> brightness;
    std::optional<int> contrast;
    std::optional<int> threshold;
};

// ============================================================================
// CAPABILITIES
// ============================================================================

struct ScanCapabilities {
    // Discrete resolutions the scanner offers. Empty when it reports a
    // continuous range instead, in which case the bounds below apply -
    // empty means "did not enumerate", never "supports none".
    std::vector<int> resolutions;
    int minResolutionDpi = 0;
    int maxResolutionDpi = 0;

    std::vector<ScanColorMode> colorModes;
    std::vector<ScanSource> sources;
    std::vector<int> bitDepths;

    // The largest area the scanner can cover from any of its sources.
    ScanArea maxArea;

    // The largest area of each source that said: a feeder takes longer sheets
    // than the glass, and sometimes narrower ones. Ask MaxAreaFor().
    std::map<ScanSource, ScanArea> maxAreaBySource;

    IOSupport supportsPreview = IOSupport::Unknown;
    IOSupport supportsBrightness = IOSupport::Unknown;
    IOSupport supportsContrast = IOSupport::Unknown;
    IOSupport supportsThreshold = IOSupport::Unknown;

    // What a page from `source` can be at most; `maxArea` for a source that
    // did not say, and for Auto.
    ScanArea MaxAreaFor(ScanSource source) const;

    bool Supports(ScanColorMode mode) const;
    bool Supports(ScanSource source) const;

    // True when the resolution is in the list, or within the range when the
    // scanner reported one instead.
    bool SupportsResolution(int dpi) const;

    // The offered resolution closest to `dpi`, preferring one at or below it
    // so a scan never silently costs more time and memory than asked for.
    int NearestResolution(int dpi) const;
};

// ============================================================================
// SCANNED IMAGE
// ============================================================================

// Raw pixels, rows from the top, `bytesPerLine` apart. What the samples mean
// is the same whichever backend scanned them:
//
//   1 bit     eight pixels a byte, the leftmost in the highest bit; 1 is black
//   8 bits    0 is black, 255 is white; colour is red, green, blue
//   16 bits   the same over 0 to 65535, in the machine's own byte order
struct ScannedImage {
    std::vector<uint8_t> data;

    int width = 0;                  // pixels
    int height = 0;                 // pixels; a backend that cannot know the
                                    // page length in advance leaves this 0 and
                                    // ScannerDevice derives it from the data
    int bytesPerLine = 0;
    int bitsPerSample = 8;

    // 0 means the backend did not say, and ScannerDevice fills it in from the
    // colour mode. Defaulting to 1 would make "not reported" and "genuinely
    // one channel" the same value, which is the mistake IOSupport exists to
    // avoid elsewhere in this module.
    int channels = 0;

    ScanColorMode colorMode = ScanColorMode::Unknown;

    // The resolution actually used, which is what makes the pixel dimensions
    // mean a physical size.
    int resolutionDpi = 0;

    // 1-based within one ScanPages() run.
    int pageNumber = 1;

    // The page as the scanner sent it, when it sent a compressed picture that
    // shows exactly what `data` holds, and its MIME type ("image/jpeg").
    // Saving a page nobody changed from this loses nothing to a second
    // compression. Empty when the scanner sent raw pixels.
    std::vector<uint8_t> encoded;
    std::string encodedFormat;

    bool IsValid() const { return !data.empty() && width > 0 && height > 0; }

    // The same page with 8 bits a sample and no padding between rows, grey
    // or RGB: what most code wants to read. An 8-bit page comes back as it
    // is; an invalid one, or one whose buffer is too short for the size it
    // claims, comes back empty.
    ScannedImage To8Bit() const;

    // Physical size of the scanned area, derived from the pixel count and the
    // resolution.
    int WidthHundredthsMM() const;
    int HeightHundredthsMM() const;
};

} // namespace UltraCanvas
