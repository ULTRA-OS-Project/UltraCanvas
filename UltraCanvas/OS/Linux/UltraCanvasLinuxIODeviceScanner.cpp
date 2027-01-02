// OS/Linux/UltraCanvasLinuxIODeviceScanner.cpp
// SANE scanner backend: enumeration, option walk, and page scanning. What the
// names a driver gives its modes and sources mean is decided next door, in
// core/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.cpp.
// Author: UltraCanvas Framework / ULTRA OS

#if defined(__linux__) && defined(ULTRACANVAS_HAS_SANE)

#include "../../include/IODeviceManager/UltraCanvasIODeviceScanner.h"
#include "../../include/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.h"
#include "../../include/IODeviceManager/UltraCanvasIODeviceManager.h"

#include <sane/sane.h>
#include <sane/saneopts.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace {

// ============================================================================
// LIBRARY LIFETIME
// ============================================================================

// sane_init/sane_exit are process-global and not reference-counted by the
// library, so the count is kept here: a second scanner opening must not
// re-init, and the first one closing must not tear the library out from under
// the others.
class SaneLibrary {
public:
    static bool Acquire() {
        std::lock_guard<std::mutex> lock(mutex);
        if (refCount == 0) {
            SANE_Int version = 0;
            if (sane_init(&version, nullptr) != SANE_STATUS_GOOD) {
                return false;
            }
        }
        ++refCount;
        return true;
    }

    static void Release() {
        std::lock_guard<std::mutex> lock(mutex);
        if (refCount > 0 && --refCount == 0) {
            sane_exit();
        }
    }

private:
    static std::mutex mutex;
    static int refCount;
};

std::mutex SaneLibrary::mutex;
int SaneLibrary::refCount = 0;

// ============================================================================
// UNIT CONVERSION
// ============================================================================

// SANE expresses scan geometry in millimetres as a fixed-point value; this
// module works in hundredths of a millimetre throughout, so the two meet
// here rather than at every call site.
int FixedToHundredthsMM(SANE_Word value) {
    // Rounded: 297 mm in fixed point is a hair less, and cut off it is 296.99.
    return static_cast<int>(std::lround(SANE_UNFIX(value) * 100.0));
}

IODeviceResultCode CodeFromSaneStatus(SANE_Status status) {
    switch (status) {
        case SANE_STATUS_GOOD:          return IODeviceResultCode::Ok;
        case SANE_STATUS_UNSUPPORTED:   return IODeviceResultCode::NotSupported;
        case SANE_STATUS_CANCELLED:     return IODeviceResultCode::Cancelled;
        case SANE_STATUS_DEVICE_BUSY:   return IODeviceResultCode::DeviceBusy;
        case SANE_STATUS_INVAL:         return IODeviceResultCode::InvalidArgument;
        case SANE_STATUS_JAMMED:        return IODeviceResultCode::HardwareError;
        // An empty feeder is how a multi-page run ends, so it is reported as
        // DeviceNotFound, which ScanPages() treats as "no more pages".
        case SANE_STATUS_NO_DOCS:       return IODeviceResultCode::DeviceNotFound;
        case SANE_STATUS_COVER_OPEN:    return IODeviceResultCode::HardwareError;
        case SANE_STATUS_IO_ERROR:      return IODeviceResultCode::IOError;
        case SANE_STATUS_NO_MEM:        return IODeviceResultCode::OutOfMemory;
        case SANE_STATUS_ACCESS_DENIED: return IODeviceResultCode::AccessDenied;
        default:                        return IODeviceResultCode::BackendError;
    }
}

// The statuses that say what to do at the scanner; None for the others.
ScanProblem ProblemFromSaneStatus(SANE_Status status) {
    switch (status) {
        case SANE_STATUS_NO_DOCS:     return ScanProblem::FeederEmpty;
        case SANE_STATUS_JAMMED:      return ScanProblem::PaperJam;
        case SANE_STATUS_COVER_OPEN:  return ScanProblem::CoverOpen;
        case SANE_STATUS_DEVICE_BUSY: return ScanProblem::Busy;
        default:                      return ScanProblem::NoProblem;
    }
}

