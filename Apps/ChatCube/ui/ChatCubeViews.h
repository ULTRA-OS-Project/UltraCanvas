// Apps/ChatCube/ui/ChatCubeViews.h
// The two lists of the ChatCube window: the conversations on the left, the
// messages of the open conversation on the right (chat bubbles, date
// separators, delivery ticks). Models adapt UltraIM data to
// UltraCanvasListView; delegates paint one row's content - the list view
// paints selection, hover and scrolling.
// Version: 0.2.39 - MessageListModel::NewestOfOthers: what a stranger wrote, for a report of their request
// Version: 0.2.38 - MessageListModel::FitOf: what the newest page, fetched again, is to the messages shown
// Version: 0.2.37 - MessageListModel::LastOwnMessage: the newest of our messages that can be changed
// Version: 0.2.36 - MessageBubbleDelegate::translationOf: a message's translation under its words
// Version: 0.2.35 - MessageListModel::OldestMessageId, OlderOf: the page before the messages shown
// Version: 0.2.34 - MessageListView::DateAtTop: the date of the messages at the top floats there while its own
//                   line is scrolled out; MessageListModel::DateRowOf
// Version: 0.2.33 - CopiedText: the words of the messages chosen, as they go on the clipboard
// Version: 0.2.32 - SetMarkdown, WholeMessageAt, IsCut: words written in Markdown formatted, too tall ones cut
// Version: 0.2.31 - ConversationListModel::Before, Shows: the order and the filters, for one chat put in its place
// Version: 0.2.30 - a line about a group's members (UltraIMNotice) centred, in the reader's language
// Version: 0.2.29 - PresenceWord, PresenceColor, LastOnlineText; SetPresence takes when they were last online
// Version: 0.2.28 - MessageListView::onHeightChanged: more or less room for the messages
// Version: 0.2.27 - reactions given from here: the pill under a point (ReactionAt), our own ones in the
//                   accent; MessageAction::React; ColourEmoji
// Version: 0.2.26 - a reply's quote: the picture of the message replied to as a small tile (QuotePictureRect),
//                   the quote itself (QuoteRect); MessageListModel::QuotedMessage, RowOfId, Prepend,
//                   KeepQuoted;
//                   MessageListView::ShowRow, FlashMessage: a message gone to, centred and lit for a moment;
//                   MessageGist, OneLine, MessagePicture
// Version: 0.2.25 - IsVideoClipFile: whether a file is a video clip by its first bytes
// Version: 0.2.24 - the class comment names the reactions under a message
// Version: 0.2.23 - MessageBubbleDelegate::SetChoosing: a box beside each message while messages are
//                   chosen to be forwarded; MessageAction::Forward
// Version: 0.2.22 - MessageBubbleDelegate::TextRangeRect: where part of a row's words was painted;
//                   the hover bar stands on the bubble's edge, off its words (kActionOverlap)
// Version: 0.2.21 - MessageBubbleDelegate::CharIndexAt (the character a double-click's word is around),
//                   LinkRect (where a row's first link was painted)
// Version: 0.2.20 - MessageBubbleDelegate: a message's links drawn as links, part of its words selected
//                   (TextIndexAt, LinkAt, SetTextSelection)
// Version: 0.2.19 - ConversationListModel::onRowsChanged: the rows came, went or were filtered (the Chats
//                   page's empty-state hint)
// Version: 0.2.18 - SetNetworkMarks, MixesNetworks: a row's network at its avatar's lower left while the
//                   list holds chats of more than one; SetDraft: a chat's unsent words in its row
// Version: 0.2.17 - SetTextFilter: the rows whose name (or last message) has the words typed
// Version: 0.2.16 - MessageListModel::senderPicture, ConversationListModel::PictureOfContact: a sender's
//                   picture beside a group message is the one they have now, not the file the message
//                   was kept with (gone once they changed it)
// Version: 0.2.15 - muted conversations (SetMarks, IsMuted): a bell crossed out in the row, the count in grey
// Version: 0.2.14 - the hover action bar: Download on a message that carries a file (actionShown)
// Version: 0.2.13 - MessageListModel::failureReason: a message that was not sent says why in its tooltip
// Version: 0.2.12 - a message's date tooltip under its bubble, never over the action bar (ShowDateTip)
// Version: 0.2.11 - a Lottie sticker plays in its bubble: TakeAnimating, the list's repaint timer
// Version: 0.2.10 - MessageListView: the hover action bar over a bubble's top right corner (Reply,
//                   Edit, Copy, Delete, as UltraFiler's icon menu over a file); BubbleRect
// Version: 0.2.9 - the conversation list shows the chats of some providers only (SetProviderFilter):
//                  Conversations() are its rows, All() every conversation
// Version: 0.2.8 - MessageListView: the messages' list view, which says when it was scrolled and
//                  whether its last row's foot is in sight (onScrolled, IsAtEnd, ScrollToEnd)
// Version: 0.2.7 - the conversation list says who is typing (SetTyping), in place of the last message
// Version: 0.2.6 - a file on its way shows its progress (SetTransfer); a sound file is played as audio
//                  (IsAudioMessage), with a note; the file name measured as drawn (bold)
// Version: 0.2.5 - a reply's quote in its bubble (filled from the rows shown when the provider gave
//                  none), "edited" beside the time, a voice message's play / pause mark (SetPlaying),
//                  FindMessage
// Version: 0.2.4 - MemberCount: a big group's whole number, not only the members listed
// Version: 0.2.3 - conversations pinned to the top and marked unread (SetMarks), each shown in its row
// Version: 0.2.2 - times and dates written as the Settings window says (SetDateTimeStyle)
// Version: 0.2.1 - pictures: avatars from the person's photo, photos and video previews in the bubbles,
//                  a sender's avatar beside their bubble in a group, files as their name and size
// Version: 0.2.0 - avatars, a rounded selection, the theme's colours
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "ChatCubeLinks.h"
#include "ChatCubeMarkdown.h"
#include "ChatCubeSettings.h"
#include "ChatCubeTranslation.h"

