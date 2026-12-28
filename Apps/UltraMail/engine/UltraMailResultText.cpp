// Apps/UltraMail/engine/UltraMailResultText.cpp
// Version: 1.1.0 - whole sentences in the reader's language (Tr); UpperFirst, AsSentence,
//                  WithoutFullStop, Quoted
// Version: 1.0.0 - moved out of ui/UltraMailAlerts.cpp, with the server named
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailResultText.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdint>
#include <initializer_list>
#include <string_view>

using UltraCanvas::Tr;
using UltraCanvas::TrF;
using UltraCanvas::TrC;

namespace UltraMail {

namespace {

// The capital of a two-byte letter (U+0080 - U+07FF): Latin, Greek, Cyrillic,
// the same in every locale. A letter without a single partner stays.
uint32_t CapitalOf(uint32_t c) {
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 0x20;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return (c & 1) ? c : c - 1;
    if (c >= 0x100 && c <= 0x177 && c != 0x131 && c != 0x138 && c != 0x149) return c & ~1u;
    if (c == 0x3AC) return 0x386;
    if (c >= 0x3AD && c <= 0x3AF) return c - 37;
    if (c == 0x3CC) return 0x38C;
    if (c == 0x3CD || c == 0x3CE) return c - 63;
    if (c >= 0x3B1 && c <= 0x3CB && c != 0x3C2) return c - 0x20;
    if (c >= 0x430 && c <= 0x44F) return c - 0x20;
    if (c >= 0x450 && c <= 0x45F) return c - 0x50;
    if (c == 0x491) return 0x490;
    return c;
}

} // namespace

std::string UpperFirst(std::string text) {
    if (text.empty()) return text;
    const unsigned char first = static_cast<unsigned char>(text[0]);
    if (first == 'i' && UltraCanvas::UltraLocalisation::CurrentLanguage().compare(0, 2, "tr") == 0)
        return "\xC4\xB0" + text.substr(1);   // Turkish: the dot stays on the capital
    if (first >= 'a' && first <= 'z') {
        text[0] = static_cast<char>(first - 0x20);
    } else if ((first & 0xE0) == 0xC0 && text.size() > 1) {
        const uint32_t c = CapitalOf((uint32_t(first & 0x1F) << 6) | (static_cast<unsigned char>(text[1]) & 0x3F));
        text[0] = static_cast<char>(0xC0 | (c >> 6));
        text[1] = static_cast<char>(0x80 | (c & 0x3F));
    } else if (first == 0xE1 && text.size() > 2) {   // U+1E00 - U+1EFF: Vietnamese, capital and small in pairs
        const uint32_t c = 0x1000u | (static_cast<unsigned char>(text[1]) & 0x3Fu) << 6
                         | (static_cast<unsigned char>(text[2]) & 0x3Fu);
        if (c >= 0x1E00 && c <= 0x1EFF && (c < 0x1E96 || c > 0x1E9F))
            text[2] = static_cast<char>(static_cast<unsigned char>(text[2]) & 0xFEu);
    }
    return text;
}

std::string AsSentence(const std::string& text) {
    if (text.empty()) return text;
    // Latin, Greek and Cyrillic end a sentence alike; Chinese, Japanese and
    // Hindi with a mark of their own.
    for (std::string_view end : { ".", "!", "?", "\xE2\x80\xA6", "\xE3\x80\x82", "\xEF\xBC\x81",
                                  "\xEF\xBC\x9F", "\xE0\xA5\xA4" })
        if (text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0)
            return UpperFirst(text);
    return UltraCanvas::LocalisationDetail::Substitute(TrC("sentence", "{0}."), { UpperFirst(text) });
}

std::string Quoted(const std::string& text) {
    return TrF("\"{0}\"", text);
}

std::string WithoutFullStop(std::string text) {
    for (std::string_view end : { ".", "\xE3\x80\x82", "\xE0\xA5\xA4" })
        if (text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0) {
            text.erase(text.size() - end.size());
            break;
        }
    return text;
}

std::string FriendlyMessage(const UltraNetResult& result, const std::string& server) {
    // The account's own server gets the advice that goes with an account: its
    // password, its address and port on the settings page. Anything else gets
    // the fact alone - there is no settings page for it.
    const bool mail = server == kMailServer;
    // The finished sentence gets the capital, not the server's name: another
    // language may start with a different word.
    switch (result.code) {
        case UltraNetResultCode::HostNotFound:
            return mail ? Tr("The mail server could not be found. Check the server address and "
                             "your internet connection.")
                        : UpperFirst(TrF("{0} could not be found. Check your internet connection.", server));
        case UltraNetResultCode::ConnectionRefused:
            return mail ? Tr("The mail server refused the connection. Check the server address "
                             "and port for this account.")
                        : UpperFirst(TrF("{0} refused the connection.", server));
        case UltraNetResultCode::ConnectionReset:
            return mail ? Tr("The mail server closed the connection unexpectedly.")
                        : UpperFirst(TrF("{0} closed the connection unexpectedly.", server));
        case UltraNetResultCode::ConnectionTimeout:
        case UltraNetResultCode::Timeout:
            return mail ? Tr("The mail server did not respond in time.")
                        : UpperFirst(TrF("{0} did not respond in time.", server));
        case UltraNetResultCode::TlsHandshakeFailed:
            return mail ? Tr("A secure connection to the mail server could not be established.")
                        : UpperFirst(TrF("A secure connection to {0} could not be established.", server));
        case UltraNetResultCode::TlsCertificateInvalid:
            return mail ? Tr("The security certificate of the mail server is not valid, so the "
                             "connection was not trusted.")
                        : UpperFirst(TrF("The security certificate of {0} is not valid, so the "
                              "connection was not trusted.", server));
        case UltraNetResultCode::TlsCertificateExpired:
            return mail ? Tr("The security certificate of the mail server has expired, so the "
                             "connection was not trusted.")
                        : UpperFirst(TrF("The security certificate of {0} has expired, so the "
                              "connection was not trusted.", server));
        case UltraNetResultCode::TlsPublicKeyMismatch:
            return mail ? Tr("The mail server did not present the security key that was trusted "
                             "before, so the connection was not trusted.")
                        : UpperFirst(TrF("{0} did not present the security key that was trusted before, so the "
                              "connection was not trusted.", server));
        case UltraNetResultCode::AuthenticationRequired:
            return mail ? Tr("The mail server asked for a sign-in. Add the password for "
                             "this account.")
                        : UpperFirst(TrF("{0} asked for a sign-in.", server));
        case UltraNetResultCode::AuthenticationFailed:
            return mail ? Tr("Sign-in was rejected. Check the e-mail address and password "
                             "for this account.")
                        : UpperFirst(TrF("{0} rejected the sign-in.", server));
        case UltraNetResultCode::AccessDenied:
            return mail ? Tr("The mail server denied access to this account.")
                        : UpperFirst(TrF("{0} denied access.", server));
        case UltraNetResultCode::InvalidUrl:
        case UltraNetResultCode::UnsupportedScheme:
            return mail ? Tr("The server address for this account is not valid.")
                        : UpperFirst(TrF("The address of {0} is not valid.", server));
        case UltraNetResultCode::PluginNotFound:
            return mail ? Tr("The mail protocol plug-in is not installed, so UltraMail "
                             "cannot reach the server.")
                        : UpperFirst(TrF("The protocol plug-in is not installed, so UltraMail cannot reach "
                              "{0}.", server));
        case UltraNetResultCode::PluginError:
            return Tr("The protocol plug-in reported a problem.");
        case UltraNetResultCode::SendFailed:
            return mail ? Tr("The message could not be handed to the mail server.")
                        : UpperFirst(TrF("The request could not be sent to {0}.", server));
        case UltraNetResultCode::ReceiveFailed:
            return mail ? Tr("The reply from the mail server could not be read.")
                        : UpperFirst(TrF("The reply from {0} could not be read.", server));
        case UltraNetResultCode::HttpError:
            if (mail)
                return result.httpStatus > 0
                           ? TrF("The mail server answered with an error (HTTP {0}).", std::to_string(result.httpStatus))
                           : Tr("The mail server answered with an error.");
            return UpperFirst(result.httpStatus > 0
                                  ? TrF("{0} answered with an error (HTTP {1}).", server, std::to_string(result.httpStatus))
                                  : TrF("{0} answered with an error.", server));
        case UltraNetResultCode::NotFound:
            return mail ? Tr("The mail server reported that the item no longer exists.")
                        : UpperFirst(TrF("{0} reported that the item no longer exists.", server));
        case UltraNetResultCode::Cancelled:
            return Tr("The operation was cancelled.");
        default:
            break;
    }
    return result.message.empty() ? Tr("The operation failed.") : result.message;
}

std::string DetailLine(const UltraNetResult& result, const std::string& server) {
    // Only worth showing when it adds to the summary FriendlyMessage produced.
    if (result.message.empty()) return {};
    if (result.message == FriendlyMessage(result, server)) return {};
    return result.message;
}

std::string DetailLine(const UltraDbResult& result) {
    return result.message;
}

bool IsRetryable(const UltraNetResult& result) {
    switch (result.code) {
        case UltraNetResultCode::HostNotFound:
        case UltraNetResultCode::ConnectionRefused:
        case UltraNetResultCode::ConnectionReset:
        case UltraNetResultCode::ConnectionTimeout:
        case UltraNetResultCode::Timeout:
        case UltraNetResultCode::SendFailed:
        case UltraNetResultCode::ReceiveFailed:
        case UltraNetResultCode::TlsHandshakeFailed:
            return true;
        default:
            return false;
    }
}

} // namespace UltraMail