// ============================================================================
// DEVICE
// ============================================================================

class SaneScannerDevice : public ScannerDevice {
public:
    explicit SaneScannerDevice(const IODeviceInfo& info) : ScannerDevice(info) {}

    ~SaneScannerDevice() override { CloseHandle(); }

protected:
    IODeviceResult DoConnect() override {
        if (!SaneLibrary::Acquire()) {
            return IODeviceResult::Error(IODeviceResultCode::BackendUnavailable,
                                         "SANE could not be initialised");
        }
        libraryHeld = true;

        const std::string name = GetDeviceInfo().connectionPath;
        const SANE_Status status = sane_open(name.c_str(), &handle);
        if (status != SANE_STATUS_GOOD) {
            handle = nullptr;
            SaneLibrary::Release();
            libraryHeld = false;
            return IODeviceResult::BackendError(
                CodeFromSaneStatus(status),
                "Could not open scanner '" + name + "': " + sane_strstatus(status),
                static_cast<int>(status));
        }
        return IODeviceResult::Ok();
    }

    void DoDisconnect() override { CloseHandle(); }

    // sane_cancel() is how a batch of pages ends, and only that: between two
    // pages it makes the driver drop what it has ready. On a duplex feeder
    // that is the back of the sheet, which is scanned with the front and
    // handed over as the next page - so every second page was lost when this
    // was called after each.
    void DoEndScan() override {
        if (handle) {
            sane_cancel(handle);
        }
    }

    IODeviceResult DoGetCapabilities(ScanCapabilities& caps) override {
        if (!handle) {
            return IODeviceResult::Error(IODeviceResultCode::InvalidState,
                                         "Scanner capabilities need an open device");
        }

        // Option 0 holds the option count; the rest are walked by name
        // because their indices differ per backend.
        for (SANE_Int index = 1;; ++index) {
            const SANE_Option_Descriptor* option =
                sane_get_option_descriptor(handle, index);
            if (!option) {
                break;
            }
            if (!option->name) {
                continue;
            }
            const std::string name = option->name;

            if (name == SANE_NAME_SCAN_RESOLUTION) {
                ReadResolutions(*option, caps);
            } else if (name == SANE_NAME_SCAN_MODE) {
                // Several names can mean one mode ("24bit Color" and its
                // "[Fast]" variant), and it is listed once.
                for (const std::string& value : StringList(*option)) {
                    const ScanColorMode mode = SaneColorModeFromName(value);
                    if (mode != ScanColorMode::Unknown) {
                        AddOnce(caps.colorModes, mode);
                    }
                }
            } else if (name == SANE_NAME_SCAN_SOURCE) {
                for (const std::string& value : StringList(*option)) {
                    const ScanSource source = SaneSourceFromName(value);
                    if (source != ScanSource::Auto) {
                        AddOnce(caps.sources, source);
                    }
                }
            } else if (name == SANE_NAME_SCAN_BR_X &&
                       option->constraint_type == SANE_CONSTRAINT_RANGE) {
                caps.maxArea.rightHundredthsMM =
                    FixedToHundredthsMM(option->constraint.range->max);
            } else if (name == SANE_NAME_SCAN_BR_Y &&
                       option->constraint_type == SANE_CONSTRAINT_RANGE) {
                caps.maxArea.bottomHundredthsMM =
                    FixedToHundredthsMM(option->constraint.range->max);
            } else if (name == SANE_NAME_BIT_DEPTH) {
                ReadWordList(*option, caps.bitDepths);
            } else if (name == SANE_NAME_PREVIEW) {
                caps.supportsPreview = IOSupport::Yes;
            }
        }

        // Every option has been seen by now, so one that is not there is a
        // "no" rather than "did not say".
        SANE_Int ignored = 0;
        caps.supportsBrightness = IOSupportFrom(FindOption(SANE_NAME_BRIGHTNESS, ignored));
        caps.supportsContrast = IOSupportFrom(FindOption(SANE_NAME_CONTRAST, ignored));
        caps.supportsThreshold = IOSupportFrom(FindOption(SANE_NAME_THRESHOLD, ignored));

        ReadAreas(caps);
        return IODeviceResult::Ok(GetDeviceId());
    }

