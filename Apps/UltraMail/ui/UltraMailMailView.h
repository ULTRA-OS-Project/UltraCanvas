// Apps/UltraMail/ui/UltraMailMailView.h
// The main window's mail area, Thunderbird/Gmail style: an outer horizontal
// split with a folder tree on the left (one email root per account, its
// mailboxes beneath) and, on the right, the content area — either the message
// list beside the message preview (reading pane on) or the list alone with the
// clicked message opening in its place (reading pane off). Driven by LocalStore.
// Version: 0.25.0 - the messages around the one being read are made ready (PrefetchAround):
//                  five below, two above; onPrefetchBodies for those not downloaded
// Version: 0.24.1 - the search belongs to its account, as the filter does: it no longer
//                  narrows the next account's list
// Version: 0.24.0 - the drafts kept on this computer (SetDraftStore) stand in the account's
//                  Drafts folder, which is made up where the server has none; a double
//                  click or Edit opens one (onEditDraft); an Add folder button under the
//                  folder tree
// Version: 0.23.0 - messages being deleted show it: MarkDeleting paints their rows red at
//                  once and the title says "deleting {n}…"; MessageDeleted takes each row
//                  out as the server confirms it
// Version: 0.22.0 - a filter belongs to its account: leaving a filtered account parks its
//                  filter (the "Show emails" kind and the panel's conditions), the next
//                  account's list starts unfiltered, and coming back puts it on again and
//                  asks "Keep filter" / "Reset filter" (ParkFilter, UnparkFilter, AskKeepFilter);
//                  OpenMessage takes off a filter or a search that hides its message
// Version: 0.21.0 - the search field also looks in the text of the downloaded messages
// Version: 0.20.0 - several messages selected at once (Ctrl / Shift with a click or the
//                  arrow keys, Ctrl+A): SelectedMessages, DeleteSelected (the Delete
//                  key, "Delete" in the row menu) and the ...Many callbacks; the
//                  filter panel beside the search field (SetCriteria); a refresh
//                  of the list leaves it scrolled where the reader put it
// Version: 0.19.0 - ShowInbox (an account's inbox under a filter: the account bar's
//                  counters) and onFilterChanged
// Version: 0.18.0 - SetAttachmentsRight (Settings > Reading > Attachments)
// Version: 0.17.1 - CellTooltip: a list cell's tooltip only when it cut its text off
// Version: 0.17.0 - the folder tree's right-click menu (onAddFolder,
//                  onDeleteFolder) and SetTreeCurrentAccountOnly
// Version: 0.16.0 - trusted and blocked senders in both menus (SenderListItems,
//                  senderLists, onSenderListChange), RescanSender
// Version: 0.15.0 - the reading pane's sender menu (SenderMenuItems), sharing the
//                  address-book items with the list's menu (AddressBookItems)
// Version: 0.14.0 - OpenMessage: one message on screen (a click on the new-mail notification)
// Version: 0.13.0 - sender icons on demand: SetIconRequester (a painted row
//                   whose badge has no icon asks for it), IconCached,
//                   RefreshBadges
// Version: 0.12.0 - folder names by the server's separator (UltraMailFolderNames)
// Version: 0.11.0 - the list sorts by the column header clicked (SetSort,
//                   onSortChanged); a list fills in one go and paints before
//                   the reading pane renders; onBodyMissing / BodyArrived
// Version: 0.10.0 - onComposeTo from the reading pane (a clicked mail address)
// Version: 0.9.0 - SetLinkTooltips (Settings > Display > Links)
// Version: 0.8.0 - onLinksShown / onLinkHovered from the reading pane
// Version: 0.7.0 - folder tree width: fitted to its names (+10 px) or fixed.
// Version: 0.6.0 - reading options (HTML / plain text, text size) and trusted
//                  picture hosts forwarded to the preview.
// Version: 0.5.0 - sender-badge column between From and Subject (address book,
//                  known-sender registry and the stored content-scan verdict).
// Version: 0.4.0 - folder sidebar, UltraCanvasListView message list, reading-
//                  pane toggle, per-folder view with lazy sync hook.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

// UltraCanvas UI headers first (X11 macro ordering; see MessagePreview.h).
#include "UltraCanvasContainer.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasSplitPane.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasDatePicker.h"

#include "UltraMailMessagePreview.h"
#include "UltraMailSenderBadge.h"
#include "UltraMailLocalStore.h"
#include "UltraMailMessageFilter.h"
#include "UltraMailMessageSort.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace UltraMail {

// One list row's read/answer state, read by the message-list row delegate to
// pick the text colour (the ● / ↩ glyphs themselves live in the row text).
struct MailRowState {
    bool unread  = false;
    bool waiting = false;
    int  attachments = 0;   // > 0: a paperclip at the right of the subject
    bool deleting = false;  // being deleted (MailView::MarkDeleting): a red row
};

