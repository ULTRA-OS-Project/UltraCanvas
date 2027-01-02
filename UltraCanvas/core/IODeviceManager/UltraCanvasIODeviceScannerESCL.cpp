// core/IODeviceManager/UltraCanvasIODeviceScannerESCL.cpp
// The eSCL scanner backend: driverless network scanning over HTTP.
//
// This is in core/ rather than under OS/ because there is nothing
// platform-specific in it. eSCL is HTTP and XML, so the same file serves
// Linux, macOS and Windows - which is the point of choosing it over WIA,
// TWAIN and ICA, each of which would be one platform's worth of work for one
// platform's worth of scanners.
//
// The protocol arithmetic lives next door in ...ESCLProtocol.cpp so it can be
// tested without a network; this file is the part that needs one.
// Author: UltraCanvas Framework / ULTRA OS

#include "IODeviceManager/UltraCanvasIODeviceScannerESCL.h"

#if defined(ULTRACANVAS_HAS_NET)

#include "IODeviceManager/UltraCanvasIODeviceManager.h"
#include "IODeviceManager/UltraCanvasIODeviceScannerESCLProtocol.h"
#include "IODeviceManager/UltraCanvasIODeviceTlsTrust.h"
#include "UltraCanvasImage.h"
#include "UltraNet/UltraNetHttp.h"
#include "UltraNet/UltraNetPlugins.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>