    IODeviceResult DoApplyConfiguration(const ScanConfiguration& config) override {
        if (!handle) {
            return IODeviceResult::Error(IODeviceResultCode::InvalidState,
                                         "Configuring the scanner needs an open device");
        }

        // Every setting the driver refuses is reported. Taken silently, it
        // leaves the scanner as it was - in grey, say, with the page then
        // described as colour.
        //
        // Source first: it changes which geometry the scanner accepts, so
        // setting an area before it can be silently clamped to the old bed.
        if (config.source != ScanSource::Auto) {
            IODeviceResult set = SetNamedOption(
                SANE_NAME_SCAN_SOURCE, ScanSourceToString(config.source),
                [&](const std::vector<std::string>& offered) {
                    return SaneNameForSource(offered, config.source);
                });
            if (!set.success) return set;
        }

        if (config.colorMode != ScanColorMode::Unknown) {
            IODeviceResult set = SetNamedOption(
                SANE_NAME_SCAN_MODE, ScanColorModeToString(config.colorMode),
                [&](const std::vector<std::string>& offered) {
                    return SaneNameForColorMode(offered, config.colorMode, config.bitDepth);
                });
            if (!set.success) return set;
        }

        // The depth after the mode, which decides whether there is one to
        // choose: a driver has none for black and white.
        const bool lineart = config.colorMode == ScanColorMode::Lineart;
        const bool tones = !lineart && config.colorMode != ScanColorMode::Halftone;
        struct Setting {
            const char* option;
            const char* what;
            std::optional<double> value;
            bool needed;        // an error when the driver will not take it now
        };
        const auto optional = [](int value, bool given) {
            return given ? std::optional<double>(value) : std::nullopt;
        };
        const Setting settings[] = {
            {SANE_NAME_BIT_DEPTH, "the bit depth",
             optional(config.bitDepth, config.bitDepth > 0 && tones), false},
            {SANE_NAME_SCAN_RESOLUTION, "the resolution",
             optional(config.resolutionDpi, config.resolutionDpi > 0), true},
            {SANE_NAME_BRIGHTNESS, "the brightness",
             Scaled(SANE_NAME_BRIGHTNESS, config.brightness, SaneAdjustmentValue), true},
            {SANE_NAME_CONTRAST, "the contrast",
             Scaled(SANE_NAME_CONTRAST, config.contrast, SaneAdjustmentValue), true},
            // Only black and white is made with one.
            {SANE_NAME_THRESHOLD, "the black and white threshold",
             lineart ? Scaled(SANE_NAME_THRESHOLD, config.threshold, SaneThresholdValue)
                     : std::nullopt,
             true}};
        for (const Setting& setting : settings) {
            IODeviceResult set =
                SetNumber(setting.option, setting.what, setting.value, setting.needed);
            if (!set.success) return set;
        }

        // No area asked for is all of it. Left alone, the scanner would use the
        // driver's own default, or what the scan before this one had set.
        const ScanArea area = config.area.IsValid() ? config.area : ReadMaxArea();
        if (area.IsValid()) {
            const std::pair<const char*, int> edges[] = {
                {SANE_NAME_SCAN_TL_X, area.leftHundredthsMM},
                {SANE_NAME_SCAN_TL_Y, area.topHundredthsMM},
                {SANE_NAME_SCAN_BR_X, area.rightHundredthsMM},
                {SANE_NAME_SCAN_BR_Y, area.bottomHundredthsMM}};
            for (const auto& [edge, hundredthsMM] : edges) {
                IODeviceResult set = SetNumber(edge, "the scan area", hundredthsMM / 100.0, false);
                if (!set.success) return set;
            }
        }

        return IODeviceResult::Ok(GetDeviceId());
    }