class MailView {
public:
    void SetStore(LocalStore* store) { store_ = store; preview_.SetStore(store); }
    // The drafts kept on this computer (not owned), listed in the account's
    // Drafts folder beside the server's own. Tell LocalDraftsChanged after one
    // was saved, sent or deleted.
    void SetDraftStore(const DraftStore* drafts) { drafts_ = drafts; preview_.SetDraftStore(drafts); }
    void LocalDraftsChanged(const std::string& accountId);
    // One of them is to be written on: a double click on its row, Edit in its
    // menu or in the reading pane.
    std::function<void(const MessageEnvelope&)> onEditDraft;
    // Some are to be deleted. They never reach onDelete / onDeleteMany, which
    // delete on the server.
    std::function<void(const std::vector<MessageEnvelope>&)> onDeleteDrafts;
    void SetMailDir(std::string dir) { mailDir_ = dir; preview_.SetMailDir(std::move(dir)); }
    // Signed and encrypted mail in the reading pane (MessagePreview::SetSecureKeys).
    void SetSecureKeys(SecureKeys keys) { preview_.SetSecureKeys(std::move(keys)); }
    // Keep the account list (drives the folder tree) and forward it to the
    // preview (which resolves the "self" address for replies).
    void SetAccounts(std::vector<Account> accounts);

    // The address book behind the sender badge: who is a contact, and in which
    // section. Re-set it after the address book changes; the next Reload()
    // draws the new colours.
    void SetContacts(ContactIndex contacts);
    // The sender-icon cache the badge reads icons from (not owned).
    void SetIconCache(const SenderIconCache* cache);
    // Asked for the icon of a badge on screen that has none cached yet
    // (SenderBadge::iconKey) - the app hands the key to the cache's loader.
    void SetIconRequester(std::function<void(const std::string& key)> request);
    // An icon has been cached: the rows (and the reading pane) waiting for it
    // show it. UI thread.
    void IconCached(const std::string& key);
    // Every row's badge worked out again (after the icon settings changed).
    void RefreshBadges();
    // The message on screen scanned again at once (the scam warnings changed,
    // and its stored verdict was marked stale); its row's badge follows.
    void RecheckShownMessage();
    // The sender's mail in the list scanned again (the reader trusted or
    // blocked them): `entry` is an address or "@example.com". The bodies are
    // read and scanned off the UI thread, the first 300 in the list's order;
    // the rows' badges follow when the verdicts come back.
    void RescanSender(const std::string& entry);

    // The reader's trusted and blocked senders, for the sender menus, and a
    // change from them: `entry` (an address or "@example.com") added to or
    // taken off the blocked list (`blockList`) or the trusted one.
    std::function<SenderLists()> senderLists;
    std::function<void(const std::string& entry, bool blockList, bool add)> onSenderListChange;

    // Build the mail area. Call once; add the result to a parent.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build();

    // Show an account (its inbox, or — when re-shown for the same account after
    // a sync — the folder currently open). Rebuilds the folder tree.
    void ShowAccount(const std::string& accountId);
    // Show a specific folder of an account (a folder-tree click). Rebuilds the
    // list and raises onOpenFolder so the app can lazily fetch it.
    void ShowFolder(const std::string& accountId, const std::string& folder);
    // Show an account's inbox narrowed by `filter` (kind All: all of it) - a
    // click on a counter of the account bar. One rebuild of the list.
    void ShowInbox(const std::string& accountId, MessageFilter filter);
    // Re-query the current account/folder (after a sync or a flag change).
    void Reload();
    // One message on screen as a click on its row would put it: its account
    // and folder shown, the row selected and scrolled to, the message opened
    // (and so read). A filter, the filter panel's conditions or the search
    // that hide it are taken off (the filter is parked with the account, and
    // the next visit asks about it). False when the folder does not hold it -
    // gone from the server; the folder is shown anyway.
    bool OpenMessage(const std::string& accountId, const std::string& folder, int64_t uid);
    // The message waiting to be shown once the list is painted, shown now:
    // at start, so the window appears with it rather than an empty pane.
    void ShowPendingPreviewNow();

    // The folders of an account changed in the store (the first folder list of
    // an account just added): the tree shows them. The list stays as it is.
    void FoldersChanged() { RebuildFolderTree(); }
    // The bodies of these messages were downloaded in the background: their
    // rows get the badge and the paperclip the body decides, and the reading
    // pane the message when it is the one waited for.
    void BodiesArrived(const std::string& accountId, const std::string& folder,
                       const std::vector<int64_t>& uids);

    // Append freshly-synced messages to the list as their headers arrive, so a
    // large mailbox fills in instead of looking hung. No-op unless the batch is
    // for the account and folder currently shown (each envelope carries its
    // folder). The final Reload() after the sync re-queries the store and puts
    // rows in exact date order.
    void AppendMessages(const std::string& accountId,
                        const std::vector<MessageEnvelope>& batch);