namespace UltraCanvas {

namespace {

// How long to wait for each call. A scan is slow - a page at 600 dpi can take
// a minute - so the page fetch gets far longer than the metadata calls, which
// should answer at once or be treated as unreachable.
constexpr int kMetadataTimeoutMs = 10000;
constexpr int kScanTimeoutMs = 180000;

// HTTP 503 is how a scanner says "not yet": it is warming up, finishing the
// job before, or the page is still going through. It is asked again after a
// pause, this often, unless its status says what is really wrong - and for a
// page for as long as the status says the scanner is working, up to
// kScanTimeoutMs. The numbers are sane-airscan's, which has met more scanners
// than this has.
constexpr std::chrono::milliseconds kRetryPause{1000};
constexpr int kStartAttempts = 10;
constexpr int kPageAttempts = 30;
// Idle and out of paper, and still "not yet" this often in a row: the run is
// over. Not at the first time - the last sheet has left the tray, which then
// says it is empty, while the sheet is still being read.
constexpr int kEmptyAttempts = 3;

UltraNetHttpOptions MetadataOptions() {
    UltraNetHttpOptions options;
    options.timeoutMs = kMetadataTimeoutMs;
    options.connectTimeoutMs = 5000;
    return options;
}

// Every call to the scanner goes through here, so one reached over https://
// is trusted on first use (UltraCanvasIODeviceTlsTrust.h) whichever call
// reaches it first.
UltraNetResult Send(UltraNetHttpMethod method, const std::string& url,
                    UltraNetResponse& response, const UltraNetHttpOptions& options,
                    const std::vector<uint8_t>& body = {}) {
    UltraNetHttpRequest request;
    request.url = url;
    request.method = method;
    request.body = body;
    request.options = options;
    return Internal::DeviceHttpRequest(request, response);
}

// ============================================================================
// DECODING A PAGE
// ============================================================================

// eSCL hands back an encoded image - JPEG almost always - while ScannedImage
// holds raw pixels. Decoding goes through the same image stack the rest of
// UltraCanvas uses rather than a second one written for scanning.
IODeviceResult DecodePage(const std::vector<uint8_t>& encoded,
                          ScanColorMode wanted, ScannedImage& out) {
    if (encoded.empty()) {
        return IODeviceResult::Error(IODeviceResultCode::MediaError,
                                     "The scanner returned an empty page");
    }

    // The image library has to be initialised before anything is decoded, and
    // decoding without it does not fail - it crashes, somewhere inside the
    // library, with a message about an unclassed type. An application built
    // on UltraCanvas normally initialises it at startup, but a scan can be
    // driven by a tool that never opened a window, and a backend that dies
    // because its host did not call something is a bad way to find that out.
    //
    // Doing it here is safe: the underlying init is idempotent, so a second
    // call from an application that already did it is a no-op, and once_flag
    // keeps concurrent scans from racing into it.
    static std::once_flag imagingReady;
    static bool imagingOk = false;
    std::call_once(imagingReady, []() {
        imagingOk = UCImageRaster::InitializeImageSubsysterm("UltraCanvasScanner");
    });
    if (!imagingOk) {
        return IODeviceResult::Error(
            IODeviceResultCode::BackendUnavailable,
            "The image library could not be started, so a scanned page cannot "
            "be decoded");
    }

    std::shared_ptr<UCImageRaster> image = UCImageRaster::LoadFromMemory(encoded);

    // Not IsValid(): that also requires a file name, and an image decoded
    // from memory has none. Width and the error slot are what actually say
    // whether the decode worked.
    if (!image || image->GetWidth() <= 0 || !image->errorMessage.empty()) {
        return IODeviceResult::Error(
            IODeviceResultCode::MediaError,
            "Could not decode the page the scanner returned" +
                (image && !image->errorMessage.empty()
                     ? ": " + image->errorMessage
                     : std::string()));
    }

    std::shared_ptr<UCPixmapCairo> pixmap = image->GetPixmap();
    const uint32_t* pixels = pixmap ? pixmap->GetPixelData() : nullptr;
    if (!pixels) {
        return IODeviceResult::Error(IODeviceResultCode::MediaError,
                                     "The decoded page had no pixels");
    }

    const int width = pixmap->GetRawWidth();
    const int height = pixmap->GetRawHeight();
    if (width <= 0 || height <= 0) {
        return IODeviceResult::Error(IODeviceResultCode::MediaError,
                                     "The decoded page had no size");
    }

    const bool grey = wanted == ScanColorMode::Grayscale ||
                      wanted == ScanColorMode::Lineart ||
                      wanted == ScanColorMode::Halftone;
    const int channels = grey ? 1 : 3;

    out.width = width;
    out.height = height;
    out.bitsPerSample = 8;
    out.channels = channels;
    out.bytesPerLine = width * channels;
    out.colorMode = grey ? ScanColorMode::Grayscale : ScanColorMode::Color;
    out.data.clear();
    out.data.reserve(static_cast<size_t>(out.bytesPerLine) *
                     static_cast<size_t>(height));

    for (int y = 0; y < height; ++y) {
        const uint32_t* row = pixels + static_cast<size_t>(y) *
                                       static_cast<size_t>(width);
        for (int x = 0; x < width; ++x) {
            // 32-bit native-endian ARGB, alpha-premultiplied. A scanned page
            // is opaque, so the premultiplication is the identity and the
            // channels come out as they went in.
            const uint32_t pixel = row[x];
            const uint8_t r = static_cast<uint8_t>((pixel >> 16) & 0xFFu);
            const uint8_t g = static_cast<uint8_t>((pixel >> 8) & 0xFFu);
            const uint8_t b = static_cast<uint8_t>(pixel & 0xFFu);

            if (grey) {
                // Rec. 601 luma, as everywhere else in this codebase.
                out.data.push_back(static_cast<uint8_t>(
                    (r * 299u + g * 587u + b * 114u) / 1000u));
            } else {
                out.data.push_back(r);
                out.data.push_back(g);
                out.data.push_back(b);
            }
        }
    }
    return IODeviceResult::Ok();
}

// "image/jpeg" or "image/png" from the picture's first bytes; empty for
// anything else. Read rather than taken from the Content-Type header, which
// some scanners leave as application/octet-stream.
std::string EncodedPictureFormat(const std::vector<uint8_t>& encoded) {
    if (encoded.size() > 3 && encoded[0] == 0xFF && encoded[1] == 0xD8) return "image/jpeg";
    if (encoded.size() > 8 && encoded[0] == 0x89 && encoded[1] == 'P' && encoded[2] == 'N' &&
        encoded[3] == 'G') {
        return "image/png";
    }
    return std::string();
}

// ============================================================================
// THE DEVICE
// ============================================================================

class EsclScannerDevice : public ScannerDevice {
public:
    EsclScannerDevice(const IODeviceInfo& info, std::string baseUrl)
        : ScannerDevice(info), base(std::move(baseUrl)) {}