    IODeviceResult DoScanPage(ScannedImage& image) override {
        if (!handle) {
            return IODeviceResult::Error(IODeviceResultCode::InvalidState,
                                         "Scanning needs an open device", GetDeviceId());
        }

        cancelled = false;

        SANE_Status status = sane_start(handle);
        if (status != SANE_STATUS_GOOD) {
            return Stopped("The scan would not start", status);
        }

        SANE_Parameters parameters = {};
        status = sane_get_parameters(handle, &parameters);
        if (status != SANE_STATUS_GOOD) {
            return Stopped("The scanner would not describe the page", status);
        }

        // What the driver settled on, which need not be what it was asked: a
        // driver rounds a resolution to one its scanner has.
        const int dpi = static_cast<int>(std::lround(ReadNumber(SANE_NAME_SCAN_RESOLUTION, 0.0)));
        if (dpi > 0) {
            image.resolutionDpi = dpi;
        }

        image.width = parameters.pixels_per_line;
        image.bytesPerLine = parameters.bytes_per_line;
        image.bitsPerSample = parameters.depth;
        image.channels = parameters.format == SANE_FRAME_RGB ? 3 : 1;
        image.colorMode = parameters.format == SANE_FRAME_RGB
                              ? ScanColorMode::Color
                              : configuration.colorMode;

        // A scanner that does not know the page length in advance reports -1,
        // which is normal for a feeder: the height is counted as lines arrive.
        const bool heightKnown = parameters.lines >= 0;
        if (heightKnown) {
            image.data.reserve(static_cast<size_t>(parameters.bytes_per_line) *
                               static_cast<size_t>(parameters.lines));
        }

        // The page is read to its end and no further: the run may go on, so
        // ending it is DoEndScan()'s.
        IODeviceResult result = ReadImage(image, parameters, heightKnown);

        // The height is left for ScannerDevice to derive from the data: a
        // feeder scan reports lines as -1 until the sheet has gone through,
        // and that arithmetic belongs in one place rather than in every
        // backend.
        return result;
    }

    void DoCancelScan() override {
        cancelled = true;
        if (handle) {
            // Safe to call from another thread while sane_read() blocks; that
            // is what SANE documents it for.
            sane_cancel(handle);
        }
    }

private:
    // The result for a status that stopped the scan: the scanner's own reason
    // where it gave one, else what was being done and SANE's words for it.
    IODeviceResult Stopped(const std::string& doing, SANE_Status status) {
        const ScanProblem problem = ProblemFromSaneStatus(status);
        if (problem != ScanProblem::NoProblem) {
            return ScanStoppedBy(problem, static_cast<int>(status));
        }
        return IODeviceResult::BackendError(CodeFromSaneStatus(status),
                                            doing + ": " + sane_strstatus(status),
                                            static_cast<int>(status), GetDeviceId());
    }

    IODeviceResult ReadImage(ScannedImage& image, const SANE_Parameters& parameters,
                             bool heightKnown) {
        std::vector<uint8_t> buffer(64 * 1024);

        while (ShouldContinueScanning() && !cancelled) {
            SANE_Int read = 0;
            const SANE_Status status =
                sane_read(handle, buffer.data(), static_cast<SANE_Int>(buffer.size()),
                          &read);

            if (status == SANE_STATUS_EOF) {
                break;
            }
            if (status != SANE_STATUS_GOOD) {
                if (status == SANE_STATUS_CANCELLED) {
                    return IODeviceResult::Error(IODeviceResultCode::Cancelled,
                                                 "The scan was cancelled", GetDeviceId());
                }
                return Stopped("Reading the page failed", status);
            }

            if (read > 0) {
                image.data.insert(image.data.end(), buffer.begin(),
                                  buffer.begin() + read);

                if (heightKnown && parameters.bytes_per_line > 0) {
                    const size_t expected =
                        static_cast<size_t>(parameters.bytes_per_line) *
                        static_cast<size_t>(parameters.lines);
                    if (expected > 0) {
                        ReportProgress(static_cast<float>(image.data.size()) /
                                       static_cast<float>(expected));
                    }
                }
            }
        }

        if (cancelled || !ShouldContinueScanning()) {
            return IODeviceResult::Error(IODeviceResultCode::Cancelled,
                                         "The scan was cancelled", GetDeviceId());
        }
        return IODeviceResult::Ok(GetDeviceId());
    }