#include "UltraCanvasListDelegate.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasTimer.h"
#include "UltraIM/UltraIMTypes.h"

#include <chrono>
#include <functional>
#include <memory>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ChatCube {

struct Look;            // ChatCubeTheme.h

// "14:05" / "21.10.2026" in local time - or "2:05 PM" / "2026-10-21" /
// "10/21/2026", as SetDateTimeStyle last said (Settings: Time & date).
std::string FormatTime(int64_t timestampMs);
std::string FormatDate(int64_t timestampMs);
// "online", "away", "do not disturb", "offline"; "" where the network does not say.
std::string PresenceWord(UltraIMPresence presence);
// The colour of its dot.
UltraCanvas::Color PresenceColor(UltraIMPresence presence, const Look& look);
// When someone was last online, in words: "Today at 14:05", "Yesterday at
// 14:05", "17.12.2026 at 12:31"; that they are online now; or that it is not
// known - not said by their network, or kept to themselves.
std::string LastOnlineText(UltraIMPresence presence, int64_t lastSeenMs);
void SetDateTimeStyle(bool clock24, DateStyle dateStyle);
// Whether a file is a video clip - MP4 / QuickTime or WebM / Matroska - by
// its first bytes, whatever its name: a preview picture a network gives
// that is one (a Telegram sender's MPEG-4 preview) cannot be drawn, a frame
// of it can. False for a file that cannot be read.
bool IsVideoClipFile(const std::string& path);
// "0:12" / "1:05:09" for a video's or a voice message's length.
std::string FormatDuration(double seconds);
// "840 bytes" / "12 KB" / "1.2 MB" for a file's size.
std::string FormatSize(int64_t bytes);
// A photo, a video or a sticker: shown as a picture in its bubble.
bool HasPicture(const UltraIMMessage& message);
// A message that is a location (an openstreetmap.org link with a marker,
// ParseLocationText): the place. ChatCube draws it as a map card.
struct MapPlace;
bool LocationOf(const UltraIMMessage& message, MapPlace& place);
// A file that is sound, by its name: .mp3, .ogg, .opus, .m4a, .flac, .wav, ...
bool IsAudioFileName(const std::string& name);
// A message ChatCube plays as audio in its bubble: a voice message, or a
// sound file sent as a file.
bool IsAudioMessage(const UltraIMMessage& message);
// The picture file a message is shown by - the photo or the sticker itself, a
// video's or a file's preview picture - "" when it has none (yet).
const std::string& MessagePicture(const UltraIMMessage& message);
// What stands for a message in a line - a reply's quote, the bar over the
// field: its words, else what it is ("Photo", a file's name, a place's).
std::string MessageGist(const UltraIMMessage& message);
// A text on one line, at most `max` bytes (never cut inside a letter).
std::string OneLine(std::string text, size_t max);
// A message chosen to be copied: its words, when it was written and by whom.
struct CopiedMessage {
    int64_t     timestampMs = 0;
    std::string sender;
    std::string text;
};
// The words of the messages chosen as they go on the clipboard, in the order
// given (the chat's: oldest first). One message: its words, as they are.
// Several: a line each (or as many as its words have), begun with when it
// was written and by whom - "[14:05] Anna: the words" - so that a copied
// stretch of a chat still says who said what. The date stands before the
// time ("[21.10.2026, 14:05]") when they are not all of one day. A message
// without words is left out.
std::string CopiedText(const std::vector<CopiedMessage>& messages);
// An emoji written so that it is drawn in colour: a heart, a dove or a
// writing hand sent without its variation selector (as Telegram names its
// reactions) is a black sign otherwise. To show only: what is sent back is
// the emoji as it came.
std::string ColourEmoji(const std::string& emoji);
// How many are in a group: memberCount where the network lists only a first
// page of them (a big Telegram supergroup), else everyone in memberIds.
long long MemberCount(const UltraIMConversation& conversation);
// A user id in groups of four, so two people can read it to each other.
std::string GroupUserId(const std::string& userId);

