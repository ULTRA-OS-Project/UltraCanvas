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
//   - of a page fetched before the oldest message shown (OldestMessageId),
//     what is older than the messages shown (OlderOf): all of it, up to that
//     message when the page ends with it; nothing when it holds what is
//     shown, or when the list has changed since it was asked for;
//   - what stands for a message in a quote (MessageGist): its words, else
//     what it is; on one line, cut between letters (OneLine).
// And the words of the messages chosen as they go on the clipboard
// (CopiedText): one message's as they are, several each with its time and
// who wrote it, the date with the time when they are not all of one day.
// And how a reaction's emoji is written to be drawn in colour (ColourEmoji).
// And the chat list (ConversationListModel): a chat that changed goes alone
// to its place - pinned first, newest first - in the order a sort of every
// chat gives, through the filters, its row alone redrawn when it stays.
// And the date floating at the top of the messages (MessageListView::DateAtTop):
// while the line of the day in sight is scrolled out, and pushed out by the
// next day's.
// And the message Up in the empty field goes to (LastOwnMessage): the newest
// of our own that can be changed.
// Opens no window.
// Version: 1.6.0 - the newest page fetched again, against the messages shown (FitOf)
// Version: 1.5.0 - LastOwnMessage
// Version: 1.4.0 - the page before the messages shown (OldestMessageId, OlderOf)
// Version: 1.3.0 - the floating date
// Version: 1.2.0 - CopiedText: what several messages chosen are copied as
// Version: 1.1.0 - the chat list: one chat put in its place by Upsert, against a whole sort
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "ChatCubeViews.h"

#include <algorithm>
#include <iostream>
#include <memory>
#include <random>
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

// The ids of some messages, in their order.
static std::string Ids(const std::vector<UltraIMMessage>& messages) {
    std::string out;
    for (const UltraIMMessage& m : messages) out += (out.empty() ? "" : " ") + m.messageId;
    return out;
}

static void EarlierPages() {
    MessageListModel model;
    std::vector<UltraIMMessage> older;
    TEST("no message shown: nothing to ask a page before", model.OldestMessageId().empty());
    TEST("... and no page is taken", !model.OlderOf({Message(1)}, "", older) && older.empty());

    model.SetMessages({Message(4), Message(5), Message(6)});
    TEST("the page before is asked by the oldest message shown", model.OldestMessageId() == "m4");
    TEST("a page of older messages is taken whole",
         model.OlderOf({Message(1), Message(2), Message(3)}, "m4", older) && Ids(older) == "m1 m2 m3");
    TEST("one that ends with the message it was asked before, up to that",
         model.OlderOf({Message(2), Message(3), Message(4)}, "m4", older) && Ids(older) == "m2 m3");
    TEST("an empty page holds nothing older", model.OlderOf({}, "m4", older) && older.empty());
    // A network that does not page answers with its newest messages, whatever was asked.
    TEST("a page of what is shown already holds nothing older",
         model.OlderOf({Message(4), Message(5), Message(6)}, "m4", older) && older.empty());
    TEST("... nor one that runs into the messages shown past the oldest",
         model.OlderOf({Message(3), Message(5), Message(6)}, "m4", older) && older.empty());
    // Shown by its client id (our own message, not yet named by its network).
    UltraIMMessage ours = Message(3);
    ours.messageId.clear();
    model.SetMessages({ours, Message(4)});
    TEST("the oldest message with an id of its network is the one asked by", model.OldestMessageId() == "m4");
    TEST("a message shown under its client id is not older",
         model.OlderOf({Message(2), Message(3), Message(4)}, "m4", older) && older.empty());

    // The list changed while the page was on its way: a jump put older messages there.
    model.SetMessages({Message(4), Message(5)});
    model.Prepend({Message(2), Message(3)});
    TEST("a page asked before another message than the oldest now is not taken",
         !model.OlderOf({Message(1), Message(2), Message(3)}, "m4", older) && older.empty());
    TEST("asked again from there, it is", model.OlderOf({Message(0), Message(1)}, "m2", older) && Ids(older) == "m0 m1");
    model.Prepend(older);
    TEST("and put before, the chat is whole and in order", Rows(model) == "| m0 m1 m2 m3 m4 m5");
}