    // Mark one message read in the list without a full rebuild: clears the ●
    // glyph and dims the row, and updates the unread count. No-op unless the
    // message is in the account/folder currently shown. The app calls this after
    // it has written \Seen to the store (and is pushing it to the server).
    void MarkRead(const std::string& accountId, const std::string& folder, int64_t uid);

    // Turn the message preview (reading) pane on or off. On: list | preview
    // side by side. Off (Gmail): the list fills the area and a clicked message
    // opens in its place, with a "Back to list" button. Rebuilds the content.
    void SetReadingPane(bool on);
    bool ReadingPane() const { return readingPane_; }

    // Settings > Reading > Messages: HTML mail formatted or as plain text, and
    // the body text size (CSS px). The message on screen is shown again.
    void SetBodyOptions(bool showHtml, float textSizePx);
    // Settings > Reading > Attachments: the reading pane's attachments in a
    // column at the right of the message (true) or a row under it.
    void SetAttachmentsRight(bool right) { preview_.SetAttachmentsRight(right); }
    // Settings > Display > Email warnings: the kinds of warning the reading
    // pane's strip shows; the message on screen is shown again when they change.
    void SetWarningStrip(const WarningStripOptions& options) {
        preview_.SetWarningStrip(options);
        RecheckShownMessage();
    }
    // Settings > Display > Links: a link's address as a tooltip over the link
    // (false: only reported through onLinkHovered, for the status line). The
    // message on screen is shown again.
    void SetLinkTooltips(bool tooltips);

    // Settings > Reading > Layout: the folder tree's width. Fitted, it is as
    // wide as its longest row (account address or folder name) needs plus
    // 10 px, and follows the rows as folders arrive or a branch is opened or
    // closed; otherwise it is `fixedPx` wide. Dragging the divider still
    // resizes it until the next change here (or, fitted, the next refit).
    void SetFolderTreeWidth(bool fitToText, int fixedPx);

    // Settings > Display > Treeview: the folder tree lists only the account
    // on screen (true) or every account. Rebuilds the tree.
    void SetTreeCurrentAccountOnly(bool currentOnly);

    // The list's order. Clicking a column header changes it (the same header
    // again turns it round) and raises onSortChanged, so the app can remember
    // it; SetSort applies a remembered one. Newest first by default.
    void SetSort(const MessageSort& sort);
    const MessageSort& Sort() const { return sort_; }
    std::function<void(const MessageSort&)> onSortChanged;

    // The reading pane's message had no downloaded body; the app fetches it
    // (MessagePreview::onBodyMissing) and reports back here.
    std::function<void(const MessageEnvelope&)> onBodyMissing;
    void BodyArrived(const MessageEnvelope& env);
    // A moment after a message was selected: of the five below it in the list
    // and the two above, the ones that are not downloaded, the likeliest to
    // be opened next first - to be downloaded quietly, in place of the ones
    // asked for before (so it is raised with none, too). Each is reported by
    // BodyArrived. The downloaded ones the reading pane prepares itself.
    std::function<void(std::vector<MessageEnvelope>)> onPrefetchBodies;
    // What is ready to be shown, for a test.
    const PreparedMessages& Prepared() const { return preview_.Prepared(); }
    void ShowBodyNote(const MessageEnvelope& env, const std::string& note) {
        if (preview_.Shows(env.accountId, env.folder, env.uid)) preview_.ShowBodyNote(note);
    }

    // Narrow the list to one kind of mail ("Show emails ▸" in the row menu);
    // a filter with kind All shows everything again. Switching folder clears
    // it; switching account parks it with the account (see parkedFilters_).
    void SetFilter(MessageFilter filter);
    const MessageFilter& Filter() const { return filter_; }
    // The filter changed - set from the menu or the account bar, or cleared
    // by a switch of folder or account. The account bar shows it.
    std::function<void(const std::string& accountId, const MessageFilter&)> onFilterChanged;

    // The filter panel's conditions (the funnel beside the search field): an
    // address, the subject, a span of days - all of those set, together with
    // the "Show emails" kind and the search field. Unlike the kind they stay
    // when the folder changes, as the search does, and the funnel shows that
    // they are on; another account's list starts without them (they are
    // parked with their account, like the kind).
    void SetCriteria(MessageCriteria criteria);
    const MessageCriteria& Criteria() const { return criteria_; }