    ~EsclScannerDevice() override {
        // The job belongs to the scanner until somebody cancels it, and a
        // scanner that thinks a job is still running will refuse the next
        // one. Releasing it here costs one request and saves the next caller
        // a DeviceBusy they did nothing to deserve.
        AbandonJob();
    }

protected:
    IODeviceResult DoConnect() override {
        // eSCL has no session to open, so connecting means confirming that
        // something answering eSCL is really there - which also gets the
        // capabilities, the only document worth having up front.
        ScanCapabilities fresh;
        return DoGetCapabilities(fresh);
    }

    void DoDisconnect() override { AbandonJob(); }

    IODeviceResult DoGetCapabilities(ScanCapabilities& outCapabilities) override {
        UltraNetResponse response;
        const UltraNetResult result = Send(
            UltraNetHttpMethod::Get, base + "/ScannerCapabilities", response, MetadataOptions());

        if (!result.success) {
            return IODeviceResult::BackendError(
                IODeviceResultCode::ConnectionFailed,
                "Could not reach the scanner at " + base +
                    (result.message.empty() ? std::string() : ": " + result.message),
                response.statusCode, GetDeviceId());
        }
        if (!response.IsSuccess()) {
            return IODeviceResult::BackendError(
                IODeviceResultCode::BackendError,
                "The scanner refused to describe itself (HTTP " +
                    std::to_string(response.statusCode) + ")",
                response.statusCode, GetDeviceId());
        }

        EsclScannerDescription described;
        IODeviceResult parsed =
            ParseEsclCapabilities(response.GetBodyAsString(), described);
        if (!parsed.success) {
            parsed.deviceId = GetDeviceId();
            return parsed;
        }

        outCapabilities = described.capabilities;
        documentFormat = ChooseFormat(described.documentFormats);
        description = described;

        // A scanner named only by its address in ULTRACANVAS_ESCL_SCANNERS
        // is called what it says it is now, as an IPP printer is once it has
        // described itself - and so is a certificate trusted for it.
        IODeviceInfo info = GetDeviceInfo();
        if (FillInEsclIdentity(info, described)) {
            UpdateDeviceInfo(info);
            Internal::NoteDeviceTlsName(info.connectionPath, info.name);
        }
        return IODeviceResult::Ok(GetDeviceId());
    }

    IODeviceResult DoApplyConfiguration(const ScanConfiguration& applied) override {
        // eSCL has no endpoint that holds settings: they travel with each
        // job. So there is nothing to send, and the only thing that matters
        // is that a run already in progress does not keep using the old ones.
        (void)applied;
        AbandonJob();
        return IODeviceResult::Ok(GetDeviceId());
    }

    IODeviceResult DoScanPage(ScannedImage& image) override;

    // Closes the job: a page limit or a caller that has enough stops a feeder
    // run with sheets still to come, and a job left open makes the scanner
    // turn the next one down as busy.
    void DoEndScan() override { AbandonJob(); }

    void DoCancelScan() override {
        // **Only signals**, and ScannerDevice has done that already. This runs
        // on a different thread from the one inside DoScanPage, and jobUrl
        // belongs to that thread - releasing the job here would race a
        // request that is using it, and issuing an HTTP DELETE from a
        // function documented to only signal would block the caller of
        // CancelScan() as well.
        //
        // The scanning thread sees the flag within about a second, in the
        // middle of a page too (FetchPage), and closes the job itself.
    }

private:
    // eSCL scanners must offer JPEG, and most offer more. JPEG is chosen
    // where it exists because it is the one every scanner can produce and the
    // one the image stack always decodes; PDF would need the PDF plugin, and
    // a page of it would have to be rasterised back down anyway.
    static std::string ChooseFormat(const std::vector<std::string>& offered) {
        for (const char* preferred : {"image/jpeg", "image/png"}) {
            if (std::find(offered.begin(), offered.end(), preferred) != offered.end()) {
                return preferred;
            }
        }
        // Nothing recognised: say nothing and let the scanner pick its own
        // default, which is likelier to work than naming a type it rejected.
        return std::string();
    }