// ============================================================================
// MESSAGES
// ============================================================================

struct MessageRow {
    enum class Kind { Message, DateSeparator };
    Kind           kind = Kind::Message;
    UltraIMMessage message;     // Message rows
    std::string    dateLabel;   // DateSeparator rows
};

class MessageListModel : public UltraCanvas::IListModel {
public:
    void SetGroup(bool isGroup) { isGroup_ = isGroup; }
    bool IsGroup() const { return isGroup_; }

    void Clear();
    // History, oldest first; date separators are inserted between days.
    void SetMessages(const std::vector<UltraIMMessage>& messages);
    // Appends a new message, or - when its client id is already shown (our
    // own optimistic row, or a copy that came by a second path) - updates
    // that row instead. Returns the row.
    int Upsert(const UltraIMMessage& message);
    // Ticks of our own message, matched by client id; false when not shown.
    bool UpdateStatus(const std::string& clientId, UltraIMDeliveryStatus status);
    // A message deleted (redacted) for everyone: by its id or its client id.
    bool Remove(const std::string& messageId);
    // Whether a message is shown, by its client id.
    bool Contains(const std::string& clientId) const { return FindRow(clientId) >= 0; }
    // The row a message is on, by its client id; -1 when it is not shown.
    int RowOfMessage(const std::string& clientId) const { return FindRow(clientId); }
    // A message shown, by its id or its client id; nullptr when it is not.
    const UltraIMMessage* FindMessage(const std::string& id) const;
    // The newest message of our own that `takes` says yes to; nullptr: none shown.
    const UltraIMMessage* LastOwnMessage(const std::function<bool(const UltraIMMessage&)>& takes) const;
    // The ids of the newest `most` messages others wrote, oldest first.
    std::vector<std::string> NewestOfOthers(size_t most) const;
    // The row of the message with that id (or client id); -1 when it is not shown.
    int RowOfId(const std::string& id) const;
    // The date line a row stands under - the row itself when it is one; -1
    // when there is none over it (a message without a time).
    int DateRowOf(int row) const;
    // The message a reply answers: the one shown, else the one kept for its
    // quote (KeepQuoted); nullptr when it is neither (older than what is
    // loaded, or deleted), or `reply` is no reply.
    const UltraIMMessage* QuotedMessage(const UltraIMMessage& reply) const;
    // A message older than those shown, for the quotes of the replies to it.
    // Kept until Clear.
    void KeepQuoted(const UltraIMMessage& original);
    // A message kept so, by its id; nullptr when there is none.
    const UltraIMMessage* QuotedById(const std::string& id) const {
        auto kept = quoted_.find(id);
        return kept == quoted_.end() ? nullptr : &kept->second;
    }
    // Older messages, oldest first, put before those shown; one shown
    // already is left out.
    void Prepend(const std::vector<UltraIMMessage>& older);
    // The oldest message shown, by the id the page before it is asked with
    // ("" when no message is shown).
    std::string OldestMessageId() const;
    // Of a page that was fetched before `before` - the oldest message shown
    // when it was asked for - the messages older than those shown, in the
    // page's order: what Prepend takes. False when the list has changed
    // since (another message is the oldest now: the page is asked for again
    // from there). True with none: there is nothing older in it - it is
    // empty, or holds what is shown already, as a network answers that does
    // not page.
    bool OlderOf(const std::vector<UltraIMMessage>& page, const std::string& before,
                 std::vector<UltraIMMessage>& older) const;
    // What the chat's newest page, fetched again, is to the messages shown:
    // what the list ends with already (Same: nothing to show anew - an
    // empty page too), a page whose first message is shown (Meets: it takes
    // the list's place from there on), or one whose first message is not
    // (Apart: messages came in between, or the list holds less than a page).
    enum class PageFit { Same, Meets, Apart };
    PageFit FitOf(const std::vector<UltraIMMessage>& page) const;

    // A file on its way, out (ours) or in: how far, by the message's client
    // id. Its bubble shows a bar until ClearTransfer.
    struct Transfer {
        int64_t done = 0;
        int64_t total = 0;
        bool    upload = true;
    };
    void SetTransfer(const std::string& clientId, const Transfer& transfer);
    void ClearTransfer(const std::string& clientId);
    const Transfer* TransferOf(const std::string& clientId) const;

    // Why our message with this client id was not sent, for its tooltip
    // (empty: not known); the window keeps the reasons.
    std::function<std::string(const std::string& clientId)> failureReason;
    // The picture the sender of a message has now (empty: the one the
    // message came with). A message kept from before they changed it names
    // a file that is gone; the window knows its contacts' current ones.
    std::function<std::string(const UltraIMMessage& message)> senderPicture;

    const std::vector<MessageRow>& Rows() const { return rows_; }

