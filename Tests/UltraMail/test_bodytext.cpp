// Tests/UltraMail/test_bodytext.cpp
// The text of a message the search field looks in (UltraMailBodyText.h).
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "test_framework.h"

#include "UltraMailBodyText.h"

#include <string>

using namespace UltraMail;

TEST(bodytext_plain_body_on_one_line) {
    const std::string raw =
        "From: Anna <anna@x.example>\r\n"
        "Subject: Lunch\r\n"
        "Content-Type: text/plain; charset=utf-8\r\n"
        "\r\n"
        "Shall we meet\r\n   at the harbour\r\n\r\non Friday?\r\n";
    REQUIRE_EQ(SearchableText(raw), std::string("Shall we meet at the harbour on Friday?"));
}

TEST(bodytext_html_body_without_its_markup) {
    const std::string raw =
        "From: shop@x.example\r\n"
        "Subject: Order\r\n"
        "Content-Type: text/html; charset=utf-8\r\n"
        "\r\n"
        "<html><head><style>p { color: red }</style></head>"
        "<body><p>Your order <b>42</b> &amp; the invoice</p></body></html>\r\n";
    const std::string text = SearchableText(raw);
    REQUIRE(text.find("Your order 42 & the invoice") != std::string::npos);
    REQUIRE(text.find('<') == std::string::npos);
    REQUIRE(text.find("color") == std::string::npos);
}

TEST(bodytext_names_the_attachments) {
    const std::string raw =
        "From: a@x.example\r\n"
        "Subject: Report\r\n"
        "MIME-Version: 1.0\r\n"
        "Content-Type: multipart/mixed; boundary=\"b\"\r\n"
        "\r\n"
        "--b\r\n"
        "Content-Type: text/plain; charset=utf-8\r\n"
        "\r\n"
        "See attached.\r\n"
        "--b\r\n"
        "Content-Type: application/pdf; name=\"quarterly-figures.pdf\"\r\n"
        "Content-Disposition: attachment; filename=\"quarterly-figures.pdf\"\r\n"
        "Content-Transfer-Encoding: base64\r\n"
        "\r\n"
        "JVBERi0xLjQK\r\n"
        "--b--\r\n";
    const std::string text = SearchableText(raw);
    REQUIRE(text.find("See attached.") != std::string::npos);
    REQUIRE(text.find("quarterly-figures.pdf") != std::string::npos);
}

TEST(bodytext_is_cut_on_a_character_boundary) {
    std::string raw =
        "From: a@x.example\r\n"
        "Subject: Long\r\n"
        "Content-Type: text/plain; charset=utf-8\r\n"
        "Content-Transfer-Encoding: 8bit\r\n"
        "\r\n";
    for (int i = 0; i < 20; ++i) raw += "\xC3\xBC";   // twenty times u-umlaut, two bytes each
    const std::string text = SearchableText(raw, 5);
    REQUIRE_EQ(text.size(), static_cast<std::size_t>(4));   // two whole characters
    REQUIRE_EQ(text, std::string("\xC3\xBC\xC3\xBC"));
    REQUIRE(SearchableText("", 100).empty());
    REQUIRE(SearchableText(raw, 0).empty());
}
