// UltraAI/runtime/src/LocalRuntimeHardware.cpp
// This machine as the runtime sees it, and the pure decisions made from it:
// which bundle, how a model fits, what to put on the engine's command line.
// Author: UltraAI Module

#include "LocalRuntimeInternal.h"

#ifdef ULTRAAI_RUNTIME_HAS_HARDWARE_INFO
#include "UltraCanvasHardwareInfo.h"
#endif

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <thread>

#if defined(__APPLE__)
#include <sys/sysctl.h>
#include <sys/types.h>
#elif defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <sys/sysinfo.h>
#endif

namespace UltraAI {

namespace local_detail {

std::string CurrentPlatformId() {
    std::string os;
#if defined(_WIN32)
    os = "win";
#elif defined(__APPLE__)
    os = "macos";
#elif defined(__linux__)
    os = "linux";
#else
    os = "other";
#endif
    std::string cpu;
#if defined(__x86_64__) || defined(_M_X64)
    cpu = "x64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    cpu = "arm64";
#else
    cpu = "other";
#endif
    return os + "-" + cpu;
}

std::string CurrentMacOsVersion() {
#if defined(__APPLE__)
    char buffer[64] = {};
    size_t size = sizeof(buffer);
    if (sysctlbyname("kern.osproductversion", buffer, &size, nullptr, 0) == 0) {
        return std::string(buffer);
    }
#endif
    return {};
}

bool VersionAtLeast(const std::string& have, const std::string& need) {
    if (need.empty()) return true;
    if (have.empty()) return false;
    auto parts = [](const std::string& v) {
        std::vector<int> out;
        std::stringstream in(v);
        std::string part;
        while (std::getline(in, part, '.')) {
            out.push_back(std::atoi(part.c_str()));
        }
        return out;
    };
    const std::vector<int> a = parts(have), b = parts(need);
    for (size_t i = 0; i < std::max(a.size(), b.size()); ++i) {
        const int x = i < a.size() ? a[i] : 0;
        const int y = i < b.size() ? b[i] : 0;
        if (x != y) return x > y;
    }
    return true;
}

bool EngineVersionOlder(const std::string& version, const std::string& than) {
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    // The digits at `at`, without leading zeros: the longer is the larger.
    const auto number = [&](const std::string& s, size_t& at) {
        while (at < s.size() && s[at] == '0') ++at;
        const size_t from = at;
        while (at < s.size() && digit(s[at])) ++at;
        return s.substr(from, at - from);
    };
    size_t i = 0, j = 0;
    while (i < version.size() && j < than.size()) {
        if (digit(version[i]) && digit(than[j])) {
            const std::string a = number(version, i), b = number(than, j);
            if (a.size() != b.size()) return a.size() < b.size();
            if (a != b) return a < b;
        } else {
            if (version[i] != than[j]) return version[i] < than[j];
            ++i;
            ++j;
        }
    }
    return i >= version.size() && j < than.size();
}

namespace {

// 1.2 x the files, when no requirement is on record: weights plus the KV
// cache and the compute buffers at a modest context.
uint64_t NeedOr(uint64_t stated, uint64_t files) {
    if (stated) return stated;
    return files + files / 5;
}

uint64_t Budget(uint64_t total) { return total - total * 3 / 10; }   // 70 %

uint64_t TotalMemoryFallback() {
#if defined(__linux__)
    struct sysinfo info {};
    if (sysinfo(&info) == 0) return static_cast<uint64_t>(info.totalram) * info.mem_unit;
#elif defined(__APPLE__)
    uint64_t bytes = 0;
    size_t size = sizeof(bytes);
    if (sysctlbyname("hw.memsize", &bytes, &size, nullptr, 0) == 0) return bytes;
#elif defined(_WIN32)
    MEMORYSTATUSEX status {};
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status)) return status.ullTotalPhys;
#endif
    return 0;
}

} // namespace