    // Waits before asking again. False when the scan was cancelled meanwhile.
    bool PauseBeforeRetry() const {
        const auto until = std::chrono::steady_clock::now() + kRetryPause;
        while (std::chrono::steady_clock::now() < until) {
            if (!ShouldContinueScanning()) return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        return ShouldContinueScanning();
    }

    IODeviceResult CancelledResult() const {
        return IODeviceResult::Error(IODeviceResultCode::Cancelled,
                                     "The scan was cancelled", GetDeviceId());
    }

    // What the scanner says it is doing. Everything unknown when it does not
    // answer, which is no reason to fail a scan that may still go on.
    EsclScannerStatus AskStatus() {
        EsclScannerStatus status;
        UltraNetResponse response;
        const UltraNetResult result = Send(UltraNetHttpMethod::Get, base + "/ScannerStatus",
                                           response, MetadataOptions());
        if (result.success && response.IsSuccess()) {
            ParseEsclScannerStatus(response.GetBodyAsString(), status);
        }
        // The glass does not care what the feeder is doing.
        if (!ScanSourceIsFeeder(configuration.source)) {
            status.feeder = ScanProblem::NoProblem;
        }
        return status;
    }

    static bool NeedsSomebody(ScanProblem problem) {
        return problem == ScanProblem::PaperJam || problem == ScanProblem::CoverOpen ||
               problem == ScanProblem::MultiplePages;
    }

    IODeviceResult StartJob() {
        const std::string settings =
            BuildEsclScanSettings(configuration, documentFormat, description);

        UltraNetHttpOptions options = MetadataOptions();
        options.headers.Set("Content-Type", "text/xml");

        UltraNetResponse response;
        UltraNetResult result;
        const std::vector<uint8_t> body(settings.begin(), settings.end());
        for (int attempt = 1;; ++attempt) {
            response = UltraNetResponse();
            result = Send(UltraNetHttpMethod::Post, base + "/ScanJobs", response, options, body);
            if (response.statusCode == 201 || response.statusCode == 0) break;

            // Turned down. A job it cannot do for want of paper, or with its
            // cover open, comes back as 503 or 409 like any other refusal.
            const EsclScannerStatus status = AskStatus();
            if (NeedsSomebody(status.feeder)) {
                return ScanStoppedBy(status.feeder, response.statusCode);
            }
            if (status.feeder == ScanProblem::FeederEmpty &&
                status.state != EsclScannerStatus::State::Busy) {
                return ScanStoppedBy(ScanProblem::FeederEmpty, response.statusCode);
            }
            if (response.statusCode != 503) break;
            if (attempt >= kStartAttempts) {
                return ScanStoppedBy(ScanProblem::Busy, response.statusCode);
            }
            if (!PauseBeforeRetry()) return CancelledResult();
        }

        if (response.statusCode == 0) {
            return IODeviceResult::BackendError(
                IODeviceResultCode::CommunicationError,
                "Could not ask the scanner to start: " + result.message,
                response.statusCode, GetDeviceId());
        }
        if (response.statusCode != 201) {
            return IODeviceResult::BackendError(
                IODeviceResultCode::BackendError,
                "The scanner would not start the job (HTTP " +
                    std::to_string(response.statusCode) + ")",
                response.statusCode, GetDeviceId());
        }

        jobUrl = ResolveEsclJobUrl(base, response.headers.Get("Location"));
        if (jobUrl.empty()) {
            return IODeviceResult::BackendError(
                IODeviceResultCode::BackendError,
                "The scanner started a job but did not say where it is",
                response.statusCode, GetDeviceId());
        }
        return IODeviceResult::Ok(GetDeviceId());
    }

    void AbandonJob() {
        if (jobUrl.empty()) return;
        const std::string url = jobUrl;
        jobUrl.clear();

        UltraNetResponse response;
        // Best effort: the run is over either way, and a scanner that has
        // already finished the job answers 404 here, which is not a problem.
        Send(UltraNetHttpMethod::Delete, url, response, MetadataOptions());
    }

    std::string base;
    std::string documentFormat = "image/jpeg";
    EsclScannerDescription description;
    std::string jobUrl;
};

// One GET that CancelScan() can break off: libcurl asks this while the page
// comes in, and about once a second while the scanner is silent. Only around
// that request - the DELETE which then closes the job has to get through, and
// a POST broken off could leave a job behind whose address nobody heard.
class AbortWhen {
public:
    explicit AbortWhen(std::function<bool()> wanted) {
        previous = UltraNet_SetThreadAbortCheck({});
        UltraNet_SetThreadAbortCheck([outer = previous, wanted = std::move(wanted)] {
            return wanted() || (outer && outer());
        });
    }
    ~AbortWhen() { UltraNet_SetThreadAbortCheck(std::move(previous)); }
    AbortWhen(const AbortWhen&) = delete;
    AbortWhen& operator=(const AbortWhen&) = delete;

private:
    std::function<bool()> previous;
};

IODeviceResult EsclScannerDevice::DoScanPage(ScannedImage& image) {
    // A job covers a whole run, not a page: the feeder keeps handing sheets
    // to the same job until it empties. So one is started only when none is
    // open, and the page fetch below is what repeats.
    if (jobUrl.empty()) {
        IODeviceResult started = StartJob();
        if (!started.success) return started;
    }

    const bool feeder = ScanSourceIsFeeder(configuration.source);
    const auto started = std::chrono::steady_clock::now();
    const auto waited = [&] {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now() - started).count();
    };

