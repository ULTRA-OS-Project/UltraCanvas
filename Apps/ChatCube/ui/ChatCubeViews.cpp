// Apps/ChatCube/ui/ChatCubeViews.cpp
// The conversation list and the message list of the ChatCube window
// Version: 0.2.48 - Arabic and Hebrew words inside their bubble
// Version: 0.2.47 - the words typed over the chats: capitals in every script, an accent may be left out
// Version: 0.2.46 - MessageListModel::FitOf
// Version: 0.2.46 - NewestOfOthers: what a stranger wrote, for a report of their request
// Version: 0.2.45 - LastOwnMessage: the newest of our messages that can be changed
// Version: 0.2.44 - a message's translation under its words (translationOf)
// Version: 0.2.43 - OldestMessageId, OlderOf
// Version: 0.2.42 - the date of the messages at the top floats there while its own line is scrolled out,
//                   pushed out by the next day's (DateAtTop, PaintFloatingDate)
// Version: 0.2.41 - CopiedText
// Version: 0.2.40 - the lines about a contact's devices (linked, removed, main device changed, list rewritten)
// Version: 0.2.39 - long plain words cut too, with "Show the whole message", not only Markdown
// Version: 0.2.38 - words written in Markdown drawn formatted (FormattedLayout, PaintMarkdownBlocks: a quote's
//                   bar, a code block's shade); too tall ones cut, with "Show the whole message" under them
// Version: 0.2.37 - a chat that changed goes alone to its place in the chat list (Upsert): the others are not
//                   sorted and copied again; a new message no longer copies the whole chat to see it is the newest
// Version: 0.2.36 - what is said about a group's members (UltraIMNotice) in the reader's language; "Wants to chat
//                   with you" in the list for a chat that is a request
// Version: 0.2.35 - PresenceWord, PresenceColor, LastOnlineText; when they were last online kept with the presence
// Version: 0.2.34 - the message list says when it was laid out higher or lower (onHeightChanged)
// Version: 0.2.33 - the reactions' pills kept for a click (ReactionAt), the hand over them where the network
//                   takes reactions, our own in the accent; their emoji always in colour (ColourEmoji);
//                   React on the hover bar
// Version: 0.2.32 - a reply's quote with the original's picture as a small tile (a mark for a file, sound or
//                   place), in its words as they are now ("Photo" for one without words); the quote and
//                   its tile kept for a click (QuoteRect, QuotePictureRect), the hand over them; a
//                   message gone to lit for a moment (FlashMessage); "Sent but not yet received"
// Version: 0.2.31 - IsVideoClipFile
// Version: 0.2.30 - a file's name in the body's own weight, no longer bold
// Version: 0.2.29 - a message's reactions under its words: a pill per emoji with its count, in rows
// Version: 0.2.28 - messages chosen to be forwarded: a box in a gutter left of each row, ticked and the
//                   row tinted when chosen (SetChoosing); Forward in the hover bar
// Version: 0.2.27 - the hover bar stands on the bubble's top edge from above, over its padding only (never
//                   over the words or a link in them), or under its foot when there is no room above;
//                   TextRangeRect
// Version: 0.2.26 - CharIndexAt: the character under a point (a double-click's word); LinkRect: where a
//                   row's first link was painted
// Version: 0.2.25 - a message's words drawn through a layout of their own: links in the accent and
//                   underlined, the selected part on a tint; TextIndexAt, LinkAt, PaintedWords, SetTextSelection
// Version: 0.2.24 - onRowsChanged after the rows are set again (SetConversations, Upsert, Remove, the
//                   filters)
// Version: 0.2.23 - a chat's network as a mark at its avatar's lower left, while the list mixes networks,
//                   and in its tooltip; a chat's draft ("Draft:" in red) in place of its last message
// Version: 0.2.22 - the chats whose name or last message has the words typed (SetTextFilter); a bubble up to
//                  four fifths of a narrow list (kNarrowList, a phone)
// Version: 0.2.21 - a sender's avatar beside a group message from MessageListModel::senderPicture (the
//                   picture they have now); ConversationListModel::PictureOfContact
// Version: 0.2.20 - a muted conversation: a bell crossed out left of its count, the count and time in grey
// Version: 0.2.19 - the hover action bar: Download (an arrow into a tray) on a message with a file
// Version: 0.2.18 - a message that was not sent: its tooltip says why, when the window knows, and that a
//                   click shows the report
// Version: 0.2.17 - a message's date tooltip shows under its bubble, only while the pointer is on the
//                   bubble: above the pointer it covered the action bar
// Version: 0.2.16 - a Lottie sticker or animated emoji (Telegram's .tgs) plays in its bubble through
//                   rlottie (ChatCubeLottie), the list repainting while one is in sight
// Version: 0.2.15 - the hover action bar over a message (Reply, Edit, Copy, Delete as icons, drawn
//                   as UltraFiler's icon menu over a file); a sticker or an animated emoji whose
//                   file is no picture (a Telegram .tgs, a .webm) shows its preview picture, or its
//                   emoji large when there is none
// Version: 0.2.14 - the conversation list's rows are the chats of the providers its filter names
// Version: 0.2.13 - MessageListView: says when it was scrolled (after the paint, posted) and whether
//                   the last row's foot is in sight; ScrollToEnd reaches the foot of a row taller than the view
// Version: 0.2.12 - a location (an openstreetmap.org link with a marker) as a map card: the map
//                   with its pin (UltraCanvas DrawMap), the place's name under it
// Version: 0.2.11 - a wrapped message drawn whole: its text no longer cut to one line with an ellipsis
// Version: 0.2.10 - a row says who is typing there, in the accent, in place of the last message
// Version: 0.2.9 - a bar under a file on its way (going out or coming in) with its percent; a sound file
//                  with a note and a play mark, played in its bubble; a file's name measured bold, as
//                  it is drawn, so it stays inside its bubble; no "Video" word under the play mark
// Version: 0.2.8 - the ticks a little smaller, read in a colour of its own, "Not sent" in words, and a message's
//                  state in words on hover (Sending / Sent / Delivered / Read / Not sent)
// Version: 0.2.7 - a reply's quote at the top of its bubble, "edited" beside the time, a voice
//                  message as a play / pause mark and its length
// Version: 0.2.6 - a group's member count from MemberCount (a big supergroup lists a first page)
// Version: 0.2.5 - pinned conversations first, with a pin; one marked unread with a dot
// Version: 0.2.4 - times on a 12-hour clock and dates in three orders, from the Settings window
// Version: 0.2.3 - the ticks drawn as strokes (no font needed); a file that is a picture - an SVG
//                  drawing above all - shows it in the bubble as a photo does
// Version: 0.2.2 - a photo's preview picture shown while the photo is on its way
// Version: 0.2.1 - pictures: avatars from the person's photo, photos and video previews in the bubbles,
//                  a sender's avatar beside their bubble in a group, files as their name and size
// Version: 0.2.0 - the look from ChatCubeTheme: avatars with initials and a presence ring, a soft
//                  rounded selection, bubbles without borders in the theme's colours, senders in
//                  their avatar's colour
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeViews.h"
#include "ChatCubeTheme.h"
#include "ChatCubeLocationWindow.h"
#include "ChatCubeLottie.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasDrawnMarks.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasMapView.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasRichDocumentEditor.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <limits>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

// ---- bubble geometry ---------------------------------------------------------
constexpr int   kRowPadV = 4;
constexpr int   kRowPadH = 16;
constexpr int   kChooseGutter = 44;   // the boxes' column while messages are chosen
constexpr int   kChooseBox = 18;
constexpr int   kBubblePadH = 12;
constexpr int   kBubblePadV = 8;
constexpr int   kBubbleMaxWidth = 480;
constexpr int   kNarrowList = 520;        // narrower: a phone's chat, the bubbles wider
constexpr int   kBubbleMinWidth = 90;
constexpr float kBubbleRadius = 14.0f;
constexpr float kBodyFont = 11.0f;
constexpr float kMetaFont = 8.5f;
constexpr float kSenderFont = 9.5f;
constexpr int   kMetaHeight = 14;
constexpr int   kTickHeight = 12;       // the ticks a little smaller than the time beside them
constexpr int   kTicksGap = 4;           // between the time and the ticks
const Color     kBadgeInk(255, 255, 255, 255);   // the words on a video's dark pill
constexpr int   kSenderHeight = 16;
// A reply's quote: a bar in the accent, the original's picture as a tile when
// it has one, the name of who wrote it over its first words; the gap under it.
constexpr int   kQuoteHeight = 42;
constexpr int   kQuoteBar = 9;           // the bar and the gap after it
constexpr int   kQuoteEnd = 8;           // after the words
constexpr int   kQuoteTile = 34;
constexpr int   kQuoteTileGap = 8;
constexpr float kQuoteTileRadius = 5.0f;
constexpr size_t kQuoteWords = 160;      // of the original's words, at most (bytes)
constexpr int   kQuoteGap = 6;
constexpr float kQuoteFont = 9.0f;
// A voice message: the play mark left of its name and length.
constexpr double kVoiceMarkRadius = 15.0;
constexpr int   kVoiceInset = 38;
// A file on its way: the bar and its percent, over the time.
constexpr int   kTransferHeight = 16;
constexpr int   kTransferBar = 4;
// Reactions: a pill per emoji with its count, in rows under the words.
constexpr int   kReactionHeight = 22;
constexpr int   kReactionPadH = 8;
constexpr int   kReactionGap = 4;      // between two pills, and two rows of them
constexpr int   kReactionTop = 6;      // over the first row
constexpr float kReactionFont = 10.0f;
constexpr int   kSeparatorHeight = 34;
constexpr int   kNoticePadH = 12;       // a line about a group's members, centred
constexpr int   kNoticePadV = 5;
constexpr int   kLineHeightEstimate = 17;
// A message's words taller than this - Markdown or plain - are cut, ending in
// "...", with "Show the whole message" under them (a pasted document is no
// bubble).
constexpr int   kWordsCap = 360;
constexpr int   kMoreHeight = 26;      // that line, the gap over it included
constexpr float kMoreFont = 9.5f;
constexpr int   kMoreIcon = 13;
constexpr int   kMoreGap = 6;          // between its icon and its words
// A formatted heading's size, against the body's.
// A translation under a message's words: a line across the bubble, what it
// is, and its words.
constexpr int   kTranslationLine = 8;     // over the line, and under it
constexpr int   kTranslationCaption = 16;
constexpr float kHeading1Scale = 1.4f;
constexpr float kHeading2Scale = 1.2f;

// `a` turned toward `b` by `t` (0 none, 1 all of it), opaque: a text's
// background takes no alpha.
Color MixInk(const Color& a, const Color& b, double t) {
    auto lerp = [t](uint8_t x, uint8_t y) { return static_cast<uint8_t>(std::lround(x + (y - x) * t)); };
    return Color(lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b), 255);
}

// The font code is shown in: the system's fixed-width one.
const std::string& MonospaceFamily() {
    static std::string family;
    if (family.empty()) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) family = app->GetDefaultMonospacedFontStyle().fontFamily;
        if (family.empty()) family = "monospace";
    }
    return family;
}
// Pictures in bubbles: a photo or a video's preview at most this tall, a
// sticker at most this wide and tall; the gap to the caption under it.
constexpr int   kPictureMaxHeight = 320;
constexpr int   kStickerSide = 160;
constexpr int   kPictureMinSide = 48;
constexpr float kPictureRadius = 10.0f;
constexpr int   kPictureGap = 6;
constexpr int   kMapCardWidth = 300;     // a location's map in its bubble
constexpr int   kMapCardHeight = 160;
constexpr double kPlayMarkRadius = 22.0;
// A sender's avatar beside their bubble in a group, and the room it takes.
constexpr double kSenderAvatarRadius = 14.0;
constexpr int   kSenderAvatarInset = 36;
// The hover action bar: its buttons, the gap between them and the bar's
// edge, how far it reaches over the bubble's edge it stands on (less than
// kBubblePadV: never onto the words), and how long Copy's check mark shows.
constexpr int   kActionButton = 24;
constexpr int   kActionGap = 2;
constexpr int   kActionPad = 3;
constexpr int   kActionOverlap = 4;
static_assert(kActionOverlap < kBubblePadV, "the hover bar must not reach the bubble's words");
constexpr int   kActionFlashMs = 700;
// A message gone to: lit this long, then fading.
constexpr int   kLitMs = 700;
constexpr int   kLitFadeMs = 900;
// A sticker that is only its emoji (no picture to show): this large.
constexpr float kStickerEmojiFont = 40.0f;

// ---- conversation rows -------------------------------------------------------
constexpr int   kRowHeight = 64;
constexpr int   kListPad = 8;            // the inset of the rounded selection
constexpr double kAvatarRadius = 20.0;
constexpr float kTitleFont = 10.5f;
constexpr float kSnippetFont = 9.0f;

std::tm LocalTime(int64_t timestampMs) {
    const std::time_t t = static_cast<std::time_t>(timestampMs / 1000);
    std::tm out{};
#if defined(_WIN32)
    localtime_s(&out, &t);
#else
    localtime_r(&t, &out);
#endif
    return out;
}

// What follows the time of our own message: words for the states without
// a tick; the ticks themselves are drawn (PaintTicks, TickCount), since the
// check mark glyph is missing from the fonts of many a Windows installation.
const char* TickText(UltraIMDeliveryStatus status) {
    switch (status) {
        case UltraIMDeliveryStatus::Sending:   return "\xE2\x80\xA6";          // …
        case UltraIMDeliveryStatus::Failed:    return "! ";      // + "Not sent" (MetaLine)
        case UltraIMDeliveryStatus::Sent:
        case UltraIMDeliveryStatus::Delivered:
        case UltraIMDeliveryStatus::Read:      break;
    }
    return "";
}

int TickCount(UltraIMDeliveryStatus status) {
    switch (status) {
        case UltraIMDeliveryStatus::Sent:      return 1;
        case UltraIMDeliveryStatus::Delivered:
        case UltraIMDeliveryStatus::Read:      return 2;
        case UltraIMDeliveryStatus::Sending:
        case UltraIMDeliveryStatus::Failed:    break;
    }
    return 0;
}

// A file that is a picture by its name: a drawing (SVG) or a photo sent as
// a file rather than a photo. Shown in its bubble as a photo is, over its
// name and size.
bool IsPictureFileName(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    if (dot == std::string::npos || path.find_first_of("/\\", dot) != std::string::npos) return false;
    std::string ext = path.substr(dot + 1);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    static const char* const kPictures[] = {"svg", "svgz", "png", "jpg", "jpeg", "webp", "bmp", "gif",
                                            "heic", "heif", "tif", "tiff", "jxl", "avif"};
    for (const char* e : kPictures) {
        if (ext == e) return true;
    }
    return false;
}

// A message's state in words, for its tooltip and a failed one's line.
std::string StatusWords(UltraIMDeliveryStatus status) {
    switch (status) {
        case UltraIMDeliveryStatus::Sending:   return Tr("Sending\xE2\x80\xA6");
        case UltraIMDeliveryStatus::Sent:      return Tr("Sent but not yet received");
        case UltraIMDeliveryStatus::Delivered: return Tr("Delivered - on their device, not read yet");
        case UltraIMDeliveryStatus::Read:      return Tr("Read");
        case UltraIMDeliveryStatus::Failed:    return Tr("Not sent");
    }
    return std::string();
}

// The words of a bubble: the text, a caption under a picture (none when
// there is none), a file's name and size, a voice message's length.
const std::string& PicturePath(const UltraIMMessage& m);

// A sticker that is a Lottie animation this ChatCube can play (a Telegram
// .tgs, here): its file; "" for any other message.
const std::string& LottiePath(const UltraIMMessage& m) {
    static const std::string none;
    const UltraIMAttachment& a = m.attachment;
    if (m.type != UltraIMMessageType::Sticker || a.localPath.empty() || !LottieAvailable()) return none;
    return a.mimeType == "application/x-tgsticker" || IsLottieFile(a.localPath) ? a.localPath : none;
}

// Whether a message is a line about who is in the group: centred between the
// messages, by nobody. Another network's lines have no kind and stay bubbles
// (an IRC server's welcome is pages of them).
bool IsNotice(const UltraIMMessage& m) {
    return m.type == UltraIMMessageType::SystemEvent && m.notice != UltraIMNotice::Other;
}

// Its words in the reader's language.
std::string NoticeText(const UltraIMMessage& m) {
    const auto name = [&m](size_t i) { return i < m.noticeNames.size() ? m.noticeNames[i] : std::string(); };
    switch (m.notice) {
        case UltraIMNotice::MemberAdded: return TrF("{0} added {1}", name(0), name(1));
        case UltraIMNotice::MemberJoined: return TrF("{0} joined the group", name(0));
        case UltraIMNotice::MemberAppeared:
            return TrF("{0} is in the group now - the server does not say who added them", name(0));
        case UltraIMNotice::MemberLeft: return TrF("{0} left the group", name(0));
        case UltraIMNotice::MemberRemoved: return TrF("{0} removed {1}", name(0), name(1));
        case UltraIMNotice::MemberUnconfirmed:
            return TrF("The server lists {0} in this group, but no member added them. They are not sent your messages.",
                       name(0));
        case UltraIMNotice::MemberListConflict:
            return Tr("The server's member list of this group is not the one its members signed. Your messages go only "
                      "to the members shown here.");
        case UltraIMNotice::DeviceLinked: return TrF("{0} linked a new device", name(0));
        case UltraIMNotice::DeviceRemoved: return TrF("{0} removed a device", name(0));
        case UltraIMNotice::MainDeviceChanged: return TrF("The main device of {0} changed", name(0));
        case UltraIMNotice::DeviceListConflict:
            return TrF("The list of the devices of {0} was rewritten, which only somebody with their ChatCube ID's "
                       "key can do. This ChatCube keeps to the list it knew.", name(0));
        case UltraIMNotice::Other: break;
    }
    return m.text;
}

