// OS/Linux/UltraCanvasLinuxProgramPath.h
// The file this program was started from, as /proc names it - also after an
// update replaced that file while the program runs. The kernel then names it
// "<path> (deleted)": the file that is open is gone, and at <path> is the
// updated program, which is the one to name to anybody else (a startup
// entry, a desktop service).
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasPathUtf8.h"

#include <filesystem>
#include <string>
#include <system_error>

namespace UltraCanvas {
namespace LinuxProgramPath {

    // What /proc wrote behind the path of a replaced program.
    inline constexpr char kGone[] = " (deleted)";

    // `linked`, what the /proc link names, without that. A program whose own
    // name ends so is there under it, and keeps it. UTF-8.
    inline std::string WithoutGone(const std::string& linked) {
        const std::string gone = kGone;
        if (linked.size() <= gone.size() || linked.compare(linked.size() - gone.size(), gone.size(), gone) != 0)
            return linked;
        std::error_code ec;
        if (std::filesystem::exists(PathFromUtf8(linked), ec)) return linked;
        return linked.substr(0, linked.size() - gone.size());
    }

    // The program's path, UTF-8; "" where there is no /proc to ask.
    inline std::string Get() {
        for (const char* link : {"/proc/self/exe", "/proc/curproc/file", "/proc/curproc/exe"}) {
            std::error_code ec;
            const std::filesystem::path target = std::filesystem::read_symlink(link, ec);
            if (!ec && !target.empty()) return WithoutGone(PathToUtf8(target));
        }
        return {};
    }

} // namespace LinuxProgramPath
} // namespace UltraCanvas
