// Apps/UltraMail/ui/UltraMailComposeWindow.h
// The compose surface: To / Cc (/ Bcc) / Subject fields - the recipient
// fields complete names and addresses from the address book - an editable body, the
// attachment strip, and the buttons Send / Cancel / Attach file / Attach cloud
// link. Built from a Draft (blank, reply-prefilled or forward-prefilled) and
// hands an updated Draft back through onSend. "Attach file" reads a local file
// into the draft's attachments; "Attach cloud link" uploads through (or picks
// from) an UltraCloud account and puts the share link into the body.
// The body is plain text or formatted, switched with Plain text | Formatted
// at the end of the formatting toolbar (UltraMailFormatBar, the signature
// editor's tools). A draft with a formatted body - the reply or forward of an
// HTML message, or any draft signed with an HTML signature - opens formatted.
// Plain text shows only the switch; switching back to it drops the formatting
// and pictures, after asking.
// Every compose window has its own view (UltraMailApp keeps one per window),
// held by a shared_ptr: the answers that can come after its window closed -
// the file and cloud pickers, the plain-text question, a Link… or Picture…
// dialog - hold it weakly and find nothing to change.
// A window closed with something written in it asks first whether to keep the
// message in the Drafts folder (AllowClose, onSaveDraft).
// Version: 0.14.0 - InsertLink says until when a link works
// Version: 0.13.0 - the header fields' captions are fitted to the widest
// Version: 0.12.0 - spell checking (UltraMailSpellCheck) and its button;
//                   AllowClose: "Save this email into the Draft folder?"
// Version: 0.11.0 - the Security row: Off | S/MIME | OpenPGP, Sign, Encrypt
//                  (SetSecureMethods; the draft's secureMethod, sign, encrypt)
// Version: 0.10.0 - SetAttachmentsRight, kPreferredWidth; the action row on top
// Version: 0.9.0 - a right click on a recipient suggestion: Edit contact,
//                  Delete address, Set as SPAM (editRecipientContact,
//                  deleteRecipientAddress, markRecipientSpam)
// Version: 0.8.1 - the cloud service is shared, and handed to the cloud link
//                  picker as it is, so its uploads and sign-ins can hold it
// Version: 0.8.0 - To / Cc / Bcc complete from the address book (suggestRecipients);
//                  the Bcc toggle
// Version: 0.7.0 - one view per window: owned by a shared_ptr, late dialog
//                  answers hold it weakly
// Version: 0.6.0 - the full formatting toolbar, and the Plain text | Formatted
//                  switch
// Version: 0.5.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

// UltraCanvas UI headers before engine headers (X11 macro ordering).
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasAutoComplete.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasTextArea.h"

#include "UltraMailAttachmentStrip.h"
#include "UltraMailFormatBar.h"
#include "UltraMailComposer.h"
#include "UltraMailRecipientComplete.h"
#include "UltraMailSpellCheck.h"

#include <UltraCloud/UltraCloudService.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace UltraMail {

// Create it with std::make_shared: Build() hands weak references to itself to
// the dialogs it opens.
class ComposeView : public std::enable_shared_from_this<ComposeView> {
public:
    void SetDraft(Draft draft) { draft_ = std::move(draft); }
    // The window the composer lives in (parent of its file and cloud dialogs).
    void SetParentWindow(UltraCanvas::UltraCanvasWindowBase* window) { parent_ = window; }
    // The cloud service behind "Attach cloud link" (null = button disabled).
    // Shared: the cloud link picker hands it to its upload and sign-in
    // threads, which can outlast this window.
    void SetCloud(std::shared_ptr<UltraCloud::CloudService> cloud) { cloud_ = std::move(cloud); }
    // Signing and encrypting (UltraMailSecureMime.h): the methods this build
    // offers - "S/MIME", "OpenPGP" - set before Build(). Empty: no Security
    // row. A draft already signed or encrypted with a method not offered
    // keeps the row, so the choice is seen and can be undone.
    void SetSecureMethods(std::vector<std::string> methods) { secureMethods_ = std::move(methods); }

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build();
    // The window width at which every formatting tool fits in one row.
    static constexpr int kPreferredWidth = 1140;
    // The attachments in a column at the right of the body (true) or in a
    // row under it (false, the default) - Settings > Reading > Attachments.
    // Before or after Build().
    void SetAttachmentsRight(bool right);
    // Size the view to the window's client area (call on window resize).
    void Resize(float width, float height);

    // Add a local file to the draft's attachments (shown in the strip).
    bool AttachFile(const std::string& path);
    // Put a share link into the body: "<name>: <url>" on its own line, or
    // "<name> (link works until <date and time>): <url>" for one that ends at
    // `expiresAt` (seconds since 1970; 0: no end is known).
    void InsertLink(const std::string& name, const std::string& url, int64_t expiresAt = 0);
    // Open the cloud link picker (what the "Cloud link…" button does).
    void OpenCloudLinkPicker() { ChooseCloudLink(); }