// The chat's newest page, fetched again while it is open - a history copy
// brought earlier messages, or what the device missed.
static void PageFetchedAgain() {
    using Fit = MessageListModel::PageFit;
    MessageListModel model;
    TEST("no message shown: a page stands for the whole list", model.FitOf({Message(1), Message(2)}) == Fit::Apart);
    TEST("... and an empty one for nothing", model.FitOf({}) == Fit::Same);

    model.SetMessages({Message(4), Message(5), Message(6)});
    TEST("the page that is shown brings nothing new", model.FitOf({Message(4), Message(5), Message(6)}) == Fit::Same);
    TEST("nor one the list ends with", model.FitOf({Message(5), Message(6)}) == Fit::Same);
    TEST("an empty page changes nothing", model.FitOf({}) == Fit::Same);
    // A history copy: the earlier messages come before those the device had.
    TEST("a page with earlier messages before those shown is another one",
         model.FitOf({Message(2), Message(3), Message(4), Message(5), Message(6)}) == Fit::Apart);
    // A message more at the end, or one that came in between: the page starts with a message that is shown.
    TEST("a page that goes on after the list meets it", model.FitOf({Message(5), Message(6), Message(7)}) == Fit::Meets);
    TEST("so does one with a message in between", model.FitOf({Message(4), Message(5), Message(55), Message(6)}) == Fit::Meets);
    TEST("and one that lacks a message shown", model.FitOf({Message(4), Message(6)}) == Fit::Meets);
    TEST("a page of other messages does not", model.FitOf({Message(8), Message(9)}) == Fit::Apart);
    TEST("nor one that starts before the list and ends otherwise",
         model.FitOf({Message(3), Message(4), Message(5), Message(7)}) == Fit::Apart);

    // The reader scrolled up: earlier pages stand above the newest one.
    model.Prepend({Message(1), Message(2), Message(3)});
    TEST("with earlier pages above, the newest page is still what the list ends with",
         model.FitOf({Message(4), Message(5), Message(6)}) == Fit::Same);
    TEST("a longer one too, as far as it is shown", model.FitOf({Message(2), Message(3), Message(4), Message(5), Message(6)}) == Fit::Same);
    TEST("one that reaches further back than the list is another one",
         model.FitOf({Message(0), Message(1), Message(2), Message(3), Message(4), Message(5), Message(6)}) == Fit::Apart);

    // Our own message, not yet named by its network, is known by its client id.
    UltraIMMessage ours = Message(7);
    ours.messageId.clear();
    model.SetMessages({Message(6), ours});
    UltraIMMessage named = Message(7);
    TEST("a message shown under its client id is the same message", model.FitOf({Message(6), named}) == Fit::Same);
    // Days apart: the date lines between the messages are no messages.
    model.SetMessages({Message(1, 0), Message(2, 1), Message(3, 2)});
    TEST("date lines do not count", Rows(model) == "| m1 | m2 | m3" &&
                                     model.FitOf({Message(1, 0), Message(2, 1), Message(3, 2)}) == Fit::Same);
}