bool IsIntegratedGpuName(const std::string& vendor, const std::string& model) {
    auto lower = [](std::string text) {
        std::transform(text.begin(), text.end(), text.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    };
    const std::string v = lower(vendor), m = lower(model);
    if (v.find("amd") == std::string::npos && v.find("advanced micro") == std::string::npos) return false;
    // AMD names the graphics inside a processor "... Graphics" - "Radeon(TM)
    // Graphics", "Radeon 780M Graphics", "Radeon 8060S Graphics" - and gives
    // its cards a product line: RX, Pro, VII, Instinct.
    if (m.find("graphics") == std::string::npos) return false;
    for (const char* card : {" rx ", " pro ", " pro(", " wx ", "instinct", "firepro"}) {
        if (m.find(card) != std::string::npos) return false;
    }
    return true;
}

uint64_t SharedGpuMemory(bool integrated, uint64_t reported, uint64_t systemMemory) {
    if (!integrated) return 0;
    // Half the memory is what Windows lends a GPU by default and about what
    // Intel's Linux drivers do; neither says so where the inventory looks.
    const uint64_t shared = reported ? reported : systemMemory / 2;
    return systemMemory ? std::min(shared, systemMemory) : shared;
}

ModelFit ComputeFit(const LocalModelInfo& model, const HardwareProfile& hardware) {
    if (!model.sizeBytes && !model.memoryBytes && !model.gpuMemoryBytes) return ModelFit::Unknown;
    // What the GPU would need: the stated figure, else 1.2 x the files,
    // else the system-memory figure (a model with no files on record).
    uint64_t gpuNeed = model.gpuMemoryBytes;
    if (!gpuNeed) gpuNeed = model.sizeBytes ? NeedOr(0, model.sizeBytes) : model.memoryBytes;
    uint64_t memoryNeed = model.memoryBytes;
    if (!memoryNeed) memoryNeed = model.sizeBytes ? NeedOr(0, model.sizeBytes) : model.gpuMemoryBytes;
    const uint64_t gpu = hardware.LargestGpuMemoryBytes();
    if (gpu && gpuNeed && gpuNeed <= Budget(gpu)) return ModelFit::Recommended;
    if (hardware.memoryBytes && memoryNeed <= Budget(hardware.memoryBytes)) return ModelFit::RunsOnCpu;
    if (!hardware.memoryBytes) return ModelFit::Unknown;
    return ModelFit::TooLarge;
}

bool ChooseBundleFor(const EngineInfo& engine, const HardwareProfile& hardware,
                     const std::string& preferredAccelerator, EngineBundleInfo& out) {
    const std::string macOs = CurrentMacOsVersion();
    auto usable = [&](const EngineBundleInfo& b) {
        if (b.platform != hardware.platform) return false;
        if (hardware.platform.rfind("macos", 0) == 0 && !b.minOs.empty() &&
            !macOs.empty() && !VersionAtLeast(macOs, b.minOs)) {
            return false;
        }
        return true;
    };
    std::vector<std::string> order;
    if (!preferredAccelerator.empty()) order.push_back(preferredAccelerator);
    for (const std::string& a : hardware.accelerators) {
        if (std::find(order.begin(), order.end(), a) == order.end()) order.push_back(a);
    }
    if (std::find(order.begin(), order.end(), "cpu") == order.end()) order.push_back("cpu");
    for (const std::string& accel : order) {
        for (const EngineBundleInfo& b : engine.bundles) {
            if (!usable(b) || b.accelerator != accel) continue;
            // An optional bundle (cuda, rocm) is only chosen when asked for.
            if (b.optional && accel != preferredAccelerator) continue;
            out = b;
            return true;
        }
    }
    return false;
}

std::vector<std::string> OffloadArgs(const LocalModelInfo& model, const HardwareProfile& hardware,
                                     const std::string& accelerator) {
    std::vector<std::string> args;
    if (accelerator != "cpu" && ComputeFit(model, hardware) == ModelFit::Recommended) {
        // Everything on the GPU. Otherwise the engine's own fitting decides
        // how many layers to offload.
        args.push_back("--n-gpu-layers");
        args.push_back("999");
    } else if (accelerator == "cpu") {
        args.push_back("--n-gpu-layers");
        args.push_back("0");
    }
    for (const std::string& a : ThreadArgs(hardware)) args.push_back(a);
    return args;
}

std::vector<std::string> ThreadArgs(const HardwareProfile& hardware) {
    int threads = hardware.physicalCores > 0 ? hardware.physicalCores
                                             : hardware.logicalCores / 2;
    if (threads > 4) threads -= 2;      // leave the desktop two cores
    if (threads <= 0) return {};
    return {"--threads", std::to_string(threads)};
}

std::vector<std::string> BuildEngineArgs(const EngineInfo& engine, const LocalModelInfo& model,
                                         const std::string& accelerator, int port,
                                         const std::string& apiKeyFileUtf8,
                                         const HardwareProfile& hardware) {
    if (engine.id == "sd-server") {
        // stable-diffusion.cpp's server, with names of its own. No note in
        // the pictures: it would hold the prompt and this computer's paths
        // (the adapter marks them as made by AI instead).
        std::vector<std::string> args = {
            "--listen-ip", "127.0.0.1",
            "--listen-port", std::to_string(port),
            "--api-key-file", apiKeyFileUtf8,
            "--disable-image-metadata",
        };
        auto give = [&](const char* option, const std::string& path) {
            args.push_back(option);
            args.push_back(path);
        };
        std::string textEncoder, vae;
        for (const auto& f : model.files) {
            if (f.role == "textencoder") textEncoder = model.installedPath + "/" + f.name;
            if (f.role == "vae") vae = model.installedPath + "/" + f.name;
        }
        // The diffusion model with its parts beside it, or everything in one file.
        if (!model.primaryFile.empty()) {
            give(textEncoder.empty() && vae.empty() ? "--model" : "--diffusion-model", model.primaryFile);
        }
        if (!textEncoder.empty()) give("--llm", textEncoder);
        if (!vae.empty()) give("--vae", vae);
        // The last step, from the model's picture to pixels, in one piece and
        // without the large helper the engine picks for a processor: for a
        // megapixel 7 GB in all instead of 10, in less time, the same picture.
        if (accelerator == "cpu" || (accelerator.empty() && hardware.accelerators == std::vector<std::string>{"cpu"})) {
            give("--conv-direct", "auto,vae=on");
        }
        for (const std::string& a : ThreadArgs(hardware)) args.push_back(a);
        for (const std::string& a : engine.defaultArgs) args.push_back(a);
        for (const std::string& a : model.engineArgs) args.push_back(a);
        return args;
    }
    std::vector<std::string> args = {
        "--host", "127.0.0.1",
        "--port", std::to_string(port),
    };
    if (engine.id == "whisper-server") {
        // whisper.cpp's server takes no key (it listens on loopback only).
        // The OpenAI audio API's path, so the OpenAI adapter speaks to it as
        // it is; any language, where the server's own default is English.
        if (!model.primaryFile.empty()) {
            args.push_back("--model");
            args.push_back(model.primaryFile);
        }
        for (const char* a : {"--inference-path", kWhisperInferencePath, "--language", "auto"}) args.push_back(a);
        for (const std::string& a : ThreadArgs(hardware)) args.push_back(a);
        for (const std::string& a : engine.defaultArgs) args.push_back(a);
        for (const std::string& a : model.engineArgs) args.push_back(a);
        return args;
    }
    args.push_back("--api-key-file");
    args.push_back(apiKeyFileUtf8);
    if (!model.primaryFile.empty()) {
        args.push_back("--model");
        args.push_back(model.primaryFile);
    }
    if (engine.id == "llama-server") {
        args.push_back("--alias");
        args.push_back(model.id);
        // A multimodal projector beside the weights: a file marked as one,
        // or named "mmproj*.gguf".
        for (const auto& f : model.files) {
            if (IsProjectorFile(f) && !model.installedPath.empty()) {
                args.push_back("--mmproj");
                args.push_back(model.installedPath + "/" + f.name);
                break;
            }
        }
        if (model.capability == "embeddings") {
            args.push_back("--embeddings");
        }
        for (const std::string& a : OffloadArgs(model, hardware, accelerator)) args.push_back(a);
    }
    for (const std::string& a : engine.defaultArgs) args.push_back(a);
    for (const std::string& a : model.engineArgs) args.push_back(a);
    return args;
}

std::string EngineHealthPath(const std::string& engineId) {
    return engineId == "sd-server" ? "/v1/models" : "/health";
}

std::string BundleFolderName(const EngineBundleInfo& bundle) {
    return bundle.version + "-" + bundle.platform + "-" + bundle.accelerator;
}

} // namespace local_detail