std::string MessageText(const UltraIMMessage& m) {
    const UltraIMAttachment& a = m.attachment;
    switch (m.type) {
        case UltraIMMessageType::Text:        return m.text;
        case UltraIMMessageType::Image:       return m.text;
        case UltraIMMessageType::Video:       return m.text;
        case UltraIMMessageType::Sticker:
            return PicturePath(m).empty() && LottiePath(m).empty() ? m.text : std::string();
        case UltraIMMessageType::File: {
            std::string line = a.fileName.empty() ? Tr("File") : a.fileName;
            if (a.fileSizeBytes > 0) line += "  " + FormatSize(a.fileSizeBytes);
            if (a.durationSeconds > 0) line += "  " + FormatDuration(a.durationSeconds);
            if (!m.text.empty()) line += "\n" + m.text;
            return line;
        }
        case UltraIMMessageType::Audio: {
            // A recording (ChatCube's own are "Voice-...", Telegram's have no
            // name) is a voice message; a song keeps its name.
            const bool recording = a.fileName.empty() || a.fileName.rfind("Voice-", 0) == 0;
            std::string line = recording ? Tr("Voice message") : a.fileName;
            if (a.durationSeconds > 0) line += "  " + FormatDuration(a.durationSeconds);
            return line;
        }
        case UltraIMMessageType::SystemEvent: return m.text;
    }
    return m.text;
}

// The picture file of a message that shows one: the photo or the sticker
// itself (its preview picture while it is on its way), a video's preview
// picture, a file's own picture when it is one (an SVG drawing) and here,
// else the preview picture the provider has for it.
const std::string& PicturePath(const UltraIMMessage& m) {
    if (m.type == UltraIMMessageType::Video) return m.attachment.thumbnailPath;
    if (m.type == UltraIMMessageType::File) {
        if (m.attachment.isDownloaded && !m.attachment.localPath.empty() && IsPictureFileName(m.attachment.localPath))
            return m.attachment.localPath;
        return m.attachment.thumbnailPath;
    }
    if (m.type == UltraIMMessageType::Sticker) {
        // A Telegram animated sticker or emoji (.tgs, Lottie) or a video
        // sticker (.webm) cannot be drawn as a picture: its preview can.
        auto drawable = [](const std::string& path) {
            const size_t dot = path.find_last_of('.');
            if (dot == std::string::npos || path.find_first_of("/\\", dot) != std::string::npos) return true;
            std::string ext = path.substr(dot + 1);
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return ext != "tgs" && ext != "webm" && ext != "mp4" && ext != "json" && ext != "lottie";
        };
        const UltraIMAttachment& a = m.attachment;
        const bool animation = a.mimeType == "application/x-tgsticker" || a.mimeType.rfind("video/", 0) == 0;
        if (!a.localPath.empty() && !animation && drawable(a.localPath)) return a.localPath;
        static const std::string none;
        return !a.thumbnailPath.empty() && drawable(a.thumbnailPath) ? a.thumbnailPath : none;
    }
    return m.attachment.localPath.empty() ? m.attachment.thumbnailPath : m.attachment.localPath;
}

} // namespace

namespace {
bool      g_clock24 = true;
DateStyle g_dateStyle = DateStyle::DayMonthYear;
} // namespace

bool IsVideoClipFile(const std::string& path) {
    unsigned char head[12] = {};
    std::ifstream in(PathFromUtf8(path), std::ios::binary);
    if (!in) return false;
    in.read(reinterpret_cast<char*>(head), sizeof(head));
    const size_t n = static_cast<size_t>(in.gcount());
    // MP4 / QuickTime: a box whose type is "ftyp" (or "moov", "mdat", "wide"
    // in an old QuickTime file); WebM / Matroska: EBML's mark.
    const bool box = n >= 8 && (std::memcmp(head + 4, "ftyp", 4) == 0 || std::memcmp(head + 4, "moov", 4) == 0 ||
                                std::memcmp(head + 4, "mdat", 4) == 0 || std::memcmp(head + 4, "wide", 4) == 0);
    const bool ebml = n >= 4 && head[0] == 0x1A && head[1] == 0x45 && head[2] == 0xDF && head[3] == 0xA3;
    return box || ebml;
}

void SetDateTimeStyle(bool clock24, DateStyle dateStyle) {
    g_clock24 = clock24;
    g_dateStyle = dateStyle;
}

std::string FormatTime(int64_t timestampMs) {
    if (timestampMs <= 0) return std::string();
    const std::tm tm = LocalTime(timestampMs);
    char buffer[16];
    if (g_clock24) {
        std::strftime(buffer, sizeof(buffer), "%H:%M", &tm);
    } else {
        // "2:05 PM": no leading zero, and AM / PM whatever the locale says
        // (strftime's %p is empty in many of them).
        const int hour = tm.tm_hour % 12 == 0 ? 12 : tm.tm_hour % 12;
        std::snprintf(buffer, sizeof(buffer), "%d:%02d", hour, tm.tm_min);
        return tm.tm_hour < 12 ? TrF("{0} AM", buffer) : TrF("{0} PM", buffer);
    }
    return buffer;
}

std::string CopiedText(const std::vector<CopiedMessage>& messages) {
    std::vector<const CopiedMessage*> worded;
    for (const CopiedMessage& m : messages)
        if (!m.text.empty()) worded.push_back(&m);
    if (worded.empty()) return std::string();
    if (worded.size() == 1) return worded.front()->text;
    bool oneDay = true;
    for (const CopiedMessage* m : worded)
        oneDay = oneDay && FormatDate(m->timestampMs) == FormatDate(worded.front()->timestampMs);
    std::string out;
    for (const CopiedMessage* m : worded) {
        std::string when = FormatTime(m->timestampMs);
        if (!oneDay && !when.empty()) when = FormatDate(m->timestampMs) + ", " + when;
        if (!out.empty()) out += "\n";
        if (!when.empty()) out += "[" + when + "] ";
        if (!m->sender.empty()) out += m->sender + ": ";
        out += m->text;
    }
    return out;
}

std::string FormatDate(int64_t timestampMs) {
    if (timestampMs <= 0) return std::string();
    const std::tm tm = LocalTime(timestampMs);
    char buffer[16];
    const char* format = g_dateStyle == DateStyle::YearMonthDay   ? "%Y-%m-%d"
                         : g_dateStyle == DateStyle::MonthDayYear ? "%m/%d/%Y"
                                                                  : "%d.%m.%Y";
    std::strftime(buffer, sizeof(buffer), format, &tm);
    return buffer;
}

std::string PresenceWord(UltraIMPresence presence) {
    switch (presence) {
        case UltraIMPresence::Online:       return Tr("online");
        case UltraIMPresence::Away:         return Tr("away");
        case UltraIMPresence::DoNotDisturb: return Tr("do not disturb");
        case UltraIMPresence::Offline:      return Tr("offline");
        case UltraIMPresence::Unknown:      break;
    }
    return std::string();
}

// The colours come from the theme (ChatCubeTheme.h) at paint time, so the
// lists look like the window around them in either look.
Color PresenceColor(UltraIMPresence presence, const Look& look) {
    switch (presence) {
        case UltraIMPresence::Online:       return look.presenceOnline;
        case UltraIMPresence::Away:         return look.presenceAway;
        case UltraIMPresence::DoNotDisturb: return look.presenceBusy;
        default:                            return look.presenceOffline;
    }
}

std::string LastOnlineText(UltraIMPresence presence, int64_t lastSeenMs) {
    if (presence == UltraIMPresence::Online) return Tr("Online now");
    if (lastSeenMs <= 0) return Tr("Not known, or not shared");
    const std::string time = FormatTime(lastSeenMs);
    const auto sameDay = [](const std::tm& a, const std::tm& b) {
        return a.tm_year == b.tm_year && a.tm_yday == b.tm_yday;
    };
    std::tm day = LocalTime(std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::system_clock::now().time_since_epoch()).count());
    const std::tm seen = LocalTime(lastSeenMs);
    if (sameDay(seen, day)) return TrF("Today at {0}", time);
    // The day before by the calendar: noon, so a clock change moves no date.
    day.tm_mday -= 1;
    day.tm_hour = 12;
    day.tm_isdst = -1;
    std::mktime(&day);
    if (sameDay(seen, day)) return TrF("Yesterday at {0}", time);
    return TrF("{0} at {1}", FormatDate(lastSeenMs), time);
}

std::string FormatDuration(double seconds) {
    const int64_t total = static_cast<int64_t>(seconds + 0.5);
    char buffer[24];
    if (total >= 3600)
        std::snprintf(buffer, sizeof(buffer), "%d:%02d:%02d", static_cast<int>(total / 3600),
                      static_cast<int>(total / 60 % 60), static_cast<int>(total % 60));
    else
        std::snprintf(buffer, sizeof(buffer), "%d:%02d", static_cast<int>(total / 60), static_cast<int>(total % 60));
    return buffer;
}

std::string FormatSize(int64_t bytes) {
    if (bytes < 1000) return TrN("{n} byte", "{n} bytes", bytes);
    // One decimal, in tenths, so no float is formatted.
    int unit = 0;               // 0 KB, 1 MB, 2 GB
    int64_t tenths = bytes * 10 / 1000;
    if (tenths >= 10000) {
        unit = 1;
        tenths = bytes * 10 / (1000 * 1000);
    }
    if (tenths >= 10000) {
        unit = 2;
        tenths = bytes * 10 / (1000LL * 1000 * 1000);
    }
    std::string out = std::to_string(tenths / 10);
    if (tenths < 100) out += "." + std::to_string(tenths % 10);
    if (unit == 0) return TrF("{0} KB", out);
    if (unit == 1) return TrF("{0} MB", out);
    return TrF("{0} GB", out);
}

long long MemberCount(const UltraIMConversation& conversation) {
    return std::max<long long>(conversation.memberCount, static_cast<long long>(conversation.memberIds.size()));
}

bool IsAudioFileName(const std::string& name) {
    const size_t dot = name.find_last_of('.');
    if (dot == std::string::npos || name.find_first_of("/\\", dot) != std::string::npos) return false;
    std::string ext = name.substr(dot + 1);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    static const char* const kSounds[] = {"mp3", "ogg", "oga", "opus", "m4a", "aac", "flac", "wav", "wma", "aiff", "aif"};
    for (const char* e : kSounds) {
        if (ext == e) return true;
    }
    return false;
}

bool IsAudioMessage(const UltraIMMessage& message) {
    if (message.type == UltraIMMessageType::Audio) return true;
    if (message.type != UltraIMMessageType::File) return false;
    return message.attachment.mimeType.rfind("audio/", 0) == 0 || IsAudioFileName(message.attachment.fileName) ||
           IsAudioFileName(message.attachment.localPath);
}

bool LocationOf(const UltraIMMessage& message, MapPlace& place) {
    return message.type == UltraIMMessageType::Text && ParseLocationText(message.text, place);
}

bool HasPicture(const UltraIMMessage& message) {
    return message.type == UltraIMMessageType::Image || message.type == UltraIMMessageType::Video ||
           (message.type == UltraIMMessageType::Sticker &&
            (!PicturePath(message).empty() || !LottiePath(message).empty())) ||
           (message.type == UltraIMMessageType::File && !PicturePath(message).empty());
}

const std::string& MessagePicture(const UltraIMMessage& message) {
    static const std::string none;
    return HasPicture(message) ? PicturePath(message) : none;
}

std::string ColourEmoji(const std::string& emoji) {
    // The signs below U+3300 that are emoji, and the dove, are drawn as text
    // unless U+FE0F follows them; every other emoji is in colour by itself.
    std::string out;
    for (size_t i = 0; i < emoji.size();) {
        const unsigned char lead = static_cast<unsigned char>(emoji[i]);
        const size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        const std::string letter = emoji.substr(i, length);
        i += length;
        out += letter;
        const bool sign = (length == 3 && letter >= "\xE2\x80\xBC" && letter < "\xE3\x8C\x80" &&
                           letter != "\xEF\xB8\x8F") ||
                          letter == "\xF0\x9F\x95\x8A";
        // Not after one that says how it is drawn, nor before a skin tone.
        const bool said = emoji.compare(i, 2, "\xEF\xB8") == 0 || emoji.compare(i, 3, "\xF0\x9F\x8F") == 0;
        if (sign && !said) out += "\xEF\xB8\x8F";
    }
    return out;
}

std::string OneLine(std::string text, size_t max) {
    std::replace(text.begin(), text.end(), '\n', ' ');
    if (text.size() <= max) return text;
    size_t cut = max;
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;
    return text.substr(0, cut) + "\xE2\x80\xA6";
}

std::string MessageGist(const UltraIMMessage& m) {
    MapPlace place;
    if (LocationOf(m, place)) return place.name.empty() ? Tr("Location") : place.name;
    if (!m.text.empty()) return m.text;
    switch (m.type) {
        case UltraIMMessageType::Image:   return Tr("Photo");
        case UltraIMMessageType::Video:   return Tr("Video");
        case UltraIMMessageType::Audio:   return MessageText(m);
        case UltraIMMessageType::Sticker: return Tr("Sticker");
        default: break;
    }
    return m.attachment.fileName.empty() ? Tr("File") : m.attachment.fileName;
}

std::string GroupUserId(const std::string& userId) {
    std::string out;
    for (size_t i = 0; i < userId.size(); ++i) {
        if (i > 0 && i % 4 == 0) out += ' ';
        out += userId[i];
    }
    return out;
}

// ============================================================================
// MESSAGE LIST MODEL
// ============================================================================

void MessageListModel::Clear() {
    rows_.clear();
    transfers_.clear();
    quoted_.clear();
    NotifyDataChanged();
}

void MessageListModel::SetTransfer(const std::string& clientId, const Transfer& transfer) {
    if (clientId.empty()) return;
    transfers_[clientId] = transfer;
    const int row = FindRow(clientId);
    if (row >= 0) NotifyRowChanged(row);
}

void MessageListModel::ClearTransfer(const std::string& clientId) {
    if (transfers_.erase(clientId) == 0) return;
    const int row = FindRow(clientId);
    if (row >= 0) NotifyRowChanged(row);
}

const MessageListModel::Transfer* MessageListModel::TransferOf(const std::string& clientId) const {
    auto it = transfers_.find(clientId);
    return it == transfers_.end() ? nullptr : &it->second;
}

int MessageListModel::RowOfId(const std::string& id) const {
    if (id.empty()) return -1;
    for (int i = static_cast<int>(rows_.size()) - 1; i >= 0; --i) {
        const MessageRow& r = rows_[static_cast<size_t>(i)];
        if (r.kind == MessageRow::Kind::Message && (r.message.messageId == id || r.message.clientMessageId == id)) return i;
    }
    return -1;
}

int MessageListModel::DateRowOf(int row) const {
    if (row >= GetRowCount()) return -1;
    while (row >= 0 && rows_[static_cast<size_t>(row)].kind != MessageRow::Kind::DateSeparator) --row;
    return std::max(row, -1);
}

const UltraIMMessage* MessageListModel::FindMessage(const std::string& id) const {
    const int row = RowOfId(id);
    return row >= 0 ? &rows_[static_cast<size_t>(row)].message : nullptr;
}

std::vector<std::string> MessageListModel::NewestOfOthers(size_t most) const {
    std::vector<std::string> ids;
    for (auto row = rows_.rbegin(); row != rows_.rend() && ids.size() < most; ++row) {
        if (row->kind == MessageRow::Kind::Message && !row->message.isOwn && !row->message.messageId.empty())
            ids.push_back(row->message.messageId);
    }
    std::reverse(ids.begin(), ids.end());
    return ids;
}

const UltraIMMessage* MessageListModel::LastOwnMessage(const std::function<bool(const UltraIMMessage&)>& takes) const {
    for (auto row = rows_.rbegin(); row != rows_.rend(); ++row) {
        if (row->kind == MessageRow::Kind::Message && row->message.isOwn && takes(row->message)) return &row->message;
    }
    return nullptr;
}

const UltraIMMessage* MessageListModel::QuotedMessage(const UltraIMMessage& reply) const {
    const std::string& id = reply.replyTo.messageId;
    if (const UltraIMMessage* shown = FindMessage(id)) return shown;
    return QuotedById(id);
}

void MessageListModel::KeepQuoted(const UltraIMMessage& original) {
    if (!original.messageId.empty()) quoted_[original.messageId] = original;
}

void MessageListModel::Prepend(const std::vector<UltraIMMessage>& older) {
    std::set<std::string> shown;
    for (const MessageRow& r : rows_) {
        if (r.kind != MessageRow::Kind::Message) continue;
        shown.insert(r.message.messageId);
        shown.insert(r.message.clientMessageId);
    }
    shown.erase(std::string());
    std::vector<UltraIMMessage> all;
    for (const UltraIMMessage& m : older) {
        if (!shown.count(m.messageId) && !shown.count(m.clientMessageId)) all.push_back(m);
    }
    if (all.empty()) return;
    for (const MessageRow& r : rows_) {
        if (r.kind == MessageRow::Kind::Message) all.push_back(r.message);
    }
    SetMessages(all);
}

std::string MessageListModel::OldestMessageId() const {
    for (const MessageRow& r : rows_) {
        if (r.kind == MessageRow::Kind::Message && !r.message.messageId.empty()) return r.message.messageId;
    }
    return std::string();
}

bool MessageListModel::OlderOf(const std::vector<UltraIMMessage>& page, const std::string& before,
                               std::vector<UltraIMMessage>& older) const {
    older.clear();
    if (before.empty() || OldestMessageId() != before) return false;
    for (const UltraIMMessage& m : page) {
        if (RowOfId(m.messageId) >= 0 || RowOfId(m.clientMessageId) >= 0) {
            // Up to the message it was asked before, the page is older
            // history. Reaching another one that is shown, it is not: a
            // network that does not page answered with what it has.
            if (m.messageId != before) older.clear();
            break;
        }
        older.push_back(m);
    }
    return true;
}

