// core/IODeviceManager/UltraCanvasIODeviceScannerTypes.cpp
// Scanner vocabulary: mode properties, capability queries and image geometry.
// Author: UltraCanvas Framework / ULTRA OS

#include "../../include/IODeviceManager/UltraCanvasIODeviceScannerTypes.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace UltraCanvas {

const char* ScanColorModeToString(ScanColorMode mode) {
    switch (mode) {
        case ScanColorMode::Lineart:   return "Lineart";
        case ScanColorMode::Halftone:  return "Halftone";
        case ScanColorMode::Grayscale: return "Grayscale";
        case ScanColorMode::Color:     return "Color";
        case ScanColorMode::Unknown:   break;
    }
    return "Unknown";
}

int ScanColorModeChannels(ScanColorMode mode) {
    return mode == ScanColorMode::Color ? 3 : 1;
}

const char* ScanSourceToString(ScanSource source) {
    switch (source) {
        case ScanSource::Auto:             return "Auto";
        case ScanSource::Flatbed:          return "Flatbed";
        case ScanSource::ADF:              return "Document Feeder";
        case ScanSource::ADFDuplex:        return "Document Feeder (duplex)";
        case ScanSource::TransparencyUnit: return "Transparency Unit";
    }
    return "Unknown";
}

bool ScanSourceIsFeeder(ScanSource source) {
    return source == ScanSource::ADF || source == ScanSource::ADFDuplex;
}

// ============================================================================
// WHAT STOPPED A SCAN
// ============================================================================

const char* ScanProblemToString(ScanProblem problem) {
    switch (problem) {
        case ScanProblem::NoProblem:     return "NoProblem";
        case ScanProblem::FeederEmpty:   return "FeederEmpty";
        case ScanProblem::PaperJam:      return "PaperJam";
        case ScanProblem::CoverOpen:     return "CoverOpen";
        case ScanProblem::MultiplePages: return "MultiplePages";
        case ScanProblem::Busy:          return "Busy";
    }
    return "NoProblem";
}

std::string ScanProblemMessage(ScanProblem problem) {
    switch (problem) {
        case ScanProblem::NoProblem:          break;
        case ScanProblem::FeederEmpty:   return "The document feeder is empty";
        case ScanProblem::PaperJam:      return "Paper is jammed in the scanner";
        case ScanProblem::CoverOpen:     return "The scanner's cover is open";
        case ScanProblem::MultiplePages: return "The scanner took in several sheets at once";
        case ScanProblem::Busy:          return "The scanner is busy";
    }
    return std::string();
}

IODeviceResultCode ScanProblemResultCode(ScanProblem problem) {
    switch (problem) {
        case ScanProblem::FeederEmpty:   return IODeviceResultCode::DeviceNotFound;
        case ScanProblem::PaperJam:
        case ScanProblem::CoverOpen:
        case ScanProblem::MultiplePages: return IODeviceResultCode::HardwareError;
        case ScanProblem::Busy:          return IODeviceResultCode::DeviceBusy;
        case ScanProblem::NoProblem:          break;
    }
    return IODeviceResultCode::BackendError;
}

// ============================================================================
// CAPABILITIES
// ============================================================================

ScanArea ScanCapabilities::MaxAreaFor(ScanSource source) const {
    const auto known = maxAreaBySource.find(source);
    return known != maxAreaBySource.end() && known->second.IsValid() ? known->second
                                                                     : maxArea;
}

bool ScanCapabilities::Supports(ScanColorMode mode) const {
    // Empty means the backend did not enumerate, not that nothing is
    // supported - the rule every capability list in this module follows.
    if (colorModes.empty()) {
        return true;
    }
    return std::find(colorModes.begin(), colorModes.end(), mode) != colorModes.end();
}

bool ScanCapabilities::Supports(ScanSource source) const {
    if (sources.empty() || source == ScanSource::Auto) {
        return true;
    }
    return std::find(sources.begin(), sources.end(), source) != sources.end();
}