    UltraNetResponse response;
    UltraNetResult result;
    int empty = 0;
    for (int attempt = 1;; ++attempt) {
        UltraNetHttpOptions options;
        options.timeoutMs = kScanTimeoutMs;
        options.connectTimeoutMs = 5000;
        response = UltraNetResponse();
        {
            AbortWhen cancelled([this] { return !ShouldContinueScanning(); });
            result = Send(UltraNetHttpMethod::Get, jobUrl + "/NextDocument", response, options);
        }
        if (!ShouldContinueScanning()) {
            AbandonJob();
            return CancelledResult();
        }
        if (response.statusCode != 503) break;

        // Not yet, or not at all: the status tells them apart.
        const EsclScannerStatus status = AskStatus();
        if (NeedsSomebody(status.feeder)) {
            AbandonJob();
            return ScanStoppedBy(status.feeder, response.statusCode);
        }
        const bool ranOut = status.feeder == ScanProblem::FeederEmpty &&
                            status.state == EsclScannerStatus::State::Idle;
        empty = ranOut ? empty + 1 : 0;
        if (empty >= kEmptyAttempts) {
            AbandonJob();
            return ScanStoppedBy(ScanProblem::FeederEmpty, response.statusCode);
        }
        const bool working = status.state == EsclScannerStatus::State::Busy;
        if (waited() >= kScanTimeoutMs || (attempt >= kPageAttempts && !working)) {
            AbandonJob();
            return ScanStoppedBy(ScanProblem::Busy, response.statusCode);
        }
        if (!PauseBeforeRetry()) {
            AbandonJob();
            return CancelledResult();
        }
    }

    // **404 (or 410) is how eSCL says the feeder is empty.** It ends a run;
    // it does not fail one. Reported as DeviceNotFound, which ScanPages()
    // treats as the end of the run once at least one page has arrived - and
    // as a failure before that, which is right: there was no paper.
    //
    // **But a jam ends a job the same way**, and then the sheets after it are
    // missing from a run that looks complete. Only the status knows, so it is
    // asked before the run is called finished.
    //
    // Checked BEFORE result.success, and that order is the whole point: the
    // HTTP client reports any non-2xx as a failed result, so a 404 arrives
    // here looking exactly like a lost connection. Testing the transport
    // first turns the ordinary end of every feeder run into an error, and
    // the pages already scanned are thrown away with it. A real failure has
    // no status code at all, which is what separates the two.
    if (response.statusCode == 404 || response.statusCode == 410) {
        const EsclScannerStatus status = feeder ? AskStatus() : EsclScannerStatus();
        AbandonJob();
        if (NeedsSomebody(status.feeder)) {
            return ScanStoppedBy(status.feeder, response.statusCode);
        }
        if (feeder) {
            return ScanStoppedBy(ScanProblem::FeederEmpty, response.statusCode);
        }
        return IODeviceResult::BackendError(IODeviceResultCode::BackendError,
                                            "The scanner produced no page for this job",
                                            response.statusCode, GetDeviceId());
    }