    int GetRowCount() const override { return static_cast<int>(rows_.size()); }
    int GetColumnCount() const override { return 1; }
    UltraCanvas::ListDataValue GetData(const UltraCanvas::ListIndex& index,
                                       UltraCanvas::ListDataRole role) const override;
    bool SetData(const UltraCanvas::ListIndex&, UltraCanvas::ListDataRole,
                 const UltraCanvas::ListDataValue&) override { return false; }

private:
    int FindRow(const std::string& clientId) const;
    // A reply's quote from the message replied to, when it is shown and the
    // provider brought no quote of its own.
    void ResolveReply(UltraIMMessage& message) const;

    std::vector<MessageRow> rows_;
    std::map<std::string, Transfer> transfers_;
    std::map<std::string, UltraIMMessage> quoted_;   // KeepQuoted, by messageId
    bool isGroup_ = false;
};

// Paints a message row as a bubble: own messages right, others left with the
// sender's name and avatar in groups; a photo as its picture, a video as its
// preview picture under a play mark with its length, a file as its name and
// size (a picture still on its way is a box that says so); over a reply's
// words the quote of the message it answers, with that message's picture as a
// small tile when it has one (QuoteRect, QuotePictureRect); the caption under
// the picture; the reactions under the words as pills (emoji and count,
// wrapping onto more rows; the ones we gave in the accent, ReactionAt); the time and, for own messages, the ticks
//   ...  sending   ✓ sent   ✓✓ delivered   ✓✓ (green) read   ! failed
// GetRowHeight has no render context, so a bubble's height is measured when
// it is painted and cached per message and width; when a measurement differs
// from the estimate the list is told to lay out again (onHeightsChanged).
class MessageBubbleDelegate : public UltraCanvas::IItemDelegate {
public:
    std::function<void()> onHeightsChanged;

    void RenderItem(UltraCanvas::IRenderContext* ctx, const UltraCanvas::IListModel* model,
                    int row, int column, const UltraCanvas::ListItemStyleOption& option) override;
    int GetRowHeight(const UltraCanvas::IListModel* model, int row) const override;

    void SetViewWidth(int width);
    // The date line that floats at the top of the list now (its row; -1:
    // none): not painted in its own place, but by PaintFloatingDate - in
    // `rowRect`, the room its line has, over the bubbles.
    void SetFloatingDate(int row) { floatingDate_ = row; }
    void PaintFloatingDate(UltraCanvas::IRenderContext* ctx, const UltraCanvas::IListModel* model, int row,
                           const UltraCanvas::Rect2Di& rowRect) const;
    // The voice message playing now (its client id; "" for none): its bubble
    // shows a pause mark instead of the play mark.
    void SetPlaying(const std::string& clientId) { playing_ = clientId; }

    // Where a row's attachment was last painted - the picture of a photo,
    // a video or a sticker, the whole bubble of a file or a voice message -
    // relative to the row's top left (the space of a click's posInCell).
    // False for a row with nothing to open.
    bool MediaRect(const UltraCanvas::IListModel* model, int row, UltraCanvas::Rect2Di& outRect) const;
    // Where a row's bubble was last painted, relative to the row's top left.
    // False for a row not painted yet, or one that is no message.
    bool BubbleRect(const UltraCanvas::IListModel* model, int row, UltraCanvas::Rect2Di& outRect) const;
    // Where a reply's quote was last painted, relative to the row's top left
    // (a click on it goes to the message replied to), and the picture in it
    // (a click opens that picture, video or file). False for a row without.
    bool QuoteRect(const UltraCanvas::IListModel* model, int row, UltraCanvas::Rect2Di& outRect) const;
    bool QuotePictureRect(const UltraCanvas::IListModel* model, int row, UltraCanvas::Rect2Di& outRect) const;
    // The reaction whose pill is under a point of the row (posInCell's
    // space), as the message names it; "" for none.
    std::string ReactionAt(const UltraCanvas::IListModel* model, int row, const UltraCanvas::Point2Di& posInCell) const;
    // A message gone to: its row lit in the accent, `strength` 1 full to 0
    // not at all ("" none). The list is not repainted by this.
    void SetHighlight(const std::string& clientId, double strength) {
        highlightId_ = strength > 0.0 ? clientId : std::string();
        highlight_ = strength;
    }
    // A sticker played (a Lottie animation) in the rows painted since the
    // last call: the list paints again when its next frame is due.
    bool TakeAnimating() { const bool was = animating_; animating_ = false; return was; }