MessageListModel::PageFit MessageListModel::FitOf(const std::vector<UltraIMMessage>& page) const {
    if (page.empty()) return PageFit::Same;
    // The list's messages against the page's, from the newest back.
    size_t left = page.size();
    for (auto row = rows_.rbegin(); row != rows_.rend() && left > 0; ++row) {
        if (row->kind != MessageRow::Kind::Message) continue;
        const UltraIMMessage& shown = row->message;
        const UltraIMMessage& fetched = page[left - 1];
        const bool one = (!fetched.messageId.empty() && fetched.messageId == shown.messageId) ||
                         (!fetched.clientMessageId.empty() && fetched.clientMessageId == shown.clientMessageId);
        if (!one) break;
        --left;
    }
    if (left == 0) return PageFit::Same;
    const UltraIMMessage& first = page.front();
    return RowOfId(first.messageId) >= 0 || RowOfId(first.clientMessageId) >= 0 ? PageFit::Meets : PageFit::Apart;
}

void MessageListModel::ResolveReply(UltraIMMessage& message) const {
    if (message.replyTo.messageId.empty() || !message.replyTo.textSnippet.empty()) return;
    const UltraIMMessage* original = FindMessage(message.replyTo.messageId);
    if (!original) return;
    message.replyTo.senderId = original->senderId;
    if (message.replyTo.senderName.empty()) message.replyTo.senderName = original->senderName;
    message.replyTo.textSnippet = OneLine(MessageGist(*original), kQuoteWords);
}

void MessageListModel::SetMessages(const std::vector<UltraIMMessage>& messages) {
    rows_.clear();
    std::string lastDate;
    for (const auto& m : messages) {
        const std::string date = FormatDate(m.timestampMs);
        if (!date.empty() && date != lastDate) {
            MessageRow separator;
            separator.kind = MessageRow::Kind::DateSeparator;
            separator.dateLabel = date;
            rows_.push_back(separator);
            lastDate = date;
        }
        MessageRow row;
        row.message = m;
        if (IsNotice(row.message)) row.message.text = NoticeText(row.message);
        ResolveReply(row.message);
        rows_.push_back(row);
    }
    NotifyDataChanged();
}

int MessageListModel::FindRow(const std::string& clientId) const {
    if (clientId.empty()) return -1;
    for (int i = static_cast<int>(rows_.size()) - 1; i >= 0; --i) {
        const MessageRow& r = rows_[static_cast<size_t>(i)];
        if (r.kind == MessageRow::Kind::Message && r.message.clientMessageId == clientId) return i;
    }
    return -1;
}

int MessageListModel::Upsert(const UltraIMMessage& message) {
    const int existing = FindRow(message.clientMessageId);
    if (existing >= 0) {
        UltraIMMessage& shown = rows_[static_cast<size_t>(existing)].message;
        const UltraIMDeliveryStatus status = std::max(shown.deliveryStatus, message.deliveryStatus);
        const UltraIMReplyContext quote = shown.replyTo;
        shown = message;
        shown.deliveryStatus = status;
        // The quote found before stays, when the update brings none.
        if (shown.replyTo.messageId == quote.messageId && shown.replyTo.textSnippet.empty()) shown.replyTo = quote;
        if (IsNotice(shown)) shown.text = NoticeText(shown);
        ResolveReply(shown);
        NotifyRowChanged(existing);
        return existing;
    }
    // The newest shown: a new message comes after it, and the whole chat is
    // copied only for one that does not.
    const UltraIMMessage* newest = nullptr;
    for (auto it = rows_.rbegin(); it != rows_.rend(); ++it) {
        if (it->kind == MessageRow::Kind::Message) {
            newest = &it->message;
            break;
        }
    }
    // Older than the newest shown (history a provider brings late - a Matrix
    // invitation's messages arrive once it is accepted): into its place.
    if (newest && message.timestampMs < newest->timestampMs) {
        std::vector<UltraIMMessage> shownMessages;
        for (const auto& r : rows_) {
            if (r.kind == MessageRow::Kind::Message) shownMessages.push_back(r.message);
        }
        auto at = std::upper_bound(shownMessages.begin(), shownMessages.end(), message.timestampMs,
                                   [](int64_t ts, const UltraIMMessage& m) { return ts < m.timestampMs; });
        shownMessages.insert(at, message);
        SetMessages(shownMessages);
        return FindRow(message.clientMessageId);
    }
    // A new day starts with its date.
    const std::string lastDate = newest ? FormatDate(newest->timestampMs) : std::string();
    const std::string date = FormatDate(message.timestampMs);
    if (!date.empty() && date != lastDate) {
        MessageRow separator;
        separator.kind = MessageRow::Kind::DateSeparator;
        separator.dateLabel = date;
        rows_.push_back(separator);
        NotifyRowInserted(static_cast<int>(rows_.size()) - 1);
    }
    MessageRow row;
    row.message = message;
    if (IsNotice(row.message)) row.message.text = NoticeText(row.message);
    ResolveReply(row.message);
    rows_.push_back(row);
    const int index = static_cast<int>(rows_.size()) - 1;
    NotifyRowInserted(index);
    return index;
}

bool MessageListModel::Remove(const std::string& messageId) {
    if (messageId.empty()) return false;
    quoted_.erase(messageId);       // its picture goes from the quotes too
    for (int i = static_cast<int>(rows_.size()) - 1; i >= 0; --i) {
        const MessageRow& r = rows_[static_cast<size_t>(i)];
        if (r.kind != MessageRow::Kind::Message) continue;
        if (r.message.messageId != messageId && r.message.clientMessageId != messageId) continue;
        rows_.erase(rows_.begin() + i);
        NotifyRowRemoved(i);
        return true;
    }
    return false;
}

bool MessageListModel::UpdateStatus(const std::string& clientId, UltraIMDeliveryStatus status) {
    const int row = FindRow(clientId);
    if (row < 0) return false;
    UltraIMMessage& m = rows_[static_cast<size_t>(row)].message;
    // Ticks only move forward; Failed replaces only Sending.
    if (status == UltraIMDeliveryStatus::Failed ? m.deliveryStatus != UltraIMDeliveryStatus::Sending
                                                : (m.deliveryStatus != UltraIMDeliveryStatus::Failed &&
                                                   status <= m.deliveryStatus))
        return true;
    m.deliveryStatus = status;
    NotifyRowChanged(row);
    return true;
}

ListDataValue MessageListModel::GetData(const ListIndex& index, ListDataRole role) const {
    if (index.row < 0 || index.row >= GetRowCount()) return ListDataValue();
    const MessageRow& r = rows_[static_cast<size_t>(index.row)];
    if (role == ListDataRole::DisplayRole)
        return r.kind == MessageRow::Kind::DateSeparator ? r.dateLabel : MessageText(r.message);
    if (role == ListDataRole::ToolTipRole && r.kind == MessageRow::Kind::Message) {
        // When, and for our own message how far it got.
        std::string tip = FormatDate(r.message.timestampMs) + " " + FormatTime(r.message.timestampMs);
        if (r.message.isOwn && r.message.deliveryStatus == UltraIMDeliveryStatus::Failed) {
            const std::string why = failureReason ? failureReason(r.message.clientMessageId) : std::string();
            tip += "\n" + (why.empty() ? StatusWords(r.message.deliveryStatus) : TrF("Not sent: {0}", why));
            tip += "\n" + Tr("Click for the details");
        } else if (r.message.isOwn) {
            tip += "\n" + StatusWords(r.message.deliveryStatus);
        }
        if (r.message.isEdited) tip += "\n" + Tr("edited");
        return tip;
    }
    return ListDataValue();
}

// ============================================================================
// MESSAGE BUBBLES
// ============================================================================

void MessageBubbleDelegate::SetViewWidth(int width) {
    if (width == viewWidth_) return;
    viewWidth_ = width;
    measured_.clear();
    media_.clear();
    bubble_.clear();
    quote_.clear();
    quotePicture_.clear();
    pills_.clear();
    // The list laid its rows out with the estimates of the old width (a
    // picture's height follows the bubble's width): lay out again.
    if (onHeightsChanged) onHeightsChanged();
}

int MessageBubbleDelegate::BubbleMaxWidth() const {
    // A phone's narrow list: four fifths of it, so a line holds a few words more.
    const int share = viewWidth_ < kNarrowList ? viewWidth_ * 8 / 10 : viewWidth_ * 7 / 10;
    return std::max(kBubbleMinWidth, std::min(kBubbleMaxWidth, share));
}

Size2Di MessageBubbleDelegate::PictureSize(const UltraIMMessage& message, bool showSender) const {
    int w = message.attachment.width;
    int h = message.attachment.height;
    const std::string& path = PicturePath(message);
    if ((w <= 0 || h <= 0) && !path.empty()) {
        // The attachment did not say: the file does (its header, cached).
        UCImagePtr image = UCImage::Get(path);
        if (image && image->IsValid()) {
            w = image->GetWidth();
            h = image->GetHeight();
        }
    }
    const bool sticker = message.type == UltraIMMessageType::Sticker;
    const int maxWidth = BubbleMaxWidth() - 2 * kBubblePadH - (showSender ? kSenderAvatarInset : 0);
    if (w <= 0 || h <= 0) {
        // Not known yet: a 4:3 box the picture will most likely fill.
        if (sticker) return Size2Di(kStickerSide, kStickerSide);
        return Size2Di(maxWidth, maxWidth * 3 / 4);
    }
    const int maxHeight = sticker ? kStickerSide : kPictureMaxHeight;
    const int limitWidth = sticker ? std::min(maxWidth, kStickerSide) : maxWidth;
    const double scale = std::min({static_cast<double>(limitWidth) / w, static_cast<double>(maxHeight) / h, 1.0});
    return Size2Di(std::max(kPictureMinSide, static_cast<int>(w * scale)),
                   std::max(kPictureMinSide, static_cast<int>(h * scale)));
}

int MessageBubbleDelegate::EstimateHeight(const MessageRow& row, bool showSender) const {
    MapPlace place;
    const bool location = LocationOf(row.message, place);
    const std::string text = location ? place.name : MessageText(row.message);
    const int charsPerLine = std::max(1, (BubbleMaxWidth() - 2 * kBubblePadH) / 7);
    int lines = text.empty() ? 0 : 1;
    int column = 0;
    for (char c : text) {
        if (c == '\n' || ++column > charsPerLine) {
            ++lines;
            column = 0;
        }
    }
    if (IsNotice(row.message)) return 2 * (kRowPadV + kNoticePadV) + lines * kLineHeightEstimate;
    int picture = 0;
    if (location) picture = kMapCardHeight + (lines ? kPictureGap : 0);
    else if (HasPicture(row.message)) picture = PictureSize(row.message, showSender).height + (lines ? kPictureGap : 0);
    const int quote = row.message.replyTo.messageId.empty() ? 0 : kQuoteHeight + kQuoteGap;
    const int voice = IsAudioMessage(row.message) ? 2 * static_cast<int>(kVoiceMarkRadius) : 0;
    const int reactions = row.message.reactions.empty() ? 0 : kReactionTop + kReactionHeight;   // one row, at a guess
    return 2 * kRowPadV + 2 * kBubblePadV + picture + quote + std::max(lines * kLineHeightEstimate, voice) +
           reactions + kMetaHeight + (showSender ? kSenderHeight : 0);
}

void MessageBubbleDelegate::MeasuredAs(const MessageRow& row, bool showSender, int height) {
    // A height that differs from what the list laid out: lay out again.
    auto it = measured_.find(row.message.clientMessageId);
    const int laidOut = it != measured_.end() ? it->second : EstimateHeight(row, showSender);
    measured_[row.message.clientMessageId] = height;
    if (laidOut != height && onHeightsChanged) onHeightsChanged();
}

bool MessageBubbleDelegate::PlaceOf(const std::map<std::string, Rect2Di>& places, const IListModel* model, int row,
                                    Rect2Di& outRect) {
    const auto* messages = dynamic_cast<const MessageListModel*>(model);
    if (!messages || row < 0 || row >= messages->GetRowCount()) return false;
    const MessageRow& r = messages->Rows()[static_cast<size_t>(row)];
    if (r.kind != MessageRow::Kind::Message) return false;
    auto it = places.find(r.message.clientMessageId);
    if (it == places.end()) return false;
    outRect = it->second;
    return true;
}

bool MessageBubbleDelegate::MediaRect(const IListModel* model, int row, Rect2Di& outRect) const {
    return PlaceOf(media_, model, row, outRect);
}

bool MessageBubbleDelegate::BubbleRect(const IListModel* model, int row, Rect2Di& outRect) const {
    return PlaceOf(bubble_, model, row, outRect);
}

bool MessageBubbleDelegate::QuoteRect(const IListModel* model, int row, Rect2Di& outRect) const {
    return PlaceOf(quote_, model, row, outRect);
}

std::string MessageBubbleDelegate::ReactionAt(const IListModel* model, int row, const Point2Di& posInCell) const {
    const auto* messages = dynamic_cast<const MessageListModel*>(model);
    if (!messages || row < 0 || row >= static_cast<int>(messages->Rows().size())) return std::string();
    const MessageRow& r = messages->Rows()[static_cast<size_t>(row)];
    if (r.kind != MessageRow::Kind::Message) return std::string();
    auto pills = pills_.find(r.message.clientMessageId);
    if (pills == pills_.end()) return std::string();
    for (const auto& [emoji, box] : pills->second) {
        if (box.Contains(posInCell)) return emoji;
    }
    return std::string();
}

bool MessageBubbleDelegate::QuotePictureRect(const IListModel* model, int row, Rect2Di& outRect) const {
    return PlaceOf(quotePicture_, model, row, outRect);
}

namespace {

// Whether a reply's quote has a tile left of its words: the message replied
// to is a picture, a video, a file, sound or a place - not words alone, nor
// a sticker that is its emoji.
bool QuoteHasTile(const UltraIMMessage& original) {
    MapPlace place;
    switch (original.type) {
        case UltraIMMessageType::Text:        return LocationOf(original, place);
        case UltraIMMessageType::Sticker:     return !MessagePicture(original).empty();
        case UltraIMMessageType::SystemEvent: return false;
        default:                              return true;
    }
}

} // namespace

void MessageBubbleDelegate::PaintQuoteTile(IRenderContext* ctx, const UltraIMMessage& original, const Rect2Dd& box,
                                           const Color& ink) {
    const Point2Dd centre(box.x + box.width / 2.0, box.y + box.height / 2.0);
    if (PaintPicture(ctx, MessagePicture(original), box, kQuoteTileRadius)) {
        if (original.type == UltraIMMessageType::Video) PaintPlayMark(ctx, centre, box.width * 0.26);
        return;
    }
    // No picture (yet): what it is, on a shade of the ink.
    const char* icon = original.type == UltraIMMessageType::Text    ? "location"
                       : IsAudioMessage(original)                   ? "filter-audio"
                       : original.type == UltraIMMessageType::Image ? "filter-pictures"
                       : original.type == UltraIMMessageType::Video ? "filter-videos"
                                                                    : "filter-files";
    ctx->DrawFilledRectangle(box, Color(ink.r, ink.g, ink.b, 28), 0.0f, Colors::Transparent, kQuoteTileRadius);
    UCImagePtr mark = UCImage::Get(IconPath(icon));
    if (!mark || !mark->IsValid()) return;
    const double side = box.width * 0.56;
    ctx->DrawMask(ink, *mark, Rect2Dd(centre.x - side / 2.0, centre.y - side / 2.0, side, side), ImageFitMode::Contain);
}

const MessageBubbleDelegate::PaintedText* MessageBubbleDelegate::PaintedTextOf(const IListModel* model,
                                                                              int row) const {
    const auto* messages = dynamic_cast<const MessageListModel*>(model);
    if (!messages || row < 0 || row >= messages->GetRowCount()) return nullptr;
    const MessageRow& r = messages->Rows()[static_cast<size_t>(row)];
    if (r.kind != MessageRow::Kind::Message) return nullptr;
    auto it = texts_.find(r.message.clientMessageId);
    return it != texts_.end() && it->second.layout ? &it->second : nullptr;
}

int MessageBubbleDelegate::TextIndexAt(const IListModel* model, int row, const Point2Di& posInCell, bool clamp) const {
    const PaintedText* painted = PaintedTextOf(model, row);
    if (!painted) return -1;
    const Rect2Di& box = painted->box;
    if (!clamp && !box.Contains(posInCell)) return -1;
    const std::string text = painted->layout->GetText();
    int px = posInCell.x - box.x;
    const int py = posInCell.y - box.y;
    if (clamp) {
        if (py < 0) return 0;
        if (py >= box.height) return static_cast<int>(text.size());
        px = std::clamp(px, 0, std::max(0, box.width - 1));
    }
    const UCLayoutHitResult hit = painted->layout->XYToIndex(px, py);
    if (hit.index < 0) return -1;
    // Past the middle of a character: after it. `trailing` counts its
    // characters, not bytes - step over that many UTF-8 characters.
    size_t at = static_cast<size_t>(hit.index);
    for (int n = 0; n < hit.trailing && at < text.size(); ++n) {
        ++at;
        while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80) ++at;
    }
    return static_cast<int>(std::min(at, text.size()));
}

int MessageBubbleDelegate::CharIndexAt(const IListModel* model, int row, const Point2Di& posInCell) const {
    const PaintedText* painted = PaintedTextOf(model, row);
    if (!painted || !painted->box.Contains(posInCell)) return -1;
    // On a character, not beside a line's end: a short line's empty right
    // part is none.
    const UCLayoutHitResult hit = painted->layout->XYToIndex(posInCell.x - painted->box.x,
                                                             posInCell.y - painted->box.y);
    return hit.inside && hit.index >= 0 ? hit.index : -1;
}

