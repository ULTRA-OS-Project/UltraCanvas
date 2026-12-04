// UltraCanvas/include/Plugins/UltraMessage/UltraCanvasMessageCenter.h
// UltraCanvasMessageCenter — the desktop message centre as one composite
// element (UltraMessage proposal §11): every chat message, mail and system
// notification on the UltraMessage feed in one structured view, for any
// application to embed — the ULTRA OS desktop, UltraMail's toolbox, a DemoApp
// page.
//
// Built from catalogue elements only: an UltraCanvasSegmentedControl for the
// sections (All / Chats / Mail / System), UltraCanvasChip filters per service
// and for "unread", an UltraCanvasTextInput search field, an
// UltraCanvasTreeView of sources (conversations, mail accounts, applications)
// beside an UltraCanvasListView of feed rows (sender or title, snippet, time,
// unread mark) and a detail pane whose UltraCanvasButtons mark read, dismiss,
// open, and invoke a notification's own actions.
//
// It is a client of the bus and nothing else: Connect() opens an UltraMessage
// endpoint (or hosts the broker when none runs), queries the journal for the
// history and subscribes to `messaging.message`, `mail.message`,
// `system.notification` and `system.notification.dismissed` for what arrives
// afterwards. Reading a row posts `feed.read`; dismissing posts
// `feed.dismissed` (and `system.notification.dismissed` for a notification, so
// the adapter closes the toast); an action button posts
// `system.notification.action`. It never talks to a messenger or mail server.
//
// Threading: deliveries reach the element on the UI thread. Connect() installs
// the UltraCanvas dispatcher (UltraMsg_UseUltraCanvasApplication) when none is
// installed yet and an application exists; a program without one must call
// UltraMsg_ProcessPending itself. Journal calls are short blocking round trips
// to the local broker.
//
// Version: 0.4.1 - the detail reads as a mail (heading wrapped whole, the text on a display-only
//                  UltraCanvasTextArea, DetailText); OpenDefault / CanOpen: Open brings the
//                  application in front when a notification offers no action; the unread
//                  count unclipped at the sections' text size; icons on the buttons and the menu
// Version: 0.4.0 - a message following one from the same sender is a short row of its text
//                  only (IsContinuationRow); the list keeps its place when rows are rebuilt (a
//                  click on an unread row no longer scrolls it to the top); Delete removes the
//                  selected row, and a right-click offers it and DismissFromSameSender;
//                  MessageCenterEntry::appId - its application's icon when the message names
//                  none (UltraCanvasDesktopShell::FindApplicationIcon)
// Version: 0.3.0 - the application's icon in front of each row (MessageCenterEntry::icon, else its
//                  initial); the sources tree shows only the chosen section, and groups the
//                  chats under their messenger (WhatsApp, LINE, ...); the tree's scrollbar is the
//                  list's; SetKeepRowsDismissedElsewhere: rows go only by Dismiss; GetDismissButton
// Version: 0.2.0 - MessageCenterStyle::FromTheme and ApplyTheme: the message centre follows the theme (a
//                  dark one under a dark desktop); a SetStyle by hand stops the following. Its own
//                  texts (the sections, Search messages, Unread, Refresh, the detail pane's) through Tr
// Version: 0.1.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasSplitPane.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasChip.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasBadge.h"
#include "UltraCanvasMenu.h"
#include "UltraMessage/UltraMessage.h"
#include "UltraMessage/UltraMessageEndpoint.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

enum class MessageCenterSection { All = 0, Chats = 1, Mail = 2, System = 3 };

struct MessageCenterStyle {
    Color background     = Colors::White;
    Color sidebar        = Color(247, 248, 250);
    Color rowSelected    = Colors::SelectionHover;
    Color rowHover       = Color(240, 244, 250);
    Color textPrimary    = Color(24, 28, 35);
    Color textSecondary  = Color(110, 116, 128);
    Color unreadMark     = Colors::Selection;
    Color urgentMark     = Color(200, 40, 40);
    float fontSize       = 10.0f;
    float titleFontSize  = 13.0f;
    int   rowHeight      = 44;
    int   controlHeight  = 26;
    int   sourcesMinWidth = 160;
    int   listMinWidth    = 260;
    int   detailMinWidth  = 220;
    bool  showSources = true;   // the tree of conversations / accounts / applications
    bool  showDetail  = true;   // the pane with the full text and the action buttons
    bool  showSearch  = true;
    bool  showFilters = true;   // the chip row