    // A message's words - a text message's, or a picture's or a video's
    // caption - as they were last painted: their links are drawn as links,
    // and part of them can be selected. TextIndexAt: the byte of the
    // message's text under a point of the row (posInCell's space); -1 off
    // the words, unless `clamp`, which gives the nearest one (a selection
    // dragged past them: above them their start, below them their end).
    // LinkAt: the address of the link under the point; "" for none.
    int TextIndexAt(const UltraCanvas::IListModel* model, int row, const UltraCanvas::Point2Di& posInCell,
                    bool clamp) const;
    std::string LinkAt(const UltraCanvas::IListModel* model, int row, const UltraCanvas::Point2Di& posInCell) const;
    // CharIndexAt: the byte of the character under the point - the one a
    // double-click's word is around; -1 off the characters (beside a short
    // line's end too).
    int CharIndexAt(const UltraCanvas::IListModel* model, int row, const UltraCanvas::Point2Di& posInCell) const;
    // Where bytes [begin, end) of a row's words were painted, relative to
    // the row's top left: their part on the line they start on. False for a
    // row not painted with words, or an empty range.
    bool TextRangeRect(const UltraCanvas::IListModel* model, int row, size_t begin, size_t end,
                       UltraCanvas::Rect2Di& outRect) const;
    // Where a row's first link was painted (TextRangeRect). False for a row
    // with no link painted.
    bool LinkRect(const UltraCanvas::IListModel* model, int row, UltraCanvas::Rect2Di& outRect) const;
    // The words as painted - what TextIndexAt's bytes count in; "" for a row
    // not painted with words.
    std::string PaintedWords(const UltraCanvas::IListModel* model, int row) const;
    // The part of a message's words shown selected: bytes [begin, end) of
    // the text of the message whose client id is `clientId`. "" or an empty
    // range selects nothing. The list is not repainted by this.
    void SetTextSelection(const std::string& clientId, int begin, int end);

    // Messages being chosen, to forward or to copy them: every message row has a box in
    // a gutter at its left (the bubbles laid out in the rest), ticked and the
    // row tinted for those in `chosen` (client ids). Off: no gutter. The
    // list is not repainted by this.
    void SetChoosing(bool choosing, std::set<std::string> chosen = {}) {
        choosing_ = choosing;
        chosen_ = choosing ? std::move(chosen) : std::set<std::string>();
    }
    bool IsChoosing() const { return choosing_; }

    // Words written in Markdown (LooksLikeMarkdown) shown formatted, without
    // their marks: on unless turned off. The list is not repainted by this.
    void SetMarkdown(bool on);
    // A message whose formatted words are taller than the chat should give
    // one (kWordsCap) is shown cut, ending in "...", with "Show the whole
    // message" under it. WholeMessageAt: whether a point of the row (posInCell's
    // space) is on that line; IsCut: whether the row's message was shown cut.
    bool WholeMessageAt(const UltraCanvas::IListModel* model, int row, const UltraCanvas::Point2Di& posInCell) const;
    bool IsCut(const UltraCanvas::IListModel* model, int row) const;

    // A message's translation, shown under its words, a line between them;
    // null for none (Translation::Of). One as tall as a message is cut the
    // same way: IsTranslationCut says so of the row as last painted.
    std::function<const MessageTranslation*(const UltraIMMessage& message)> translationOf;
    bool IsTranslationCut(const std::string& clientId) const { return translationsCut_.count(clientId) > 0; }

private:
    // A message's words as last painted (TextIndexAt, LinkAt).
    struct PaintedText {
        std::shared_ptr<UltraCanvas::ITextLayout> layout;
        UltraCanvas::Rect2Di box;      // the words' extent, relative to the row's top left
        std::vector<TextLink> links;
        std::string key;               // what the layout was made for: made again when it differs
        unsigned long serial = 0;      // when it was painted last (the oldest are let go)
    };
    const PaintedText* PaintedTextOf(const UltraCanvas::IListModel* model, int row) const;
    // A message's words read as Markdown, kept until they change; null for
    // words that are not, or with SetMarkdown off. `size`: how big they are
    // formatted, at `width` in `font` (measured when either changes).
    struct Formatted {
        std::string raw;
        std::shared_ptr<const MarkdownText> md;
        int width = -1;
        std::string font;
        UltraCanvas::Size2Di size;
        unsigned long serial = 0;      // when it was painted last
    };
    std::shared_ptr<const MarkdownText> FormattedOf(const std::string& clientId, const std::string& raw);
    // A layout of formatted words: `font`, wrapped at `width`, each style's
    // font and colour (the bars and shades are drawn by PaintMarkdownBlocks).
    std::shared_ptr<UltraCanvas::ITextLayout> FormattedLayout(UltraCanvas::IRenderContext* ctx, const MarkdownText& md,
                                                              const UltraCanvas::FontStyle& font, int width,
                                                              const UltraCanvas::Color& muted,
                                                              const UltraCanvas::Color& shade) const;
    // Under a formatted layout drawn at `origin`: a quote's bar, a code
    // block's shade, as far down as `height`.
    static void PaintMarkdownBlocks(UltraCanvas::IRenderContext* ctx, const MarkdownText& md,
                                    const UltraCanvas::ITextLayout& layout, const UltraCanvas::Point2Dd& origin,
                                    int width, int height, const UltraCanvas::Color& bar,
                                    const UltraCanvas::Color& shade);
    // What `places` (media_, bubble_, quote_, ...) says of a message row.
    static bool PlaceOf(const std::map<std::string, UltraCanvas::Rect2Di>& places, const UltraCanvas::IListModel* model,
                        int row, UltraCanvas::Rect2Di& outRect);
    // The picture tile of a reply's quote in `box`: the original's picture (a
    // play mark on a video's), else a mark of what it is on a shade.
    static void PaintQuoteTile(UltraCanvas::IRenderContext* ctx, const UltraIMMessage& original,
                               const UltraCanvas::Rect2Dd& box, const UltraCanvas::Color& ink);
    // A date's pill, centred in its line; `floating`: over the bubbles, so
    // with an edge and a shadow of its own.
    static void PaintDate(UltraCanvas::IRenderContext* ctx, const std::string& label, const UltraCanvas::Rect2Di& line,
                          bool floating);
    int BubbleMaxWidth() const;
    int EstimateHeight(const MessageRow& row, bool showSender) const;
    // The height a row was painted with, for the list.
    void MeasuredAs(const MessageRow& row, bool showSender, int height);
    // The size a message's picture is shown at: the attachment's dimensions
    // (or the file's, or a 4:3 box while they are unknown) scaled into the bubble.
    UltraCanvas::Size2Di PictureSize(const UltraIMMessage& message, bool showSender) const;