    // ===== OPTION HELPERS =====

    // Backends order their options differently, so every lookup is by name.
    const SANE_Option_Descriptor* FindOption(const char* name, SANE_Int& outIndex) {
        for (SANE_Int index = 1;; ++index) {
            const SANE_Option_Descriptor* option =
                sane_get_option_descriptor(handle, index);
            if (!option) {
                break;
            }
            if (option->name && std::strcmp(option->name, name) == 0) {
                outIndex = index;
                return option;
            }
        }
        return nullptr;
    }

    void ReadResolutions(const SANE_Option_Descriptor& option, ScanCapabilities& caps) {
        if (option.constraint_type == SANE_CONSTRAINT_WORD_LIST &&
            option.constraint.word_list) {
            const SANE_Word* list = option.constraint.word_list;
            const SANE_Word count = list[0];
            for (SANE_Word i = 1; i <= count; ++i) {
                const int dpi = option.type == SANE_TYPE_FIXED
                                    ? static_cast<int>(SANE_UNFIX(list[i]))
                                    : static_cast<int>(list[i]);
                caps.resolutions.push_back(dpi);
            }
        } else if (option.constraint_type == SANE_CONSTRAINT_RANGE &&
                   option.constraint.range) {
            // A continuous range is not a list; the bounds are recorded and
            // the list left empty, which reads as "did not enumerate".
            const SANE_Range* range = option.constraint.range;
            caps.minResolutionDpi = option.type == SANE_TYPE_FIXED
                                        ? static_cast<int>(SANE_UNFIX(range->min))
                                        : static_cast<int>(range->min);
            caps.maxResolutionDpi = option.type == SANE_TYPE_FIXED
                                        ? static_cast<int>(SANE_UNFIX(range->max))
                                        : static_cast<int>(range->max);
        }
    }

    static std::vector<std::string> StringList(const SANE_Option_Descriptor& option) {
        std::vector<std::string> values;
        if (option.constraint_type != SANE_CONSTRAINT_STRING_LIST ||
            !option.constraint.string_list) {
            return values;
        }
        for (const SANE_String_Const* entry = option.constraint.string_list;
             *entry != nullptr; ++entry) {
            values.emplace_back(*entry);
        }
        return values;
    }

    template <typename T>
    static void AddOnce(std::vector<T>& list, T value) {
        if (std::find(list.begin(), list.end(), value) == list.end()) {
            list.push_back(value);
        }
    }

    // The bottom right corner the driver allows now, which is the largest
    // area of the source it is set to.
    ScanArea ReadMaxArea() {
        ScanArea area;
        SANE_Int index = 0;
        const SANE_Option_Descriptor* option = FindOption(SANE_NAME_SCAN_BR_X, index);
        if (option && option->constraint_type == SANE_CONSTRAINT_RANGE) {
            area.rightHundredthsMM = FixedToHundredthsMM(option->constraint.range->max);
        }
        option = FindOption(SANE_NAME_SCAN_BR_Y, index);
        if (option && option->constraint_type == SANE_CONSTRAINT_RANGE) {
            area.bottomHundredthsMM = FixedToHundredthsMM(option->constraint.range->max);
        }
        return area;
    }