    // The message as it is now.
    Draft CurrentDraft() const { return CollectDraft(); }
    // Whether it differs from the message the window opened with, or from the
    // one kept last (MarkSaved). A signature or a quote put in when it opened
    // is no change, and neither is typing something and deleting it again.
    bool HasUnsavedChanges() const;
    void MarkSaved() { saved_ = CurrentState(); }

    // For the window's onWindowClosing: whether it may close now. True when
    // nothing was written, or the message has been sent (CloseWithoutAsking).
    // Otherwise false, and the question "Save this email into the Draft
    // folder?" opens: Yes hands the message to onSaveDraft and closes the
    // window, No closes it, Escape goes back to writing.
    bool AllowClose();
    // Said under the question, for a message whose answers mean something
    // else than usual (one of the outbox). Empty: where a draft is kept.
    void SetCloseHint(std::string hint) { closeHint_ = std::move(hint); }
    // Closes the window as it is: the message has been sent.
    void CloseWithoutAsking();
    // The message could be kept: true, and the window closes. False - said to
    // the user by then - and it stays open, so nothing written is lost.
    std::function<bool(const Draft&)> onSaveDraft;

    // Raised when Send is clicked, with the edited draft.
    std::function<void(const Draft&)> onSend;
    // Raised when Cancel is clicked.
    std::function<void()> onCancel;
    // The address-book matches for the recipient being typed (`query`, the
    // part after the last comma of `fieldText`). Set before Build(); unset,
    // the recipient fields complete nothing.
    std::function<std::vector<RecipientSuggestion>(const std::string& query,
                                                   const std::string& fieldText)>
        suggestRecipients;
    // The right-click menu of a recipient suggestion, each entry shown only
    // when its callback is set (before Build()). Given the suggestion's bare
    // address, and `done` to call once the address book or the blocked list
    // changed (it may be never, when the user cancels): the field then shows
    // its suggestions again, as they now are.
    using RecipientAction = std::function<void(const std::string& address,
                                               std::function<void()> done)>;
    RecipientAction editRecipientContact;     // "Edit contact…"
    RecipientAction deleteRecipientAddress;   // "Delete address"
    RecipientAction markRecipientSpam;        // "Set as SPAM"

private:
    // What the writer can change, to tell whether anything was.
    struct State {
        std::string fields;      // recipients, subject, security, attachments
        std::string body;        // as written: plain text, or the HTML
        std::string plainBody;   // the text alone
        bool        formatted = false;
        bool operator==(const State& o) const {
            // Switched between plain and formatted: the same text is no change.
            return fields == o.fields &&
                   (formatted == o.formatted ? body == o.body : plainBody == o.plainBody);
        }
    };
    State CurrentState() const;
    Draft CollectDraft() const;
    void ChooseFileToAttach();
    void ChooseCloudLink();
    // Rebuild the chips and show the attachment row only while there are any.
    void RefreshAttachments();
    // Puts the attachment row under the body, or its column at the right.
    void PlaceAttachments();
    // Switches the body between the plain-text area and the rich editor,
    // carrying the text across. Formatted -> plain drops the formatting, so it
    // asks first when there is something to lose (unless `ask` is false).
    void SetFormatted(bool formatted, bool ask = true);
    // Shows the editor, the tools and the switch position for formatted_.
    void ShowMode();
    // Formatted -> plain text, without asking.
    void SwitchToPlain();
    // The menu of the suggestion `address` in `field`, at the pointer.
    void ShowRecipientMenu(const std::shared_ptr<UltraCanvas::UltraCanvasAutoComplete>& field,
                           const std::string& address, const UltraCanvas::UCEvent& event);

    Draft draft_;
    UltraCanvas::UltraCanvasWindowBase* parent_ = nullptr;
    std::shared_ptr<UltraCloud::CloudService> cloud_;
    AttachmentStrip attachments_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> to_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> cc_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> bcc_;
    std::vector<std::shared_ptr<UltraCanvas::UltraCanvasLabel>> captions_;   // To, Cc, … Security
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> bccRow_;   // shown by the Bcc toggle
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    bccToggle_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> subject_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea>  body_;       // plain drafts
    std::shared_ptr<UltraCanvas::UltraCanvasRichTextEdit> rich_;    // formatted drafts
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> mode_;  // Plain text | Formatted
    // The Security row: Off and the methods offered; Sign, Encrypt.
    std::vector<std::string>                                  secureMethods_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> secureMethod_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>         signBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>         encryptBox_;
    FormatBar formatBar_;
    std::shared_ptr<ComposeSpelling> spelling_;
    State       saved_;
    std::string closeHint_;
    bool closeConfirmed_ = false;      // answered, or sent: close without asking
    bool closeQuestionOpen_ = false;
    bool formatted_ = false;        // which of body_ / rich_ holds the message
    bool switchingMode_ = false;    // SetSelectedIndex from code, not a click
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> attachWrap_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> bodyRow_;    // the editor (and the column)
    bool attachmentsRight_ = false;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> root_;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> recipientMenu_;   // a suggestion's right-click menu
};

} // namespace UltraMail