std::string MessageBubbleDelegate::LinkAt(const IListModel* model, int row, const Point2Di& posInCell) const {
    const PaintedText* painted = PaintedTextOf(model, row);
    if (!painted || painted->links.empty()) return {};
    const int index = CharIndexAt(model, row, posInCell);
    if (index < 0) return {};
    for (const TextLink& link : painted->links) {
        if (static_cast<size_t>(index) >= link.begin && static_cast<size_t>(index) < link.end) return link.url;
    }
    return {};
}

bool MessageBubbleDelegate::LinkRect(const IListModel* model, int row, Rect2Di& outRect) const {
    const PaintedText* painted = PaintedTextOf(model, row);
    if (!painted || painted->links.empty()) return false;
    return TextRangeRect(model, row, painted->links.front().begin, painted->links.front().end, outRect);
}

bool MessageBubbleDelegate::TextRangeRect(const IListModel* model, int row, size_t begin, size_t end,
                                          Rect2Di& outRect) const {
    const PaintedText* painted = PaintedTextOf(model, row);
    if (!painted) return false;
    const std::string text = painted->layout->GetText();
    if (begin >= end || begin >= text.size()) return false;
    // From its first character to its last on the same line.
    const Rect2Di first = painted->layout->IndexToPos(static_cast<int>(begin));
    int right = first.x + first.width;
    for (size_t at = begin; at < end && at < text.size();) {
        const Rect2Di c = painted->layout->IndexToPos(static_cast<int>(at));
        if (c.y != first.y) break;
        right = std::max(right, c.x + c.width);
        ++at;
        while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80) ++at;
    }
    if (right <= first.x || first.height <= 0) return false;
    outRect = Rect2Di(painted->box.x + first.x, painted->box.y + first.y, right - first.x, first.height);
    return true;
}

void MessageBubbleDelegate::SetMarkdown(bool on) {
    if (markdown_ == on) return;
    markdown_ = on;
    formatted_.clear();
    texts_.clear();
    measured_.clear();
    whole_.clear();
}

std::shared_ptr<const MarkdownText> MessageBubbleDelegate::FormattedOf(const std::string& clientId,
                                                                       const std::string& raw) {
    if (!markdown_ || raw.empty()) return nullptr;
    auto it = formatted_.find(clientId);
    if (it == formatted_.end() || it->second.raw != raw) {
        // Read once, again only when the words change (an edit).
        Formatted f;
        f.raw = raw;
        if (LooksLikeMarkdown(raw)) f.md = std::make_shared<const MarkdownText>(ParseMarkdown(raw));
        it = formatted_.insert_or_assign(clientId, std::move(f)).first;
    }
    it->second.serial = paintSerial_;
    return it->second.md;
}

std::shared_ptr<ITextLayout> MessageBubbleDelegate::FormattedLayout(IRenderContext* ctx, const MarkdownText& md,
                                                                    const FontStyle& font, int width,
                                                                    const Color& muted, const Color& shade) const {
    std::shared_ptr<ITextLayout> layout = ctx->CreateTextLayout(md.text, false);
    layout->SetFontStyle(font);
    layout->SetAlignment(TextAlignment::Left);
    layout->SetWrap(TextWrap::WrapWordChar);
    layout->SetVerticalAlignment(VerticalAlignment::Top);
    layout->SetExplicitWidth(width);
    const auto add = [&layout](std::unique_ptr<ITextAttribute> attribute, const MarkdownSpan& span) {
        attribute->SetRange(static_cast<int>(span.begin), static_cast<int>(span.end));
        layout->InsertAttribute(std::move(attribute));
    };
    for (const MarkdownSpan& span : md.spans) {
        switch (span.style) {
            case MarkdownStyle::Bold:
                add(TextAttributeFactory::CreateFontWeight(FontWeight::Bold), span);
                break;
            case MarkdownStyle::Italic:
                add(TextAttributeFactory::CreateFontStyle(FontSlant::Italic), span);
                break;
            case MarkdownStyle::Strike:
                add(TextAttributeFactory::CreateStrikethrough(true), span);
                break;
            case MarkdownStyle::Code:
                add(TextAttributeFactory::CreateFontFamily(MonospaceFamily()), span);
                add(TextAttributeFactory::CreateBackground(shade), span);
                break;
            case MarkdownStyle::CodeBlock:
            case MarkdownStyle::Table:
                add(TextAttributeFactory::CreateFontFamily(MonospaceFamily()), span);
                break;
            case MarkdownStyle::Heading1:
            case MarkdownStyle::Heading2:
                add(TextAttributeFactory::CreateFontSize(
                        font.fontSize * (span.style == MarkdownStyle::Heading1 ? kHeading1Scale : kHeading2Scale)),
                    span);
                add(TextAttributeFactory::CreateFontWeight(FontWeight::Bold), span);
                break;
            case MarkdownStyle::Heading3:
                add(TextAttributeFactory::CreateFontWeight(FontWeight::Bold), span);
                break;
            case MarkdownStyle::Quote:
            case MarkdownStyle::Rule:
            case MarkdownStyle::Muted:
                add(TextAttributeFactory::CreateForeground(muted), span);
                break;
        }
    }
    return layout;
}

void MessageBubbleDelegate::PaintMarkdownBlocks(IRenderContext* ctx, const MarkdownText& md, const ITextLayout& layout,
                                                const Point2Dd& origin, int width, int height, const Color& bar,
                                                const Color& shade) {
    for (const MarkdownSpan& span : md.spans) {
        if ((span.style != MarkdownStyle::CodeBlock && span.style != MarkdownStyle::Quote) || span.end <= span.begin)
            continue;
        // From the top of its first line to the foot of its last, no further
        // than the words are shown (cut words end higher).
        size_t last = span.end - 1;
        while (last > span.begin && (static_cast<unsigned char>(md.text[last]) & 0xC0) == 0x80) --last;
        const Rect2Di first = layout.IndexToPos(static_cast<int>(span.begin));
        const Rect2Di end = layout.IndexToPos(static_cast<int>(last));
        const double top = first.y;
        const double bottom = std::min<double>(end.y + end.height, height);
        if (bottom <= top) continue;
        if (span.style == MarkdownStyle::CodeBlock)
            ctx->DrawFilledRectangle(Rect2Dd(origin.x - 5, origin.y + top - 3, width + 10, bottom - top + 6), shade, 0.0f,
                                     Colors::Transparent, 6.0f);
        else
            ctx->DrawFilledRectangle(Rect2Dd(origin.x + 1, origin.y + top + 1, 3, bottom - top - 2), bar, 0.0f,
                                     Colors::Transparent, 1.5f);
    }
}

bool MessageBubbleDelegate::WholeMessageAt(const IListModel* model, int row, const Point2Di& posInCell) const {
    Rect2Di place;
    return PlaceOf(whole_, model, row, place) && place.Contains(posInCell);
}

bool MessageBubbleDelegate::IsCut(const IListModel* model, int row) const {
    Rect2Di place;
    return PlaceOf(whole_, model, row, place);
}

std::string MessageBubbleDelegate::PaintedWords(const IListModel* model, int row) const {
    const PaintedText* painted = PaintedTextOf(model, row);
    return painted ? painted->layout->GetText() : std::string();
}

void MessageBubbleDelegate::SetTextSelection(const std::string& clientId, int begin, int end) {
    selectedId_ = begin != end ? clientId : std::string();
    selectedBegin_ = std::min(begin, end);
    selectedEnd_ = std::max(begin, end);
}

int MessageBubbleDelegate::GetRowHeight(const IListModel* model, int row) const {
    const auto* messages = dynamic_cast<const MessageListModel*>(model);
    if (!messages || row < 0 || row >= messages->GetRowCount()) return 24;
    const MessageRow& r = messages->Rows()[static_cast<size_t>(row)];
    if (r.kind == MessageRow::Kind::DateSeparator) return kSeparatorHeight;
    auto it = measured_.find(r.message.clientMessageId);
    if (it != measured_.end()) return it->second;
    return EstimateHeight(r, messages->IsGroup() && !r.message.isOwn);
}

void MessageBubbleDelegate::PaintDate(IRenderContext* ctx, const std::string& label, const Rect2Di& line,
                                      bool floating) {
    const Look look = CurrentLook();
    ctx->SetFontSize(kMetaFont + 0.5f);
    ctx->SetFontWeight(FontWeight::Bold);
    const int textWidth = ctx->GetTextLineWidth(label);
    const Rect2Dd pill(line.x + (line.width - textWidth) / 2.0 - 12, line.y + 7, textWidth + 24, kSeparatorHeight - 14);
    if (floating) {
        // As the hover bar stands over the bubbles: the panel with a
        // hairline and a soft shadow under it.
        ctx->DrawFilledRectangle(Rect2Dd(pill.x, pill.y + 1.5, pill.width, pill.height), Color(0, 0, 0, 28), 0.0f,
                                 Colors::Transparent, 10.0f);
        ctx->DrawFilledRectangle(pill, look.panel, 1.0f, look.lineStrong, 10.0f);
    } else {
        ctx->DrawFilledRectangle(pill, look.well, 0.0f, Colors::Transparent, 10.0f);
    }
    ctx->SetTextWrap(TextWrap::WrapNone);
    ctx->SetTextAlignment(TextAlignment::Center);
    ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
    ctx->SetTextPaint(look.inkMuted);
    ctx->DrawTextInRect(label, pill);
}

void MessageBubbleDelegate::PaintFloatingDate(IRenderContext* ctx, const IListModel* model, int row,
                                              const Rect2Di& rowRect) const {
    const auto* messages = dynamic_cast<const MessageListModel*>(model);
    if (!ctx || !messages || row < 0 || row >= messages->GetRowCount()) return;
    // Beside the gutter while messages are chosen, as its own line is.
    Rect2Di line = rowRect;
    if (choosing_) {
        line.x += kChooseGutter;
        line.width -= kChooseGutter;
    }
    PaintDate(ctx, messages->Rows()[static_cast<size_t>(row)].dateLabel, line, true);
}