    // The theme's roles over a base's own shape (sizes, what it shows): the
    // panel behind the feed and the detail, the well for the sources, the
    // soft accent behind the chosen row and the hover fill, ink and muted
    // ink, the accent for the unread mark and danger for an urgent one.
    static MessageCenterStyle FromTheme(const UltraCanvasTheme& theme, const MessageCenterStyle& base);
    static MessageCenterStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, MessageCenterStyle()); }
    static MessageCenterStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
};

// One row of the feed, as the element understands it.
struct MessageCenterEntry {
    UltraMsgMessage message;
    MessageCenterSection section = MessageCenterSection::System;
    std::string service;        // "telegram", "mail", "org.example.app", ...
    std::string serviceTitle;   // the service's name to show: "WhatsApp", "Telegram", the mail account
    std::string sourceKey;      // conversation key / mail account / application id
    std::string sourceTitle;    // what the sources tree shows for it
    std::string sender;         // who: chat sender, mail from, application name
    std::string title;          // the row's first line: sender, or subject / summary
    std::string snippet;        // the row's second line
    std::string heading;        // the detail pane's heading: a notification's summary, a mail's
                                // subject, a chat's sender (in its group); "" = the row's title
    std::string body;           // the detail pane's text (it may start with the heading)
    bool unread = true;
    bool urgent = false;
    int64_t timeMs = 0;
    std::vector<UltraMessage::NotificationAction> actions;   // system notifications only
    std::string mirrorOf;       // a chat / mail row mirrored from a notification: its id
    std::string icon;           // the application's icon: a file path, file:// URI or icon-theme name; "" = none
    std::string appId;          // the application it came from (Windows: its AppUserModelID); its
                                // icon is looked up by it when `icon` names none that can be read
};

class UltraCanvasMessageCenter : public UltraCanvasContainer {
public:
    UltraCanvasMessageCenter(const std::string& identifier, float x, float y, float w, float h);
    ~UltraCanvasMessageCenter() override;

    // ---- the bus ---------------------------------------------------------

    // App id "org.ultraos.messagecenter", display name "Message Centre",
    // UI-thread delivery, hosting a broker when none answers.
    static UltraMsgConnectOptions DefaultConnectOptions();
    // Connects, loads the history and subscribes. False (with onError) when
    // no broker could be reached or started; the element then shows the
    // reason in its status line and stays usable for rows fed by Ingest().
    bool Connect(const UltraMsgConnectOptions& options = DefaultConnectOptions());
    void Disconnect();
    bool IsConnected() const;
    UltraMsgHandle GetEndpoint() const { return endpoint_; }

    // Re-reads the journal (the last `historyLimit` rows of the feed topics).
    void Refresh();
    void SetHistoryLimit(int rows) { historyLimit_ = rows > 0 ? rows : 1; }
    int  GetHistoryLimit() const { return historyLimit_; }

    // Whether a row stays when its message is dismissed somewhere else - the
    // toast closed, or cleared from the system's notification list, another
    // client dismissing it - and when a Refresh no longer finds it in the
    // journal. On: a row goes only by Dismiss (or RemoveEntry) here, for as
    // long as the element runs. Off (the default): it goes with the message.
    // On, the detail pane's button and the row menu read Delete.
    void SetKeepRowsDismissedElsewhere(bool keep);
    bool GetKeepRowsDismissedElsewhere() const { return keepDismissedElsewhere_; }

    // ---- what is shown ---------------------------------------------------

    void SetSection(MessageCenterSection section);
    MessageCenterSection GetSection() const { return section_; }
    // A source key from the tree ("" = every source of the section).
    void SetSource(const std::string& sourceKey);
    const std::string& GetSource() const { return sourceKey_; }
    // The messenger group of the tree's Chats ("" = every service); what
    // selecting a group's node there sets.
    void SetSourceService(const std::string& service);
    const std::string& GetSourceService() const { return sourceService_; }
    // A service chip ("" = every service).
    void SetServiceFilter(const std::string& service);
    void SetUnreadOnly(bool unreadOnly);
    bool IsUnreadOnly() const { return unreadOnly_; }
    void SetSearchText(const std::string& text);

    int GetUnreadCount() const;     // over every entry, whatever the filters
    int GetVisibleCount() const { return static_cast<int>(visible_.size()); }
    const MessageCenterEntry* GetSelectedEntry() const;
    const std::vector<MessageCenterEntry>& GetEntries() const { return entries_; }

