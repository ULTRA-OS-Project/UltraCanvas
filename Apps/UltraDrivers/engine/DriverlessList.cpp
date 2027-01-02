// Apps/UltraDrivers/engine/DriverlessList.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "DriverlessList.h"

#include "Devices.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDiskCache.h"
#include "UltraCanvasFileError.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#ifdef ULTRADRIVERS_HAVE_NET
#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"
#endif

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraDrivers {
namespace {

constexpr auto kKeptFor = std::chrono::hours(24 * 30);

// "Unknown  RICOH MP 9002" is "RICOH MP 9002"; "Hewlett Packard" is HP.
std::string CleanName(const std::string& written) {
    std::string name;
    std::istringstream words(written);
    for (std::string word; words >> word;) name += (name.empty() ? "" : " ") + word;
    for (const auto& [start, instead] : { std::pair{ "Unknown ", "" }, { "Hewlett Packard ", "HP " },
                                          { "Hewlett-Packard ", "HP " } })
        if (name.rfind(start, 0) == 0) name.replace(0, std::string(start).size(), instead);
    return name;
}

std::string ReadFile(const std::string& path) {
    std::ifstream in(PathFromUtf8(path), std::ios::binary);
    return { std::istreambuf_iterator<char>(in), {} };
}

std::string Fetch(const std::string& address, const std::function<bool()>& isStopped) {
#ifdef ULTRADRIVERS_HAVE_NET
    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    const auto before = UltraNet_SetThreadAbortCheck(isStopped);
    UltraNetHttpRequest request;
    request.url = address;
    request.options.timeoutMs = 30000;
    request.options.connectTimeoutMs = 10000;
    request.options.maxReceiveSize = int64_t(16) << 20;
    request.headers.Set("User-Agent", "UltraDrivers");
    UltraNetResponse response;
    UltraNet_HttpRequest(request, response);
    UltraNet_SetThreadAbortCheck(before);
    if (response.IsComplete() && response.statusCode == 200) return response.GetBodyAsString();
#else
    (void)address;
    (void)isStopped;
#endif
    return {};
}

} // namespace

std::vector<DriverlessPrinter> ParseDriverlessList(const std::string& json) {
    // [{"model": "_dummy_"}, {"model": "Canon CP910", "airprt": "1", "ippeve": "0"}, ...]
    std::vector<DriverlessPrinter> printers;
    std::unordered_map<std::string, size_t> byKey;
    const JSONValue list = JSON::Parse(json);
    for (const JSONValue& entry : list.GetElements()) {
        const bool airPrint = entry.Get("airprt").GetString() == "1";
        const bool everywhere = entry.Get("ippeve").GetString() == "1";
        DriverlessPrinter printer;
        printer.name = CleanName(entry.Get("model").GetString());
        if (printer.name.empty() || (!airPrint && !everywhere)) continue;
        printer.key = ModelKey(printer.name);
        const auto [known, isNew] = byKey.emplace(printer.key, printers.size());
        if (isNew) printers.push_back(printer);
        std::string& standards = printers[known->second].standards;
        const bool both = (airPrint || standards.find("AirPrint") != std::string::npos) &&
                          (everywhere || standards.find("IPP") != std::string::npos);
        standards = both ? "AirPrint, IPP Everywhere" : airPrint ? "AirPrint" : "IPP Everywhere";
    }
    return printers;
}

std::string DriverlessListFile() {
    const std::string folder = DiskCache::Directory("printers");
    return folder.empty() ? folder : folder + "/driverless.json";
}

std::vector<DriverlessPrinter> LoadDriverlessList(const std::string& cacheFile, const std::function<bool()>& isStopped,
                                                  const std::string& address) {
    std::error_code error;
    const fs::path file = PathFromUtf8(cacheFile);
    const auto written = fs::last_write_time(file, error);
    std::vector<DriverlessPrinter> kept;
    if (!cacheFile.empty() && !error) {
        kept = ParseDriverlessList(ReadFile(cacheFile));
        if (!kept.empty() && fs::file_time_type::clock::now() - written < kKeptFor) return kept;
    }
    const std::string answer = Fetch(address, isStopped);
    std::vector<DriverlessPrinter> printers = ParseDriverlessList(answer);
    if (printers.empty()) return kept;
    if (!cacheFile.empty())
        WriteFileAtomically(cacheFile, [&](const std::string& path) -> std::string {
            std::ofstream out(PathFromUtf8(path), std::ios::binary);
            out << answer;
            out.close();
            return out ? "" : "not written";
        });
    return printers;
}

void AddDriverless(std::vector<KnownPrinter>& printers, const std::vector<DriverlessPrinter>& driverless) {
    std::unordered_map<std::string, const DriverlessPrinter*> byKey;
    for (const DriverlessPrinter& printer : driverless) byKey.emplace(printer.key, &printer);
    std::unordered_set<std::string> named;
    for (KnownPrinter& printer : printers) {
        named.insert(printer.key);
        if (const auto found = byKey.find(printer.key); found != byKey.end()) printer.driverless = found->second->standards;
    }
    for (const DriverlessPrinter& entry : driverless) {
        if (!named.insert(entry.key).second) continue;
        KnownPrinter printer;
        printer.name = entry.name;
        printer.key = entry.key;
        printer.searchText = SearchTextOf(entry.name);
        printer.driverless = entry.standards;
        printers.push_back(std::move(printer));
    }
}

} // namespace UltraDrivers