void MessageBubbleDelegate::RenderItem(IRenderContext* ctx, const IListModel* model,
                                       int row, int column, const ListItemStyleOption& option) {
    (void)column;
    const auto* messages = dynamic_cast<const MessageListModel*>(model);
    if (!ctx || !messages || row < 0 || row >= messages->GetRowCount()) return;
    const MessageRow& r = messages->Rows()[static_cast<size_t>(row)];
    // While messages are being chosen (to forward them) each row has a box
    // in a gutter at its left, and the bubbles are laid out in what is left;
    // what is kept of where they were painted stays relative to the row.
    const Rect2Di& rowRect = option.rect;
    Rect2Di cell = rowRect;
    if (choosing_) {
        cell.x += kChooseGutter;
        cell.width -= kChooseGutter;
    }
    if (cell.width > 0 && cell.width != viewWidth_) SetViewWidth(cell.width);

    const Look look = CurrentLook();
    // Gone to from a reply's quote: the whole row lit, fading.
    if (highlight_ > 0.0 && r.kind == MessageRow::Kind::Message && highlightId_ == r.message.clientMessageId)
        ctx->DrawFilledRectangle(Rect2Dd(rowRect.x, rowRect.y, rowRect.width, rowRect.height),
                                 Color(look.accent.r, look.accent.g, look.accent.b,
                                       static_cast<uint8_t>(std::clamp(highlight_, 0.0, 1.0) * 56.0)));
    if (choosing_ && r.kind == MessageRow::Kind::Message &&
        r.message.type != UltraIMMessageType::SystemEvent) {
        const bool chosen = chosen_.count(r.message.clientMessageId) > 0;
        if (chosen) ctx->DrawFilledRectangle(Rect2Dd(rowRect.x, rowRect.y, rowRect.width, rowRect.height),
                                             Color(look.accent.r, look.accent.g, look.accent.b, 28));
        // The box, centred in the gutter: filled with the accent and ticked
        // when chosen, an outline when not.
        const double side = kChooseBox;
        const Rect2Dd box(rowRect.x + (kChooseGutter - side) / 2.0, rowRect.y + (rowRect.height - side) / 2.0,
                          side, side);
        if (chosen) {
            ctx->DrawFilledRectangle(box, look.accent, 0.0f, Colors::Transparent, 4.0f);
            DrawTickMark(ctx, Point2Dd(box.x + side / 2.0, box.y + side / 2.0), side * 0.8, Colors::White);
        } else {
            ctx->DrawFilledRectangle(box, look.panel, 1.5f, look.lineStrong, 4.0f);
        }
    }
    if (r.kind == MessageRow::Kind::DateSeparator) {
        // Floating at the top of the list now: painted there, over the rows.
        if (row != floatingDate_) PaintDate(ctx, r.dateLabel, cell, false);
        return;
    }

    const UltraIMMessage& m = r.message;
    if (IsNotice(m)) {
        ctx->SetFontSize(kMetaFont + 0.5f);
        ctx->SetFontWeight(FontWeight::Normal);
        ctx->SetTextWrap(TextWrap::WrapWordChar);
        const int room = BubbleMaxWidth() - 2 * kNoticePadH;
        const Size2Di words = ctx->GetTextDimensions(m.text, Size2Di(room, 0));
        MeasuredAs(r, false, words.height + 2 * (kRowPadV + kNoticePadV));
        const Rect2Dd pill(cell.x + (cell.width - words.width) / 2.0 - kNoticePadH, cell.y + kRowPadV,
                           words.width + 2 * kNoticePadH, words.height + 2 * kNoticePadV);
        ctx->DrawFilledRectangle(pill, look.well, 0.0f, Colors::Transparent, 10.0f);
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Top);
        ctx->SetTextPaint(look.inkMuted);
        // In the width it was measured in, so its lines break the same way.
        ctx->DrawTextInRect(m.text, Rect2Dd(cell.x + (cell.width - room) / 2.0, pill.y + kNoticePadV, room,
                                            words.height + kNoticePadV));
        return;
    }
    const bool showSender = messages->IsGroup() && !m.isOwn;
    // A location: its map where a picture would be, its name for the text
    MapPlace place;
    const bool location = LocationOf(m, place);
    // In a group, the sender's avatar sits left of their bubble.
    const int inset = showSender ? kSenderAvatarInset : 0;
    const std::string raw = location ? place.name : MessageText(m);
    // A message's own words (not a file's name, a voice message's line or
    // a place's name): drawn through a layout of their own, below.
    const bool words = !location && (m.type == UltraIMMessageType::Text || m.type == UltraIMMessageType::Image ||
                                     m.type == UltraIMMessageType::Video);
    // Written in Markdown: shown formatted, without their marks.
    const std::shared_ptr<const MarkdownText> md = words ? FormattedOf(m.clientMessageId, raw) : nullptr;
    const std::string text = md ? md->text : raw;
    const bool picture = location || HasPicture(m);
    const Size2Di pictureSize =
        location ? Size2Di(std::min(kMapCardWidth, BubbleMaxWidth() - 2 * kBubblePadH - inset), kMapCardHeight)
                 : picture ? PictureSize(m, showSender) : Size2Di(0, 0);
    // Sound - a voice message or a song sent as a file - has a play mark
    // left of its words, and a song a note before its name.
    const bool voice = IsAudioMessage(m);
    const bool song = voice && m.type == UltraIMMessageType::File;
    const int noteWidth = song ? 16 : 0;
    const int textInset = voice ? kVoiceInset + noteWidth : 0;
    const auto* listModel = dynamic_cast<const MessageListModel*>(model);
    const MessageListModel::Transfer* transfer = listModel ? listModel->TransferOf(m.clientMessageId) : nullptr;
    const int transferHeight = transfer && transfer->total > 0 ? kTransferHeight : 0;
    const int maxText = BubbleMaxWidth() - 2 * kBubblePadH - inset - textInset;
    const bool quoted = !m.replyTo.messageId.empty();

    // A sticker with no picture to show (an animated emoji whose preview has
    // not come, or has none that can be drawn) is its emoji, large.
    const float bodyFont = m.type == UltraIMMessageType::Sticker && !picture ? kStickerEmojiFont : kBodyFont;
    // Measured as it is drawn - in the body's own weight, a file's name too.
    ctx->SetFontSize(bodyFont);
    ctx->SetFontWeight(FontWeight::Normal);
    ctx->SetTextWrap(TextWrap::WrapWordChar);
    Size2Di textSize(0, 0);
    if (md && !text.empty()) {
        // Formatted: measured as the layout it is drawn with, again only
        // when the width or the font changes.
        Formatted& f = formatted_[m.clientMessageId];
        FontStyle font = ctx->GetFontStyle();
        const std::string fontKey = font.ToFontDesc();
        if (f.width != maxText || f.font != fontKey) {
            // The colours do not change the size.
            const std::shared_ptr<ITextLayout> layout =
                FormattedLayout(ctx, *md, font, maxText, look.inkMuted, look.well);
            const Size2Dd size = layout->GetLayoutSize();
            f.size = Size2Di(static_cast<int>(std::ceil(size.width)), static_cast<int>(std::ceil(size.height)));
            f.width = maxText;
            f.font = fontKey;
        }
        textSize = f.size;
    } else if (!text.empty()) {
        textSize = ctx->GetTextDimensions(text, Size2Di(maxText, 0));
    }
    // Too tall for the chat: cut, with the line that opens it whole under it.
    const bool cut = words && textSize.height > kWordsCap;
    if (cut) textSize.height = kWordsCap;
    const int moreHeight = cut ? kMoreHeight : 0;
    const std::string moreWords = cut ? Tr("Show the whole message") : std::string();
    int moreWidth = 0;
    if (cut) {
        ctx->SetFontSize(kMoreFont);
        ctx->SetFontWeight(FontWeight::Bold);
        moreWidth = kMoreIcon + kMoreGap + ctx->GetTextLineWidth(moreWords);
        ctx->SetFontSize(bodyFont);
        ctx->SetFontWeight(FontWeight::Normal);
    }
    // Its translation, when it has one: under the words.
    const MessageTranslation* translation = translationOf ? translationOf(m) : nullptr;
    Size2Di translationSize(0, 0);
    int translationHeight = 0;
    bool translationCut = false;
    if (translation) {
        ctx->SetFontSize(kMetaFont);
        const int captionWidth = ctx->GetTextLineWidth(translation->caption);
        ctx->SetFontSize(kBodyFont);
        if (!translation->text.empty()) translationSize = ctx->GetTextDimensions(translation->text, Size2Di(maxText, 0));
        translationCut = translationSize.height > kWordsCap;
        if (translationCut) translationSize.height = kWordsCap;
        translationHeight = 2 * kTranslationLine + 1 + kTranslationCaption + translationSize.height;
        translationSize.width = std::min(maxText, std::max(translationSize.width, captionWidth));
        ctx->SetFontSize(bodyFont);
    }
    // The time, then for our own message its state: a word, or ticks drawn
    // after the time.
    const bool failed = m.isOwn && m.deliveryStatus == UltraIMDeliveryStatus::Failed;
    const std::string meta = (m.isEdited ? Tr("edited") + "  " : std::string()) + FormatTime(m.timestampMs) +
                             (m.isOwn ? std::string("  ") + TickText(m.deliveryStatus) : "") +
                             (failed ? StatusWords(m.deliveryStatus) : std::string());
    const int ticks = m.isOwn ? TickCount(m.deliveryStatus) : 0;
    const int ticksWidth = ticks ? TicksWidth(ticks, kTickHeight) + kTicksGap : 0;
    ctx->SetFontSize(kMetaFont);
    const int metaWidth = ctx->GetTextLineWidth(meta) + ticksWidth;
    int senderWidth = 0;
    if (showSender) {
        ctx->SetFontSize(kSenderFont);
        ctx->SetFontWeight(FontWeight::Bold);
        senderWidth = ctx->GetTextLineWidth(m.senderName);
    }
    // A reply's quote: the name and the first words, as wide as they need
    // up to the bubble's width.
    // Shown here itself: its words as they are now, and its picture.
    const UltraIMMessage* original = quoted ? messages->QuotedMessage(m) : nullptr;
    const bool quoteTile = original && QuoteHasTile(*original);
    std::string quoteName, quoteText;
    int quoteWidth = 0;
    if (quoted) {
        quoteName = !m.replyTo.senderName.empty() ? m.replyTo.senderName
                    : original && original->isOwn ? Tr("You")
                                                  : Tr("Reply");
        quoteText = original                         ? OneLine(MessageGist(*original), kQuoteWords)
                    : m.replyTo.textSnippet.empty() ? Tr("A message not shown here")
                                                    : OneLine(m.replyTo.textSnippet, kQuoteWords);
        ctx->SetFontSize(kQuoteFont);
        ctx->SetFontWeight(FontWeight::Bold);
        quoteWidth = ctx->GetTextLineWidth(quoteName);
        ctx->SetFontWeight(FontWeight::Normal);
        quoteWidth = std::max(quoteWidth, ctx->GetTextLineWidth(quoteText)) + kQuoteBar + kQuoteEnd + 1 +
                     (quoteTile ? kQuoteTile + kQuoteTileGap : 0);
    }
    const int voiceHeight = voice ? 2 * static_cast<int>(kVoiceMarkRadius) : 0;
    // Reactions: each pill's words and width, laid out in rows as wide as
    // the bubble can be; the widest row widens the bubble as far as it may.
    struct ReactionPill {
        std::string emoji;      // as the message names it
        std::string words;
        bool own = false;
        int width = 0;
        int rowIndex = 0;
        int x = 0;              // from the content's left edge
    };
    std::vector<ReactionPill> pills;
    int reactionRows = 0;
    int reactionsWidth = 0;
    if (!m.reactions.empty()) {
        ctx->SetFontSize(kReactionFont);
        ctx->SetFontWeight(FontWeight::Normal);
        const int room = maxText + textInset;
        int x = 0;
        reactionRows = 1;
        for (const auto& [emoji, count] : m.reactions) {
            ReactionPill pill;
            pill.emoji = emoji;
            pill.words = ColourEmoji(emoji) + " " + UltraLocalisation::FormatInteger(count);
            pill.own = std::find(m.ownReactions.begin(), m.ownReactions.end(), emoji) != m.ownReactions.end();
            pill.width = ctx->GetTextLineWidth(pill.words) + 2 * kReactionPadH;
            if (x > 0 && x + pill.width > room) {
                ++reactionRows;
                x = 0;
            }
            pill.rowIndex = reactionRows - 1;
            pill.x = x;
            x += pill.width + kReactionGap;
            reactionsWidth = std::max(reactionsWidth, x - kReactionGap);
            pills.push_back(pill);
        }
    }
    const int reactionsHeight =
        reactionRows ? kReactionTop + reactionRows * kReactionHeight + (reactionRows - 1) * kReactionGap : 0;
    const int contentWidth = std::min(maxText + textInset,
                                      std::max({textSize.width + textInset, moreWidth + textInset, translationSize.width,
                                                metaWidth, senderWidth, pictureSize.width,
                                                std::min(quoteWidth, maxText + textInset), reactionsWidth}));
    // A file on its way gets room for its bar and its words.
    const int bubbleWidth = std::max(transferHeight ? 220 : kBubbleMinWidth, contentWidth + 2 * kBubblePadH);
    // The width words are laid out in: all there is, as nothing shows where
    // it ends - but words written from right to left start there, so for them
    // it is the bubble's own (and a pixel, for what measuring rounded off).
    const auto wordsRoom = [&](const std::string& shown, int inset) {
        return UCRichDocumentEditor::ContainsRightToLeft(shown) ? std::min(maxText, contentWidth - inset + 1) : maxText;
    };
    const int pictureHeight = picture ? pictureSize.height + (text.empty() ? 0 : kPictureGap) : 0;
    const int quoteHeight = quoted ? kQuoteHeight + kQuoteGap : 0;
    const int bodyHeight = std::max(textSize.height + moreHeight, voiceHeight);
    const int bubbleHeight = 2 * kBubblePadV + quoteHeight + pictureHeight + bodyHeight + translationHeight +
                             reactionsHeight + transferHeight + kMetaHeight + (showSender ? kSenderHeight : 0);
    const int rowHeight = bubbleHeight + 2 * kRowPadV;

    MeasuredAs(r, showSender, rowHeight);

    const double left = m.isOwn ? cell.x + cell.width - kRowPadH - bubbleWidth : cell.x + kRowPadH + inset;
    const Rect2Dd bubble(left, cell.y + kRowPadV, bubbleWidth, bubbleHeight);
    bubble_[m.clientMessageId] = Rect2Di(static_cast<int>(bubble.x - rowRect.x), static_cast<int>(bubble.y - cell.y),
                                         bubbleWidth, bubbleHeight);
    // Ours on the accent's tint with no border; theirs on the panel with a
    // hairline, so both sit on the ground without a frame around them.
    if (m.isOwn) ctx->DrawFilledRectangle(bubble, look.bubbleOwn, 0.0f, Colors::Transparent, kBubbleRadius);
    else ctx->DrawFilledRectangle(bubble, look.bubbleOther, 1.0f, look.bubbleOtherLine, kBubbleRadius);
    if (showSender) {
        // The avatar at the bubble's foot, as the messengers do.
        const Point2Dd centre(cell.x + kRowPadH + kSenderAvatarRadius,
                              bubble.y + bubble.height - kSenderAvatarRadius);
        // Their picture as it is now, when the window knows it: the file a
        // kept message names is gone once they changed their picture.
        std::string picture = messages->senderPicture ? messages->senderPicture(m) : std::string();
        if (picture.empty()) picture = m.senderAvatarPath;
        PaintAvatar(ctx, centre, kSenderAvatarRadius, m.senderName, m.senderId.empty() ? m.senderName : m.senderId,
                    false, picture, look);
    }

    double y = bubble.y + kBubblePadV;
    const double x = bubble.x + kBubblePadH;
    ctx->SetTextAlignment(TextAlignment::Left);
    ctx->SetTextVerticalAlignment(VerticalAlignment::Top);
    if (showSender) {
        ctx->SetFontSize(kSenderFont);
        ctx->SetFontWeight(FontWeight::Bold);
        ctx->SetTextWrap(TextWrap::WrapNone);
        ctx->SetTextPaint(AvatarColor(m.senderId.empty() ? m.senderName : m.senderId, look));
        ctx->DrawTextInRect(m.senderName, Rect2Dd(x, y, contentWidth, kSenderHeight));
        y += kSenderHeight;
    }
    quote_.erase(m.clientMessageId);
    quotePicture_.erase(m.clientMessageId);
    pills_.erase(m.clientMessageId);
    if (quoted) {
        // On a shade of the bubble, a bar in the sender's colour.
        const Rect2Dd box(x, y, contentWidth, kQuoteHeight);
        const Color shade = m.isOwn ? Color(0, 0, 0, 22) : look.well;
        ctx->DrawFilledRectangle(box, shade, 0.0f, Colors::Transparent, 6.0f);
        const Color bar = m.replyTo.senderId.empty() ? look.accent : AvatarColor(m.replyTo.senderId, look);
        ctx->DrawFilledRectangle(Rect2Dd(box.x, box.y, 3, box.height), bar, 0.0f, Colors::Transparent, 1.5f);
        const Rect2Di place(static_cast<int>(box.x - rowRect.x), static_cast<int>(box.y - cell.y),
                            static_cast<int>(box.width), kQuoteHeight);
        quote_[m.clientMessageId] = place;
        double wordsX = box.x + kQuoteBar;
        if (quoteTile) {
            const int inside = (kQuoteHeight - kQuoteTile) / 2;
            const Rect2Dd tile(wordsX, box.y + inside, kQuoteTile, kQuoteTile);
            PaintQuoteTile(ctx, *original, tile, m.isOwn ? look.bubbleOwnInk : look.ink);
            // A picture that is here, a video or a file opens by a click on it;
            // sound and a place are gone to, as the rest of the quote is.
            const bool opens = original->type == UltraIMMessageType::Video ||
                               (original->type == UltraIMMessageType::File && !IsAudioMessage(*original)) ||
                               !MessagePicture(*original).empty();
            if (opens)
                quotePicture_[m.clientMessageId] = Rect2Di(place.x + kQuoteBar, place.y + inside, kQuoteTile, kQuoteTile);
            wordsX += kQuoteTile + kQuoteTileGap;
        }
        const double wordsWidth = std::max(0.0, box.x + box.width - kQuoteEnd - wordsX);
        ctx->SetTextWrap(TextWrap::WrapNone);
        ctx->SetTextAlignment(TextAlignment::Left);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->SetFontSize(kQuoteFont);
        ctx->SetFontWeight(FontWeight::Bold);
        ctx->SetTextPaint(bar);
        ctx->DrawTextInRect(quoteName, Rect2Dd(wordsX, box.y + 4, wordsWidth, box.height / 2.0 - 3));
        ctx->SetFontWeight(FontWeight::Normal);
        ctx->SetTextPaint(m.isOwn ? look.bubbleOwnInk : look.inkMuted);
        ctx->DrawTextInRect(quoteText, Rect2Dd(wordsX, box.y + box.height / 2.0, wordsWidth, box.height / 2.0 - 4));
        y += quoteHeight;
    }
    media_.erase(m.clientMessageId);
    if (picture) {
        // The photo, the sticker, or the video's preview under a play mark;
        // a box that says so while the picture is still on its way.
        const Rect2Dd box(x, y, pictureSize.width, pictureSize.height);
        if (location) {
            // The map around the place, its pin, OpenStreetMap's credit;
            // tiles still on their way are grey until they come
            const GeoPoint at{place.latitude, place.longitude};
            DrawMap(ctx, box, at, place.zoom, &at, true);
            ctx->DrawFilledRectangle(box, Colors::Transparent, 1.0f, m.isOwn ? Color(0, 0, 0, 40) : look.line, 0.0f);
        }
        // A Lottie sticker plays; the list repaints while one is in sight.
        const std::string& lottie = location ? std::string() : LottiePath(m);
        bool painted = false;
        if (!lottie.empty() && PaintLottie(ctx, lottie, box)) {
            painted = true;
            animating_ = true;
        }
        if (!painted) painted = location || PaintPicture(ctx, PicturePath(m), box, kPictureRadius);
        if (!painted) {
            ctx->DrawFilledRectangle(box, look.well, 0.0f, Colors::Transparent, kPictureRadius);
            std::string waiting;
            if (m.deliveryStatus == UltraIMDeliveryStatus::Sending) waiting = Tr("Sending\xE2\x80\xA6");
            else if (m.deliveryStatus == UltraIMDeliveryStatus::Failed) waiting = Tr("Not sent");
            else if (m.type != UltraIMMessageType::Video) waiting = Tr("Fetching the picture\xE2\x80\xA6");
            // (a video without its preview picture: the play mark says enough)
            ctx->SetFontSize(kMetaFont + 0.5f);
            ctx->SetFontWeight(FontWeight::Normal);
            ctx->SetTextWrap(TextWrap::WrapNone);
            ctx->SetTextAlignment(TextAlignment::Center);
            ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
            ctx->SetTextPaint(look.inkMuted);
            ctx->DrawTextInRect(waiting, box);
        }
        if (m.type == UltraIMMessageType::Video) {
            PaintPlayMark(ctx, Point2Dd(box.x + box.width / 2.0, box.y + box.height / 2.0), kPlayMarkRadius);
            // Its length, bottom left, on a dark pill; "fetching" while the
            // video itself is on its way.
            const std::string badge = m.attachment.durationSeconds > 0 ? FormatDuration(m.attachment.durationSeconds) : "";
            if (!badge.empty()) {
                // A tick after the length once the video is here to play.
                const bool here = m.attachment.isDownloaded;
                const int tickWidth = here ? TicksWidth(1, kMetaHeight) + kTicksGap : 0;
                ctx->SetFontSize(kMetaFont);
                ctx->SetFontWeight(FontWeight::Bold);
                ctx->SetTextWrap(TextWrap::WrapNone);
                const int badgeWidth = ctx->GetTextLineWidth(badge) + tickWidth + 12;
                const Rect2Dd pill(box.x + 8, box.y + box.height - 8 - 18, badgeWidth, 18);
                ctx->DrawFilledRectangle(pill, Color(0, 0, 0, 150), 0.0f, Colors::Transparent, 9.0f);
                ctx->SetTextAlignment(TextAlignment::Left);
                ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
                ctx->SetTextPaint(kBadgeInk);
                ctx->DrawTextInRect(badge, Rect2Dd(pill.x + 6, pill.y, pill.width - 12 - tickWidth, pill.height));
                if (here)
                    PaintTicks(ctx, Rect2Dd(pill.x + 6, pill.y + (pill.height - kMetaHeight) / 2.0, pill.width - 12,
                                            kMetaHeight), 1, kBadgeInk);
            }
        }
        media_[m.clientMessageId] = Rect2Di(static_cast<int>(box.x - rowRect.x), static_cast<int>(box.y - cell.y),
                                            pictureSize.width, pictureSize.height);
        y += pictureHeight;
    }
    if (m.type == UltraIMMessageType::File || voice) {
        // The whole bubble opens the file, its picture included.
        media_[m.clientMessageId] = Rect2Di(static_cast<int>(bubble.x - rowRect.x), static_cast<int>(bubble.y - cell.y),
                                            bubbleWidth, bubbleHeight);
    }
    if (voice) {
        const Point2Dd centre(x + kVoiceMarkRadius, y + bodyHeight / 2.0);
        if (playing_ == m.clientMessageId) PaintPauseMark(ctx, centre, kVoiceMarkRadius);
        else PaintPlayMark(ctx, centre, kVoiceMarkRadius);
        if (song)
            PaintNote(ctx, Rect2Dd(x + kVoiceInset - 2, y + (bodyHeight - 16) / 2.0, 14, 16),
                      m.isOwn ? look.bubbleOwnInk : look.ink);
    }
    if (!text.empty()) {
        ctx->SetFontSize(bodyFont);
        ctx->SetFontWeight(FontWeight::Normal);
        ctx->SetTextWrap(TextWrap::WrapWordChar);
        ctx->SetTextAlignment(TextAlignment::Left);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Top);
        ctx->SetTextPaint(m.isOwn ? look.bubbleOwnInk : look.ink);
        // A line's worth of slack below: in a rectangle exactly as tall as
        // the measured text, a rounding difference between measuring and
        // drawing made the renderer give up on the second line and end the
        // first with an ellipsis - every wrapped message, on a phone nearly
        // all of them. The text is top-aligned, so the slack draws nothing.
        // Cut words get no slack: the renderer ends them with "..." where
        // the rectangle ends.
        const Rect2Dd textRect(x + textInset, y + (bodyHeight - moreHeight - textSize.height) / 2.0,
                               wordsRoom(text, textInset),
                               cut ? textSize.height : textSize.height + bodyFont);
        // A message's own words: through a layout of their own, laid out as
        // DrawTextInRect lays them out (formatted, when they are Markdown),
        // with the links in the accent and underlined and the selected part
        // on a tint - kept for TextIndexAt and LinkAt.
        if (words) {
            const bool selected = selectedId_ == m.clientMessageId && selectedBegin_ < selectedEnd_;
            const Color bubbleFill = m.isOwn ? look.bubbleOwn : look.bubbleOther;
            // Half the accent over the bubble: a tint either bubble shows.
            const Color tint(static_cast<uint8_t>((look.accent.r + bubbleFill.r) / 2),
                             static_cast<uint8_t>((look.accent.g + bubbleFill.g) / 2),
                             static_cast<uint8_t>((look.accent.b + bubbleFill.b) / 2), 255);
            // Formatted words: the muted ink, a code's shade and a quote's
            // bar, each a mix of the ink and the bubble.
            const Color ink = m.isOwn ? look.bubbleOwnInk : look.ink;
            const Color muted = MixInk(bubbleFill, ink, 0.62);
            const Color shade = MixInk(bubbleFill, ink, 0.09);
            const Color bar = MixInk(bubbleFill, look.accent, 0.7);
            FontStyle font = ctx->GetFontStyle();
            const Size2Di box(static_cast<int>(textRect.width), static_cast<int>(textRect.height));
            const std::string key = text + '\x1f' + std::to_string(box.width) + 'x' + std::to_string(box.height) +
                                    '\x1f' + font.ToFontDesc() + '\x1f' + std::to_string(look.accent.ToARGB()) + '/' +
                                    std::to_string(tint.ToARGB()) + '/' + std::to_string(ink.ToARGB()) + '\x1f' +
                                    (selected ? std::to_string(selectedBegin_) + '-' + std::to_string(selectedEnd_)
                                              : std::string());
            PaintedText& painted = texts_[m.clientMessageId];
            painted.serial = ++paintSerial_;
            if (!painted.layout || painted.key != key) {
                std::shared_ptr<ITextLayout> layout;
                if (md) {
                    layout = FormattedLayout(ctx, *md, font, box.width, muted, shade);
                } else {
                    layout = ctx->CreateTextLayout(text, false);
                    layout->SetFontStyle(font);
                    layout->SetAlignment(TextAlignment::Left);
                    layout->SetWrap(TextWrap::WrapWordChar);
                    layout->SetVerticalAlignment(VerticalAlignment::Top);
                    layout->SetExplicitWidth(box.width);
                }
                layout->SetExplicitHeight(box.height);
                layout->SetEllipsize(EllipsizeMode::EllipsizeEnd);
                painted.links = md ? md->links : FindLinks(text);
                for (const TextLink& link : painted.links) {
                    auto ink = TextAttributeFactory::CreateForeground(look.accent);
                    ink->SetRange(static_cast<int>(link.begin), static_cast<int>(link.end));
                    layout->InsertAttribute(std::move(ink));
                    auto underline = TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle);
                    underline->SetRange(static_cast<int>(link.begin), static_cast<int>(link.end));
                    layout->InsertAttribute(std::move(underline));
                }
                if (selected) {
                    auto fill = TextAttributeFactory::CreateBackground(tint);
                    fill->SetRange(selectedBegin_, selectedEnd_);
                    layout->InsertAttribute(std::move(fill));
                }
                painted.layout = std::move(layout);
                painted.key = key;
            }
            painted.box = Rect2Di(static_cast<int>(textRect.x - rowRect.x), static_cast<int>(textRect.y - cell.y),
                                  textSize.width, textSize.height);
            if (md)
                PaintMarkdownBlocks(ctx, *md, *painted.layout, textRect.TopLeft(), textSize.width, textSize.height, bar,
                                    shade);
            ctx->DrawTextLayout(*painted.layout, textRect.TopLeft());
            if (cut) {
                // Under the cut words, the line that opens them whole.
                const Rect2Dd line(textRect.x, textRect.y + textSize.height + 3, moreWidth, kMoreHeight - 6);
                UCImagePtr mark = UCImage::Get(IconPath("expand"));
                if (mark && mark->IsValid())
                    ctx->DrawMask(look.accent, *mark,
                                  Rect2Dd(line.x, line.y + (line.height - kMoreIcon) / 2.0, kMoreIcon, kMoreIcon),
                                  ImageFitMode::Contain);
                ctx->SetFontSize(kMoreFont);
                ctx->SetFontWeight(FontWeight::Bold);
                ctx->SetTextWrap(TextWrap::WrapNone);
                ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
                ctx->SetTextPaint(look.accent);
                ctx->DrawTextInRect(moreWords, Rect2Dd(line.x + kMoreIcon + kMoreGap, line.y,
                                                       line.width - kMoreIcon - kMoreGap, line.height));
                whole_[m.clientMessageId] = Rect2Di(static_cast<int>(line.x - rowRect.x),
                                                    static_cast<int>(line.y - cell.y), moreWidth,
                                                    static_cast<int>(line.height));
            } else {
                whole_.erase(m.clientMessageId);
            }
            // The words of the messages painted lately are kept; older ones
            // go, a long chat's worth of layouts not held for nothing.
            if (texts_.size() > 256) {
                for (auto it = texts_.begin(); it != texts_.end();) {
                    if (it->second.serial + 128 < paintSerial_) it = texts_.erase(it);
                    else ++it;
                }
            }
            if (formatted_.size() > 256) {
                for (auto it = formatted_.begin(); it != formatted_.end();) {
                    if (it->second.serial + 128 < paintSerial_) it = formatted_.erase(it);
                    else ++it;
                }
            }
        } else {
            ctx->DrawTextInRect(text, textRect);
        }
    }
    y += bodyHeight;

    if (translationCut) translationsCut_.insert(m.clientMessageId);
    else translationsCut_.erase(m.clientMessageId);
    if (translation) {
        const Color bubbleFill = m.isOwn ? look.bubbleOwn : look.bubbleOther;
        const Color ink = m.isOwn ? look.bubbleOwnInk : look.ink;
        ctx->DrawFilledRectangle(Rect2Dd(x, y + kTranslationLine, contentWidth, 1), MixInk(bubbleFill, ink, 0.18));
        double top = y + 2 * kTranslationLine + 1;
        ctx->SetFontWeight(FontWeight::Normal);
        ctx->SetTextAlignment(TextAlignment::Left);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Top);
        ctx->SetTextWrap(TextWrap::WrapNone);
        ctx->SetFontSize(kMetaFont);
        ctx->SetTextPaint(MixInk(bubbleFill, ink, 0.66));
        ctx->DrawTextInRect(translation->caption, Rect2Dd(x, top, contentWidth, kTranslationCaption));
        top += kTranslationCaption;
        if (!translation->text.empty()) {
            ctx->SetFontSize(kBodyFont);
            ctx->SetTextWrap(TextWrap::WrapWordChar);
            ctx->SetTextPaint(ink);
            // A line of slack below unless it is cut, as for the words above.
            ctx->DrawTextInRect(translation->text,
                                Rect2Dd(x, top, wordsRoom(translation->text, 0),
                                        translationCut ? translationSize.height : translationSize.height + kBodyFont));
        }
        y += translationHeight;
    }

    if (!pills.empty()) {
        // On a shade of the bubble, the emoji and its count; one we gave
        // on the accent.
        y += kReactionTop;
        const Color pillFill = m.isOwn ? Color(0, 0, 0, 22) : look.well;
        ctx->SetFontSize(kReactionFont);
        ctx->SetFontWeight(FontWeight::Normal);
        ctx->SetTextWrap(TextWrap::WrapNone);
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        auto& places = pills_[m.clientMessageId];
        for (const ReactionPill& pill : pills) {
            const Rect2Dd box(x + pill.x, y + pill.rowIndex * (kReactionHeight + kReactionGap), pill.width,
                              kReactionHeight);
            ctx->DrawFilledRectangle(box, pill.own ? look.accent : pillFill, 0.0f, Colors::Transparent,
                                     kReactionHeight / 2.0f);
            ctx->SetTextPaint(pill.own ? look.onAccent : m.isOwn ? look.bubbleOwnInk : look.ink);
            ctx->DrawTextInRect(pill.words, box);
            places.emplace_back(pill.emoji, Rect2Di(static_cast<int>(box.x - rowRect.x), static_cast<int>(box.y - cell.y),
                                                    static_cast<int>(box.width), static_cast<int>(box.height)));
        }
        y += reactionsHeight - kReactionTop;
    }

    if (transferHeight) {
        // The bar, and how far in words: "Sending 42 %" / "Receiving 42 %".
        const double fraction = std::clamp(static_cast<double>(transfer->done) / static_cast<double>(transfer->total), 0.0, 1.0);
        const int percent = static_cast<int>(fraction * 100.0);
        ctx->SetFontSize(kMetaFont);
        ctx->SetFontWeight(FontWeight::Normal);
        ctx->SetTextWrap(TextWrap::WrapNone);
        const std::string words = transfer->upload ? TrF("Sending {0} %", std::to_string(percent))
                                                   : TrF("Receiving {0} %", std::to_string(percent));
        const int wordsWidth = ctx->GetTextLineWidth(words) + 8;
        const double barWidth = std::max(20.0, bubble.width - 2 * kBubblePadH - wordsWidth);
        const Rect2Dd track(x, y + (kTransferHeight - kTransferBar) / 2.0, barWidth, kTransferBar);
        ctx->DrawFilledRectangle(track, m.isOwn ? Color(0, 0, 0, 30) : look.well, 0.0f, Colors::Transparent, 2.0f);
        if (fraction > 0)
            ctx->DrawFilledRectangle(Rect2Dd(track.x, track.y, std::max(4.0, track.width * fraction), track.height),
                                     look.accent, 0.0f, Colors::Transparent, 2.0f);
        ctx->SetTextAlignment(TextAlignment::Right);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->SetTextPaint(look.inkMuted);
        ctx->DrawTextInRect(words, Rect2Dd(x, y, bubble.width - 2 * kBubblePadH, kTransferHeight));
        y += kTransferHeight;
    }

    ctx->SetFontSize(kMetaFont);
    ctx->SetTextWrap(TextWrap::WrapNone);
    ctx->SetTextAlignment(TextAlignment::Right);
    ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
    Color metaColor = look.inkMuted;
    // Sent and delivered grey, read in a colour of its own.
    Color tickColor = metaColor;
    if (m.isOwn && m.deliveryStatus == UltraIMDeliveryStatus::Read) tickColor = look.readTicks;
    if (m.isOwn && m.deliveryStatus == UltraIMDeliveryStatus::Failed) metaColor = look.danger;
    ctx->SetTextPaint(metaColor);
    ctx->DrawTextInRect(meta, Rect2Dd(bubble.x, y, bubble.width - kBubblePadH - ticksWidth, kMetaHeight));
    if (ticks)
        PaintTicks(ctx, Rect2Dd(bubble.x, y + (kMetaHeight - kTickHeight) / 2.0, bubble.width - kBubblePadH, kTickHeight),
                   ticks, tickColor);
}