    // Adds a feed message, or replaces the row with the same id (what the
    // subscriptions call; a host or a test may push rows without a bus).
    void Ingest(const UltraMsgMessage& message);
    void RemoveEntry(const std::string& messageId);
    void Clear();

    // ---- acting on rows ---------------------------------------------------

    void MarkRead(const std::string& messageId, bool read);
    void Dismiss(const std::string& messageId);
    // Every row from the sender of `messageId` - the same conversation (or
    // mail account, or application) and the same sender - dismissed at once.
    // What the list's right-click offers beside Dismiss.
    void DismissFromSameSender(const std::string& messageId);
    // Whether the shown row `row` continues the one above it: the same
    // sender in the same conversation. It is drawn short, its text only -
    // the sender's name and the icon stand once, above the run.
    bool IsContinuationRow(int row) const;
    // What Open does without an onOpen: the notification's first action,
    // else the application it came from in front (its window, or started:
    // UltraCanvasDesktopShell::OpenApplication). For a host whose onOpen
    // handles some rows itself and leaves the rest to the centre.
    void OpenDefault(const MessageCenterEntry& entry);
    // Whether Open does anything for the row: an onOpen, an action, or an
    // application to bring forward. The button and the menu entry show then.
    bool CanOpen(const MessageCenterEntry& entry) const;
    // The detail pane's text: the body, without the heading it starts with.
    static std::string DetailText(const MessageCenterEntry& entry);
    void InvokeAction(const std::string& messageId, const std::string& actionId);
    // What "Open" and a double-click do: onOpen when set, else the first
    // action of a notification.
    void Open(const std::string& messageId);

    // ---- callbacks --------------------------------------------------------

    std::function<void(const MessageCenterEntry&)> onOpen;
    std::function<void(const MessageCenterEntry*)> onSelectionChanged;   // nullptr = nothing selected
    std::function<void(int unread)> onUnreadCountChanged;
    std::function<void(const UltraMsgResult&)> onError;

    // ---- looks and parts --------------------------------------------------

    // A style set here is the application's: the element stops following
    // the theme (SetFollowTheme(true) after it takes the theme's colours
    // over its shape again).
    void SetStyle(const MessageCenterStyle& style);
    const MessageCenterStyle& GetStyle() const { return style_; }
    // MessageCenterStyle::FromTheme over the current style. The parts it
    // colours itself (the feed, the sources, the detail labels, the status
    // line) take it from here; the controls in the header and the filter
    // row follow the theme on their own.
    void ApplyTheme(const UltraCanvasTheme& theme) override;

    std::shared_ptr<UltraCanvasListView>         GetListView() const { return list_; }
    std::shared_ptr<UltraCanvasTreeView>         GetSourcesTree() const { return sources_; }
    std::shared_ptr<UltraCanvasSegmentedControl> GetSectionControl() const { return sections_; }
    std::shared_ptr<UltraCanvasTextInput>        GetSearchInput() const { return search_; }
    std::shared_ptr<UltraCanvasContainer>        GetDetailPane() const { return detail_; }
    std::shared_ptr<UltraCanvasLabel>            GetStatusLabel() const { return status_; }
    // The footer row (counts, then the bus): a host adds its own quiet
    // controls at its end, as UltraNotifications its Quit.
    std::shared_ptr<UltraCanvasContainer>        GetFooter() const { return footer_; }
    // The detail pane's Dismiss: a host may name it after what it does there.
    std::shared_ptr<UltraCanvasButton>           GetDismissButton() const { return dismissButton_; }

    // Section of a topic, and the entry the element builds from a message
    // (exposed for tests).
    static MessageCenterSection SectionForTopic(const std::string& topic);
    static bool BuildEntry(const UltraMsgMessage& message, MessageCenterEntry& out);
    static std::string FormatTime(int64_t timestampMs, int64_t nowMs);

private:
    class RowDelegate;
    class RowModel;

    void BuildHeader();
    void BuildFilters();
    void BuildBody();
    void BuildDetail();
    void ApplyStyle();

    void Subscribe();
    void Unsubscribe();
    void SetStatus(const std::string& text);
    void Fail(const UltraMsgResult& result, const std::string& what);

    void RebuildVisible();
    void RebuildSources();
    void RebuildServiceChips();
    void ShowDetail(const MessageCenterEntry* entry);
    void SelectVisibleRow(int row);
    int  FindEntry(const std::string& messageId) const;
    bool Matches(const MessageCenterEntry& entry) const;
    void NotifyUnread();

