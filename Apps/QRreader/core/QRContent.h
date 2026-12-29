// Apps/QRreader/core/QRContent.h
// What a QR code holds, made ready to show and to open: the text as it is,
// what kind of thing it is, the part a person should look at before opening
// it, and the address to hand to the system.
//
// A QR code is a link nobody can read, which is what makes one on a parking
// meter or in a letter a good place for a forged one. So the title of a link
// is the site it really goes to - what stands behind the last "@" and
// before the first "/", as a browser reads it - and only kinds of address a
// browser, a mail program or a phone program takes can be opened at all.
// Everything else (a Wi-Fi password, an "otpauth" secret, a "file:" address)
// is text to read and copy.
//
// No window and no network: Tests/QRreaderTests.cpp runs it as it is.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>

namespace QRreader {

enum class QRContentKind {
    Link,          // a web address
    EmailAddress,  // a mail to write
    PhoneNumber,   // a number to call or write to
    PlainText      // anything else
};

struct QRContent {
    QRContentKind kind = QRContentKind::PlainText;
    // What the code says, as valid UTF-8: shown in full, and copied.
    std::string text;
    // What to look at first: the web site, the mail address, the number.
    // Empty for a plain text.
    std::string title;
    // What to open; empty when there is nothing to open. Always http, https,
    // mailto, tel or sms, and never with a space or a control character.
    std::string address;

    bool CanOpen() const { return !address.empty(); }
};

QRContent ReadQRContent(const std::string& data);

} // namespace QRreader
