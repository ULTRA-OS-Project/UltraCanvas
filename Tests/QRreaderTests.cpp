// Tests/QRreaderTests.cpp
// What QRreader makes of a QR code's content (Apps/QRreader/core/QRContent.h):
// which site a link really goes to, what may be opened at all, and what
// stays text to read. Headless: no window, no picture, no network.
// Author: UltraCanvas Framework / ULTRA OS
#include "core/QRContent.h"

#include <cstdio>
#include <string>

using namespace QRreader;

static int g_failures = 0;
static int g_checks = 0;

static const char* Name(QRContentKind kind) {
    switch (kind) {
        case QRContentKind::Link: return "link";
        case QRContentKind::EmailAddress: return "mail";
        case QRContentKind::PhoneNumber: return "phone";
        case QRContentKind::PlainText: return "text";
    }
    return "?";
}

static void Expect(const std::string& data, QRContentKind kind, const std::string& title, const std::string& address) {
    ++g_checks;
    const QRContent content = ReadQRContent(data);
    if (content.kind == kind && content.title == title && content.address == address) return;
    ++g_failures;
    std::printf("  FAIL: \"%s\"\n    is   %s \"%s\" -> \"%s\"\n    want %s \"%s\" -> \"%s\"\n", data.c_str(),
                Name(content.kind), content.title.c_str(), content.address.c_str(), Name(kind), title.c_str(),
                address.c_str());
}

static void ExpectText(const std::string& data) { Expect(data, QRContentKind::PlainText, "", ""); }

static void ExpectShown(const std::string& data, const std::string& shown) {
    ++g_checks;
    const std::string text = ReadQRContent(data).text;
    if (text == shown) return;
    ++g_failures;
    std::printf("  FAIL: shown as \"%s\", want \"%s\"\n", text.c_str(), shown.c_str());
}

static void TestLinks() {
    std::printf("Links\n");
    const auto link = QRContentKind::Link;
    Expect("https://www.example.com/menu?table=5#drinks", link, "www.example.com",
           "https://www.example.com/menu?table=5#drinks");
    Expect("http://example.com", link, "example.com", "http://example.com");
    Expect("HTTPS://ULTRAOS.EU", link, "ultraos.eu", "https://ULTRAOS.EU");
    Expect("  https://example.com/a \r\n", link, "example.com", "https://example.com/a");
    Expect("http://192.168.1.1:8080/setup", link, "192.168.1.1:8080", "http://192.168.1.1:8080/setup");
    Expect("https://example.com/two words", link, "example.com", "https://example.com/two%20words");
    Expect("https://example.com/\xC3\xA4pfel", link, "example.com", "https://example.com/\xC3\xA4pfel");
    // Without a scheme
    Expect("www.example.com", link, "www.example.com", "https://www.example.com");
    Expect("example.com/menu", link, "example.com", "https://example.com/menu");
    // As bookmarks are written into codes
    Expect("URL:https://example.com", link, "example.com", "https://example.com");
    Expect("URLTO:Our menu:https://example.com/menu", link, "example.com", "https://example.com/menu");
}

// The site shown is the one the browser goes to, whatever else is written
// into the link to look like another.
static void TestMisleadingLinks() {
    std::printf("Links made to look like another\n");
    const auto link = QRContentKind::Link;
    Expect("https://my-bank.com@evil.example/login", link, "evil.example", "https://my-bank.com@evil.example/login");
    Expect("https://my-bank.com:443@evil.example", link, "evil.example", "https://my-bank.com:443@evil.example");
    Expect("https://a@b@evil.example/", link, "evil.example", "https://a@b@evil.example/");
    Expect("https://evil.example/@my-bank.com", link, "evil.example", "https://evil.example/@my-bank.com");
    Expect("https://evil.example?@my-bank.com", link, "evil.example", "https://evil.example?@my-bank.com");
    Expect("https://evil.example#@my-bank.com", link, "evil.example", "https://evil.example#@my-bank.com");
    // A browser ends the site at "\"; written as "/" everybody does
    Expect("https://evil.example\\@my-bank.com", link, "evil.example", "https://evil.example/@my-bank.com");
    Expect("https:evil.example", link, "evil.example", "https://evil.example");
    Expect("https:\\\\evil.example", link, "evil.example", "https://evil.example");
    Expect("https:////evil.example/a", link, "evil.example", "https://evil.example/a");
    // Marks that turn the reading direction (U+202E, U+2066)
    ExpectText("https://example.com/\xE2\x80\xAEmoc.knab");
    ExpectText("\xE2\x81\xA6https://example.com");
}

