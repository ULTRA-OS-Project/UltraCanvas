// Apps/UltraMail/engine/UltraMailTypes.cpp
// FolderRole / MailSecurity / MailProtocol / authentication method /
// signature kind <-> string mapping.
// Version: 0.4.0 - MailProtocol, DefaultPort
// Version: 0.3.0 - signature kind, Signature::IsActive
// Version: 0.2.0 - authentication method
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailTypes.h"

namespace UltraMail {

std::string ToString(MailSecurity security) {
    switch (security) {
        case MailSecurity::Plain:     return "none";
        case MailSecurity::StartTls: return "starttls";
        case MailSecurity::SslTls:   return "ssl";
    }
    return "ssl";
}

MailSecurity MailSecurityFromString(const std::string& s) {
    if (s == "none")     return MailSecurity::Plain;
    if (s == "starttls") return MailSecurity::StartTls;
    return MailSecurity::SslTls;
}

std::string ToString(MailProtocol protocol) {
    switch (protocol) {
        case MailProtocol::Jmap: return "jmap";
        case MailProtocol::Imap: break;
    }
    return "imap";
}

MailProtocol MailProtocolFromString(const std::string& s) {
    if (s == "jmap") return MailProtocol::Jmap;
    return MailProtocol::Imap;
}

int DefaultPort(MailProtocol protocol, MailSecurity security) {
    if (protocol == MailProtocol::Jmap) return 443;
    return security == MailSecurity::SslTls ? 993 : 143;
}

std::string ToString(FolderRole role) {
    switch (role) {
        case FolderRole::Inbox:   return "inbox";
        case FolderRole::Sent:    return "sent";
        case FolderRole::Drafts:  return "drafts";
        case FolderRole::Junk:    return "junk";
        case FolderRole::Trash:   return "trash";
        case FolderRole::Archive: return "archive";
        case FolderRole::All:     return "all";
        case FolderRole::Normal:
        default:                  return "normal";
    }
}

std::string ToString(UltraNetMailAuth auth) {
    switch (auth) {
        case UltraNetMailAuth::Password:          return "password";
        case UltraNetMailAuth::EncryptedPassword: return "encrypted";
        case UltraNetMailAuth::OAuth2:            return "oauth2";
        case UltraNetMailAuth::Kerberos:          return "kerberos";
        case UltraNetMailAuth::NTLM:              return "ntlm";
        case UltraNetMailAuth::NoAuth:              return "none";
        case UltraNetMailAuth::Any:
        default:                                  return "auto";
    }
}

UltraNetMailAuth MailAuthFromString(const std::string& s) {
    if (s == "password")  return UltraNetMailAuth::Password;
    if (s == "encrypted") return UltraNetMailAuth::EncryptedPassword;
    if (s == "oauth2")    return UltraNetMailAuth::OAuth2;
    if (s == "kerberos")  return UltraNetMailAuth::Kerberos;
    if (s == "ntlm")      return UltraNetMailAuth::NTLM;
    if (s == "none")      return UltraNetMailAuth::NoAuth;
    return UltraNetMailAuth::Any;
}

std::string ToString(SignatureKind kind) {
    switch (kind) {
        case SignatureKind::Text: return "text";
        case SignatureKind::Html: return "html";
        case SignatureKind::Off: break;
    }
    return "none";
}

SignatureKind SignatureKindFromString(const std::string& s) {
    if (s == "text") return SignatureKind::Text;
    if (s == "html") return SignatureKind::Html;
    return SignatureKind::Off;
}

namespace {
bool HasVisibleText(const std::string& s) {
    for (char c : s)
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') return true;
    return false;
}
} // namespace

bool Signature::IsActive() const {
    switch (kind) {
        case SignatureKind::Text: return HasVisibleText(text);
        // A signature of only a picture (a logo) has no text but still shows.
        case SignatureKind::Html: return HasVisibleText(html);
        case SignatureKind::Off: break;
    }
    return false;
}

MailSecurity EffectiveSecurity(int port, MailSecurity chosen) {
    if (chosen == MailSecurity::Plain) return chosen;         // explicit plaintext stays
    switch (port) {
        case 465: case 993:          return MailSecurity::SslTls;    // implicit-TLS ports
        case 587: case 25: case 143: return MailSecurity::StartTls;  // STARTTLS ports
        default:                     return chosen;                  // non-standard: trust user
    }
}

void ApplyConnection(const MailServerSettings& server, UltraNetMailOptions& options) {
    // Reconcile against the port so implicit TLS never reaches a STARTTLS port
    // (and vice versa); see EffectiveSecurity. The scheme in SmtpServerUrl /
    // IncomingServerUrl is derived the same way, so the flag and the URL
    // always agree. A JMAP server is HTTPS whatever the port: the JMAP
    // plug-in talks TLS from the first byte.
    const MailSecurity sec = server.protocol == MailProtocol::Jmap
        ? MailSecurity::SslTls : EffectiveSecurity(server.port, server.security);
    options.useTls      = sec != MailSecurity::Plain;
    options.implicitTls = sec == MailSecurity::SslTls;
    options.auth        = server.auth;
}

FolderRole FolderRoleFromString(const std::string& s) {
    if (s == "inbox")   return FolderRole::Inbox;
    if (s == "sent")    return FolderRole::Sent;
    if (s == "drafts")  return FolderRole::Drafts;
    if (s == "junk")    return FolderRole::Junk;
    if (s == "trash")   return FolderRole::Trash;
    if (s == "archive") return FolderRole::Archive;
    if (s == "all")     return FolderRole::All;
    return FolderRole::Normal;
}

std::string ToString(FolderDownload choice) {
    switch (choice) {
        case FolderDownload::AllFolders: return "all";
        case FolderDownload::Ask:        return "ask";
        case FolderDownload::InboxOnly:
        default:                         return "inbox";
    }
}

FolderDownload FolderDownloadFromString(const std::string& s) {
    if (s == "all") return FolderDownload::AllFolders;
    if (s == "ask") return FolderDownload::Ask;
    return FolderDownload::InboxOnly;
}

} // namespace UltraMail