    // The messages selected in the list, in list order: one after a click,
    // several after Ctrl / Shift with a click or the arrow keys, or Ctrl+A.
    std::vector<MessageEnvelope> SelectedMessages() const;
    // Delete what is selected - the Delete key in the list and "Delete" in
    // the row menu: onDelete for one message, onDeleteMany for several. A
    // message already being deleted is not handed over again.
    void DeleteSelected();
    // Messages the app is deleting, from the moment it starts until the
    // server answers: their rows turn red at once and the list's title says
    // "deleting {n}…", so a Delete that takes the server a while shows that it
    // is under way. `on` false: the deletion failed, the rows look as before.
    void MarkDeleting(const std::vector<MessageEnvelope>& mail, bool on);
    // The server has deleted (or moved to the trash) one of them: its row
    // leaves the list now, not when the last of the group is done.
    void MessageDeleted(const MessageEnvelope& m);
    bool IsDeleting(const MessageEnvelope& m) const;

    // The folder currently shown (for Reload, which fetches it too).
    const std::string& CurrentFolder() const { return curFolder_; }
    // Whether that folder is only on this computer: the Drafts folder of an
    // account whose server has none. Nothing to fetch.
    bool CurrentFolderIsLocal() const { return IsLocalFolder(curAccount_, curFolder_); }
    // The messages the list shows, in list order (after the filter).
    const std::vector<MessageEnvelope>& ShownMessages() const { return messages_; }

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Container() const { return root_; }

    // Forwarded to the preview.
    std::function<void(const Attachment&)> onOpenAttachment;
    // An S/MIME certificate learnt from a good signature (MessagePreview::onCertificateLearnt).
    std::function<void(const std::string& address, const std::string& certificatePem)> onCertificateLearnt;
    std::function<void(const Attachment&)> onSaveAttachment;
    std::function<void(const SourceMessage&, const std::string& selfName,
                       const std::string& selfAddr)> onReply;
    std::function<void(const SourceMessage&, const std::string& selfName,
                       const std::string& selfAddr)> onForward;
    std::function<void(const MessageEnvelope&)> onDelete;
    std::function<void(const MessageEnvelope&)> onJunk;
    std::function<void(const MessageEnvelope&)> onMarkUnread;
    // An unread message was opened by the user: the app marks it read (local
    // store + server). Not raised for a message merely re-selected by a
    // background rebuild (see suppressAutoRead_).
    std::function<void(const MessageEnvelope&)> onMarkRead;
    // The message list's right-click menu: put a message on or off the
    // needs-an-answer list, take it out of the junk mailbox, leave its mailing
    // list, or move it to another folder of the account.
    std::function<void(const MessageEnvelope&, bool needsAnswer)> onSetNeedsAnswer;
    std::function<void(const MessageEnvelope&)> onNotJunk;
    std::function<void(const MessageEnvelope&)> onUnsubscribe;
    std::function<void(const MessageEnvelope&, const std::string& folder)> onMoveTo;
    // The same for several selected messages at once (the row menu with more
    // than one row selected, the Delete key): all of one account and folder.
    // One message always goes to the single-message callbacks above.
    std::function<void(const std::vector<MessageEnvelope>&)> onDeleteMany;
    std::function<void(const std::vector<MessageEnvelope>&)> onJunkMany;
    std::function<void(const std::vector<MessageEnvelope>&)> onNotJunkMany;
    std::function<void(const std::vector<MessageEnvelope>&, bool read)> onMarkMany;
    std::function<void(const std::vector<MessageEnvelope>&, const std::string& folder)> onMoveManyTo;
    // The message list's right-click menu offers "Add to contacts" for a
    // sender not in the address book and "Edit contact" for one that is.
    // "Add to contact group ▸": file the sender (added to the address book
    // first when new) in a section or one of the user's groups, which
    // `contactGroups` lists.
    std::function<void(const MessageEnvelope&, const ContactPlace&)> onAddToContactGroup;
    std::function<std::vector<GroupCount>()> contactGroups;
    std::function<void(const MessageEnvelope&)> onAddContact;
    std::function<void(const MessageEnvelope&)> onEditContact;
    std::function<void(const std::string& subject, const std::string& raw)> onViewSource;
    // The reading pane's links (MessagePreview::onLinksShown / onLinkHovered).
    std::function<void(const std::vector<MessageLink>&)> onLinksShown;
    std::function<void(const std::string& href)> onLinkHovered;
    // A clicked mail address in the reading pane (MessagePreview::onComposeTo).
    std::function<void(const std::string& selfName, const std::string& selfAddr,
                       const std::string& mailtoHref)> onComposeTo;
    // Forwarded to the preview: which senders' remote images load without asking.
    std::function<bool(const std::string& address)> remoteImagesAllowed;
    std::function<void(const std::string& address)> onAlwaysAllowRemoteImages;
    // Forwarded too: whether a remote picture's host is a trusted website.
    std::function<bool(const std::string& url)> remoteImageHostTrusted;

