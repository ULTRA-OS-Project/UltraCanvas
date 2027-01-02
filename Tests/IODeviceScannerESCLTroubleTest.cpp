// Tests/IODeviceScannerESCLTroubleTest.cpp
// The eSCL backend against network scanners that are not at their best: still
// warming up, out of paper, jammed, or halfway through a page somebody no
// longer wants. Every one of them is a scanner that works; what is tested is
// that the backend waits when it should, stops when it should, says what is
// wrong, and never leaves a job open behind it - which makes the scanner turn
// the next one down as busy.
//
// The scanners are in IODeviceScannerESCLTroubleScanner.py, which starts this
// with their address. Run without one, it is skipped (exit code 77).
// Author: UltraCanvas Framework

#include <cstdlib>
#include <iostream>

#if defined(ULTRACANVAS_HAS_NET)

#include "IODeviceManager/UltraCanvasIODeviceManager.h"
#include "IODeviceManager/UltraCanvasIODeviceScanner.h"
#include "UltraNet/UltraNetHttp.h"

#include <chrono>
#include <future>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;
std::string g_address;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    if (!condition) ++g_failures;
}

void SetEnv(const char* name, const std::string& value) {
#if defined(_WIN32)
    _putenv_s(name, value.c_str());
#else
    setenv(name, value.c_str(), 1);
#endif
}

// How often `request` was sent to a scanner.
int Requests(const std::string& scanner, const std::string& request) {
    UltraNetHttpRequest ask;
    ask.url = g_address + "/" + scanner + "/requests";
    UltraNetResponse response;
    UltraNet_HttpRequest(ask, response);
    const std::string log = "\n" + response.GetBodyAsString() + "\n";
    int count = 0;
    for (size_t at = log.find("\n" + request + "\n"); at != std::string::npos;
         at = log.find("\n" + request + "\n", at + 1)) {
        ++count;
    }
    return count;
}

struct Run {
    IODeviceResult result;
    std::vector<ScannedImage> pages;
    ScanProblem problem = ScanProblem::NoProblem;
    double seconds = 0.0;
};

// A whole run on one of the scanners. `cancelAfter` milliseconds, when not 0,
// is when somebody presses Stop.
Run ScanFrom(const std::string& scanner, ScanSource source, int maxPages = 0, int cancelAfter = 0) {
    Run run;
    auto device = std::dynamic_pointer_cast<ScannerDevice>(
        IODeviceManager::GetInstance().GetDeviceById("escl:" + g_address + "/" + scanner + "/eSCL"));
    if (!device || !device->Connect().success) {
        run.result = IODeviceResult::Error(IODeviceResultCode::DeviceNotFound, "not listed");
        return run;
    }
    ScanConfiguration wanted;
    wanted.source = source;
    wanted.colorMode = ScanColorMode::Grayscale;
    wanted.resolutionDpi = 300;
    wanted.maxPages = maxPages;
    device->SetConfiguration(wanted);

    std::thread somebody;
    if (cancelAfter > 0) {
        somebody = std::thread([device, cancelAfter] {
            std::this_thread::sleep_for(std::chrono::milliseconds(cancelAfter));
            device->CancelScan();
        });
    }
    const auto started = std::chrono::steady_clock::now();
    run.result = device->ScanPages([&](const ScannedImage& image) {
        run.pages.push_back(image);
        return true;
    });
    run.seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    if (somebody.joinable()) somebody.join();
    run.problem = device->GetLastScanProblem();
    return run;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cout << "SKIPPED: no scanner address; run "
                     "IODeviceScannerESCLTroubleScanner.py with this test\n";
        return 77;
    }
    g_address = argv[1];

    std::string urls;
    for (const char* name : {"warming", "jammed", "nopaper", "drained", "stack", "slow"}) {
        urls += (urls.empty() ? "" : ",") + g_address + "/" + name + "/eSCL";
    }
    SetEnv("ULTRACANVAS_ESCL_SCANNERS", urls);
    SetEnv("ULTRACANVAS_DEVICE_BACKENDS", "eSCL");
    IODeviceManager& manager = IODeviceManager::GetInstance();
    manager.Initialize();
    manager.EnumerateDevices(IODeviceCategory::Scanner);

    // All of them at once, as the waiting is most of it.
    const auto scan = [](const char* scanner, ScanSource source, int maxPages = 0,
                         int cancelAfter = 0) {
        return std::async(std::launch::async, ScanFrom, std::string(scanner), source, maxPages,
                          cancelAfter);
    };
    auto warming = scan("warming", ScanSource::Flatbed);
    auto jammed = scan("jammed", ScanSource::ADF);
    auto nopaper = scan("nopaper", ScanSource::ADF);
    auto drained = scan("drained", ScanSource::ADF);
    auto stack = scan("stack", ScanSource::ADF, 2);
    auto slow = scan("slow", ScanSource::Flatbed, 0, 500);

    const std::string release = "DELETE eSCL/ScanJobs/1";

    std::cout << "A scanner that is warming up\n";
    Run run = warming.get();
    Check(run.result.success && run.pages.size() == 1,
          "is waited for, and the page comes (" + run.result.message + ")");
    Check(Requests("warming", "POST eSCL/ScanJobs") == 2 &&
              Requests("warming", "GET eSCL/ScanJobs/1/NextDocument") == 2,
          "asked again once for the job and once for the page");
    Check(!run.pages.empty() && run.pages[0].encodedFormat == "image/png" &&
              !run.pages[0].encoded.empty() && run.pages[0].resolutionDpi == 300,
          "the page carries the picture the scanner sent");

    std::cout << "\nA jam after two pages\n";
    run = jammed.get();
    Check(!run.result.success && run.problem == ScanProblem::PaperJam,
          "is not taken for the end of the stack (" + run.result.message + ")");
    Check(run.pages.size() == 2, "and the two pages are kept");
    Check(Requests("jammed", release) == 1, "the job is closed");

    std::cout << "\nNo paper\n";
    run = nopaper.get();
    Check(!run.result.success && run.problem == ScanProblem::FeederEmpty && run.pages.empty(),
          "a job turned down for it says so (" + run.result.message + ")");
    Check(Requests("nopaper", "POST eSCL/ScanJobs") == 1, "without asking again");

    std::cout << "\nA feeder that runs out without a 404\n";
    run = drained.get();
    Check(run.result.success && run.pages.size() == 1 && run.problem == ScanProblem::NoProblem,
          "ends the run after the page it had");
    Check(Requests("drained", release) == 1, "the job is closed");

    std::cout << "\nA page limit in the middle of a stack\n";
    run = stack.get();
    Check(run.result.success && run.pages.size() == 2, "two pages, as asked");
    Check(Requests("stack", release) == 1, "and the job is closed, not left to time out");

    std::cout << "\nStop, in the middle of a slow page\n";
    run = slow.get();
    Check(run.result.code == IODeviceResultCode::Cancelled, "the run ends as cancelled");
    Check(run.seconds < 10.0,
          "within seconds, not when the page is done (" + std::to_string(run.seconds) + " s)");
    Check(Requests("slow", release) == 1, "and the scanner is told");

    manager.Shutdown();
    std::cout << "\n" << (g_failures ? std::to_string(g_failures) + " test(s) FAILED\n"
                                     : std::string("All tests passed.\n"));
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}

#else

int main() {
    std::cout << "SKIPPED: this build has no UltraNet\n";
    return 77;
}

#endif