static void TestNotOpened() {
    std::printf("What is never opened\n");
    ExpectText("javascript:alert(1)");
    ExpectText("file:///etc/passwd");
    ExpectText("data:text/html,<h1>Hello</h1>");
    ExpectText("smb://server/share");
    ExpectText("ms-settings:privacy");
    ExpectText("--help");
    ExpectText("https://");
    ExpectText("https:///");
    ExpectText("https://:80/");
    ExpectText("https://user@/path");
    ExpectText("https://exa mple.com/");
    ExpectText("https://example.com\x01/");
    ExpectText("otpauth://totp/A:b?secret=GEZDGNBV&image=https://example.com/a.png");
    ExpectText("WIFI:T:WPA;S:Guests;P:welcome;;");
    ExpectText("");
    ExpectText("   \n ");
}

static void TestLinksInsideText() {
    std::printf("A link inside a longer text\n");
    const auto link = QRContentKind::Link;
    Expect("Table 5: https://example.com/menu.", link, "example.com", "https://example.com/menu");
    Expect("Our site (http://example.com/a), open daily", link, "example.com", "http://example.com/a");
    Expect("BEGIN:VCARD\nFN:Ada\nURL:https://example.com/ada\nEND:VCARD", link, "example.com",
           "https://example.com/ada");
    Expect("https://example.com/a\nTable 5", link, "example.com", "https://example.com/a");
    ExpectText("Ask about xhttps://example.com");
    ExpectText("and/or");
    ExpectText("1.5/2");
    ExpectText("Hello, world");
    ExpectText("a..b/c");
}

static void TestMail() {
    std::printf("Mail addresses\n");
    const auto mail = QRContentKind::EmailAddress;
    Expect("mailto:ada@example.com", mail, "ada@example.com", "mailto:ada@example.com");
    Expect("ada@example.com", mail, "ada@example.com", "mailto:ada@example.com");
    Expect("mailto:ada@example.com?subject=Hello%20there&attach=/etc/passwd", mail, "ada@example.com",
           "mailto:ada@example.com?subject=Hello%20there");
    Expect("mailto:ada@example.com?subject=Hello there&body=a", mail, "ada@example.com",
           "mailto:ada@example.com?subject=Hello%20there&body=a");
    Expect("MATMSG:TO:ada@example.com;SUB:Hello\\; there;BODY:a & b;;", mail, "ada@example.com",
           "mailto:ada@example.com?subject=Hello%3B%20there&body=a%20%26%20b");
    ExpectText("mailto:");
    ExpectText("mailto:nobody");
    ExpectText("@example.com");
    ExpectText("a@b");
    ExpectText("a@.com");
}

static void TestPhone() {
    std::printf("Phone numbers\n");
    const auto phone = QRContentKind::PhoneNumber;
    Expect("tel:+49 30 1234-567", phone, "+49 30 1234-567", "tel:+49301234567");
    Expect("TEL:110", phone, "110", "tel:110");
    Expect("smsto:+491701234567:On my way", phone, "+491701234567", "sms:+491701234567");
    Expect("sms:12345?body=JOIN", phone, "12345", "sms:12345");
    ExpectText("tel:");
    ExpectText("tel:call-me");
    ExpectText("+49 30 1234567 or 7654321");
}

static void TestShownText() {
    std::printf("The text shown\n");
    ExpectShown("  Hello \n", "Hello");
    ExpectShown("Two\nlines", "Two\nlines");
    ExpectShown("Gr\xC3\xBC\xC3\x9F" "e \xE4\xBD\xA0\xE5\xA5\xBD \xF0\x9F\x98\x80", "Gr\xC3\xBC\xC3\x9F" "e \xE4\xBD\xA0\xE5\xA5\xBD \xF0\x9F\x98\x80");
    // Not UTF-8, cut short, overlong, a surrogate, a NUL
    ExpectShown("a\xFF" "b", "a\xEF\xBF\xBD" "b");
    ExpectShown("a\xC3", "a\xEF\xBF\xBD");
    ExpectShown("a\xC0\xAF", "a\xEF\xBF\xBD\xEF\xBF\xBD");
    ExpectShown("\xED\xA0\x80", "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD");
    ExpectShown(std::string("a\0b", 3), "a\xEF\xBF\xBD" "b");
}

int main() {
    TestLinks();
    TestMisleadingLinks();
    TestNotOpened();
    TestLinksInsideText();
    TestMail();
    TestPhone();
    TestShownText();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