// ===== HardwareProfile =====

uint64_t HardwareProfile::LargestGpuMemoryBytes() const {
    uint64_t largest = 0;
    for (const Gpu& g : gpus) largest = std::max(largest, g.UsableMemoryBytes());
    return largest;
}

std::string HardwareProfile::CurrentPlatform() {
    return local_detail::CurrentPlatformId();
}

void HardwareProfile::DeriveAccelerators() {
    accelerators.clear();
    const bool mac = platform.rfind("macos", 0) == 0;
    if (mac) {
        accelerators.push_back("metal");
    } else if (!gpus.empty()) {
        // Any GPU with a driver has Vulkan on a current Linux or Windows;
        // vendor toolkits are offered, never chosen.
        accelerators.push_back("vulkan");
        for (const Gpu& g : gpus) {
            std::string vendor = g.vendor;
            std::transform(vendor.begin(), vendor.end(), vendor.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (vendor.find("nvidia") != std::string::npos &&
                std::find(accelerators.begin(), accelerators.end(), "cuda12") == accelerators.end()) {
                accelerators.push_back("cuda12");
            }
            if ((vendor.find("amd") != std::string::npos || vendor.find("advanced micro") != std::string::npos) &&
                std::find(accelerators.begin(), accelerators.end(), "rocm") == accelerators.end()) {
                accelerators.push_back("rocm");
            }
        }
    }
    accelerators.push_back("cpu");
}

HardwareProfile HardwareProfile::Detect() {
    HardwareProfile hw;
    hw.platform = local_detail::CurrentPlatformId();
#ifdef ULTRAAI_RUNTIME_HAS_HARDWARE_INFO
    const UltraCanvas::CPUInfo cpu = UltraCanvas::UltraCanvasHardwareInfo::GetCPU();
    hw.physicalCores = cpu.physicalCores;
    hw.logicalCores  = cpu.logicalCores;
    hw.x86MicroarchitectureLevel = cpu.x86MicroarchitectureLevel;
    const UltraCanvas::MemoryInfo memory = UltraCanvas::UltraCanvasHardwareInfo::GetMemory();
    hw.memoryBytes          = memory.totalBytes;
    hw.availableMemoryBytes = memory.availableBytes;
    for (const UltraCanvas::GPUInfo& g : UltraCanvas::UltraCanvasHardwareInfo::ListGPUs()) {
        if (g.kind == UltraCanvas::GPUKind::Software || g.kind == UltraCanvas::GPUKind::Virtual) continue;
        Gpu gpu;
        gpu.vendor           = g.vendor;
        gpu.model            = g.model;
        gpu.videoMemoryBytes = g.videoMemoryBytes;
        gpu.discrete         = g.kind == UltraCanvas::GPUKind::Discrete;
        const bool integrated = g.kind == UltraCanvas::GPUKind::Integrated ||
            (g.kind == UltraCanvas::GPUKind::Unknown && local_detail::IsIntegratedGpuName(g.vendor, g.model));
        gpu.sharedMemoryBytes = local_detail::SharedGpuMemory(integrated, g.sharedMemoryBytes, hw.memoryBytes);
        hw.gpus.push_back(std::move(gpu));
    }
    for (const UltraCanvas::NPUInfo& n : UltraCanvas::UltraCanvasHardwareInfo::ListNPUs()) {
        const std::string name = n.model.empty() ? n.vendor : n.model;
        if (!name.empty()) hw.npus.push_back(name);
    }
#endif
    if (!hw.logicalCores) {
        hw.logicalCores = static_cast<int>(std::thread::hardware_concurrency());
    }
    if (!hw.memoryBytes) hw.memoryBytes = local_detail::TotalMemoryFallback();
    if (!hw.availableMemoryBytes) hw.availableMemoryBytes = hw.memoryBytes;
#if defined(__APPLE__) && (defined(__aarch64__) || defined(_M_ARM64))
    // Apple silicon: unified memory; the GPU's share is what Metal may use.
    if (hw.gpus.empty() && hw.memoryBytes) {
        Gpu gpu;
        gpu.vendor = "Apple";
        gpu.model  = "Apple silicon";
        gpu.videoMemoryBytes = hw.memoryBytes * 3 / 4;
        hw.gpus.push_back(std::move(gpu));
    }
#endif
    hw.DeriveAccelerators();
    return hw;
}

} // namespace UltraAI
