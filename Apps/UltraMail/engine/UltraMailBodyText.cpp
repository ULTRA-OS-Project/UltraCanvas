// Apps/UltraMail/engine/UltraMailBodyText.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraMailBodyText.h"

#include "UltraMailMimeCodec.h"

#include "HTMLReader/HTMLDocument.h"   // HTML::ExtractPlainText

namespace UltraMail {

namespace {

// Every run of whitespace as one space, the ends trimmed.
std::string OneLine(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool pendingSpace = false;
    for (unsigned char c : text) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f') {
            pendingSpace = !out.empty();
            continue;
        }
        if (pendingSpace) { out += ' '; pendingSpace = false; }
        out += static_cast<char>(c);
    }
    return out;
}

} // namespace

std::string SearchableText(const std::string& rawMessage, std::size_t limit) {
    if (rawMessage.empty() || limit == 0) return {};
    const ParsedMessage message = MimeCodec::Parse(rawMessage);
    std::string text = message.bodyIsHtml
        ? UltraCanvas::HTML::ExtractPlainText(message.body)
        : OneLine(message.body);
    for (const Attachment& attachment : message.attachments) {
        if (attachment.filename.empty()) continue;
        if (!text.empty()) text += ' ';
        text += attachment.filename;
    }
    if (text.size() > limit) {
        // Not in the middle of a character: back to the start of the one cut.
        std::size_t end = limit;
        while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) --end;
        text.resize(end);
    }
    return text;
}

} // namespace UltraMail
