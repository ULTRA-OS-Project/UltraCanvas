// UltraCloud/ui/UltraCloudResultText.h
// What a failed UltraCloud call says to a person, in their language.
//
// DescribeResult picks a whole sentence by the result's code (and HTTP
// status) that says what to do about it. Result::ShownMessage() is the
// particular case behind it, in the same language - what was being done and
// why it failed ("upload /a.txt: the storage is full (HTTP 507)"), a server's
// own words as they came - and fits in brackets after the sentence.
// ResultDetail is everything there is, for a tooltip, a "Details" view or a
// bug report: that message, the English one a log is searched by where it
// differs, and the transport's diagnostics.
//
//   status->SetText(UltraCloud::DescribeResult(r) + " (" + r.ShownMessage() + ")");
//   status->SetTooltip(UltraCloud::ResultDetail(r));
//
// Version: 0.4.0 - ResultDetail has the message in the person's language and in English
// Version: 0.3.0 - NotInPlan
// Version: 0.2.0 - StorageFull
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraLocalisation/UltraLocalisation.h"

#include <UltraCloud/UltraCloudTypes.h>

#include <string>

namespace UltraCloud {

// One sentence for the code; empty for a success.
inline std::string DescribeResult(const Result& r) {
    using UltraCanvas::Tr;
    using UltraCanvas::TrF;
    switch (r.code) {
        case ResultCode::Ok:              return std::string();
        case ResultCode::NotFound:        return Tr("The file or folder was not found on the server.");
        case ResultCode::AuthFailed:      return Tr("The server did not accept the sign-in - check the user name and the password.");
        case ResultCode::Unsupported:     return Tr("This cloud service cannot do that.");
        case ResultCode::Network:         return Tr("The server could not be reached - check the address and the connection.");
        case ResultCode::Server:
            return r.httpStatus > 0 ? TrF("The server answered with an error (HTTP {0}).", r.httpStatus)
                                    : Tr("The server answered with an error.");
        case ResultCode::InvalidArgument: return Tr("The address, path or name is not valid.");
        case ResultCode::IoError:         return Tr("A file on this computer could not be read or written.");
        case ResultCode::RateLimited:     return Tr("The cloud service is limiting requests - wait a moment and try again.");
        case ResultCode::Cancelled:       return Tr("Cancelled");
        case ResultCode::StorageFull:     return Tr("The cloud storage is full - delete files there or get more storage.");
        case ResultCode::NotInPlan:       return Tr("Your cloud storage plan does not include this.");
        case ResultCode::Unknown:         break;
    }
    return Tr("Something went wrong with the cloud service.");
}

// All of it, a line each: the message in the person's language, the English
// one when that differs, and the transport's diagnostics.
inline std::string ResultDetail(const Result& r) {
    std::string text;
    for (const std::string& part : {r.ShownMessage(),
                                    r.ShownMessage() == r.message ? std::string() : r.message,
                                    r.diagnostics}) {
        if (part.empty()) continue;
        if (!text.empty()) text += "\n";
        text += part;
    }
    return text;
}

} // namespace UltraCloud