static void FloatingDates() {
    auto model = std::make_shared<MessageListModel>();
    std::vector<UltraIMMessage> messages;
    for (int day = 0; day < 2; ++day)
        for (int i = 0; i < 20; ++i) messages.push_back(Message(day * 20 + i, day));
    model->SetMessages(messages);
    // Rows: the first day's line, its 20 messages, the second day's, its 20.
    TEST("a message stands under its day's line", model->DateRowOf(1) == 0 && model->DateRowOf(20) == 0);
    TEST("a day's line under itself", model->DateRowOf(0) == 0 && model->DateRowOf(21) == 21);
    TEST("the next day's messages under theirs", model->DateRowOf(22) == 21 && model->DateRowOf(41) == 21);
    TEST("no row, no line", model->DateRowOf(-1) == -1 && model->DateRowOf(42) == -1);
    MessageListModel undated;
    UltraIMMessage noTime = Message(1);
    noTime.timestampMs = 0;
    undated.SetMessages({noTime});
    TEST("a message without a time has none over it", Rows(undated) == "m1" && undated.DateRowOf(0) == -1);

    MessageListView list("messages", 0, 0, 500, 300);
    list.SetVariableRowHeights(true);
    list.SetModel(model);
    auto bubbles = std::make_shared<MessageBubbleDelegate>();
    list.SetDelegate(bubbles);
    list.SetBubbles(bubbles);
    list.Arrange(UltraCanvas::Rect2Df(0, 0, 500, 300), UltraCanvas::CSSLayout::LayoutContext());
    const int lineHeight = list.GetCellRect(0, 0).height;
    const int top = list.GetCellRect(0, 0).y;             // under the list's own border
    std::cerr << "      (the rows start at y " << top << ")" << std::endl;
    const int secondDay = list.GetCellRect(21, 0).y - top;    // the offset that puts its line at the top
    TEST("the messages are taller than the view", list.GetScrollMetrics().maxScroll > secondDay);
    const auto at = [&list](int offset) {
        list.SetVerticalScrollOffset(offset);
        return list.DateAtTop();
    };
    TEST("its own line at the top: none floats", at(0).row == -1);
    auto date = at(1);
    TEST("the line scrolled a little: it is held at the top", date.row == 0 && date.rect.y == top);
    date = at(secondDay / 2);
    TEST("among the day's messages: its date floats", date.row == 0 && date.rect.y == top &&
                                                          date.rect.height == lineHeight);
    TEST("as wide as the rows, so centred as its line is", date.rect.width == list.GetCellRect(5, 0).width);
    date = at(secondDay - lineHeight);
    TEST("the next day's line just under it: still in place", date.row == 0 && date.rect.y == top);
    date = at(secondDay - lineHeight + 10);
    TEST("that line coming up pushes it out", date.row == 0 && date.rect.y == top - 10);
    TEST("at the top, the next day's own line shows", at(secondDay).row == -1);
    date = at(secondDay + 1);
    TEST("scrolled out, its date floats in turn", date.row == 21 && date.rect.y == top);
    list.ScrollToEnd();
    TEST("and at the end of the chat", list.DateAtTop().row == 21);

    // Everything in sight: the lines themselves show.
    model->SetMessages({Message(1), Message(2, 1)});
    TEST("a short chat: none floats", list.DateAtTop().row == -1);
    model->Clear();
    TEST("an empty one neither", list.DateAtTop().row == -1);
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

static UltraIMConversation Chat(const std::string& id, int64_t time, const std::string& provider = "telegram") {
    UltraIMConversation c;
    c.providerId = provider;
    c.conversationId = id;
    c.title = "Chat " + id;
    c.lastMessageSnippet = "said in " + id;
    c.lastMessageTimeMs = time;
    return c;
}

static std::vector<std::string> Ids(const std::vector<UltraIMConversation>& list) {
    std::vector<std::string> ids;
    for (const auto& c : list) ids.push_back(c.conversationId);
    return ids;
}

static void ChatList() {
    ConversationListModel model;
    int dataChanged = 0, rowChanged = 0, rowsChanged = 0;
    model.onDataChanged = [&]() { ++dataChanged; };
    model.onRowChanged = [&](int) { ++rowChanged; };
    model.onRowsChanged = [&]() { ++rowsChanged; };
    model.SetConversations({Chat("a", 100), Chat("b", 300), Chat("c", 200), Chat("d", 50, "matrix")});
    TEST("newest first", Ids(model.Conversations()) == std::vector<std::string>({"b", "c", "a", "d"}));
    TEST("two networks mix", model.MixesNetworks());

    // A message in the oldest: it goes to the top.
    dataChanged = rowChanged = rowsChanged = 0;
    TEST("a new message takes it to the top", model.Upsert(Chat("a", 400)) == 0);
    TEST("the rest keep their order", Ids(model.Conversations()) == std::vector<std::string>({"a", "b", "c", "d"}));
    TEST("moved: the rows are set again", dataChanged == 1 && rowsChanged == 1);

    // Read, nothing newer: it stays, and only its row is drawn again.
    dataChanged = rowChanged = rowsChanged = 0;
    UltraIMConversation read = Chat("c", 200);
    read.unreadCount = 0;
    TEST("read where it is: its row", model.Upsert(read) == 2);
    TEST("staying: its row alone redrawn", rowChanged == 1 && dataChanged == 0 && rowsChanged == 0);
    TEST("and the order is the same", Ids(model.Conversations()) == std::vector<std::string>({"a", "b", "c", "d"}));

    // A presence not told keeps the one known.
    UltraIMConversation online = Chat("b", 300);
    online.presence = UltraIMPresence::Online;
    online.lastSeenMs = 12345;
    model.Upsert(online);
    model.Upsert(Chat("b", 300));
    const UltraIMConversation* b = model.Find("b");
    TEST("an update without a presence keeps it", b && b->presence == UltraIMPresence::Online && b->lastSeenMs == 12345);

    // A new chat, into its place.
    TEST("a new one into its place", model.Upsert(Chat("e", 250)) == 2);
    TEST("between the newer and the older", Ids(model.Conversations()) == std::vector<std::string>({"a", "b", "e", "c", "d"}));

    // Pinned ones stay first, whatever comes in the others.
    model.SetMarks({ConversationListModel::MarkKey(Chat("d", 0, "matrix"))}, {}, {});
    TEST("pinned first", model.Conversations().front().conversationId == "d");
    TEST("a newer message does not pass the pinned one", model.Upsert(Chat("c", 900)) == 1);

    // Filtered out: no row, before or after; let through, it gets one.
    model.SetProviderFilter({"matrix"});
    dataChanged = rowChanged = rowsChanged = 0;
    TEST("filtered out: no row", model.Upsert(Chat("a", 950)) == -1);
    TEST("nothing shown changed", dataChanged == 0 && rowChanged == 0 && rowsChanged == 0);
    TEST("but it is kept", model.Find("a") && model.Find("a")->lastMessageTimeMs == 950);
    model.SetProviderFilter({});
    TEST("let through again, in its place", Ids(model.Conversations()) == std::vector<std::string>({"d", "a", "c", "b", "e"}));
    model.SetTextFilter("chat e");
    TEST("the words filter too", Ids(model.Conversations()) == std::vector<std::string>({"e"}));
    TEST("a change to one the words keep out: no row", model.Upsert(Chat("b", 1000)) == -1);
    TEST("one they let through: its row", model.Upsert(Chat("e", 1001)) == 0);
    UltraIMConversation accent = Chat("u", 1002);
    accent.title = "Übersetzer";
    model.Upsert(accent);
    for (const char* typed : {"über", "ÜBER", "uber"}) {
        model.SetTextFilter(typed);
        TEST("found in capitals or not, with the accent or without", Ids(model.Conversations()) == std::vector<std::string>({"u"}));
    }
    model.SetTextFilter("");

    // Many changes, one at a time: the order is the one a sort of every chat gives.
    std::mt19937 random(7);
    ConversationListModel many;
    std::vector<UltraIMConversation> chats;
    for (int i = 0; i < 60; ++i) chats.push_back(Chat(std::to_string(i), 1000 + (i * 37) % 500, i % 4 ? "telegram" : "matrix"));
    many.SetConversations(chats);
    many.SetMarks({ConversationListModel::MarkKey(chats[5]), ConversationListModel::MarkKey(chats[8])}, {}, {});
    many.SetProviderFilter({"telegram"});
    bool same = true;
    for (int round = 0; round < 300; ++round) {
        UltraIMConversation& c = chats[random() % chats.size()];
        c.lastMessageTimeMs = 1000 + static_cast<int64_t>(random() % 2000);
        many.Upsert(c);
        ConversationListModel sorted;
        sorted.SetConversations(chats);
        sorted.SetMarks({ConversationListModel::MarkKey(chats[5]), ConversationListModel::MarkKey(chats[8])}, {}, {});
        sorted.SetProviderFilter({"telegram"});
        if (Ids(many.Conversations()) != Ids(sorted.Conversations()) || Ids(many.All()) != Ids(sorted.All())) {
            same = false;
            break;
        }
    }
    TEST("300 changes: the order of a whole sort, rows and all", same);
}

// What Copy puts on the clipboard for the messages chosen.
static void CopiedWords() {
    SetDateTimeStyle(true, DateStyle::DayMonthYear);
    // Noon on 2026-01-05, a minute apart; the third three days later.
    const int64_t one = 1767614400000LL, two = one + 60000, later = one + 3 * 86400000LL;
    TEST("nothing chosen: nothing", CopiedText({}).empty());
    // One message: its words as they are - no time, no name, nothing added.
    TEST("one message: its words", CopiedText({{one, "Anna", "Ohne Alkohol bitte"}}) == "Ohne Alkohol bitte");
    TEST("one message of several lines: as written",
         CopiedText({{one, "Anna", "first line\nsecond line"}}) == "first line\nsecond line");
    // Several: in the order given, each with when and who.
    const std::string day = CopiedText({{one, "Anna", "Warte nicht zulange"}, {two, "Stefan", "ja 15 min"}});
    TEST("two messages: a line each, time and writer first",
         day == "[" + FormatTime(one) + "] Anna: Warte nicht zulange\n[" + FormatTime(two) + "] Stefan: ja 15 min");
    TEST("of one day: no date", day.find(FormatDate(one)) == std::string::npos);
    // Not all of one day: the date before every time.
    const std::string days = CopiedText({{one, "Anna", "today"}, {later, "Anna", "three days on"}});
    TEST("of two days: the date with each time",
         days == "[" + FormatDate(one) + ", " + FormatTime(one) + "] Anna: today\n[" + FormatDate(later) + ", " +
                     FormatTime(later) + "] Anna: three days on");
    // A message without words - a picture with no caption - is left out, and
    // one left alone is copied as one message is.
    TEST("a message without words is left out",
         CopiedText({{one, "Anna", ""}, {two, "Stefan", "only this"}}) == "only this");
    TEST("three, one without words: the two",
         CopiedText({{one, "Anna", "a"}, {two, "Stefan", ""}, {two, "Stefan", "b"}}) ==
             "[" + FormatTime(one) + "] Anna: a\n[" + FormatTime(two) + "] Stefan: b");
    // Nobody known to have written it, or no time: what is known.
    TEST("no writer: the time and the words",
         CopiedText({{one, "", "a"}, {two, "", "b"}}) == "[" + FormatTime(one) + "] a\n[" + FormatTime(two) + "] b");
    TEST("no time: the writer and the words", CopiedText({{0, "Anna", "a"}, {0, "Bo", "b"}}) == "Anna: a\nBo: b");
    // The words themselves are never changed: their own line breaks stay.
    TEST("several lines in one of several",
         CopiedText({{one, "Anna", "x\ny"}, {two, "Bo", "z"}}) ==
             "[" + FormatTime(one) + "] Anna: x\ny\n[" + FormatTime(two) + "] Bo: z");
}

static void LastOwn() {
    MessageListModel model;
    const auto any = [](const UltraIMMessage&) { return true; };
    TEST("no message of ours among none", model.LastOwnMessage(any) == nullptr);
    std::vector<UltraIMMessage> shown = {Message(1), Message(2), Message(3, 1), Message(4, 1)};
    TEST("nor among other people's", (model.SetMessages(shown), model.LastOwnMessage(any) == nullptr));
    shown[0].isOwn = shown[1].isOwn = true;
    model.SetMessages(shown);
    const UltraIMMessage* last = model.LastOwnMessage(any);
    TEST("the newest of ours, before theirs of another day", last && last->clientMessageId == shown[1].clientMessageId);
    last = model.LastOwnMessage([&](const UltraIMMessage& m) { return m.clientMessageId != shown[1].clientMessageId; });
    TEST("the one before, when it cannot be changed", last && last->clientMessageId == shown[0].clientMessageId);
    TEST("none, when none can", model.LastOwnMessage([](const UltraIMMessage&) { return false; }) == nullptr);
    UltraIMMessage sending = Message(5, 1);
    sending.isOwn = true;
    sending.deliveryStatus = UltraIMDeliveryStatus::Sending;
    model.Upsert(sending);
    last = model.LastOwnMessage(any);
    TEST("one still being sent is the last", last && last->clientMessageId == sending.clientMessageId);
}

int main() {
    LastOwn();
    QuotedMessages();
    Colours();
    OlderHistory();
    EarlierPages();
    PageFetchedAgain();
    FloatingDates();
    Gists();
    ChatList();
    CopiedWords();
    std::cerr << (testCount - failCount) << " of " << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