    // The folder tree selected a folder under a different account: the app
    // updates the selected account (and the account bar) without re-showing the
    // inbox, so the tree's chosen folder stays open.
    std::function<void(const std::string& accountId)> onSelectAccount;
    // A folder was opened from the tree: the app may lazily sync it if it has
    // never been fetched (only the inbox is synced up front).
    std::function<void(const std::string& accountId, const std::string& folder)> onOpenFolder;
    // The folder tree's right-click menu. Add folder: a new folder below
    // `parent` (a folder's full name), or at the top of the account when
    // `parent` is empty - the menu of the account row or its inbox. Delete
    // folder: `folder` and the mail in it (the menu offers it only where
    // CanDeleteFolder allows). The app asks for the name, or for a yes.
    std::function<void(const std::string& accountId, const std::string& parent)> onAddFolder;
    std::function<void(const std::string& accountId, const std::string& folder)> onDeleteFolder;
    // The entries of that menu for the tree row `nodeId`: a header naming the
    // account or folder, Add folder…, and Delete folder… (greyed, with the
    // reason as its tooltip, where the folder cannot be deleted). Empty for a
    // row that is no account or folder.
    std::vector<UltraCanvas::MenuItemData> FolderMenuItems(const std::string& nodeId);

private:
    // Layout ----------------------------------------------------------------
    void ApplyContentLayout();          // (re)build contentHost_ per readingPane_
    void BuildListBox();                // listBox_ + list_ + model_ + delegate_
    void BuildMessageBox();             // messageBox_ + preview_
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildBackBar();
    void OpenMessageInPlace();          // Gmail mode: show the message, hide the list
    void ShowListInPlace();             // Gmail mode: back to the list

    // Folder tree -----------------------------------------------------------
    void RebuildFolderTree();
    // The account's folders as the store has them and, where drafts are kept
    // here and the server has no Drafts folder, one for them.
    std::vector<Folder> FoldersOf(const std::string& accountId) const;
    bool IsLocalFolder(const std::string& accountId, const std::string& folder) const;
    // What a folder is called on screen: the server's name for it, or - for
    // the one made up here - "Drafts" in the reader's language.
    std::string FolderTitle(const std::string& accountId, const std::string& folder,
                            const std::string& delimiter) const;
    // The folder the kept drafts of the account are listed in; "" for none.
    std::string DraftsFolderOf(const std::string& accountId) const;
    // Adds the kept drafts to `mail` when the folder on screen is that one.
    void AddLocalDrafts(std::vector<MessageEnvelope>& mail);
    const DraftStore* drafts_ = nullptr;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> addFolderButton_;   // under the tree
    // Apply the folder tree width chosen in SetFolderTreeWidth. Fitting needs
    // the window's render context to measure the text: without one yet it
    // tries once more on the next turn of the event loop (allowRetry).
    void ApplyFolderTreeWidth(bool allowRetry = true);
    void SelectFolderNode(const std::string& accountId, const std::string& folder);
    // The right-click menu of a tree row (onAddFolder, onDeleteFolder); kept
    // alive while it is open.
    void ShowFolderMenu(UltraCanvas::TreeNode* node, const UltraCanvas::UCEvent& event);
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> treeMenu_;
    bool treeCurrentAccountOnly_ = false;