    // No status at all means the request never got an answer - the scanner
    // went away, or was never there.
    if (!result.success && response.statusCode == 0) {
        AbandonJob();
        return IODeviceResult::BackendError(
            IODeviceResultCode::CommunicationError,
            "Lost the scanner while fetching a page: " + result.message,
            response.statusCode, GetDeviceId());
    }

    if (!response.IsSuccess()) {
        const EsclScannerStatus status = AskStatus();
        AbandonJob();
        if (NeedsSomebody(status.feeder)) {
            return ScanStoppedBy(status.feeder, response.statusCode);
        }
        return IODeviceResult::BackendError(
            IODeviceResultCode::BackendError,
            "The scanner would not return the page (HTTP " +
                std::to_string(response.statusCode) + ")",
            response.statusCode, GetDeviceId());
    }

    IODeviceResult decoded = DecodePage(response.body, configuration.colorMode, image);
    if (!decoded.success) {
        AbandonJob();
        decoded.deviceId = GetDeviceId();
        return decoded;
    }

    // What the scanner sent is kept as long as it shows what the page does. A
    // colour picture turned into a grey page does not.
    if (image.channels == 3 || EsclPictureIsGrey(response.body)) {
        image.encodedFormat = EncodedPictureFormat(response.body);
        if (!image.encodedFormat.empty()) image.encoded = std::move(response.body);
    }

    image.resolutionDpi = configuration.resolutionDpi;
    ReportProgress(1.0f);   // eSCL reports nothing until the page is whole