    // The largest area of each source. A driver only tells it for the source
    // it is set to, so each is set in turn and the first one put back. This
    // sets an option and moves nothing.
    void ReadAreas(ScanCapabilities& caps) {
        SANE_Int index = 0;
        const SANE_Option_Descriptor* option = FindOption(SANE_NAME_SCAN_SOURCE, index);
        const std::vector<std::string> names = option && Settable(*option)
                                                   ? StringList(*option)
                                                   : std::vector<std::string>();
        const std::string before = names.empty() ? std::string() : ReadString(index, *option);
        if (before.empty()) {
            return;
        }
        for (ScanSource source : caps.sources) {
            if (SetString(SANE_NAME_SCAN_SOURCE, SaneNameForSource(names, source)) !=
                SANE_STATUS_GOOD) {
                continue;
            }
            const ScanArea area = ReadMaxArea();
            if (!area.IsValid()) {
                continue;
            }
            caps.maxAreaBySource[source] = area;
            caps.maxArea.rightHundredthsMM =
                std::max(caps.maxArea.rightHundredthsMM, area.rightHundredthsMM);
            caps.maxArea.bottomHundredthsMM =
                std::max(caps.maxArea.bottomHundredthsMM, area.bottomHundredthsMM);
        }
        SetString(SANE_NAME_SCAN_SOURCE, before);
    }

    void ReadWordList(const SANE_Option_Descriptor& option, std::vector<int>& values) {
        if (option.constraint_type != SANE_CONSTRAINT_WORD_LIST ||
            !option.constraint.word_list) {
            return;
        }
        const SANE_Word* list = option.constraint.word_list;
        const SANE_Word count = list[0];
        for (SANE_Word i = 1; i <= count; ++i) {
            values.push_back(static_cast<int>(list[i]));
        }
    }

    // Whether the driver takes a value for the option now. One that does not
    // apply to the mode or source set is there but inactive.
    static bool Settable(const SANE_Option_Descriptor& option) {
        return SANE_OPTION_IS_ACTIVE(option.cap) && SANE_OPTION_IS_SETTABLE(option.cap);
    }

    std::string ReadString(SANE_Int index, const SANE_Option_Descriptor& option) {
        if (option.type != SANE_TYPE_STRING || option.size <= 0) {
            return std::string();
        }
        std::vector<char> buffer(static_cast<size_t>(option.size) + 1, 0);
        if (sane_control_option(handle, index, SANE_ACTION_GET_VALUE, buffer.data(), nullptr) !=
            SANE_STATUS_GOOD) {
            return std::string();
        }
        return std::string(buffer.data());
    }

    SANE_Status SetString(const char* name, const std::string& value) {
        SANE_Int index = 0;
        const SANE_Option_Descriptor* option = FindOption(name, index);
        if (!option || option->type != SANE_TYPE_STRING) {
            return SANE_STATUS_UNSUPPORTED;
        }
        // SANE writes back into this buffer, so it is sized to the option's
        // declared length rather than to the string being set.
        std::vector<char> buffer(std::max(static_cast<size_t>(option->size), value.size()) + 1, 0);
        std::memcpy(buffer.data(), value.data(), value.size());
        SANE_Int info = 0;
        return sane_control_option(handle, index, SANE_ACTION_SET_VALUE, buffer.data(), &info);
    }

    // Sets an option whose values are names, to the one `choose` picks out of
    // the driver's own list. A driver without the option, or with nothing to
    // choose from, has one way of doing it and is left to it; one that offers
    // no such thing, or refuses it, is an error.
    template <typename Choose>
    IODeviceResult SetNamedOption(const char* name, const char* what, Choose choose) {
        SANE_Int index = 0;
        const SANE_Option_Descriptor* option = FindOption(name, index);
        const std::vector<std::string> offered = option ? StringList(*option)
                                                        : std::vector<std::string>();
        if (offered.empty() || !Settable(*option)) {
            return IODeviceResult::Ok(GetDeviceId());
        }
        const std::string chosen = choose(offered);
        if (chosen.empty()) {
            return IODeviceResult::Error(IODeviceResultCode::NotSupported,
                                         std::string("This scanner does not offer ") + what,
                                         GetDeviceId());
        }
        const SANE_Status status = SetString(name, chosen);
        if (status != SANE_STATUS_GOOD) {
            return Refused(std::string(what) + " (\"" + chosen + "\")", status);
        }
        return IODeviceResult::Ok(GetDeviceId());
    }