// ============================================================================
// THE MESSAGES' LIST VIEW
// ============================================================================

bool MessageListView::IsAtEnd() const {
    const ScrollMetrics m = GetScrollMetrics();
    return m.scrollOffset >= m.maxScroll - kEndSlack;
}

void MessageListView::ScrollToEnd() {
    const int rows = GetModel() ? GetModel()->GetRowCount() : 0;
    if (rows <= 0) return;
    // Not laid out yet: the list view keeps the last row to show once it has
    // its size.
    EnsureRowVisible(rows - 1);
    // Laid out: the very foot, which EnsureRowVisible does not reach when the
    // last row is taller than the view (it shows such a row's top).
    if (GetScrollMetrics().viewportHeight > 0) SetVerticalScrollOffset(std::numeric_limits<int>::max());
    RequestRedraw();
}

void MessageListView::ShowRow(int row) {
    if (!GetModel() || row < 0 || row >= GetModel()->GetRowCount()) return;
    const Rect2Di area = RowsArea();
    const Rect2Di cell = GetCellRect(row, 0);
    // Not laid out yet: the list view keeps the row to show once it has its size.
    if (area.height <= 0 || cell.height <= 0) {
        EnsureRowVisible(row);
        return;
    }
    if (cell.y >= area.y && cell.y + cell.height <= area.y + area.height) return;
    const int top = GetScrollMetrics().scrollOffset + cell.y - area.y;
    SetVerticalScrollOffset(std::max(0, top - std::max(0, (area.height - cell.height) / 2)));
    RequestRedraw();
}

void MessageListView::FlashMessage(const std::string& clientId) {
    StopMessageFlash();
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app || !bubbles_ || clientId.empty()) return;
    litMessage_ = clientId;
    litStart_ = std::chrono::steady_clock::now();
    bubbles_->SetHighlight(clientId, 1.0);
    litTimer_ = app->StartTimer(30, true, [this](TimerId) {
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - litStart_).count();
        if (ms >= kLitMs + kLitFadeMs) StopMessageFlash();
        else if (ms > kLitMs) bubbles_->SetHighlight(litMessage_, 1.0 - (ms - kLitMs) / kLitFadeMs);
        else return;            // still full: nothing new to paint
        RequestRedraw();
    });
    RequestRedraw();
}

void MessageListView::StopMessageFlash() {
    litMessage_.clear();
    if (bubbles_) bubbles_->SetHighlight(std::string(), 0.0);
    if (litTimer_ == InvalidTimerId) return;
    if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(litTimer_);
    litTimer_ = InvalidTimerId;
}

void MessageListView::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
    UltraCanvasListView::Arrange(finalRect, ctx);
    const int height = GetScrollMetrics().viewportHeight;
    if (height == laidOutHeight_) return;
    laidOutHeight_ = height;
    if (onHeightChanged && height > 0) onHeightChanged();
}

void MessageListView::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    // Worked out before the rows are painted: the date's own line, half
    // scrolled out, is not painted under the floating one.
    const FloatingDate date = bubbles_ ? DateAtTop() : FloatingDate();
    if (bubbles_) bubbles_->SetFloatingDate(date.row);
    UltraCanvasListView::Render(ctx, dirtyRect);
    // Over the rows, in the clip the list left for them; the bar over the date.
    if (date.row >= 0) bubbles_->PaintFloatingDate(ctx, GetModel(), date.row, date.rect);
    PaintActionBar(ctx);
    // A sticker playing in sight: paint again when its next frame is due.
    if (bubbles_ && bubbles_->TakeAnimating() && repaintTimer_ == InvalidTimerId) {
        if (auto* app = UltraCanvasApplication::GetInstance()) {
            repaintTimer_ = app->StartTimer(static_cast<unsigned int>(LottieFrameIntervalMs()), false,
                                            [this](TimerId) {
                                                repaintTimer_ = InvalidTimerId;
                                                RequestRedraw();
                                            });
        }
    }
    const int offset = GetVerticalScrollOffset();
    if (offset == reportedOffset_ || !onScrolled) return;
    reportedOffset_ = offset;
    // Told after the paint, not inside it: the handler shows and hides
    // elements. Asked again then, so a relayout that came in between counts.
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
    app->PostToUIThread([self]() {
        const std::shared_ptr<UltraCanvasUIElement> element = self.lock();
        if (!element) return;
        auto* list = static_cast<MessageListView*>(element.get());
        if (list->onScrolled) list->onScrolled(list->IsAtEnd());
    });
}

MessageListView::FloatingDate MessageListView::DateAtTop() const {
    FloatingDate date;
    const auto* messages = dynamic_cast<const MessageListModel*>(GetModel());
    if (!messages) return date;
    const Rect2Di area = RowsArea();
    const int top = RowAt(area.y);
    const int row = messages->DateRowOf(top);
    if (row < 0) return date;
    Rect2Di line = GetCellRect(row, 0);
    if (line.y >= area.y) return date;      // in sight, at its own place
    line.y = area.y;
    // The next day's line reaching up to it pushes it out.
    for (int next = top + 1; next < messages->GetRowCount(); ++next) {
        const int nextTop = GetCellRect(next, 0).y;
        if (nextTop >= area.y + line.height) break;
        if (messages->Rows()[static_cast<size_t>(next)].kind != MessageRow::Kind::DateSeparator) continue;
        line.y = nextTop - line.height;
        break;
    }
    date.row = row;
    date.rect = line;
    return date;
}

// ---- the hover action bar ----------------------------------------------------

