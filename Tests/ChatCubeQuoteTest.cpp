// Tests/ChatCubeQuoteTest.cpp
// A reply's quote in ChatCube, and the way to the message it answers
// (Apps/ChatCube/ui/ChatCubeViews.cpp, MessageListModel):
//   - the message a reply answers is found among those shown, by its id or
//     its client id; one older than those shown only once it is kept for its
//     quote (KeepQuoted), and no longer when it is deleted or the chat closed;
//   - a kept one is not a row: it is not shown, and a row of the same message
//     goes before it;
//   - older history put before what is shown (Prepend) is in order, holds no
//     message twice and keeps the rows after it, each day with one date line;
//   - what stands for a message in a quote (MessageGist): its words, else
//     what it is; on one line, cut between letters (OneLine).
// And how a reaction's emoji is written to be drawn in colour (ColourEmoji).
// Opens no window.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "ChatCubeViews.h"

#include <iostream>
#include <string>
#include <vector>

using namespace ChatCube;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

// Noon on 2026-01-05, and a minute later per message: one day in any zone's
// date but at the ends of the world, two when `day` says so.
static UltraIMMessage Message(int number, int day = 0, const std::string& replyTo = "") {
    UltraIMMessage m;
    m.messageId = "m" + std::to_string(number);
    m.clientMessageId = "c" + std::to_string(number);
    m.conversationId = "chat";
    m.text = "Message " + std::to_string(number);
    m.timestampMs = 1767614400000LL + day * 86400000LL * 3 + number * 1000LL;
    m.replyTo.messageId = replyTo;
    return m;
}

// The rows: a message by its id, a date line as "|".
static std::string Rows(const MessageListModel& model) {
    std::string out;
    for (const MessageRow& row : model.Rows()) {
        if (!out.empty()) out += " ";
        out += row.kind == MessageRow::Kind::Message ? row.message.messageId : "|";
    }
    return out;
}

static void QuotedMessages() {
    MessageListModel model;
    const UltraIMMessage reply = Message(5, 0, "m4");
    model.SetMessages({Message(4), reply});
    TEST("a message shown is found by its id", model.RowOfId("m4") == 1);
    TEST("and by its client id", model.RowOfId("c4") == 1);
    TEST("no id finds nothing", model.RowOfId("") == -1 && model.FindMessage("") == nullptr);
    TEST("the message a reply answers", model.QuotedMessage(reply) && model.QuotedMessage(reply)->text == "Message 4");
    TEST("a message that is no reply quotes nothing", model.QuotedMessage(Message(4)) == nullptr);

    const UltraIMMessage late = Message(6, 0, "m1");
    model.Upsert(late);
    TEST("one older than those shown is not there", model.QuotedMessage(late) == nullptr);
    model.KeepQuoted(Message(1));
    TEST("once kept it is", model.QuotedMessage(late) && model.QuotedMessage(late)->text == "Message 1");
    TEST("without being a row", Rows(model) == "| m4 m5 m6" && model.RowOfId("m1") == -1);
    UltraIMMessage changed = Message(1);
    changed.text = "Changed";
    model.Prepend({changed});
    TEST("a row goes before the one kept", model.QuotedMessage(late)->text == "Changed");

    model.Remove("m1");
    TEST("deleted, it leaves the quote as well", model.QuotedMessage(late) == nullptr);
    model.KeepQuoted(Message(1));
    model.Clear();
    TEST("another chat starts without", model.QuotedMessage(late) == nullptr);
}

static void OlderHistory() {
    MessageListModel model;
    model.SetMessages({Message(4), Message(5)});
    model.Prepend({Message(1), Message(2), Message(3)});
    TEST("older messages come before, under one date line", Rows(model) == "| m1 m2 m3 m4 m5");
    model.Prepend({Message(0), Message(1), Message(2)});
    TEST("one shown already is not shown twice", Rows(model) == "| m0 m1 m2 m3 m4 m5");
    model.Prepend({Message(3), Message(4)});
    TEST("nothing new changes nothing", Rows(model) == "| m0 m1 m2 m3 m4 m5");

    model.SetMessages({Message(8, 1)});
    model.Prepend({Message(7, 0)});
    TEST("each day has its date line", Rows(model) == "| m7 | m8");
}

static void Gists() {
    UltraIMMessage m = Message(1);
    TEST("words stand for themselves", MessageGist(m) == "Message 1");
    m.type = UltraIMMessageType::Image;
    TEST("a picture's caption too", MessageGist(m) == "Message 1");
    m.text.clear();
    TEST("a picture without one is a photo", MessageGist(m) == "Photo");
    m.type = UltraIMMessageType::Video;
    TEST("a video", MessageGist(m) == "Video");
    m.type = UltraIMMessageType::File;
    TEST("a file without a name", MessageGist(m) == "File");
    m.attachment.fileName = "Offer 2026.pdf";
    TEST("a file is its name", MessageGist(m) == "Offer 2026.pdf");

    // The reply's quote where the provider brought none.
    MessageListModel model;
    UltraIMMessage photo = Message(1);
    photo.type = UltraIMMessageType::Image;
    photo.text.clear();
    model.SetMessages({photo, Message(2, 0, "m1")});
    TEST("a photo without words is quoted as one", model.FindMessage("m2")->replyTo.textSnippet == "Photo");

    TEST("lines run together", OneLine("one\ntwo", 20) == "one two");
    TEST("short words stay whole", OneLine("abc", 3) == "abc");
    TEST("cut with an ellipsis", OneLine("abcdef", 3) == "abc\xE2\x80\xA6");
    TEST("never inside a letter", OneLine("a\xC3\xA4\xC3\xB6", 2) == "a\xE2\x80\xA6");
}

static void Colours() {
    const std::string heart = "\xE2\x9D\xA4", coloured = "\xEF\xB8\x8F", dove = "\xF0\x9F\x95\x8A",
                      fire = "\xF0\x9F\x94\xA5", joiner = "\xE2\x80\x8D", thumbs = "\xF0\x9F\x91\x8D",
                      hand = "\xE2\x9C\x8D", tone = "\xF0\x9F\x8F\xBD";
    TEST("a heart is a coloured one", ColourEmoji(heart) == heart + coloured);
    TEST("said already, it is left", ColourEmoji(heart + coloured) == heart + coloured);
    TEST("a dove", ColourEmoji(dove) == dove + coloured);
    TEST("a heart on fire stays one emoji", ColourEmoji(heart + joiner + fire) == heart + coloured + joiner + fire);
    TEST("not between a hand and its skin tone", ColourEmoji(hand + tone) == hand + tone);
    TEST("one in colour by itself is left", ColourEmoji(thumbs) == thumbs);
    TEST("a server's own emoji is its name", ColourEmoji(":partyparrot:") == ":partyparrot:");
    TEST("nothing stays nothing", ColourEmoji("").empty());
}

int main() {
    QuotedMessages();
    Colours();
    OlderHistory();
    Gists();
    std::cerr << (testCount - failCount) << " of " << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