    int viewWidth_ = 600;
    int floatingDate_ = -1;                             // SetFloatingDate
    std::string playing_;
    std::map<std::string, int> measured_;               // client id -> height at viewWidth_
    std::map<std::string, UltraCanvas::Rect2Di> media_; // client id -> what MediaRect answers
    std::map<std::string, UltraCanvas::Rect2Di> bubble_; // client id -> what BubbleRect answers
    std::map<std::string, UltraCanvas::Rect2Di> quote_;        // client id -> what QuoteRect answers
    std::map<std::string, UltraCanvas::Rect2Di> quotePicture_; // client id -> what QuotePictureRect answers
    std::map<std::string, std::vector<std::pair<std::string, UltraCanvas::Rect2Di>>> pills_; // client id -> its reactions
    std::string highlightId_;                            // SetHighlight
    double highlight_ = 0.0;
    std::map<std::string, PaintedText> texts_;           // client id -> its words as last painted
    unsigned long paintSerial_ = 0;
    std::string selectedId_;                             // SetTextSelection
    int selectedBegin_ = 0;
    int selectedEnd_ = 0;
    bool animating_ = false;
    bool choosing_ = false;                              // SetChoosing
    std::set<std::string> chosen_;
    bool markdown_ = true;                               // SetMarkdown
    std::map<std::string, Formatted> formatted_;         // client id -> its words read as Markdown
    std::map<std::string, UltraCanvas::Rect2Di> whole_;  // client id -> its "Show the whole message" line
    std::set<std::string> translationsCut_;              // client ids: IsTranslationCut
};

// What the hover action bar over a message offers.
// Download is shown on a message that carries a file only (actionShown).
// Forward starts choosing the messages to forward, this one chosen.
// React lists the emoji the message can be given; shown where the network
// takes reactions (actionShown), and there a reaction's pill is a button too.
enum class MessageAction { Reply, Edit, Copy, Delete, Download, Forward, React };

// The list the messages are shown in: an UltraCanvasListView that says when
// its rows were scrolled - by the reader (the wheel, the scrollbar, a finger,
// the keys) or by the code - so the window can tell whether the newest
// message is in sight. A new message then follows the end only when the
// reader was there, and a "Down" button stands in for it otherwise.
class MessageListView : public UltraCanvas::UltraCanvasListView {
public:
    using UltraCanvas::UltraCanvasListView::UltraCanvasListView;

    // How far above the end still counts as at the end, in pixels: the
    // rows' last few pixels are not worth a button.
    static constexpr int kEndSlack = 24;

    // The rows were scrolled; atEnd: the last row's foot is in sight. Called
    // after the paint that shows the new place (posted to the UI thread, so
    // the handler may show and hide elements), once per new place.
    std::function<void(bool atEnd)> onScrolled;

    // The view was laid out higher or lower than before - the window's size,
    // a video opened under the messages. Called within the layout, before the
    // paint: what the handler scrolls to is what is seen first.
    std::function<void()> onHeightChanged;

    // The last row's foot is in sight (within kEndSlack), or there is
    // nothing to scroll.
    bool IsAtEnd() const;
    // Scrolls to the foot of the last row, however tall it is; before the
    // view has its size, once it has it.
    void ScrollToEnd();
    // Scrolls a row to the middle of the view (a row taller than the view to
    // its top); one wholly in sight stays where it is.
    void ShowRow(int row);
    // Lights a message's row for a moment - the message a reply's quote led
    // to - and lets it fade. FlashedMessage: whose is lit now ("" none).
    void FlashMessage(const std::string& clientId);
    const std::string& FlashedMessage() const { return litMessage_; }