namespace {

std::string ActionWords(MessageAction action) {
    switch (action) {
        case MessageAction::Reply:  return Tr("Reply");
        case MessageAction::Edit:   return Tr("Edit");
        case MessageAction::Copy:   return Tr("Copy text");
        case MessageAction::Delete: return Tr("Delete");
        case MessageAction::Download: return Tr("Download the file");
        case MessageAction::Forward: return TrC("message", "Forward");
        case MessageAction::React:  return Tr("React");
    }
    return std::string();
}

// Small vector glyphs, as UltraFiler's icon menu draws its own: no icon
// files, crisp at any scale.
void PaintActionGlyph(IRenderContext* ctx, MessageAction action, const Rect2Di& button, const Color& ink) {
    const double cx = button.x + button.width / 2.0;
    const double cy = button.y + button.height / 2.0;
    const double r = button.width * 0.24;
    ctx->SetStrokePaint(ink);
    ctx->SetStrokeWidth(1.5f);
    switch (action) {
        case MessageAction::Reply: {
            // An arrow pointing back to the left, its shaft bending down.
            const double tipX = cx - r * 1.2, tipY = cy - r * 0.3;
            ctx->DrawLine(Point2Dd(tipX, tipY), Point2Dd(tipX + r * 0.7, tipY - r * 0.7));
            ctx->DrawLine(Point2Dd(tipX, tipY), Point2Dd(tipX + r * 0.7, tipY + r * 0.7));
            const double bend = r * 0.9;
            const Point2Dd centre(cx + r * 0.3, tipY + bend);
            ctx->DrawLine(Point2Dd(tipX, tipY), Point2Dd(centre.x, tipY));
            Point2Dd last(centre.x, tipY);
            for (int i = 1; i <= 8; ++i) {
                const double t = 3.14159265358979 / 2.0 * i / 8.0;
                const Point2Dd p(centre.x + bend * std::sin(t), centre.y - bend * std::cos(t));
                ctx->DrawLine(last, p);
                last = p;
            }
            break;
        }
        case MessageAction::Edit: {
            // A pencil, slanted: its body, its tip and the end cap.
            const Point2Dd a(cx - r * 1.0, cy + r * 1.0);   // the tip
            const Point2Dd b(cx + r * 0.8, cy - r * 0.8);   // the cap's middle
            const double w = r * 0.35;                      // half the body's width, across
            const Point2Dd n(w * 0.7071, w * 0.7071);       // across the body
            const Point2Dd neck1(a.x + r * 0.45 + n.x, a.y - r * 0.45 + n.y);
            const Point2Dd neck2(a.x + r * 0.45 - n.x, a.y - r * 0.45 - n.y);
            ctx->DrawLine(a, neck1);
            ctx->DrawLine(a, neck2);
            ctx->DrawLine(neck1, Point2Dd(b.x + n.x, b.y + n.y));
            ctx->DrawLine(neck2, Point2Dd(b.x - n.x, b.y - n.y));
            ctx->DrawLine(Point2Dd(b.x + n.x, b.y + n.y), Point2Dd(b.x - n.x, b.y - n.y));
            break;
        }
        case MessageAction::React: {
            // A smiling face: its outline, the eyes and the mouth.
            const double face = r * 1.2;
            ctx->DrawCircle(Point2Dd(cx, cy), face);
            for (double side : {-1.0, 1.0})
                ctx->DrawLine(Point2Dd(cx + side * face * 0.36, cy - face * 0.36),
                              Point2Dd(cx + side * face * 0.36, cy - face * 0.12));
            Point2Dd last(cx - face * 0.5, cy + face * 0.2);
            for (int i = 1; i <= 8; ++i) {
                const double t = 3.14159265358979 * i / 8.0;
                const Point2Dd p(cx - face * 0.5 * std::cos(t), cy + face * 0.2 + face * 0.38 * std::sin(t));
                ctx->DrawLine(last, p);
                last = p;
            }
            break;
        }
        case MessageAction::Copy:
            // Two overlapping sheets.
            ctx->DrawRectangle(Rect2Dd(cx - r, cy - r * 1.2, r * 1.4, r * 1.7));
            ctx->DrawRectangle(Rect2Dd(cx - r * 0.4, cy - r * 0.5, r * 1.4, r * 1.7));
            break;
        case MessageAction::Delete:
            // A bin: its body, lid and handle.
            ctx->DrawRectangle(Rect2Dd(cx - r * 0.8, cy - r * 0.5, r * 1.6, r * 1.6));
            ctx->DrawLine(Point2Dd(cx - r * 1.1, cy - r * 0.5), Point2Dd(cx + r * 1.1, cy - r * 0.5));
            ctx->DrawLine(Point2Dd(cx - r * 0.35, cy - r * 0.5), Point2Dd(cx - r * 0.35, cy - r * 0.95));
            ctx->DrawLine(Point2Dd(cx - r * 0.35, cy - r * 0.95), Point2Dd(cx + r * 0.35, cy - r * 0.95));
            ctx->DrawLine(Point2Dd(cx + r * 0.35, cy - r * 0.95), Point2Dd(cx + r * 0.35, cy - r * 0.5));
            break;
        case MessageAction::Download:
            // An arrow down into an open tray.
            ctx->DrawLine(Point2Dd(cx, cy - r * 1.1), Point2Dd(cx, cy + r * 0.4));
            ctx->DrawLine(Point2Dd(cx - r * 0.6, cy - r * 0.2), Point2Dd(cx, cy + r * 0.4));
            ctx->DrawLine(Point2Dd(cx + r * 0.6, cy - r * 0.2), Point2Dd(cx, cy + r * 0.4));
            ctx->DrawLine(Point2Dd(cx - r * 1.1, cy + r * 0.5), Point2Dd(cx - r * 1.1, cy + r * 1.1));
            ctx->DrawLine(Point2Dd(cx - r * 1.1, cy + r * 1.1), Point2Dd(cx + r * 1.1, cy + r * 1.1));
            ctx->DrawLine(Point2Dd(cx + r * 1.1, cy + r * 1.1), Point2Dd(cx + r * 1.1, cy + r * 0.5));
            break;
        case MessageAction::Forward: {
            // Reply's arrow turned round: pointing on to the right, its shaft
            // bending down from the left.
            const double tipX = cx + r * 1.2, tipY = cy - r * 0.3;
            ctx->DrawLine(Point2Dd(tipX, tipY), Point2Dd(tipX - r * 0.7, tipY - r * 0.7));
            ctx->DrawLine(Point2Dd(tipX, tipY), Point2Dd(tipX - r * 0.7, tipY + r * 0.7));
            const double bend = r * 0.9;
            const Point2Dd centre(cx - r * 0.3, tipY + bend);
            ctx->DrawLine(Point2Dd(tipX, tipY), Point2Dd(centre.x, tipY));
            Point2Dd last(centre.x, tipY);
            for (int i = 1; i <= 8; ++i) {
                const double t = 3.14159265358979 / 2.0 * i / 8.0;
                const Point2Dd p(centre.x - bend * std::sin(t), centre.y - bend * std::cos(t));
                ctx->DrawLine(last, p);
                last = p;
            }
            break;
        }
    }
}

} // namespace

MessageListView::~MessageListView() {
    StopFlash();
    StopMessageFlash();
    if (repaintTimer_ != InvalidTimerId)
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(repaintTimer_);
}

void MessageListView::SetActionBarEnabled(bool enabled) {
    if (actionBar_ == enabled) return;
    actionBar_ = enabled;
    barRow_ = -1;
    barHits_.clear();
    RequestRedraw();
}

Rect2Di MessageListView::RowsArea() const {
    // No header: the rows start inside the border and the padding.
    const ScrollMetrics m = GetScrollMetrics();
    return Rect2Di(GetBorderLeftWidth() + GetPaddingLeft(), GetBorderTopWidth() + GetPaddingTop(), m.viewportWidth,
                   m.viewportHeight);
}