    IODeviceResult Refused(const std::string& what, SANE_Status status) {
        return IODeviceResult::BackendError(
            CodeFromSaneStatus(status),
            "The scanner refused " + what + ": " + sane_strstatus(status),
            static_cast<int>(status), GetDeviceId());
    }

    static bool IsNumber(const SANE_Option_Descriptor& option) {
        return (option.type == SANE_TYPE_INT || option.type == SANE_TYPE_FIXED) &&
               option.size == static_cast<SANE_Int>(sizeof(SANE_Word));
    }

    static double ToDouble(const SANE_Option_Descriptor& option, SANE_Word word) {
        return option.type == SANE_TYPE_FIXED ? SANE_UNFIX(word) : static_cast<double>(word);
    }

    double ReadNumber(const char* name, double fallback) {
        SANE_Int index = 0;
        const SANE_Option_Descriptor* option = FindOption(name, index);
        SANE_Word word = 0;
        if (!option || !IsNumber(*option) || !SANE_OPTION_IS_ACTIVE(option->cap) ||
            sane_control_option(handle, index, SANE_ACTION_GET_VALUE, &word, nullptr) !=
                SANE_STATUS_GOOD) {
            return fallback;
        }
        return ToDouble(*option, word);
    }

    // `percent` on the option's own scale; nothing when there is no value or
    // the driver states no scale.
    std::optional<double> Scaled(const char* name, const std::optional<int>& percent,
                                 double (*scale)(int, double, double)) {
        SANE_Int index = 0;
        const SANE_Option_Descriptor* option = percent ? FindOption(name, index) : nullptr;
        if (!option || !IsNumber(*option)) {
            return std::nullopt;
        }
        if (option->constraint_type == SANE_CONSTRAINT_RANGE && option->constraint.range) {
            return scale(*percent, ToDouble(*option, option->constraint.range->min),
                         ToDouble(*option, option->constraint.range->max));
        }
        if (option->constraint_type == SANE_CONSTRAINT_WORD_LIST && option->constraint.word_list &&
            option->constraint.word_list[0] > 0) {
            const SANE_Word* list = option->constraint.word_list;
            std::vector<double> values;
            for (SANE_Word i = 1; i <= list[0]; ++i) {
                values.push_back(ToDouble(*option, list[i]));
            }
            const auto [lowest, highest] = std::minmax_element(values.begin(), values.end());
            const double wanted = scale(*percent, *lowest, *highest);
            return *std::min_element(values.begin(), values.end(), [&](double a, double b) {
                return std::abs(a - wanted) < std::abs(b - wanted);
            });
        }
        return std::nullopt;
    }

    // Sets an option whose value is a number. Without a value the option goes
    // back to what the driver had before this set it the first time, so one
    // page's brightness is not the next one's. `needed` makes an option the
    // driver has but does not take in the mode set an error; otherwise it is
    // left alone.
    IODeviceResult SetNumber(const char* name, const char* what, std::optional<double> value,
                             bool needed) {
        SANE_Int index = 0;
        const SANE_Option_Descriptor* option = FindOption(name, index);
        const auto original = originals.find(name);
        if (!option || !IsNumber(*option) || (!value && original == originals.end())) {
            return IODeviceResult::Ok(GetDeviceId());
        }
        if (!Settable(*option)) {
            if (!value || !needed) {
                return IODeviceResult::Ok(GetDeviceId());
            }
            return IODeviceResult::Error(
                IODeviceResultCode::NotSupported,
                std::string("This scanner does not take ") + what + " with these settings",
                GetDeviceId());
        }

        SANE_Word word = 0;
        if (!value) {
            word = original->second;
        } else {
            if (original == originals.end() &&
                sane_control_option(handle, index, SANE_ACTION_GET_VALUE, &word, nullptr) ==
                    SANE_STATUS_GOOD) {
                originals[name] = word;
            }
            word = option->type == SANE_TYPE_FIXED ? SANE_FIX(*value)
                                                   : static_cast<SANE_Word>(std::lround(*value));
        }
        SANE_Int info = 0;
        const SANE_Status status =
            sane_control_option(handle, index, SANE_ACTION_SET_VALUE, &word, &info);
        return status == SANE_STATUS_GOOD ? IODeviceResult::Ok(GetDeviceId())
                                          : Refused(what, status);
    }