    // Message list ----------------------------------------------------------
    // `markTopRead` marks the auto-selected top message read (a reading-pane
    // folder switch, where showing it counts as reading it); a background
    // rebuild passes false so newly-arrived mail is not silently marked read.
    // Refreshing the folder already on screen reconciles the rows in place
    // (DiffListFromStore); a folder/account switch or an empty list rebuilds.
    void RebuildList(bool markTopRead = false);
    // `keepView`: a refresh nobody asked for (the fallback of the in-place
    // update) - the list stays scrolled where it is and is not brought back
    // to the selected row.
    void FullRebuild(bool markTopRead, bool keepView = false);
    // Reconcile the visible rows to the store's current state (post-sync) without
    // a clear+rebuild: insert new messages, remove deleted ones, update changed
    // read state — keeping selection and scroll. Falls back to FullRebuild on a
    // near-total turnover (e.g. a UIDVALIDITY renumber).
    void DiffListFromStore(bool markTopRead);
    // Build one row's model item + parallel state (shared by rebuild / insert).
    void BuildMessageRow(const MessageEnvelope& m, const std::set<int64_t>& waitingUids,
                         UltraCanvas::MultiColumnListItem& outItem,
                         MailRowState& outState, SenderBadge& outBadge) const;
    // In-place row mutation (model + messages_/rowStates_/rowBadges_/security_):
    void InsertMessageRowAt(int row, const MessageEnvelope& m,
                            const std::set<int64_t>& waitingUids);
    void RemoveRowByUid(int64_t uid);
    void UpdateRowFlags(int row, uint32_t newFlags);
    // Re-draw one row's cell-0 text (sender + ●/↩ glyphs) from its current state.
    void RefreshRowText(int row);
    // The row `m` belongs at in the list as it is sorted (sort_).
    // The whole text of a list cell that cut it off - the sender's name and
    // address, the subject or the date - for its tooltip; empty for others.
    std::string CellTooltip(int row, int column) const;
    int SortedInsertPos(const MessageEnvelope& m) const;
    // What the order is worked out from: the sender and subject as the row
    // shows them, the badge's kind.
    MessageSortText SortText() const;
    // Put the rows on screen into sort_'s order, keeping the selection.
    void ApplySort();
    // The header's ▲/▼ for sort_.
    void ShowSortIndicator();
    // Show `row` in the reading pane once the list has been painted: the pane
    // (an HTML message's layout) is the slow part of showing a folder, and the
    // list should not wait for it. `markRead` as for SelectRowImpl.
    void PreviewAfterPaint(int row, bool markRead);
    uint64_t previewToken_ = 0;   // the latest PreviewAfterPaint wins
    std::function<void()> pendingPreview_;   // the one it posted (ShowPendingPreviewNow)
    // Make the messages around the selected one ready to be opened, once the
    // selection has rested on it for a moment: an arrow key held down passes
    // rows nobody reads.
    void PrefetchSoon();
    void PrefetchAround();
    // PrefetchRows around the selected message, as messages.
    std::vector<MessageEnvelope> MessagesAround() const;
    uint64_t prefetchToken_ = 0;   // the latest PrefetchSoon wins
    // The next message shown follows an account switch: the timing trace
    // reports it with its steps however fast it was (a click on a message
    // only when it was slow).
    bool traceNextPreview_ = false;
    // Clear the unread ● and dim one row in place (keeps the ↩ waiting glyph).
    void MarkRowRead(int row);
    // The badge for one message, from the address book, the brand registry and
    // the stored content-scan verdict.
    SenderBadge BadgeFor(const MessageEnvelope& m) const;
    // Its class alone (sorting and filtering need no icon or tooltip).
    SenderClass ClassFor(const MessageEnvelope& m) const;
    // True when the folder on screen is the account's junk/spam mailbox (a
    // message sitting in it is spam by the server's own verdict).
    bool CurrentFolderIsJunk() const;
    // Re-draw one row's badge after the reading pane scanned that message's
    // body for the first time.
    void RefreshRowBadge(const MessageEnvelope& message, const MessageSecurity& security);
    // The same for a known row; false when there is no such row.
    bool ApplyRowSecurity(std::size_t row, const MessageSecurity& security);
    void UpdateListTitle();
    // Show the message at `row` in the preview. The public entry marks it read
    // unless a programmatic (background) selection is in progress; SelectRowImpl
    // takes the decision explicitly so the reading-pane auto-preview can opt in.
    void SelectRow(int row);
    void SelectRowImpl(int row, bool markRead);

    LocalStore*                  store_ = nullptr;
    std::vector<Account>         accounts_;
    std::string                  curAccount_;
    std::string                  curFolder_ = "INBOX";
    std::vector<MessageEnvelope> messages_;    // list rows, in list order
    // The address book index (SetContacts): which menu entry a sender gets.
    ContactIndex contacts_;
    // The row's right-click menu; kept alive while it is open.
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> rowMenu_;
    void ShowRowMenu(int row, const UltraCanvas::UCEvent& event);
    // Its entries when several rows are selected and one of them was clicked:
    // what can be done to all of them at once.
    void AddSelectionMenuItems(const std::vector<MessageEnvelope>& mail);
    // "Move to folder ▸" for `mail` (all of one account and folder).
    std::vector<UltraCanvas::MenuItemData> MoveToItems(const std::vector<MessageEnvelope>& mail);
    // The rows selected, ascending.
    std::vector<int> SelectedRows() const;
    // An action from this view takes `mail` out of the list (delete, spam,
    // move): when the message being read goes with it, the next one is shown
    // instead of an empty pane (leavingUids_).
    void NoteLeaving(const std::vector<MessageEnvelope>& mail);
    void RaiseDelete(const std::vector<MessageEnvelope>& mail);
    void RaiseJunk(const std::vector<MessageEnvelope>& mail, bool junk);
    void RaiseMove(const std::vector<MessageEnvelope>& mail, const std::string& folder);
    std::set<int64_t> leavingUids_;
    // The messages being deleted (MarkDeleting), "account\nfolder\nuid": a
    // refresh of the list keeps their rows red until the server has answered.
    std::set<std::string> deleting_;
    static std::string DeletingKey(const MessageEnvelope& m);
    void ShowDeletingRows();         // rowStates_ follow deleting_, repainted
    bool deletedReloadPosted_ = false;