    // The date of the messages at the top of the view, while that day's own
    // line is scrolled out above: it floats at the top, over the messages,
    // until the next day's line comes up and pushes it out. row: the day's
    // line (-1: none floats - its own is in sight at its place, or there is
    // none); rect: where the line stands instead, element-local. Needs the
    // bubbles' delegate, which paints it (SetBubbles).
    struct FloatingDate {
        int row = -1;
        UltraCanvas::Rect2Di rect;
    };
    FloatingDate DateAtTop() const;

    // ---- the hover action bar --------------------------------------------
    // Over the top right corner of the bubble under the pointer, as a
    // tooltip sits: React, Reply, Forward, Edit, Copy, Download (a message with a file) and
    // Delete as small icons, like UltraFiler's icon menu over a file. A button the message does not allow
    // (actionEnabled false) is greyed and does nothing; a press on one calls
    // onMessageAction with the row and where the button is in the window
    // (for a menu under it). The bar needs the bubbles' delegate to know
    // where a bubble is (SetBubbles). Copy answers by itself: its button
    // flashes with a check mark (FlashAction).
    std::function<bool(int row, MessageAction action)> actionEnabled;
    // Whether the bar has the button at all for this row (unset: every one
    // but Download and React); Download stands before Delete when it is shown.
    std::function<bool(int row, MessageAction action)> actionShown;
    std::function<void(int row, MessageAction action, const UltraCanvas::Point2Di& buttonBottomLeftInWindow)>
        onMessageAction;
    // Also takes over the rows' tooltip (when, and how far our message got):
    // shown under the bubble, where it cannot cover the bar over its top.
    void SetBubbles(std::shared_ptr<MessageBubbleDelegate> bubbles) {
        bubbles_ = std::move(bubbles);
        SetShowItemTooltips(false);
    }
    void SetActionBarEnabled(bool enabled);
    void FlashAction(int row, MessageAction action);
    ~MessageListView() override;

    void Arrange(const UltraCanvas::Rect2Df& finalRect, const UltraCanvas::CSSLayout::LayoutContext& ctx) override;
    void Render(UltraCanvas::IRenderContext* ctx, const UltraCanvas::Rect2Df& dirtyRect) override;
    bool OnEvent(const UltraCanvas::UCEvent& event) override;

private:
    struct ActionHit {
        UltraCanvas::Rect2Di rect;   // element-local
        MessageAction action;
        bool enabled;
    };
    // Where the bar over a row goes (element-local); false when the row has
    // no bubble painted, or it is out of sight.
    bool ActionBarRect(int row, UltraCanvas::Rect2Di& bar) const;
    // The buttons of the bar over a row, left to right.
    std::vector<MessageAction> BarActions(int row) const;
    // The rows' area (element-local, less the scrollbar) and the row at an
    // element-local y in it (-1: none).
    UltraCanvas::Rect2Di RowsArea() const;
    int RowAt(int y) const;
    void PaintActionBar(UltraCanvas::IRenderContext* ctx);
    void StopFlash();
    // The date tooltip of the bubble under the pointer (row -1: none).
    void ShowDateTip(int row, const UltraCanvas::Point2Di& pointer);

    int reportedOffset_ = -1;   // the scroll offset onScrolled was last told of
    std::shared_ptr<MessageBubbleDelegate> bubbles_;
    bool actionBar_ = true;
    int barRow_ = -1;                       // the row the bar was painted for
    std::vector<ActionHit> barHits_;        // its buttons, as painted
    int hotAction_ = -1;                    // the button under the pointer
    int tipRow_ = -1;                       // the row whose date tooltip shows
    int pressedAction_ = -1;                // the button pressed, until the release
    // Copy's answer: the button flashes the accent with a check mark.
    int flashRow_ = -1;
    int flashAction_ = -1;
    std::chrono::steady_clock::time_point flashStart_{};
    UltraCanvas::TimerId flashTimer_ = UltraCanvas::InvalidTimerId;
    // FlashMessage: whose row is lit, since when.
    void StopMessageFlash();
    std::string litMessage_;
    std::chrono::steady_clock::time_point litStart_{};
    UltraCanvas::TimerId litTimer_ = UltraCanvas::InvalidTimerId;
    int                  laidOutHeight_ = 0;    // the rows' room at the last layout (onHeightChanged)
    UltraCanvas::TimerId repaintTimer_ = UltraCanvas::InvalidTimerId;   // a sticker's next frame
};

// ============================================================================
// CONVERSATIONS
// ============================================================================

class ConversationListModel : public UltraCanvas::IListModel {
public:
    // The key of a conversation in the marks: "<provider>/<conversation id>".
    static std::string MarkKey(const UltraIMConversation& conversation);
    // Pinned conversations come first (newest first among them); one marked
    // unread shows so with nothing new in it; a muted one shows its mark and
    // its count in grey. Keys as MarkKey makes them.
    void SetMarks(std::set<std::string> pinned, std::set<std::string> markedUnread,
                  std::set<std::string> muted);
    bool IsPinned(const UltraIMConversation& conversation) const;
    bool IsMarkedUnread(const UltraIMConversation& conversation) const;
    bool IsMuted(const UltraIMConversation& conversation) const;

