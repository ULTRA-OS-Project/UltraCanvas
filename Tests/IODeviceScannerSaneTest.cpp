// Tests/IODeviceScannerSaneTest.cpp
// The SANE backend (OS/Linux/UltraCanvasLinuxIODeviceScanner.cpp) against a
// libsane that is not there: the sane_* functions it calls are defined in this
// file and behave like a duplex office scanner whose driver is particular -
// as drivers are. So what depends on the order of the calls, and on a driver
// saying no, is tested without a scanner and without SANE installed.
//
// The scanner scripted here:
//
//   - scans both sides of a sheet in one pass and hands the back over as the
//     page after the front; sane_cancel() drops what it has ready, as SANE's
//     documentation says it does, and ejects the sheet;
//   - has Brother's mode names, and refuses any other - keeping the mode set;
//   - takes longer sheets in its feeder than on its glass, and says so only
//     for the source it is set to;
//   - rounds a resolution it does not have to the nearest it does;
//   - has a brightness that only works in colour and grey.
// Author: UltraCanvas Framework

#include "IODeviceManager/UltraCanvasIODeviceManager.h"
#include "IODeviceManager/UltraCanvasIODeviceScanner.h"

#include <sane/sane.h>
#include <sane/saneopts.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

// ============================================================================
// THE DRIVER
// ============================================================================

namespace {

enum Option : SANE_Int {
    kCount, kMode, kSource, kResolution, kBrightness, kTop, kLeft, kRight, kBottom, kOptions
};

const SANE_String_Const kModes[] = {"Black & White", "Gray[Error Diffusion]", "True Gray",
                                    "24bit Color", "24bit Color[Fast]", nullptr};
const SANE_String_Const kSources[] = {"FlatBed", "Automatic Document Feeder(left aligned)",
                                      "Automatic Document Feeder(left aligned,Duplex)", nullptr};
constexpr int kPixels = 16;
constexpr int kLines = 4;

struct FakeDriver {
    std::string mode = "24bit Color";
    std::string source = "FlatBed";
    SANE_Word resolution = 300;
    SANE_Word brightness = 7;       // what its owner set in another program
    SANE_Word corners[4] = {0, 0, SANE_FIX(215.9), SANE_FIX(297.0)};

    int sheets = 0;                 // in the feeder
    bool backWaiting = false;       // the back of a sheet, scanned already
    int page = 0;                   // the page being read, as a shade
    int linesLeft = 0;
    SANE_Status startStatus = SANE_STATUS_GOOD;
    int startsBeforeStatus = 0;

    int cancels = 0;
    int pagesRead = 0;

    SANE_Option_Descriptor options[kOptions];
    SANE_Range width{0, SANE_FIX(215.9), 0};
    SANE_Range height{0, SANE_FIX(297.0), 0};
    SANE_Range range{-50, 50, 1};
    SANE_Word resolutions[4] = {3, 150, 300, 600};

    bool Duplex() const { return source == kSources[2]; }
    bool Feeder() const { return source != kSources[0]; }
    bool Colour() const { return mode.find("Color") != std::string::npos; }
    bool OneBit() const { return mode == kModes[0] || mode == kModes[1]; }
};

FakeDriver driver;

void Describe(Option which, const char* name, SANE_Value_Type type, SANE_Int size) {
    SANE_Option_Descriptor& option = driver.options[which];
    option = SANE_Option_Descriptor();
    option.name = name;
    option.title = name;
    option.desc = name;
    option.type = type;
    option.size = size;
    option.cap = SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT;
    option.constraint_type = SANE_CONSTRAINT_NONE;
}

void DescribeAll() {
    constexpr SANE_Int word = sizeof(SANE_Word);
    Describe(kCount, "", SANE_TYPE_INT, word);
    driver.options[kCount].cap = SANE_CAP_SOFT_DETECT;
    Describe(kMode, SANE_NAME_SCAN_MODE, SANE_TYPE_STRING, 32);
    driver.options[kMode].constraint_type = SANE_CONSTRAINT_STRING_LIST;
    driver.options[kMode].constraint.string_list = kModes;
    Describe(kSource, SANE_NAME_SCAN_SOURCE, SANE_TYPE_STRING, 64);
    driver.options[kSource].constraint_type = SANE_CONSTRAINT_STRING_LIST;
    driver.options[kSource].constraint.string_list = kSources;
    Describe(kResolution, SANE_NAME_SCAN_RESOLUTION, SANE_TYPE_INT, word);
    driver.options[kResolution].constraint_type = SANE_CONSTRAINT_WORD_LIST;
    driver.options[kResolution].constraint.word_list = driver.resolutions;
    Describe(kBrightness, SANE_NAME_BRIGHTNESS, SANE_TYPE_INT, word);
    driver.options[kBrightness].constraint_type = SANE_CONSTRAINT_RANGE;
    driver.options[kBrightness].constraint.range = &driver.range;
    if (driver.OneBit()) driver.options[kBrightness].cap |= SANE_CAP_INACTIVE;
    const char* corners[] = {SANE_NAME_SCAN_TL_Y, SANE_NAME_SCAN_TL_X, SANE_NAME_SCAN_BR_X,
                             SANE_NAME_SCAN_BR_Y};
    for (int i = 0; i < 4; ++i) {
        const Option which = static_cast<Option>(kTop + i);
        Describe(which, corners[i], SANE_TYPE_FIXED, word);
        driver.options[which].constraint_type = SANE_CONSTRAINT_RANGE;
        driver.options[which].constraint.range = i == 0 || i == 3 ? &driver.height : &driver.width;
    }
}

}  // namespace