    // What a refresh of the list keeps: where it is scrolled to (the rows at
    // the top of the view, by UID - rows may arrive or go above them), which
    // messages are selected, and the ones after the message being read, the
    // first of which is shown when that one was deleted or moved.
    struct ListViewState {
        bool                 scrolled = false;   // false: at the top, and stays there
        std::vector<int64_t> topUids;            // from the first row in view on
        int                  within = 0;         // how far that row is scrolled past
        std::set<int64_t>    selectedUids;
        std::vector<int64_t> afterShown;
    };
    ListViewState CaptureListView() const;
    void RestoreListScroll(const ListViewState& state);
    // The row of the first of `uids` still in the list; -1 when none is.
    int FirstRowOf(const std::vector<int64_t>& uids) const;
    // The message being read left the list. Taken out from here
    // (leavingUids_): the one after it is selected and, in the reading pane,
    // shown. Gone from the server: the pane is emptied.
    void ShownMessageGone(const ListViewState& state);
    // "Show emails ▸" entries; `senderAddr` adds "Same sender".
    std::vector<UltraCanvas::MenuItemData> ShowEmailsItems(const std::string& senderAddr);
    // The sender and the address book: Add to contact group ▸, and Add to
    // contacts or Edit contact - in the list's menu and the reading pane's.
    std::vector<UltraCanvas::MenuItemData> AddressBookItems(const MessageEnvelope& m);
    // The reading pane's sender menu: copy the address, show the sender's
    // mail, the address book, spam.
    std::vector<UltraCanvas::MenuItemData> SenderMenuItems(const MessageEnvelope& m);
    // Always trust / Block this sender / Block everything from the domain -
    // or their undoing - for both menus.
    std::vector<UltraCanvas::MenuItemData> SenderListItems(const MessageEnvelope& m);
    std::string mailDir_;
    uint64_t    rescanToken_ = 0;
    std::vector<MailRowState>    rowStates_;    // parallel to messages_ / list rows
    std::vector<SenderBadge>     rowBadges_;    // parallel to messages_ / list rows
    // The stored scan verdicts of the folder on screen, by UID — one query per
    // list rather than one per row.
    std::map<int64_t, MessageSecurity> security_;
    MessageFilter                filter_;
    MessageCriteria              criteria_;
    // The funnel beside the search field and the panel it opens, under the
    // field: an address, the subject, the first and the last day.
    std::shared_ptr<UltraCanvas::UltraCanvasButton>     filterButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer>  filterPanel_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  filterAddress_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>  filterSubject_;
    std::shared_ptr<UltraCanvas::UltraCanvasDatePicker> filterFrom_;
    std::shared_ptr<UltraCanvas::UltraCanvasDatePicker> filterTo_;
    bool                         filterPanelOpen_ = false;
    // True while SetCriteria writes the conditions into the panel's fields:
    // each field reports its change, and reading the panel back between two
    // of them would mix the new conditions with the old.
    bool                         fillingFilterPanel_ = false;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildFilterPanel();
    void CriteriaFromPanel();        // the fields changed: narrow the list
    void ShowFilterState();          // the funnel lit, the panel shown or hidden
    MessageFilter                reportedFilter_;   // the last onFilterChanged gave,
    std::string                  reportedAccount_;  // and for which account
    void ReportFilter();
    // The filter an account was left with - the "Show emails" kind with the
    // folder it was set in, the panel's conditions and what the search field
    // holds - by account. Another
    // account's list starts unfiltered; coming back (its card, the tree) puts
    // the filter on again and asks whether to keep it. A counter of the account
    // bar sets a filter of its own and drops the parked one; OpenMessage (a
    // click on the new-mail notification) leaves it parked for the next visit.
    struct ParkedFilter {
        std::string     folder;     // the kind holds in this folder only
        MessageFilter   filter;
        MessageCriteria criteria;
        std::string     search;
    };
    std::map<std::string, ParkedFilter> parkedFilters_;
    // Whether anything narrows the list: any of the three.
    bool Narrowed() const {
        return filter_.Active() || criteria_.Active() || !searchWords_.empty();
    }
    ParkedFilter CurrentFilter() const { return {curFolder_, filter_, criteria_, searchText_}; }
    void ClearFilter();              // all three off; the list is not rebuilt
    std::string                  askFilterAccount_;     // asked about once its list is shown
    bool                         quietAccountSwitch_ = false;   // OpenMessage
    void ParkFilter();               // leaving curAccount_ (curFolder_ still its own)
    void UnparkFilter();             // arrived: curAccount_ and curFolder_ set, list not rebuilt
    void AskKeepFilter();            // posts the question below
    void OpenKeepFilterQuestion();   // "Keep filter" / "Reset filter"
    bool                         askPosted_ = false;
    void PutCriteria(MessageCriteria criteria);   // criteria_ and the panel's fields, no rebuild
    std::string DescribeFilter(const MessageFilter& filter, const MessageCriteria& criteria,
                               const std::string& search) const;
    MessageSort                  sort_;
    // True while the list's selection is set by code (a rebuild, a re-sort):
    // the selection callback then neither shows the row nor marks it read -
    // whoever set it decides that. Without it a rebuild rendered the message
    // twice, and every sync that added mail above it rendered it again.
    bool                         programmaticSelection_ = false;
    // The search field above the list and what it holds: every word must occur
    // in the sender's name or address or in the subject (case-insensitive).
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    std::string                  searchText_;
    void PutSearch(const std::string& text);   // into the field too; the list is not rebuilt
    void SetSearchText(const std::string& text);   // the text and its words
    // Its words: as typed, and lower-cased for the messages' text.
    std::vector<std::pair<std::string, std::string>> searchWords_;
    // What the downloaded messages of one folder say (UltraMailBodyText.h),
    // lower-cased, by UID: the search field looks there too. Read off the UI
    // thread the first time a search is typed in the folder and kept until a
    // search in another folder; in memory only, never written anywhere.
    // `folderMail` is the folder's mail before any filter.
    void IndexBodyText(const std::vector<MessageEnvelope>& folderMail);
    std::unordered_map<int64_t, std::string> bodyText_;
    std::unordered_set<int64_t>  bodyTextAsked_;     // read, or being read
    std::string                  bodyTextAccount_;
    std::string                  bodyTextFolder_;
    bool                         bodyTextReading_ = false;
    uint64_t                     bodyTextToken_ = 0;
    bool SearchMatches(const MessageEnvelope& m) const;
    // What the filter needs to know about a message beyond its envelope.
    MessageFacts FactsFor(const MessageEnvelope& m, const std::set<int64_t>& waitingUids,
                          int64_t todayStart) const;
    // Drop the messages the filter does not keep (no-op without a filter).
    void ApplyFilter(std::vector<MessageEnvelope>& messages,
                     const std::set<int64_t>& waitingUids) const;
    SenderBadgeResolver          badges_;
    const SenderIconCache*       icons_ = nullptr;
    std::function<void(const std::string& key)> iconRequester_;
    bool                         curFolderIsJunk_ = false;
    int                          shownUnread_ = 0;
    bool                         readingPane_ = true;
    bool                         suppressTreeCallback_ = false;
    bool                         folderTreeFitToText_ = true;
    int                          folderTreeFixedWidth_ = 200;
    bool                         folderTreeRetryPosted_ = false;
    // True while RebuildList drives a programmatic row selection, so the
    // selection-changed callback does not mark that auto-selected row read.
    bool                         suppressAutoRead_ = false;
    // The message currently shown in the preview, so a rebuild (after a sync)
    // can restore the selection instead of jumping to the newest row. Tracked by
    // identity because row indices change across a rebuild; uids are per-folder,
    // so the folder is kept too (a match only counts within the same folder).
    int64_t                      selectedUid_ = -1;
    std::string                  selectedFolder_;
    // The account/folder the rows currently represent, so RebuildList can tell a
    // same-folder refresh (reconcile in place) from a switch (full rebuild).
    std::string                  loadedAccount_;
    std::string                  loadedFolder_;

