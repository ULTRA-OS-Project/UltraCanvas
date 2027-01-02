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
// Where only the text for the person is needed, UltraNet_FailureText(result)
// is that one string - never empty -, UltraNet_FailureText(response) the same
// for an async request, which has no result; UltraNet_SignInText(result) is for
// a sign-in in the browser, where a refusal is about no password.
//
// A part of a sentence, for the end of one ("upload /x: ..."). Header-only:
// UltraNet itself does not link the translations, its callers do.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <UltraLocalisation/UltraLocalisation.h>
#include <UltraNet/UltraNetCore.h>
#include <UltraNet/UltraNetHttp.h>

#include <cstdlib>
#include <string>
#include <string_view>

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

// The failure is about a file on this computer, not about the server: the code
// is the same one, the message names the file.
inline bool UltraNet_FailedOnLocalFile(const UltraNetResult& result) {
    for (const char* words : { "local file", "output file", "file to send" })
        if (result.message.find(words) != std::string::npos) return true;
    return false;
}

// A person reads English: everything is as the transport worded it, for a
// translation is for a language that has one, not a second English.
inline bool UltraNet_ShowsTransportWords() {
    const std::string language = UltraCanvas::UltraLocalisation::CurrentLanguage();
    return language.empty() || language.compare(0, 2, "en") == 0;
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
        case UltraNetResultCode::ReceiveFailed:
            why = result.message == "response exceeded maxReceiveSize" ? Tr("the server's answer is too large")
                                                                       : Tr("receiving from the server failed");
            break;
        case UltraNetResultCode::TlsHandshakeFailed:    why = Tr("the encrypted connection could not be set up"); break;
        case UltraNetResultCode::TlsCertificateInvalid: why = Tr("the server's certificate is not valid or not trusted"); break;
        case UltraNetResultCode::TlsCertificateExpired: why = Tr("the server's certificate has expired"); break;
        case UltraNetResultCode::TlsPublicKeyMismatch:  why = Tr("the server's key is not the one expected"); break;
        case UltraNetResultCode::RedirectRefused:       why = Tr("the server points to an address without encryption, which is not followed"); break;
        case UltraNetResultCode::AuthenticationRequired: why = Tr("the server asks for a sign-in"); break;
        case UltraNetResultCode::AuthenticationFailed:  why = Tr("the user name or the password was not accepted"); break;
        case UltraNetResultCode::AccessDenied:
            why = UltraNet_FailedOnLocalFile(result) ? Tr("the file could not be written on this computer")
                                                     : Tr("access was refused");
            break;
        case UltraNetResultCode::NotFound:
            why = UltraNet_FailedOnLocalFile(result) ? Tr("the file on this computer could not be read")
                                                     : Tr("not found");
            break;
        case UltraNetResultCode::HttpError:
            // A bare "HTTP 503"; a message with more in it is the service's own.
            if (result.message.rfind("HTTP ", 0) == 0 &&
                result.message.find_first_not_of("0123456789", 5) == std::string::npos)
                why = TrF("the server answered with HTTP {0}", result.message.substr(5));
            break;
        case UltraNetResultCode::PluginNotFound:
            why = Tr("the part of the program for this kind of connection is not installed");
            break;
        case UltraNetResultCode::SshHostKeyUnknown:     why = Tr("the server's key is not known yet"); break;
        case UltraNetResultCode::SshHostKeyChanged:     why = Tr("the server's key is not the one expected"); break;
        case UltraNetResultCode::Cancelled:             why = Tr("called off"); break;
        case UltraNetResultCode::InsufficientMemory:    why = Tr("there is not enough memory"); break;
        default: break;   // its message says more than its code
    }
    const std::string reply = UltraNet_RefusingReply(result);
    if (!reply.empty()) {
        why = why.empty() ? TrF("the server said \"{0}\"", reply)
                          : TrF("{0} - the server said \"{1}\"", why, reply);
    }
    if (why.empty() || UltraNet_ShowsTransportWords()) why = result.message;
    return UltraCanvas::LocalisedText(result.message, why);
}

// The text for the person alone; "no answer" when the failure left no word.
inline std::string UltraNet_FailureText(const UltraNetResult& result) {
    using UltraCanvas::Tr;
    const std::string why = UltraNet_ResultText(result).local;
    return why.empty() ? Tr("no answer") : why;
}

// Why an async request's response did not come, or not whole.
inline std::string UltraNet_FailureText(const UltraNetResponse& response) {
    return UltraNet_FailureText(UltraNetResult::Error(
            response.transferCode,
            response.transferError.empty() ? response.statusMessage : response.transferError));
}

// Why a sign-in in the browser (UltraNet_OAuth2AuthorizeInteractive and the
// calls it is made of) brought no token. What the provider said stays as it
// came ("invalid_client - ...").
inline std::string UltraNet_SignInText(const UltraNetResult& result) {
    using UltraCanvas::Tr;
    using UltraCanvas::TrF;
    if (!result.message.empty() && UltraNet_ShowsTransportWords()) return result.message;
    switch (result.code) {
        case UltraNetResultCode::Cancelled: return Tr("the sign-in was called off");
        case UltraNetResultCode::Timeout:   return Tr("no answer came in time");
        case UltraNetResultCode::ConnectionRefused:
            if (result.message.rfind("cannot listen on", 0) == 0)
                return Tr("another program uses the port the browser's answer comes to");
            break;
        case UltraNetResultCode::AuthenticationFailed:
        case UltraNetResultCode::AuthenticationRequired: {
            if (result.message.find("access_denied") != std::string::npos)
                return Tr("the sign-in was declined in the browser");
            std::string said = result.message;
            for (const std::string_view before : { "authorization denied: ", "token endpoint error: " })
                if (said.rfind(before, 0) == 0) said.erase(0, before.size());
            return said.empty() ? Tr("the sign-in was refused")
                                : TrF("the sign-in was refused: {0}", said);
        }
        default: break;
    }
    return UltraNet_FailureText(result);
}