extern "C" {

SANE_Status sane_init(SANE_Int* version, SANE_Auth_Callback) {
    if (version) *version = SANE_VERSION_CODE(1, 0, 0);
    return SANE_STATUS_GOOD;
}

void sane_exit(void) {}

SANE_Status sane_get_devices(const SANE_Device*** list, SANE_Bool) {
    static const SANE_Device office = {"fake:office", "Acme", "Office", "sheetfed scanner"};
    static const SANE_Device* devices[] = {&office, nullptr};
    *list = devices;
    return SANE_STATUS_GOOD;
}

SANE_Status sane_open(SANE_String_Const, SANE_Handle* handle) {
    DescribeAll();
    *handle = &driver;
    return SANE_STATUS_GOOD;
}

void sane_close(SANE_Handle) {}

const SANE_Option_Descriptor* sane_get_option_descriptor(SANE_Handle, SANE_Int option) {
    return option >= 0 && option < kOptions ? &driver.options[option] : nullptr;
}

SANE_Status sane_control_option(SANE_Handle, SANE_Int option, SANE_Action action, void* value,
                                SANE_Int* info) {
    if (option < 0 || option >= kOptions) return SANE_STATUS_INVAL;
    if (!SANE_OPTION_IS_ACTIVE(driver.options[option].cap)) return SANE_STATUS_INVAL;
    if (info) *info = 0;
    SANE_Word* number = option == kResolution ? &driver.resolution
                        : option == kBrightness ? &driver.brightness
                        : option >= kTop ? &driver.corners[option - kTop]
                                         : nullptr;
    std::string* text = option == kMode ? &driver.mode
                        : option == kSource ? &driver.source
                                            : nullptr;
    if (action == SANE_ACTION_GET_VALUE) {
        if (option == kCount) {
            *static_cast<SANE_Word*>(value) = kOptions;
        } else if (text) {
            std::strcpy(static_cast<char*>(value), text->c_str());
        } else {
            *static_cast<SANE_Word*>(value) = *number;
        }
        return SANE_STATUS_GOOD;
    }
    if (action != SANE_ACTION_SET_VALUE || option == kCount) return SANE_STATUS_UNSUPPORTED;
    if (text) {
        // A name it never offered is refused, and nothing changes.
        const std::string wanted(static_cast<const char*>(value));
        for (const SANE_String_Const* name = driver.options[option].constraint.string_list; *name;
             ++name) {
            if (wanted != *name) continue;
            *text = wanted;
            driver.height.max = driver.Feeder() ? SANE_FIX(355.6) : SANE_FIX(297.0);
            DescribeAll();
            if (info) *info = SANE_INFO_RELOAD_OPTIONS;
            return SANE_STATUS_GOOD;
        }
        return SANE_STATUS_INVAL;
    }
    SANE_Word wanted = *static_cast<SANE_Word*>(value);
    if (option == kResolution) {
        wanted = *std::min_element(
            driver.resolutions + 1, driver.resolutions + 4, [&](SANE_Word a, SANE_Word b) {
                return std::abs(a - wanted) < std::abs(b - wanted);
            });
    }
    *number = wanted;
    return SANE_STATUS_GOOD;
}

SANE_Status sane_start(SANE_Handle) {
    if (driver.startStatus != SANE_STATUS_GOOD && driver.startsBeforeStatus-- <= 0) {
        return driver.startStatus;
    }
    if (driver.Feeder()) {
        if (driver.backWaiting) {
            driver.backWaiting = false;
        } else if (driver.sheets > 0) {
            --driver.sheets;
            driver.backWaiting = driver.Duplex();
        } else {
            return SANE_STATUS_NO_DOCS;
        }
    }
    ++driver.page;
    driver.linesLeft = kLines;
    return SANE_STATUS_GOOD;
}

SANE_Status sane_get_parameters(SANE_Handle, SANE_Parameters* parameters) {
    parameters->format = driver.Colour() ? SANE_FRAME_RGB : SANE_FRAME_GRAY;
    parameters->last_frame = SANE_TRUE;
    parameters->pixels_per_line = kPixels;
    parameters->lines = kLines;
    parameters->depth = driver.OneBit() ? 1 : 8;
    parameters->bytes_per_line = driver.OneBit() ? kPixels / 8
                                                 : kPixels * (driver.Colour() ? 3 : 1);
    return SANE_STATUS_GOOD;
}

SANE_Status sane_read(SANE_Handle handle, SANE_Byte* data, SANE_Int room, SANE_Int* length) {
    *length = 0;
    if (driver.linesLeft == 0) {
        ++driver.pagesRead;
        return SANE_STATUS_EOF;
    }
    SANE_Parameters parameters;
    sane_get_parameters(handle, &parameters);
    const SANE_Int lines = std::min(driver.linesLeft, room / parameters.bytes_per_line);
    *length = lines * parameters.bytes_per_line;
    std::memset(data, driver.page, static_cast<size_t>(*length));
    driver.linesLeft -= lines;
    return SANE_STATUS_GOOD;
}

void sane_cancel(SANE_Handle) {
    ++driver.cancels;
    driver.backWaiting = false;     // the sheet is ejected, its back unread
    driver.linesLeft = 0;
}

SANE_String_Const sane_strstatus(SANE_Status status) {
    return status == SANE_STATUS_INVAL ? "Invalid argument" : "Something else";
}

}  // extern "C"