    void CloseHandle() {
        originals.clear();
        if (handle) {
            sane_close(handle);
            handle = nullptr;
        }
        if (libraryHeld) {
            SaneLibrary::Release();
            libraryHeld = false;
        }
    }

    SANE_Handle handle = nullptr;
    bool libraryHeld = false;
    std::atomic<bool> cancelled{false};

    // What the driver had before SetNumber() first changed an option.
    std::map<std::string, SANE_Word> originals;
};

// ============================================================================
// ENUMERATION
// ============================================================================

std::vector<IODevicePtr> EnumerateSaneScanners() {
    std::vector<IODevicePtr> scanners;

    if (!SaneLibrary::Acquire()) {
        return scanners;
    }

    const SANE_Device** devices = nullptr;
    // local_only false so networked backends (net, escl, airscan) are
    // included; a driverless network scanner is the common case now.
    if (sane_get_devices(&devices, SANE_FALSE) == SANE_STATUS_GOOD && devices) {
        for (int i = 0; devices[i] != nullptr; ++i) {
            const SANE_Device& device = *devices[i];
            if (!device.name) {
                continue;
            }

            IODeviceInfo info;
            info.deviceId = std::string("sane:") + device.name;
            info.connectionPath = device.name;
            info.category = IODeviceCategory::Scanner;
            info.backend = "SANE";
            info.manufacturer = device.vendor ? device.vendor : "";
            info.model = device.model ? device.model : "";
            info.state = IODeviceState::Disconnected;

            info.name = info.manufacturer.empty()
                            ? info.model
                            : info.manufacturer + " " + info.model;
            if (info.name.empty()) {
                info.name = device.name;
            }
            if (device.type) {
                info.description = device.type;
            }

            // SANE device names carry their backend and connection, e.g.
            // "escl:https://…" or "genesys:libusb:001:004".
            const std::string name = device.name;
            if (name.rfind("net:", 0) == 0 || name.rfind("escl:", 0) == 0 ||
                name.rfind("airscan:", 0) == 0) {
                info.transport = IODeviceTransport::Network;
            } else if (name.find("libusb:") != std::string::npos ||
                       name.find("usb") != std::string::npos) {
                info.transport = IODeviceTransport::USB;
            }

            scanners.push_back(std::make_shared<SaneScannerDevice>(info));
        }
    }

    SaneLibrary::Release();
    return scanners;
}

}  // namespace

namespace Internal {

void RegisterSaneScannerBackend(IODeviceManager& manager) {
    manager.RegisterEnumerator(IODeviceCategory::Scanner, "SANE", EnumerateSaneScanners);

    // SANE finds driverless network scanners too, and the eSCL backend has
    // them already: one scanner, one entry. Ours is the one kept, because it
    // keeps the JPEG the scanner sent and is the same on every platform.
    manager.SetDuplicateFilter(
        IODeviceCategory::Scanner, [](const IODeviceInfo& device, const IODeviceInfo& other) {
            return device.backend == "SANE" && other.backend == "eSCL" &&
                   SaneDeviceIsEsclScanner(device, other);
        });
}

}  // namespace Internal
}  // namespace UltraCanvas

#endif  // __linux__ && ULTRACANVAS_HAS_SANE