    // A flatbed produces one page and then has nothing more to give, so the
    // job is closed immediately. Left open, the next Scan() would fetch from
    // a spent job and read its 404 as an empty feeder on a device that has
    // no feeder.
    if (!ScanSourceIsFeeder(configuration.source)) {
        AbandonJob();
    }
    return IODeviceResult::Ok(GetDeviceId());
}

// ============================================================================
// FINDING SCANNERS
// ============================================================================

// Scanners named outright, as a comma-separated list of base URLs.
//
// This is not a fallback for a broken discovery path so much as the way a
// scanner on another subnet is reached at all: mDNS does not cross routers.
std::vector<std::string> ExplicitScannerUrls() {
    std::vector<std::string> urls;
    const char* setting = std::getenv("ULTRACANVAS_ESCL_SCANNERS");
    if (!setting) return urls;

    std::istringstream list(setting);
    std::string entry;
    while (std::getline(list, entry, ',')) {
        while (!entry.empty() && std::isspace(static_cast<unsigned char>(entry.front()))) {
            entry.erase(0, 1);
        }
        while (!entry.empty() && std::isspace(static_cast<unsigned char>(entry.back()))) {
            entry.pop_back();
        }
        while (!entry.empty() && entry.back() == '/') entry.pop_back();
        if (!entry.empty()) urls.push_back(entry);
    }
    return urls;
}

// Browses for _uscan._tcp through the mDNS plugin.
//
// The plugin is a module loaded at run time, and nothing else in the
// application loads it, so this asks for it itself. Refreshing is idempotent.
std::vector<IODeviceInfo> DiscoverOverMdns() {
    std::vector<IODeviceInfo> found;

    UltraNet_RefreshPlugins();
    std::shared_ptr<IUltraNetPlugin> plugin = UltraNet_GetPlugin("mdns");
    auto* directory = dynamic_cast<IDirectoryProtocolPlugin*>(plugin.get());
    if (!directory) {
        // No plugin here. Not an error: a build without it still reaches
        // every scanner named explicitly.
        return found;
    }

    // Both the plain and the TLS service types, since a scanner may offer
    // either or both - and one offering both is one scanner, listed once.
    // Plain HTTP is browsed first and wins: a scanner's certificate is
    // self-signed in all but a few cases and TLS verification stays on, so
    // the https:// address would fail where the http:// one works. The TLS
    // address is kept in the attributes for a caller that wants it.
    std::map<std::string, size_t> seen;     // scanner identity -> index in found
    struct ServiceType { const char* name; bool tls; };
    for (const ServiceType& service : {ServiceType{"_uscan._tcp", false},
                                       ServiceType{"_uscans._tcp", true}}) {
        UltraNetDirectoryQuery query;
        query.baseDn = service.name;
        query.timeLimitSeconds = 3;

        std::vector<UltraNetDirectoryEntry> entries;
        if (!directory->Search("mdns://", query, entries).success) continue;

        for (const UltraNetDirectoryEntry& entry : entries) {
            auto host = entry.attributes.find("host");
            auto port = entry.attributes.find("port");
            if (host == entry.attributes.end() || host->second.empty()) continue;
            if (port == entry.attributes.end() || port->second.empty()) continue;

            int portNumber = 0;
            try {
                portNumber = std::stoi(port->second[0]);
            } catch (...) {
                continue;
            }

            std::vector<std::string> txt;
            auto records = entry.attributes.find("txt");
            if (records != entry.attributes.end()) txt = records->second;

            const std::string url = EsclBaseUrlFromMdns(host->second[0], portNumber,
                                                        txt, service.tls);
            if (url.empty()) continue;

            const std::string identity = EsclScannerIdentity(txt, host->second[0]);
            if (!identity.empty()) {
                auto known = seen.find(identity);
                if (known != seen.end()) {
                    // The same scanner again: over TLS, or on another
                    // interface or address family.
                    if (service.tls) found[known->second].attributes["escl-tls-url"] = url;
                    continue;
                }
                seen[identity] = found.size();
            }

            IODeviceInfo info;
            info.deviceId = "escl:" + url;
            // The instance name, which is unique on the network and is what a
            // scan dialog should show - two scanners of one model share a
            // "ty" and would be indistinguishable by it. The mDNS plugin's
            // `dn` is the full service name, escaped on Bonjour, so the
            // instance is cut out of it. The model stays in `model`.
            info.name = EsclInstanceFromServiceName(entry.dn);
            if (info.name.empty()) info.name = EsclTxtValue(txt, "ty");
            if (info.name.empty()) info.name = url;
            info.model = EsclTxtValue(txt, "ty");
            info.serialNumber = EsclTxtValue(txt, "uuid");
            info.category = IODeviceCategory::Scanner;
            info.transport = IODeviceTransport::Network;
            info.backend = "eSCL";
            info.connectionPath = url;
            info.location = host->second[0];
            info.attributes["discovery"] = "mdns";
            info.attributes["mdns-name"] = entry.dn;
            // Every address it answered from, for telling it from a scanner
            // another backend knows by address.
            auto ip = entry.attributes.find("ip");
            if (ip != entry.attributes.end()) {
                std::string addresses;
                for (const std::string& address : ip->second) {
                    if (!addresses.empty()) addresses += ' ';
                    addresses += address;
                }
                info.attributes["addresses"] = addresses;
            }
            if (service.tls) info.attributes["escl-tls-url"] = url;
            found.push_back(std::move(info));
        }
    }
    return found;
}

std::vector<IODevicePtr> EnumerateEsclScanners() {
    std::vector<IODeviceInfo> infos = DiscoverOverMdns();

    for (const std::string& url : ExplicitScannerUrls()) {
        const std::string deviceId = "escl:" + url;
        // A scanner named explicitly that mDNS also found is one scanner.
        const bool already = std::any_of(
            infos.begin(), infos.end(),
            [&](const IODeviceInfo& info) { return info.deviceId == deviceId; });
        if (already) continue;

        IODeviceInfo info;
        info.deviceId = deviceId;
        info.name = url;
        info.category = IODeviceCategory::Scanner;
        info.transport = IODeviceTransport::Network;
        info.backend = "eSCL";
        info.connectionPath = url;
        info.attributes["discovery"] = "configured";
        infos.push_back(std::move(info));
    }

    std::vector<IODevicePtr> devices;
    devices.reserve(infos.size());
    for (const IODeviceInfo& info : infos) {
        // So a scanner reached over https:// is listed under its name among
        // the trusted certificates, not only its address.
        Internal::NoteDeviceTlsName(info.connectionPath, info.name);
        devices.push_back(std::make_shared<EsclScannerDevice>(info, info.connectionPath));
    }
    return devices;
}

}  // namespace

namespace Internal {

void RegisterEsclScannerBackend(IODeviceManager& manager) {
    manager.RegisterEnumerator(IODeviceCategory::Scanner, "eSCL",
                               EnumerateEsclScanners);
}

}  // namespace Internal
}  // namespace UltraCanvas

#endif  // ULTRACANVAS_HAS_NET