// ============================================================================
// THE TESTS
// ============================================================================

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

ScannerDevicePtr FreshScanner() {
    IODeviceManager& manager = IODeviceManager::GetInstance();
    manager.Shutdown();
    driver = FakeDriver();
    manager.Initialize();
    manager.EnumerateDevices(IODeviceCategory::Scanner);
    auto scanner = std::dynamic_pointer_cast<ScannerDevice>(
        manager.GetDevice(IODeviceCategory::Scanner, 0));
    if (scanner) scanner->Connect();
    return scanner;
}

// The shade of every page of a run: which pages arrived.
std::vector<int> ScanRun(ScannerDevice& scanner, IODeviceResult& result) {
    std::vector<int> shades;
    result = scanner.ScanPages([&](const ScannedImage& image) {
        shades.push_back(image.data.empty() ? -1 : image.data.front());
        return true;
    });
    return shades;
}

void TestBothSidesOfEverySheet() {
    std::cout << "\nBoth sides of every sheet\n";
    auto scanner = FreshScanner();
    ScanConfiguration duplex;
    duplex.source = ScanSource::ADFDuplex;
    duplex.colorMode = ScanColorMode::Grayscale;
    Check(scanner->SetConfiguration(duplex).success, "the duplex feeder is set");

    driver.sheets = 3;
    IODeviceResult result;
    const std::vector<int> pages = ScanRun(*scanner, result);
    Check(result.success && pages == std::vector<int>({1, 2, 3, 4, 5, 6}),
          "three sheets are six pages, in order (" + std::to_string(pages.size()) + ")");
    Check(driver.cancels == 1, "sane_cancel once, when the run is over");

    driver.sheets = 2;
    duplex.maxPages = 1;
    scanner->SetConfiguration(duplex);
    driver.cancels = 0;
    ScanRun(*scanner, result);
    Check(driver.cancels == 1, "and at a page limit too");
}

void TestTheDriversOwnNames() {
    std::cout << "\nThe driver's own names for its modes\n";
    auto scanner = FreshScanner();
    const ScanCapabilities caps = scanner->GetCapabilities();
    Check(caps.colorModes.size() == 4, "black and white, dithered, grey and colour are offered");
    Check(caps.sources.size() == 3, "and all three sources");

    ScanConfiguration wanted;
    const auto modeFor = [&](ScanColorMode mode) {
        wanted.colorMode = mode;
        return scanner->SetConfiguration(wanted).success ? driver.mode : std::string("(refused)");
    };
    Check(modeFor(ScanColorMode::Grayscale) == "True Gray", "grey is its True Gray");
    Check(modeFor(ScanColorMode::Lineart) == "Black & White", "one bit is its Black & White");
    Check(modeFor(ScanColorMode::Color) == "24bit Color", "colour is its 24bit Color");

    ScannedImage image;
    Check(scanner->Scan(image).success && image.channels == 3 &&
              image.colorMode == ScanColorMode::Color,
          "and a colour page comes back in colour");
}