bool ScanCapabilities::SupportsResolution(int dpi) const {
    if (dpi <= 0) {
        return false;
    }
    if (!resolutions.empty()) {
        return std::find(resolutions.begin(), resolutions.end(), dpi) != resolutions.end();
    }
    if (minResolutionDpi > 0 && maxResolutionDpi > 0) {
        return dpi >= minResolutionDpi && dpi <= maxResolutionDpi;
    }
    return true;    // nothing reported
}

int ScanCapabilities::NearestResolution(int dpi) const {
    if (dpi <= 0) {
        return dpi;
    }

    if (!resolutions.empty()) {
        // Prefer the closest at or below the request: scanning at a higher
        // dpi than asked for costs time and memory quadratically, which is
        // not a substitution to make silently.
        int best = 0;
        for (int candidate : resolutions) {
            if (candidate <= dpi && candidate > best) {
                best = candidate;
            }
        }
        if (best > 0) {
            return best;
        }
        // Everything on offer is higher, so take the lowest of those.
        return *std::min_element(resolutions.begin(), resolutions.end());
    }

    if (minResolutionDpi > 0 && dpi < minResolutionDpi) {
        return minResolutionDpi;
    }
    if (maxResolutionDpi > 0 && dpi > maxResolutionDpi) {
        return maxResolutionDpi;
    }
    return dpi;
}

// ============================================================================
// SCANNED IMAGE
// ============================================================================

namespace {
// 1 inch is 2540 hundredths of a millimetre.
constexpr int kHundredthsMMPerInch = 2540;
}

ScannedImage ScannedImage::To8Bit() const {
    if (!IsValid() || bytesPerLine <= 0 || (channels != 1 && channels != 3)) {
        return ScannedImage();
    }
    const size_t samples = static_cast<size_t>(width) * static_cast<size_t>(channels);
    size_t needed = 0;      // bytes of a row that carry pixels
    switch (bitsPerSample) {
        // A row of bits is one plane: no backend hands over packed colour.
        case 1:  needed = channels == 1 ? (samples + 7) / 8 : 0; break;
        case 8:  needed = samples; break;
        case 16: needed = samples * 2; break;
        default: break;
    }
    const size_t stride = static_cast<size_t>(bytesPerLine);
    if (needed == 0 || stride < needed ||
        data.size() < stride * static_cast<size_t>(height - 1) + needed) {
        return ScannedImage();
    }
    if (bitsPerSample == 8 && stride == samples) {
        return *this;
    }

    ScannedImage page = *this;
    page.bitsPerSample = 8;
    page.bytesPerLine = static_cast<int>(samples);
    page.data.assign(samples * static_cast<size_t>(height), 0);
    for (int y = 0; y < height; ++y) {
        const uint8_t* in = data.data() + stride * static_cast<size_t>(y);
        uint8_t* out = page.data.data() + samples * static_cast<size_t>(y);
        if (bitsPerSample == 1) {
            for (size_t x = 0; x < samples; ++x) {
                out[x] = (in[x / 8] >> (7 - x % 8)) & 1u ? 0 : 255;
            }
        } else if (bitsPerSample == 16) {
            for (size_t x = 0; x < samples; ++x) {
                uint16_t sample = 0;
                std::memcpy(&sample, in + x * 2, sizeof(sample));
                out[x] = static_cast<uint8_t>((sample * 255u + 32767u) / 65535u);
            }
        } else {
            std::memcpy(out, in, samples);
        }
    }
    if (page.colorMode == ScanColorMode::Lineart || page.colorMode == ScanColorMode::Halftone) {
        page.colorMode = ScanColorMode::Grayscale;
    }
    return page;
}

int ScannedImage::WidthHundredthsMM() const {
    if (resolutionDpi <= 0) {
        return 0;
    }
    return width * kHundredthsMMPerInch / resolutionDpi;
}

int ScannedImage::HeightHundredthsMM() const {
    if (resolutionDpi <= 0) {
        return 0;
    }
    return height * kHundredthsMMPerInch / resolutionDpi;
}

}  // namespace UltraCanvas