    void PostFeedState(const char* topic, const MessageCenterEntry& entry);
    // Dismisses these rows with one rebuild; the row that takes the first
    // one's place is selected, so Delete can go on down the list.
    void DismissEntries(const std::vector<std::string>& messageIds);
    void ShowRowMenu(int row, const UCEvent& event);
    static bool SameSender(const MessageCenterEntry& a, const MessageCenterEntry& b);
    enum class MessageCenterIcon { Open, MarkRead, MarkUnread, Delete, DeleteAll, Refresh };
    static std::string IconFile(MessageCenterIcon icon);
    static void SetButtonIcon(const std::shared_ptr<UltraCanvasButton>& button, const std::string& icon);
    std::string DismissText() const;
    std::shared_ptr<UltraCanvasButton> MakeIconButton(const std::string& id, MessageCenterIcon icon,
                                                      const std::string& name);
    void BuildFooter();
    void UpdateCount();
    void UpdateSectionCounts();
    void SetConnectionState(bool connected, const std::string& text, const std::string& details);
    void ClearNote();

    MessageCenterStyle style_;
    UltraMsgHandle endpoint_ = UltraMsgInvalidHandle;
    bool ownsEndpoint_ = false;
    std::vector<UltraMsgHandle> subscriptions_;
    int historyLimit_ = 500;

    std::vector<MessageCenterEntry> entries_;
    std::vector<int> visible_;              // indexes into entries_, newest first
    std::vector<char> continuation_;        // per shown row: continues the row above (SameSender)
    MessageCenterSection section_ = MessageCenterSection::All;
    std::string sourceKey_;
    std::string sourceService_;
    std::string serviceFilter_;
    bool keepDismissedElsewhere_ = false;
    bool unreadOnly_ = false;
    std::string searchText_;
    std::string selectedId_;
    int lastUnread_ = -1;
    bool suppressTreeCallback_ = false;

    // parts
    std::shared_ptr<UltraCanvasContainer> header_;
    std::shared_ptr<UltraCanvasSegmentedControl> sections_;
    std::shared_ptr<UltraCanvasTextInput> search_;
    std::shared_ptr<UltraCanvasButton> refreshButton_;
    std::shared_ptr<UltraCanvasContainer> filters_;
    std::shared_ptr<UltraCanvasChip> unreadChip_;
    std::vector<std::shared_ptr<UltraCanvasChip>> serviceChips_;
    std::shared_ptr<UltraCanvasSplitPane> split_;
    std::shared_ptr<UltraCanvasContainer> sourcesPane_;
    std::shared_ptr<UltraCanvasContainer> listPane_;
    std::shared_ptr<UltraCanvasContainer> detailPane_;
    std::shared_ptr<UltraCanvasTreeView> sources_;
    std::shared_ptr<UltraCanvasListView> list_;
    std::shared_ptr<RowModel> model_;
    std::shared_ptr<RowDelegate> delegate_;
    std::shared_ptr<UltraCanvasContainer> detail_;
    std::shared_ptr<UltraCanvasLabel> detailTitle_;
    std::shared_ptr<UltraCanvasLabel> detailMeta_;
    std::shared_ptr<UltraCanvasTextArea> detailBody_;   // read-only, like a mail's text
    std::shared_ptr<UltraCanvasContainer> detailButtons_;
    std::shared_ptr<UltraCanvasButton> openButton_;
    std::shared_ptr<UltraCanvasButton> readButton_;
    std::shared_ptr<UltraCanvasButton> dismissButton_;
    std::vector<std::shared_ptr<UltraCanvasButton>> actionButtons_;
    std::shared_ptr<UltraCanvasLabel> status_;          // the bus in one word (details in its tooltip)
    std::shared_ptr<UltraCanvasContainer> footer_;
    std::shared_ptr<UltraCanvasLabel> countLabel_;      // "6 messages · 4 unread", or a passing note
    std::shared_ptr<UltraCanvasContainer> connectionDot_;
    std::shared_ptr<UltraCanvasContainer> detailHead_;  // the heading and the icon buttons
    bool connected_ = false;
    bool noteShown_ = false;
    std::shared_ptr<UltraCanvasMenu> rowMenu_;
};

inline std::shared_ptr<UltraCanvasMessageCenter> CreateMessageCenter(
        const std::string& identifier, float x = 0, float y = 0, float w = 0, float h = 0) {
    return std::make_shared<UltraCanvasMessageCenter>(identifier, x, y, w, h);
}

} // namespace UltraCanvas