int MessageListView::RowAt(int y) const {
    const int count = GetModel() ? GetModel()->GetRowCount() : 0;
    const Rect2Di area = RowsArea();
    if (count <= 0 || y < area.y || y >= area.y + area.height) return -1;
    // The rows run down in order: the last one whose top is at or above y.
    int lo = 0, hi = count - 1, found = -1;
    while (lo <= hi) {
        const int mid = lo + (hi - lo) / 2;
        if (GetCellRect(mid, 0).y <= y) {
            found = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    if (found < 0) return -1;
    const Rect2Di cell = GetCellRect(found, 0);
    return y < cell.y + cell.height ? found : -1;
}

std::vector<MessageAction> MessageListView::BarActions(int row) const {
    static const MessageAction kOrder[] = {MessageAction::React,    MessageAction::Reply, MessageAction::Forward,
                                           MessageAction::Edit,     MessageAction::Copy,  MessageAction::Download,
                                           MessageAction::Delete};
    std::vector<MessageAction> actions;
    for (MessageAction a : kOrder) {
        const bool shown = actionShown ? actionShown(row, a)
                                       : a != MessageAction::Download && a != MessageAction::React;
        if (shown) actions.push_back(a);
    }
    return actions;
}

bool MessageListView::ActionBarRect(int row, Rect2Di& bar) const {
    Rect2Di bubble;
    if (!bubbles_ || !bubbles_->BubbleRect(GetModel(), row, bubble)) return false;
    const Rect2Di cell = GetCellRect(row, 0);
    if (cell.width <= 0) return false;
    const Rect2Di viewport = RowsArea();
    const int count = static_cast<int>(BarActions(row).size());
    if (count == 0) return false;
    const int width = count * kActionButton + (count - 1) * kActionGap + 2 * kActionPad;
    const int height = kActionButton + 2 * kActionPad;
    const int bubbleLeft = cell.x + bubble.x;
    const int bubbleRight = bubbleLeft + bubble.width;
    const int bubbleTop = cell.y + bubble.y;
    if (bubbleTop + bubble.height < viewport.y || bubbleTop > viewport.y + viewport.height) return false;
    // At the bubble's top right corner, standing on its edge from above -
    // over the edge and its padding only, never over the words or a link in
    // them; inside the rows, and never left of the bubble's own left edge.
    int x = bubbleRight - width - 8;
    x = std::max(x, bubbleLeft);
    x = std::min(x, viewport.x + viewport.width - width - 2);
    x = std::max(x, viewport.x + 2);
    const int top = viewport.y + 2;
    const int bottom = viewport.y + viewport.height - 2;
    int y = bubbleTop + kActionOverlap - height;
    // No room above it (the bubble at the top of the list): under its foot
    // instead, over the edge there. A bubble taller than the list has room
    // for neither: at the list's top, as near the corner as it gets.
    if (y < top) y = bubbleTop + bubble.height - kActionOverlap;
    if (y + height > bottom) y = top;
    bar = Rect2Di(x, y, width, height);
    return true;
}

void MessageListView::PaintActionBar(IRenderContext* ctx) {
    barHits_.clear();
    if (!actionBar_ || barRow_ < 0 || !GetModel() || barRow_ >= GetModel()->GetRowCount()) return;
    Rect2Di bar;
    if (!ActionBarRect(barRow_, bar)) return;
    const Look look = CurrentLook();
    // The bar: the panel with a hairline and a soft shadow under it.
    ctx->DrawFilledRectangle(Rect2Dd(bar.x + 1, bar.y + 2, bar.width, bar.height), Color(0, 0, 0, 28), 0.0f,
                             Colors::Transparent, 8.0f);
    ctx->DrawFilledRectangle(Rect2Dd(bar), look.panel, 1.0f, look.lineStrong, 8.0f);
    int x = bar.x + kActionPad;
    const int y = bar.y + kActionPad;
    for (MessageAction a : BarActions(barRow_)) {
        const Rect2Di button(x, y, kActionButton, kActionButton);
        const bool enabled = !actionEnabled || actionEnabled(barRow_, a);
        const int index = static_cast<int>(a);
        double phase = -1.0;
        if (flashRow_ == barRow_ && flashAction_ == index) {
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() -
                                                                        flashStart_).count();
            if (ms < kActionFlashMs) phase = ms / kActionFlashMs;
        }
        if (phase >= 0.0) {
            // Done: the accent with a check mark that pops in, then back.
            ctx->DrawFilledRectangle(Rect2Dd(button), look.accent, 0.0f, Colors::Transparent, 5.0f);
            const double pop = 1.0 + 0.3 * std::sin(3.14159265358979 * std::min(1.0, phase / 0.3));
            const double cx = button.x + button.width / 2.0, cy = button.y + button.height / 2.0;
            const double r = button.width * 0.24 * pop;
            ctx->SetStrokePaint(look.onAccent);
            ctx->SetStrokeWidth(1.8f);
            ctx->DrawLine(Point2Dd(cx - r, cy), Point2Dd(cx - r * 0.3, cy + r * 0.7));
            ctx->DrawLine(Point2Dd(cx - r * 0.3, cy + r * 0.7), Point2Dd(cx + r, cy - r * 0.7));
        } else {
            Color ink = look.ink;
            if (enabled && hotAction_ == index) {
                const bool held = pressedAction_ == index;
                const Color fill = a == MessageAction::Delete ? look.danger : (held ? look.pressed : look.hover);
                ctx->DrawFilledRectangle(Rect2Dd(button), fill, 0.0f, Colors::Transparent, 5.0f);
                if (a == MessageAction::Delete) ink = Color(255, 255, 255, 255);
            }
            if (!enabled) ink.a = static_cast<uint8_t>(ink.a * 0.35);
            PaintActionGlyph(ctx, a, button, ink);
        }
        barHits_.push_back({button, a, enabled});
        x += kActionButton + kActionGap;
    }
}

void MessageListView::ShowDateTip(int row, const Point2Di& pointer) {
    Rect2Di bubble;
    const Rect2Di cell = row >= 0 ? GetCellRect(row, 0) : Rect2Di();
    const bool onBubble = row >= 0 && bubbles_ && bubbles_->BubbleRect(GetModel(), row, bubble) &&
                          Rect2Di(cell.x + bubble.x, cell.y + bubble.y, bubble.width, bubble.height).Contains(pointer);
    if (!onBubble) {
        if (tipRow_ >= 0) UltraCanvasTooltipManager::HideTooltip();
        tipRow_ = -1;
        return;
    }
    if (row == tipRow_) return;
    tipRow_ = row;
    const std::string text = GetTooltipTextAt(row, 0);
    if (text.empty() || !GetWindow()) return;
    // The manager puts a tooltip above the pointer - over the bar at the
    // bubble's top. Here its top is a little under the bubble's foot: told
    // once to measure it, then where its body goes (the same text, so no
    // second layout).
    const Point2Df origin = GetPositionInWindow();
    int footY = static_cast<int>(origin.y) + cell.y + bubble.y + bubble.height;
    // The bar under the bubble (no room above it): the tooltip under the bar.
    Rect2Di bar;
    if (actionBar_ && ActionBarRect(row, bar) && bar.y > cell.y + bubble.y)
        footY = std::max(footY, static_cast<int>(origin.y) + bar.y + bar.height);
    const int x = static_cast<int>(origin.x) + pointer.x;
    UltraCanvasTooltipManager::UpdateAndShowTooltip(GetWindow(), text, Point2Di(x, footY));
    const int height = UltraCanvasTooltipManager::GetTooltipSize().height;
    const int offsetY = UltraCanvasTooltipManager::GetStyle().offsetY;
    UltraCanvasTooltipManager::UpdateAndShowTooltip(GetWindow(), text, Point2Di(x, footY + 6 + offsetY + height));
}

void MessageListView::FlashAction(int row, MessageAction action) {
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    StopFlash();
    flashRow_ = row;
    flashAction_ = static_cast<int>(action);
    flashStart_ = std::chrono::steady_clock::now();
    flashTimer_ = app->StartTimer(30, true, [this](TimerId) {
        if (std::chrono::steady_clock::now() - flashStart_ >= std::chrono::milliseconds(kActionFlashMs)) StopFlash();
        RequestRedraw();
    });
    RequestRedraw();
}

void MessageListView::StopFlash() {
    flashRow_ = -1;
    flashAction_ = -1;
    if (flashTimer_ == InvalidTimerId) return;
    if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(flashTimer_);
    flashTimer_ = InvalidTimerId;
}

bool MessageListView::OnEvent(const UCEvent& event) {
    // Text being selected: the drag and the release are the selection's,
    // over the bar too.
    if (HasOwnedPress()) return UltraCanvasListView::OnEvent(event);
    if (event.type == UCEventType::MouseMove && !event.fromTouch && bubbles_) {
        // A link, a reply's quote and a reaction that can be given show the
        // hand, a message's words the text cursor.
        UCMouseCursor cursor = UCMouseCursor::Default;
        const int row = Contains(event.pointer) ? RowAt(event.pointer.y) : -1;
        if (row >= 0) {
            const Rect2Di cell = GetCellRect(row, 0);
            const Point2Di at(event.pointer.x - cell.x, event.pointer.y - cell.y);
            Rect2Di quote;
            if (!bubbles_->LinkAt(GetModel(), row, at).empty() ||
                (bubbles_->QuoteRect(GetModel(), row, quote) && quote.Contains(at)) ||
                (!bubbles_->ReactionAt(GetModel(), row, at).empty() && actionShown &&
                 actionShown(row, MessageAction::React)))
                cursor = UCMouseCursor::Hand;
            else if (bubbles_->TextIndexAt(GetModel(), row, at, false) >= 0) cursor = UCMouseCursor::Text;
        }
        if (GetMouseCursor() != cursor) SetMouseCursor(cursor);
    }
    if (!actionBar_ || IsDisabled() || !IsVisible()) return UltraCanvasListView::OnEvent(event);
    auto buttonAt = [this](const Point2Di& p) -> int {
        for (size_t i = 0; i < barHits_.size(); ++i)
            if (barHits_[i].rect.Contains(p)) return static_cast<int>(i);
        return -1;
    };
    auto setHot = [this](int hot, const UCEvent& e) {
        const int action = hot >= 0 ? static_cast<int>(barHits_[static_cast<size_t>(hot)].action) : -1;
        if (action == hotAction_) return;
        hotAction_ = action;
        tipRow_ = -1;      // the button's tooltip in place of the date's
        if (hot >= 0) {
            const ActionHit& hit = barHits_[static_cast<size_t>(hot)];
            std::string words = ActionWords(hit.action);
            if (!hit.enabled) words += " - " + Tr("not for this message");
            UltraCanvasTooltipManager::UpdateAndShowTooltip(GetWindow(), words, e.pointerWindow);
        } else {
            UltraCanvasTooltipManager::HideTooltip();
        }
        RequestRedraw();
    };
    Rect2Di bar;
    const bool overBar = barRow_ >= 0 && ActionBarRect(barRow_, bar) && bar.Contains(event.pointer);
    switch (event.type) {
        case UCEventType::MouseMove: {
            if (overBar) {
                // The bar stands over the row above: the pointer on it keeps
                // the bar of the message it belongs to.
                setHot(buttonAt(event.pointer), event);
                return true;
            }
            setHot(-1, event);
            pressedAction_ = -1;
            const bool handled = UltraCanvasListView::OnEvent(event);
            int row = Contains(event.pointer) ? RowAt(event.pointer.y) : -1;
            Rect2Di probe;
            if (row >= 0 && !ActionBarRect(row, probe)) row = -1;   // a date, or a row not painted
            if (row != barRow_) {
                barRow_ = row;
                RequestRedraw();
            }
            ShowDateTip(row, event.pointer);
            return handled;
        }
        case UCEventType::MouseLeave:
            setHot(-1, event);
            ShowDateTip(-1, event.pointer);
            pressedAction_ = -1;
            if (barRow_ >= 0) {
                barRow_ = -1;
                RequestRedraw();
            }
            return UltraCanvasListView::OnEvent(event);
        case UCEventType::MouseDown:
        case UCEventType::MouseDoubleClick:
            if (!overBar) break;
            // On the bar: its button's, never the row's (no selection, no
            // edit by a double click, no context menu).
            if (event.button == UCMouseButton::Left) {
                pressedAction_ = buttonAt(event.pointer) >= 0
                                     ? static_cast<int>(barHits_[static_cast<size_t>(buttonAt(event.pointer))].action)
                                     : -1;
                RequestRedraw();
            }
            return true;
        case UCEventType::MouseUp: {
            if (pressedAction_ < 0) break;
            const int pressed = pressedAction_;
            pressedAction_ = -1;
            RequestRedraw();
            const int hot = overBar ? buttonAt(event.pointer) : -1;
            if (hot < 0) return true;
            const ActionHit hit = barHits_[static_cast<size_t>(hot)];
            if (static_cast<int>(hit.action) != pressed || !hit.enabled) return true;
            UltraCanvasTooltipManager::HideTooltipImmediately();
            const Point2Df origin = GetPositionInWindow();
            const Point2Di under(static_cast<int>(origin.x) + hit.rect.x,
                                 static_cast<int>(origin.y) + hit.rect.y + hit.rect.height + 2);
            if (onMessageAction) onMessageAction(barRow_, hit.action, under);
            return true;
        }
        default:
            break;
    }
    return UltraCanvasListView::OnEvent(event);
}

// ============================================================================
// CONVERSATION LIST
// ============================================================================

std::string ConversationListModel::MarkKey(const UltraIMConversation& conversation) {
    return conversation.providerId + "/" + conversation.conversationId;
}

void ConversationListModel::SetMarks(std::set<std::string> pinned, std::set<std::string> markedUnread,
                                     std::set<std::string> muted) {
    pinned_ = std::move(pinned);
    markedUnread_ = std::move(markedUnread);
    muted_ = std::move(muted);
    Sort();
    NotifyDataChanged();
}

bool ConversationListModel::IsPinned(const UltraIMConversation& conversation) const {
    return pinned_.count(MarkKey(conversation)) > 0;
}

bool ConversationListModel::IsMarkedUnread(const UltraIMConversation& conversation) const {
    return markedUnread_.count(MarkKey(conversation)) > 0;
}

bool ConversationListModel::IsMuted(const UltraIMConversation& conversation) const {
    return muted_.count(MarkKey(conversation)) > 0;
}

// Every conversation in the list's order, then the rows: those the filter
// lets through.
void ConversationListModel::Sort() {
    std::stable_sort(all_.begin(), all_.end(),
                     [this](const UltraIMConversation& a, const UltraIMConversation& b) { return Before(a, b); });
    mixesNetworks_ = false;
    for (const UltraIMConversation& c : all_) {
        if (c.providerId != all_.front().providerId) {
            mixesNetworks_ = true;
            break;
        }
    }
    if (filter_.empty() && textFilter_.empty()) {
        list_ = all_;
        return;
    }
    list_.clear();
    for (const UltraIMConversation& c : all_) {
        if (Shows(c)) list_.push_back(c);
    }
}

// Pinned first, newest first among them and among the rest, then by name.
bool ConversationListModel::Before(const UltraIMConversation& a, const UltraIMConversation& b) const {
    const bool pa = IsPinned(a), pb = IsPinned(b);
    if (pa != pb) return pa;
    if (a.lastMessageTimeMs != b.lastMessageTimeMs) return a.lastMessageTimeMs > b.lastMessageTimeMs;
    return a.title < b.title;
}

bool ConversationListModel::Shows(const UltraIMConversation& c) const {
    if (!filter_.empty() && filter_.count(c.providerId) == 0) return false;
    return UltraLocalisation::ContainsText(c.title, textFilter_) ||
           UltraLocalisation::ContainsText(c.lastMessageSnippet, textFilter_);
}

void ConversationListModel::RowsChanged() {
    NotifyDataChanged();
    if (onRowsChanged) onRowsChanged();
}

void ConversationListModel::SetTextFilter(const std::string& text) {
    if (text == textFilter_) return;
    textFilter_ = text;
    Sort();
    RowsChanged();
}

void ConversationListModel::SetProviderFilter(std::set<std::string> providers) {
    if (providers == filter_) return;
    filter_ = std::move(providers);
    Sort();
    RowsChanged();
}

void ConversationListModel::SetConversations(std::vector<UltraIMConversation> conversations) {
    all_ = std::move(conversations);
    Sort();
    RowsChanged();
}

// One conversation changed - a message came, it was read, someone came
// online: it alone goes to its place, in every conversation and in the rows.
// The rest is neither sorted nor copied again: with a few thousand chats,
// each holding its members, that took tens of milliseconds a time, and a
// network tells of several changes per message - long enough to hold the
// window up before it showed the message.
int ConversationListModel::Upsert(const UltraIMConversation& conversation) {
    UltraIMConversation updated = conversation;
    const auto known = std::find_if(all_.begin(), all_.end(), [&](const UltraIMConversation& c) {
        return c.conversationId == conversation.conversationId;
    });
    if (known != all_.end()) {
        if (conversation.presence == UltraIMPresence::Unknown) {
            updated.presence = known->presence;
            updated.lastSeenMs = known->lastSeenMs;
        }
        all_.erase(known);
    }
    const auto before = [this](const UltraIMConversation& a, const UltraIMConversation& b) { return Before(a, b); };
    all_.insert(std::upper_bound(all_.begin(), all_.end(), updated, before), updated);
    if (!mixesNetworks_) {
        mixesNetworks_ = std::any_of(all_.begin(), all_.end(),
                                     [&](const UltraIMConversation& c) { return c.providerId != updated.providerId; });
    }

    const int oldRow = FindRow(updated.conversationId);
    const bool shown = Shows(updated);
    // Where it was, between the same neighbours: only its row is drawn again.
    if (oldRow >= 0 && shown) {
        const size_t i = static_cast<size_t>(oldRow);
        const bool stays = (i == 0 || !Before(updated, list_[i - 1])) &&
                           (i + 1 == list_.size() || !Before(list_[i + 1], updated));
        if (stays) {
            list_[i] = std::move(updated);
            NotifyRowChanged(oldRow);
            return oldRow;
        }
    }
    if (oldRow >= 0) list_.erase(list_.begin() + oldRow);
    int row = -1;
    if (shown) {
        const auto at = std::upper_bound(list_.begin(), list_.end(), updated, before);
        row = static_cast<int>(at - list_.begin());
        list_.insert(at, std::move(updated));
    }
    // Neither shown before nor now: the rows are as they were.
    if (oldRow >= 0 || row >= 0) RowsChanged();
    return row;
}

std::string ConversationListModel::PictureOfContact(const std::string& providerId,
                                                    const std::string& contactId) const {
    if (contactId.empty()) return std::string();
    for (const UltraIMConversation& c : all_) {
        if (c.isGroup || c.directContactId != contactId) continue;
        if (!providerId.empty() && !c.providerId.empty() && c.providerId != providerId) continue;
        return c.avatarPath;
    }
    return std::string();
}

bool ConversationListModel::Remove(const std::string& conversationId) {
    const auto known = std::find_if(all_.begin(), all_.end(), [&](const UltraIMConversation& c) {
        return c.conversationId == conversationId;
    });
    if (known == all_.end()) return false;
    all_.erase(known);
    Sort();
    RowsChanged();
    return true;
}

void ConversationListModel::SetPresence(const std::string& contactId, UltraIMPresence presence,
                                        int64_t lastSeenMs) {
    for (UltraIMConversation& c : all_) {
        if (c.directContactId != contactId) continue;
        c.presence = presence;
        c.lastSeenMs = lastSeenMs;
    }
    for (size_t i = 0; i < list_.size(); ++i) {
        if (list_[i].directContactId == contactId) {
            list_[i].presence = presence;
            list_[i].lastSeenMs = lastSeenMs;
            NotifyRowChanged(static_cast<int>(i));
        }
    }
}

void ConversationListModel::SetTyping(const std::string& conversationId, const std::string& text) {
    auto it = typing_.find(conversationId);
    const std::string before = it == typing_.end() ? std::string() : it->second;
    if (before == text) return;
    if (text.empty()) typing_.erase(conversationId);
    else typing_[conversationId] = text;
    const int row = FindRow(conversationId);
    if (row >= 0) NotifyRowChanged(row);
}

std::string ConversationListModel::TypingText(const std::string& conversationId) const {
    auto it = typing_.find(conversationId);
    return it == typing_.end() ? std::string() : it->second;
}

void ConversationListModel::SetDraft(const std::string& conversationId, const std::string& text) {
    const std::string before = DraftText(conversationId);
    if (text == before) return;
    if (text.empty()) drafts_.erase(conversationId);
    else drafts_[conversationId] = text;
    NotifyDataChanged();
}

std::string ConversationListModel::DraftText(const std::string& conversationId) const {
    auto it = drafts_.find(conversationId);
    return it == drafts_.end() ? std::string() : it->second;
}

void ConversationListModel::SetNetworkMarks(std::map<std::string, NetworkMark> marks) {
    marks_ = std::move(marks);
    NotifyDataChanged();
}

const ConversationListModel::NetworkMark* ConversationListModel::MarkOf(const std::string& providerId) const {
    auto it = marks_.find(providerId);
    return it == marks_.end() ? nullptr : &it->second;
}

int ConversationListModel::FindRow(const std::string& conversationId) const {
    for (size_t i = 0; i < list_.size(); ++i) {
        if (list_[i].conversationId == conversationId) return static_cast<int>(i);
    }
    return -1;
}

const UltraIMConversation* ConversationListModel::Find(const std::string& conversationId) const {
    for (const UltraIMConversation& c : all_) {
        if (c.conversationId == conversationId) return &c;
    }
    return nullptr;
}

ListDataValue ConversationListModel::GetData(const ListIndex& index, ListDataRole role) const {
    if (index.row < 0 || index.row >= GetRowCount()) return ListDataValue();
    const UltraIMConversation& c = list_[static_cast<size_t>(index.row)];
    if (role == ListDataRole::DisplayRole) return c.title;
    if (role == ListDataRole::ToolTipRole) {
        std::string tip = c.isGroup ? c.title + "\n" + TrN("{n} member", "{n} members", MemberCount(c))
                                    : c.title + "\n" + GroupUserId(c.directContactId);
        // Which network it is on, when the list holds more than one.
        const NetworkMark* mark = mixesNetworks_ ? MarkOf(c.providerId) : nullptr;
        if (mark && !mark->name.empty()) tip += "\n" + mark->name;
        return tip;
    }
    return ListDataValue();
}

int ConversationDelegate::GetRowHeight(const IListModel*, int) const {
    return kRowHeight;
}

void ConversationDelegate::RenderItem(IRenderContext* ctx, const IListModel* model,
                                      int row, int column, const ListItemStyleOption& option) {
    (void)column;
    const auto* list = dynamic_cast<const ConversationListModel*>(model);
    if (!ctx || !list || row < 0 || row >= list->GetRowCount()) return;
    const UltraIMConversation& c = list->Conversations()[static_cast<size_t>(row)];
    const Rect2Di& cell = option.rect;
    const Look look = CurrentLook();

    // The row's own selection and hover: a rounded, inset tint, so the list
    // reads as cards on the sidebar rather than stripes (the list view's
    // own selection is switched off by the window).
    const Rect2Dd inset(cell.x + kListPad, cell.y + 2, cell.width - 2 * kListPad, cell.height - 4);
    Color surface = look.sidebar;
    if (option.isSelected) surface = look.accentSoft;
    else if (option.isHovered) surface = look.hover;
    if (option.isSelected || option.isHovered)
        ctx->DrawFilledRectangle(inset, surface, 0.0f, Colors::Transparent, 12.0f);

    // The avatar, with the presence at its corner for a person.
    const Point2Dd avatar(inset.x + 8 + kAvatarRadius, cell.y + cell.height / 2.0);
    PaintAvatar(ctx, avatar, kAvatarRadius, c.title, c.isGroup ? c.conversationId : c.directContactId, c.isGroup,
                c.avatarPath, look);
    if (!c.isGroup && c.presence != UltraIMPresence::Unknown)
        PaintPresence(ctx, avatar, kAvatarRadius, PresenceColor(c.presence, look), surface);
    // Its network, at the other corner, when the list mixes networks.
    if (const ConversationListModel::NetworkMark* mark = list->MixesNetworks() ? list->MarkOf(c.providerId) : nullptr)
        PaintNetworkMark(ctx, avatar, kAvatarRadius, mark->icon, mark->mask, look, surface);

    const double textX = avatar.x + kAvatarRadius + 12;
    const double rightEdge = inset.x + inset.width - 10;
    const double topY = cell.y + 13;
    // Marked unread with nothing new in it: a dot where the count would be.
    const bool markedUnread = c.unreadCount <= 0 && list->IsMarkedUnread(c);
    const bool unread = c.unreadCount > 0 || markedUnread;
    // Muted: what is new there waits, in grey, not in the accent.
    const bool muted = list->IsMuted(c);
    const Color newInk = muted ? look.inkMuted : look.accent;

    // The time, top right; the unread count under it.
    ctx->SetFontSize(kSnippetFont);
    ctx->SetFontWeight(FontWeight::Normal);
    ctx->SetTextWrap(TextWrap::WrapNone);
    const std::string time = FormatTime(c.lastMessageTimeMs);
    const int timeWidth = time.empty() ? 0 : ctx->GetTextLineWidth(time);
    if (!time.empty()) {
        ctx->SetTextAlignment(TextAlignment::Right);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->SetTextPaint(unread ? newInk : look.inkFaint);
        ctx->DrawTextInRect(time, Rect2Dd(rightEdge - timeWidth - 2, topY, timeWidth + 2, 18));
    }
    int badgeWidth = 0;
    if (markedUnread) {
        badgeWidth = 12;
        ctx->DrawFilledCircle(Point2Dd(rightEdge - 6, topY + 31), 6.0f, newInk);
    } else if (c.unreadCount > 0) {
        const std::string count = c.unreadCount > 99 ? "99+" : std::to_string(c.unreadCount);
        ctx->SetFontWeight(FontWeight::Bold);
        badgeWidth = std::max(20, ctx->GetTextLineWidth(count) + 12);
        const Rect2Dd pill(rightEdge - badgeWidth, topY + 22, badgeWidth, 18);
        ctx->DrawFilledRectangle(pill, newInk, 0.0f, Colors::Transparent, 9.0f);
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->SetTextPaint(look.onAccent);
        ctx->DrawTextInRect(count, pill);
    }
    // Pinned: the pin left of the count (or where the count would be).
    if (list->IsPinned(c)) {
        const double pinSide = 14;
        const double pinX = rightEdge - badgeWidth - (badgeWidth > 0 ? 6 : 0) - pinSide;
        PaintPin(ctx, Rect2Dd(pinX, topY + 24, pinSide, pinSide), look.inkFaint);
        badgeWidth += static_cast<int>(pinSide) + (badgeWidth > 0 ? 6 : 0);
    }
    // Muted: the bell crossed out, left of the pin and the count.
    if (muted) {
        const double side = 14;
        const double x = rightEdge - badgeWidth - (badgeWidth > 0 ? 6 : 0) - side;
        PaintMuted(ctx, Rect2Dd(x, topY + 24, side, side), look.inkFaint);
        badgeWidth += static_cast<int>(side) + (badgeWidth > 0 ? 6 : 0);
    }

    ctx->SetFontSize(kTitleFont);
    ctx->SetFontWeight(unread ? FontWeight::Bold : FontWeight::Normal);
    ctx->SetTextAlignment(TextAlignment::Left);
    ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
    ctx->SetTextPaint(look.ink);
    ctx->DrawTextInRect(c.title, Rect2Dd(textX, topY, rightEdge - textX - timeWidth - 8, 18));

    ctx->SetFontSize(kSnippetFont);
    ctx->SetFontWeight(FontWeight::Normal);
    ctx->SetTextPaint(unread ? look.ink : look.inkMuted);
    std::string snippet = c.lastMessageSnippet.empty() ? Tr("No messages yet") : c.lastMessageSnippet;
    if (c.isEncrypted && c.lastMessageSnippet.empty()) snippet = Tr("End-to-end encrypted");
    // Not let in yet: that, rather than what they write.
    if (c.isRequest) {
        snippet = c.isGroup ? Tr("Invitation to a group") : Tr("Wants to chat with you");
        ctx->SetTextPaint(look.accent);
    }
    // Someone typing there: that, in the accent, instead of the last message.
    const std::string typing = list->TypingText(c.conversationId);
    double snippetX = textX;
    if (!typing.empty()) {
        snippet = typing;
        ctx->SetTextPaint(look.accent);
    } else if (std::string draft = list->DraftText(c.conversationId); !draft.empty()) {
        // Words left unsent there: "Draft:" in red, then their first line.
        const std::string label = Tr("Draft:");
        ctx->SetTextPaint(look.danger);
        const int labelWidth = ctx->GetTextLineWidth(label);
        ctx->DrawTextInRect(label, Rect2Dd(textX, topY + 22, labelWidth + 2, 18));
        snippetX = textX + labelWidth + 5;
        const size_t lineEnd = draft.find('\n');
        if (lineEnd != std::string::npos) draft.erase(lineEnd);
        snippet = draft;
        ctx->SetTextPaint(look.inkMuted);
    }
    ctx->DrawTextInRect(snippet, Rect2Dd(snippetX, topY + 22, std::max(0.0, rightEdge - snippetX - badgeWidth - 8), 18));
}

} // namespace ChatCube