    // Folder-tree node id -> (accountId, folderName).
    std::map<std::string, std::pair<std::string, std::string>> folderNodeId_;
    // The rows the user collapsed, by node id. Every rebuild of the tree
    // expands it in full (the rows are new nodes with no state of their own),
    // so without this a folder rescan - one follows every mail check - would
    // reopen what they closed. An id stays in the set while its folder is
    // missing from the tree: a folder renamed on the server and back is not
    // the user opening it.
    std::set<std::string> collapsedFolders_;
    // (accountId + "\n" + folder) -> the separator its name is read by, for
    // every folder in the tree (RebuildFolderTree).
    std::map<std::string, std::string> folderDelims_;
    std::string DelimiterOf(const std::string& accountId, const std::string& folder) const;

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> root_;
    std::shared_ptr<UltraCanvas::UltraCanvasSplitPane>  outerSplit_;
    std::shared_ptr<UltraCanvas::UltraCanvasGroupBox>   folderBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasTreeView>   folderTree_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer>  contentHost_;
    std::shared_ptr<UltraCanvas::UltraCanvasSplitPane>  innerSplit_;   // reading-pane mode
    std::shared_ptr<UltraCanvas::UltraCanvasGroupBox>   listBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasGroupBox>   messageBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer>  backBar_;      // Gmail mode
    std::shared_ptr<UltraCanvas::UltraCanvasListView>   list_;
    std::shared_ptr<UltraCanvas::UltraCanvasMultiColumnListModel> model_;
    std::shared_ptr<UltraCanvas::IItemDelegate>         delegate_;
    MessagePreview preview_;
};

} // namespace UltraMail