void TestTheAreaOfEachSource() {
    std::cout << "\nAn area for each source\n";
    auto scanner = FreshScanner();
    driver.source = kSources[0];
    const ScanCapabilities caps = scanner->GetCapabilities();
    Check(caps.MaxAreaFor(ScanSource::Flatbed).bottomHundredthsMM == 29700 &&
              caps.MaxAreaFor(ScanSource::ADF).bottomHundredthsMM == 35560 &&
              caps.maxArea.bottomHundredthsMM == 35560,
          "the glass and the feeder each have their own");
    Check(driver.source == kSources[0], "asking put the source back");

    // Corners: top, left, right, bottom.
    const auto corner = [](int which) { return SANE_UNFIX(driver.corners[which]); };
    ScanConfiguration wanted;
    wanted.source = ScanSource::Flatbed;
    wanted.area.leftHundredthsMM = 1000;
    wanted.area.topHundredthsMM = 2000;
    wanted.area.rightHundredthsMM = 9000;
    wanted.area.bottomHundredthsMM = 7000;
    scanner->SetConfiguration(wanted);
    Check(std::abs(corner(1) - 10.0) < 0.01 && std::abs(corner(0) - 20.0) < 0.01 &&
              std::abs(corner(2) - 90.0) < 0.01 && std::abs(corner(3) - 70.0) < 0.01,
          "a part of the glass is set");
    wanted.area = ScanArea();
    scanner->SetConfiguration(wanted);
    Check(corner(0) == 0.0 && corner(1) == 0.0 && std::abs(corner(2) - 215.9) < 0.01 &&
              std::abs(corner(3) - 297.0) < 0.01,
          "and none asked for afterwards is all of it, not that part again");
    wanted.source = ScanSource::ADF;
    scanner->SetConfiguration(wanted);
    Check(std::abs(corner(3) - 355.6) < 0.01, "all of it in the feeder is longer");
}

void TestWhatTheDriverDecided() {
    std::cout << "\nWhat the driver made of a setting\n";
    auto scanner = FreshScanner();
    driver.resolutions[3] = 400;    // has 400 where the capabilities said 600
    ScanConfiguration wanted;
    wanted.resolutionDpi = 600;
    wanted.brightness = 100;
    Check(scanner->SetConfiguration(wanted).success, "the settings are taken");
    ScannedImage image;
    scanner->Scan(image);
    Check(image.resolutionDpi == 400, "a page carries the resolution it was scanned at");
    Check(driver.brightness == 50, "brightness is on the driver's scale");

    wanted.brightness.reset();
    scanner->SetConfiguration(wanted);
    Check(driver.brightness == 7, "and goes back to what it was when it is not asked for");

    wanted.brightness = 20;
    wanted.colorMode = ScanColorMode::Lineart;
    const IODeviceResult refused = scanner->SetConfiguration(wanted);
    Check(refused.code == IODeviceResultCode::NotSupported,
          "a setting that does nothing in the mode asked for is said (" + refused.message + ")");
}

void TestWhatIsWrongAtTheScanner() {
    std::cout << "\nWhat is wrong at the scanner\n";
    auto scanner = FreshScanner();
    ScanConfiguration feeder;
    feeder.source = ScanSource::ADF;
    scanner->SetConfiguration(feeder);

    IODeviceResult result;
    ScanRun(*scanner, result);
    Check(!result.success && scanner->GetLastScanProblem() == ScanProblem::FeederEmpty,
          "no paper");

    driver.sheets = 5;
    driver.startStatus = SANE_STATUS_JAMMED;
    driver.startsBeforeStatus = 2;
    const std::vector<int> pages = ScanRun(*scanner, result);
    Check(pages.size() == 2 && result.code == IODeviceResultCode::HardwareError &&
              scanner->GetLastScanProblem() == ScanProblem::PaperJam,
          "a jam at the third sheet: two pages kept, and not taken for the end of the stack");

    driver.startStatus = SANE_STATUS_COVER_OPEN;
    driver.startsBeforeStatus = 0;
    ScanRun(*scanner, result);
    Check(scanner->GetLastScanProblem() == ScanProblem::CoverOpen, "the cover open");
}

}  // namespace

int main() {
    std::cout << "SANE backend tests\n==================\n";

    // Only this backend: the camera one beside it looks at real hardware.
    if (!FreshScanner()) {
        std::cout << "[FAIL] the backend did not list the scanner\n";
        return 1;
    }
    TestBothSidesOfEverySheet();
    TestTheDriversOwnNames();
    TestTheAreaOfEachSource();
    TestWhatTheDriverDecided();
    TestWhatIsWrongAtTheScanner();
    IODeviceManager::GetInstance().Shutdown();

    std::cout << "\n" << (g_failures ? std::to_string(g_failures) + " test(s) FAILED\n"
                                     : std::string("All SANE backend tests passed.\n"));
    return g_failures ? 1 : 0;
}
