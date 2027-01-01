// Apps/UltraAdminShared/ui/Conversation.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "Conversation.h"

#include "ActionDialog.h"

#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;
using namespace UltraFeedback;

namespace UltraAdmin {

std::string PriorityLabel(const std::string& priority) {
    if (priority == "low") return Tr("Low");
    if (priority == "normal") return Tr("Normal");
    if (priority == "high") return Tr("High");
    if (priority == "urgent") return Tr("Urgent");
    return Tr("No priority");
}

BadgeVariant PriorityVariant(const std::string& priority) {
    if (priority == "urgent") return BadgeVariant::Danger;
    if (priority == "high") return BadgeVariant::Warning;
    return BadgeVariant::Neutral;
}

std::string LanguageName(const std::string& language) {
    const std::string name = UltraLocalisation::NativeName(language);
    return name.empty() ? language : name;
}

namespace {

std::string ValueOf(const std::shared_ptr<UltraCanvasDropdown>& dropdown) {
    const DropdownItem* item = dropdown ? dropdown->GetSelectedItem() : nullptr;
    return item ? item->value : std::string();
}

} // namespace

void AddQuestion(UltraCanvasContainer& pane, UltraCanvasWindowBase* window, Async& async, const Item& item, Files::Fetch fetch, Notice notice) {
    if (!item.body.empty()) pane.AddChild(Ui::MakeWrapped("cvBody", item.body, Ui::SizeBody()));
    int n = 0;
    for (const auto& field : item.fields) {
        const std::string id = "cvField" + std::to_string(n++);
        pane.AddChild(Ui::MakeWrapped(id + "Caption", FieldLabel(field.first), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
        auto value = Ui::MakeWrapped(id, FieldValueText(field.first, field.second), Ui::SizeBody());
        if (field.first == "code" || field.first == "output" || field.first == "api") {
            const FontStyle mono = UltraCanvasTheme::Current().Font(ThemeTextRole::Mono);
            value->SetFont(mono.fontFamily, mono.fontSize);
        }
        pane.AddChild(value);
    }
    if (!item.attachments.empty()) {
        pane.AddChild(Ui::MakeWrapped("cvFilesCaption", Tr("Files"), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
        pane.AddChild(Files::MakeList("cvFile", window, async, item.attachments, std::move(fetch), std::move(notice)));
    }
    if (item.duplicateOf > 0)
        pane.AddChild(Ui::MakeWrapped("cvDuplicate", TrF("Merged into item {0}.", item.duplicateOf), Ui::SizeSmall(), LabelVariant::Muted));
}

void AddThread(UltraCanvasContainer& pane, const Item& item) {
    pane.AddChild(Ui::MakeWrapped("cvThread", Tr("Conversation"), Ui::SizeBody(), LabelVariant::Heading, FontWeight::Bold));
    if (item.entries.empty())
        pane.AddChild(Ui::MakeWrapped("cvNoEntries", Tr("Nobody has answered yet."), Ui::SizeBody(), LabelVariant::Faint));
    for (const Entry& entry : item.entries) {
        const std::string id = "cvEntry" + std::to_string(entry.id);
        if (entry.kind == "status") {
            pane.AddChild(Ui::MakeWrapped(id,
                                          TrF("{0}, {1}: the status is now \"{2}\"", entry.authorName, DayText(entry.createdAt),
                                              item.kind == kHelp ? HelpStatusLabel(entry.body, true) : StatusLabel(entry.body)),
                                          Ui::SizeSmall(), LabelVariant::Muted));
            continue;
        }
        const bool note = entry.kind == "note";
        auto box = Ui::MakeColumn(id, 2);
        box->SetPadding(8, 10, 8, 10);
        box->SetBorders(note ? 2 : 1, note ? Ui::Roles().lineStrong : Ui::Roles().line, 8);
        if (entry.staff) box->SetBackgroundColor(note ? Ui::Roles().well : Ui::Roles().panel);
        const std::string who = note ? TrF("{0} - a note for the team", entry.authorName)
                                : entry.staff ? TrF("{0} (the team)", entry.authorName)
                                              : entry.authorName;
        box->AddChild(Ui::MakeWrapped(id + "Who", TrF("{0}, {1}", who, DayText(entry.createdAt)), Ui::SizeSmall(), LabelVariant::Muted,
                                      FontWeight::Bold));
        box->AddChild(Ui::MakeWrapped(id + "Body", entry.body, Ui::SizeBody()));
        pane.AddChild(box);
    }
}

// ===========================================================================
// The answer
// ===========================================================================
void AnswerBox::Build(UltraCanvasContainer& pane, const Item& item, const std::string& product, const std::vector<StandardReply>& replies,
                      Notice notice, std::function<void()> send) {
    item_ = item;
    item_.entries.clear();   // only what a standard reply is filled in from
    product_ = product;
    replies_ = replies;
    notice_ = std::move(notice);

    auto quick = Ui::MakeRow("cvQuick");
    reply_ = CreateDropdown("cvReply", 0, 0, 0, Ui::kControlHeight);
    reply_->layoutItem.SetFlexGrow(3).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    reply_->SetTooltip(Tr("A standard reply fills the answer in and sets the status that goes with it; change either before sending"));
    FillReplies();
    reply_->onSelectionChanged = [this](int, const DropdownItem&) { UseReply(); };
    quick->AddChild(reply_);
    status_ = CreateDropdown("cvThenStatus", 0, 0, 0, Ui::kControlHeight);
    status_->layoutItem.SetFlexGrow(2).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    status_->AddItem(Tr("Leave the status"), "");
    for (const std::string& status : StatusesOf(item.kind))
        if (status != "duplicate" && status != item.status)
            status_->AddItem(TrF("Set: {0}", item.kind == kHelp ? HelpStatusLabel(status, true) : StatusLabel(status)), status);
    status_->SetSelectedIndex(0, false);
    quick->AddChild(status_);
    pane.AddChild(quick);

    text_ = std::make_shared<UltraCanvasTextArea>("cvAnswer", 0, 0, 0, 96);
    text_->SetWordWrap(true);
    text_->SetBorders(1, Ui::Roles().line, 4);
    text_->SetShowLineNumbers(false);
    text_->SetHighlightSyntax(false);
    text_->SetPlaceholder(item.isPrivate ? Tr("Answer the sender") : Tr("Answer - the sender is told, and the board shows it"));
    text_->layoutItem.SetFlexShrink(0);
    pane.AddChild(text_);
    auto foot = Ui::MakeRow("cvFoot");
    note_ = UltraCanvasCheckbox::CreateCheckbox("cvInternal", 0, 0, 0, Ui::kControlHeight, Tr("A note for the team - the sender does not see it"),
                                                false);
    note_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    foot->AddChild(note_);
    send_ = Ui::MakePill("cvSend", Tr("Send"), 100, ButtonVariant::Primary);
    send_->onClick = std::move(send);
    foot->AddChild(send_);
    pane.AddChild(foot);
}

void AnswerBox::Clear() {
    reply_.reset();
    status_.reset();
    text_.reset();
    note_.reset();
    send_.reset();
    notice_ = nullptr;
}

void AnswerBox::SetBusy(bool busy) {
    if (!send_) return;
    send_->SetDisabled(busy);
    text_->SetReadOnly(busy);
    note_->SetDisabled(busy);
    reply_->SetDisabled(busy);
    status_->SetDisabled(busy);
}

void AnswerBox::SetReplies(const std::vector<StandardReply>& replies) {
    replies_ = replies;
    FillReplies();
}

void AnswerBox::FillReplies() {
    if (!reply_) return;
    reply_->ClearItems();
    reply_->AddItem(Tr("Standard reply"), "");
    for (const StandardReply& reply : replies_)
        if (reply.For(item_.kind)) reply_->AddItem(reply.title, reply.id);
    reply_->SetSelectedIndex(0, false);
}

void AnswerBox::UseReply() {
    if (!reply_ || !text_ || !status_) return;
    const std::string id = ValueOf(reply_);
    for (const StandardReply& reply : replies_) {
        if (reply.id != id) continue;
        text_->SetText(reply.Filled(item_.language, item_.authorName, item_.title, product_), false);
        // The sender's language, when the reply is written in it; else English, and said so.
        const std::string base = item_.language.substr(0, item_.language.find('-'));
        const bool english = reply.LanguageFor(item_.language) == "en";
        if (notice_)
            notice_(english && !base.empty() && base != "en"
                        ? TrF("This reply has no text in {0} yet: the English one is filled in.", LanguageName(item_.language))
                        : std::string());
        if (note_) note_->SetChecked(false);   // a standard reply is for the sender
        // The status it sets - unless the item has it already, or its kind has none such.
        int index = 0;
        for (int i = 0; i < status_->GetItemCount(); ++i) {
            const DropdownItem* choice = status_->GetItem(i);
            if (choice && !reply.status.empty() && choice->value == reply.status) index = i;
        }
        status_->SetSelectedIndex(index, false);
        return;
    }
}

AnswerBox::Draft AnswerBox::Written() const {
    if (!text_) return {};
    return {Trimmed(text_->GetText()), note_->IsChecked(), ValueOf(status_)};
}

void AnswerBox::Write(const Draft& draft) {
    if (!text_) return;
    text_->SetText(draft.text, false);
    note_->SetChecked(draft.note);
    int index = 0;   // a status the item has by now, or its kind no more, is left out
    for (int i = 0; i < status_->GetItemCount(); ++i)
        if (const DropdownItem* choice = status_->GetItem(i); choice && choice->value == draft.status) index = i;
    status_->SetSelectedIndex(index, false);
}

// ===========================================================================
// What was written and not sent
// ===========================================================================
void Drafts::Of(const std::string& operatorId) {
    if (operatorId != operator_) written_.clear();
    operator_ = operatorId;
}

void Drafts::Keep(int64_t item, const AnswerBox& box) {
    if (item == 0) return;
    const AnswerBox::Draft draft = box.Written();
    if (draft.text.empty()) written_.erase(item);
    else written_[item] = draft;
}

void Drafts::Show(int64_t item, AnswerBox& box) const {
    if (const auto at = written_.find(item); at != written_.end()) box.Write(at->second);
    if (sending_.count(item)) box.SetBusy(true);
}

void Drafts::Ended(int64_t item, bool sent) {
    sending_.erase(item);
    if (sent) written_.erase(item);
}

void Drafts::Forget() {
    written_.clear();
    operator_.clear();
}

} // namespace UltraAdmin