    // Only the conversations of these providers are rows (none named: all
    // of them). The others are kept: Find, Upsert, Remove and All() reach
    // them, and they are rows again when the filter lets them through.
    void SetProviderFilter(std::set<std::string> providers);
    const std::set<std::string>& ProviderFilter() const { return filter_; }
    // Only the conversations whose name, or last message, has `text` in it,
    // case ignored ("" all) - with the provider filter, both must let one through.
    void SetTextFilter(const std::string& text);

    void SetConversations(std::vector<UltraIMConversation> conversations);
    // Inserts or replaces one, keeping newest first. Returns its row (-1:
    // the filter keeps it out of the rows).
    int Upsert(const UltraIMConversation& conversation);
    bool Remove(const std::string& conversationId);
    void SetPresence(const std::string& contactId, UltraIMPresence presence, int64_t lastSeenMs);
    // Who is typing in a conversation, in words ("typing…", "Anna is
    // typing…"), shown in its row in place of the last message; "" clears it.
    void SetTyping(const std::string& conversationId, const std::string& text);
    std::string TypingText(const std::string& conversationId) const;
    // A chat's unsent words - its draft, kept while another chat is open -
    // shown in its row after "Draft:" in place of the last message; "" clears it.
    void SetDraft(const std::string& conversationId, const std::string& text);
    std::string DraftText(const std::string& conversationId) const;

    // Each network's mark: its icon, drawn on a disc at the lower left of
    // the avatar of each of its chats while the list holds chats of more
    // than one network (MixesNetworks), and its name, in the row's tooltip.
    struct NetworkMark {
        std::string icon;       // the icon's file
        bool mask = true;       // drawn in the ink (an outline icon); false: as it is (a logo)
        std::string name;
    };
    void SetNetworkMarks(std::map<std::string, NetworkMark> marks);     // by provider id
    const NetworkMark* MarkOf(const std::string& providerId) const;
    bool MixesNetworks() const { return mixesNetworks_; }
    // The row of a conversation (-1: none, or not shown) and the
    // conversation itself, shown or not.
    int  FindRow(const std::string& conversationId) const;
    const UltraIMConversation* Find(const std::string& conversationId) const;
    // The rows, in the list's order; and every conversation, shown or not.
    const std::vector<UltraIMConversation>& Conversations() const { return list_; }
    const std::vector<UltraIMConversation>& All() const { return all_; }
    // The picture of the person a 1:1 chat on that network is with ("" when
    // there is no such chat, or they have none).
    std::string PictureOfContact(const std::string& providerId, const std::string& contactId) const;

    // After the rows were set again - a conversation came or went, or a
    // filter changed - whether or not their number did. The list view keeps
    // onDataChanged for itself; this is the window's (the Chats page's
    // empty-state hint).
    std::function<void()> onRowsChanged;

    int GetRowCount() const override { return static_cast<int>(list_.size()); }
    int GetColumnCount() const override { return 1; }
    UltraCanvas::ListDataValue GetData(const UltraCanvas::ListIndex& index,
                                       UltraCanvas::ListDataRole role) const override;
    bool SetData(const UltraCanvas::ListIndex&, UltraCanvas::ListDataRole,
                 const UltraCanvas::ListDataValue&) override { return false; }

private:
    void Sort();
    bool Before(const UltraIMConversation& a, const UltraIMConversation& b) const;   // the list's order
    bool Shows(const UltraIMConversation& c) const;                                  // the filters let it through
    void RowsChanged();                             // NotifyDataChanged, then onRowsChanged
    std::vector<UltraIMConversation> all_;          // every conversation, sorted
    std::vector<UltraIMConversation> list_;         // the rows: those of all_ the filter lets through
    std::set<std::string> filter_;                  // provider ids (empty: no filter)
    std::string textFilter_;                        // as typed ("" no filter)
    std::set<std::string> pinned_;
    std::set<std::string> markedUnread_;
    std::set<std::string> muted_;
    std::map<std::string, std::string> typing_;     // conversation id -> who is typing, in words
    std::map<std::string, std::string> drafts_;     // conversation id -> its unsent words
    std::map<std::string, NetworkMark> marks_;      // provider id -> its mark
    bool mixesNetworks_ = false;                    // all_ has chats of more than one provider
};

// One row: the avatar (initials on the person's colour, a presence dot at
// its corner; a group mark for a group; its network's mark at the other
// corner when the list mixes networks), the title, the last message or the
// draft, its
// time and the unread count - a dot when it was marked unread, grey when the
// chat is muted - a bell crossed out when muted and a pin when pinned, on a
// rounded tint when selected or hovered.
class ConversationDelegate : public UltraCanvas::IItemDelegate {
public:
    void RenderItem(UltraCanvas::IRenderContext* ctx, const UltraCanvas::IListModel* model,
                    int row, int column, const UltraCanvas::ListItemStyleOption& option) override;
    int GetRowHeight(const UltraCanvas::IListModel*, int) const override;
};

} // namespace ChatCube
