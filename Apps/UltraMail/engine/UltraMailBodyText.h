// Apps/UltraMail/engine/UltraMailBodyText.h
// What a message says, as text to search in: the body a reader sees (an HTML
// body without its markup) and the names of the attachments. The message
// list reads it from the downloaded messages of the folder on screen, so the
// search field finds a word in the mail itself and not only in the sender and
// the subject. Headless.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstddef>
#include <string>

namespace UltraMail {

// The most of one message that is kept for searching: enough for any letter,
// and a bound on what a folder of newsletters costs in memory.
inline constexpr std::size_t kSearchableTextLimit = 64 * 1024;

// The searchable text of a raw RFC 5322 message: its display body - an HTML
// body as the words on the page, entities decoded - on one line, then the
// file name of each attachment. Cut at `limit` bytes, on a character
// boundary. Empty for a message with no text part and no attachment (and
// for an encrypted one, whose text is not readable without its key).
std::string SearchableText(const std::string& rawMessage,
                           std::size_t limit = kSearchableTextLimit);

} // namespace UltraMail
