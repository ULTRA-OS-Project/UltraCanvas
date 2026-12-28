// include/UltraNet/UltraNetResultText.h
// Why a network call failed, for a person, in their language.
//
// UltraNetResult::message is the transport's own text - libcurl's "Could not
// resolve host: nas.local" - in English, from a library with some hundred of
// them, so it cannot be a translation key. UltraNet_ResultText says the same
// by the result's code, and keeps the English message beside it for the log
// and a bug report. What an FTP server answered stays as it came: "550
// Permission denied" is what tells the user what to change.
//
//   const UltraCanvas::LocalisedText why = UltraNet_ResultText(result);
//   status->SetText(why.local);    // "aucun serveur trouvé sous ce nom"
//   log(why.english);              // "Could not resolve host: nas.local"
//
// A part of a sentence, for the end of one ("upload /x: ..."). Header-only:
// UltraNet itself does not link the translations, its callers do.
//
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <UltraLocalisation/UltraLocalisation.h>
#include <UltraNet/UltraNetCore.h>

#include <cstdlib>
#include <string>

// The last thing an FTP server said when it was a refusal ("550 Permission
// denied"), from the diagnostics; empty when it refused nothing.
inline std::string UltraNet_RefusingReply(const UltraNetResult& result) {
    static const std::string kLine = "Last server reply: ";
    const std::string::size_type at = result.diagnostics.rfind(kLine);
    if (at == std::string::npos || (at != 0 && result.diagnostics[at - 1] != '\n')) return {};
    const std::string::size_type begin = at + kLine.size();
    const std::string reply =
            result.diagnostics.substr(begin, result.diagnostics.find('\n', begin) - begin);
    return std::atoi(reply.c_str()) >= 400 ? reply : std::string();
}

inline UltraCanvas::LocalisedText UltraNet_ResultText(const UltraNetResult& result) {
    using UltraCanvas::Tr;
    using UltraCanvas::TrF;
    std::string why;
    switch (result.code) {
        case UltraNetResultCode::InvalidUrl:            why = Tr("the address is not valid"); break;
        case UltraNetResultCode::UnsupportedScheme:     why = Tr("this kind of address is not supported"); break;
        case UltraNetResultCode::HostNotFound:          why = Tr("no server was found under this name"); break;
        case UltraNetResultCode::ConnectionRefused:     why = Tr("no connection to the server"); break;
        case UltraNetResultCode::ConnectionReset:       why = Tr("the connection was broken off"); break;
        case UltraNetResultCode::ConnectionTimeout:
        case UltraNetResultCode::Timeout:               why = Tr("the server did not answer in time"); break;
        case UltraNetResultCode::SendFailed:            why = Tr("sending to the server failed"); break;
        case UltraNetResultCode::ReceiveFailed:         why = Tr("receiving from the server failed"); break;
        case UltraNetResultCode::TlsHandshakeFailed:    why = Tr("the encrypted connection could not be set up"); break;
        case UltraNetResultCode::TlsCertificateInvalid: why = Tr("the server's certificate is not valid or not trusted"); break;
        case UltraNetResultCode::TlsCertificateExpired: why = Tr("the server's certificate has expired"); break;
        case UltraNetResultCode::TlsPublicKeyMismatch:  why = Tr("the server's key is not the one expected"); break;
        case UltraNetResultCode::RedirectRefused:       why = Tr("the server points to an address without encryption, which is not followed"); break;
        case UltraNetResultCode::AuthenticationRequired: why = Tr("the server asks for a sign-in"); break;
        case UltraNetResultCode::AuthenticationFailed:  why = Tr("the user name or the password was not accepted"); break;
        case UltraNetResultCode::NotFound:              why = Tr("not found"); break;
        case UltraNetResultCode::Cancelled:             why = Tr("called off"); break;
        case UltraNetResultCode::InsufficientMemory:    why = Tr("there is not enough memory"); break;
        default: break;   // its message says more than its code
    }
    const std::string reply = UltraNet_RefusingReply(result);
    if (!reply.empty()) {
        why = why.empty() ? TrF("the server said \"{0}\"", reply)
                          : TrF("{0} - the server said \"{1}\"", why, reply);
    }
    // In English everything is as the transport worded it: a translation is
    // for a language that has one, not a second English.
    const std::string language = UltraCanvas::UltraLocalisation::CurrentLanguage();
    if (why.empty() || language.empty() || language.compare(0, 2, "en") == 0) why = result.message;
    return UltraCanvas::LocalisedText(result.message, why);
}
