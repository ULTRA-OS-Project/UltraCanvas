// Apps/UltraAdminShared/ui/Triage.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "Triage.h"

#include "ActionDialog.h"
#include "Conversation.h"

#include "UltraCanvasFormLayout.h"
#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;
using namespace UltraFeedback;

namespace UltraAdmin {

namespace {

std::string ValueOf(const std::shared_ptr<UltraCanvasDropdown>& picker) {
    const DropdownItem* item = picker ? picker->GetSelectedItem() : nullptr;
    return item ? item->value : std::string();
}

std::string TextOf(const std::shared_ptr<UltraCanvasTextInput>& input) { return input ? Trimmed(input->GetText()) : std::string(); }

DropdownItem GroupHeading(const std::string& text) {
    DropdownItem heading;
    heading.text = text;
    heading.enabled = false;
    return heading;
}

} // namespace

void AddHeading(UltraCanvasContainer& pane, const Item& item, const std::vector<Product>& products) {
    pane.AddChild(Ui::MakeWrapped("trTitle", item.title, Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));

    auto marks = Ui::MakeRow("trMarks", 24);
    marks->AddChild(CreateBadge("trNumber", 0, 0, TrF("Number {0}", item.id), BadgeVariant::Neutral));
    marks->AddChild(CreateBadge("trKind", 0, 0, KindLabel(item.kind), BadgeVariant::Neutral));
    marks->AddChild(CreateBadge("trStatus", 0, 0, StatusLabel(item, true), StatusVariant(item.status)));
    if (!item.priority.empty())
        marks->AddChild(CreateBadge("trPriority", 0, 0, PriorityLabel(item.priority), PriorityVariant(item.priority)));
    if (item.kind != kHelp)
        marks->AddChild(CreateBadge("trPrivate", 0, 0, item.isPrivate ? Tr("Private") : Tr("On the board"),
                                    item.isPrivate ? BadgeVariant::Warning : BadgeVariant::Successful));
    marks->AddStretchSpacer(1);
    pane.AddChild(marks);

    std::string origin = TrF("{0}, {1}", item.authorName, DayText(item.createdAt));
    const std::string product = ProductText(products, item);
    if (!product.empty()) origin = product + "  ·  " + origin;
    if (item.kind != kHelp) origin += "  ·  " + TrN("{n} vote", "{n} votes", item.votes);
    // The language the sender's app spoke: the one a standard reply is filled in.
    if (!item.language.empty()) origin += "  ·  " + TrF("Writes in {0}", LanguageName(item.language));
    pane.AddChild(Ui::MakeWrapped("trOrigin", origin, Ui::SizeSmall(), LabelVariant::Muted));
}

void TriageBox::Build(UltraCanvasContainer& pane, const Item& item, const std::vector<Product>& products, const std::string& me, bool mayWrite,
                      Actions actions) {
    Clear();
    item_ = item;
    products_ = products;
    mayWrite_ = mayWrite;
    const bool help = item.kind == kHelp;

    auto triage = Ui::MakeColumn("trBox", Ui::kInnerGap);
    triage->SetPadding(10, 12, 10, 12);
    triage->SetBorders(1, Ui::Roles().line, 8);
    triage->SetBackgroundColor(Ui::Roles().panel);
    auto grid = CreateFormGrid("trGrid");

    status_ = CreateDropdown("trStatusPick", 0, 0, 0, Ui::kControlHeight);
    {
        int index = 0;
        for (const std::string& status : StatusesOf(item.kind)) {
            if (status == "duplicate" && item.status != "duplicate") continue;   // that is what "Merge" is for
            if (status == item.status) index = status_->GetItemCount();
            status_->AddItem(help ? HelpStatusLabel(status, true) : StatusLabel(status), status);
        }
        status_->SetSelectedIndex(index, false);
    }
    AddFormRow(grid, "trStatusRow", Tr("Status"), status_);

    priority_ = CreateDropdown("trPriorityPick", 0, 0, 0, Ui::kControlHeight);
    {
        int index = 0;
        for (const std::string& priority : Priorities()) {
            if (priority == item.priority) index = priority_->GetItemCount();
            priority_->AddItem(PriorityLabel(priority), priority);
        }
        priority_->SetSelectedIndex(index, false);
    }
    AddFormRow(grid, "trPriorityRow", Tr("Priority"), priority_);

    auto whose = Ui::MakeRow("trWhose");
    assignee_ = CreateTextInput("trAssignee", 0, 0, 0, Ui::kControlHeight);
    assignee_->SetText(item.assignee);
    assignee_->SetPlaceholder(Tr("Nobody yet"));
    assignee_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    whose->AddChild(assignee_);
    auto take = Ui::MakePill("trTake", Tr("Take it"), 80);
    take->SetTooltip(Tr("Put your name in; \"Save\" makes it yours"));
    take->SetDisabled(!mayWrite);
    take->onClick = [in = assignee_.get(), me]() { in->SetText(me); };
    whose->AddChild(take);
    AddFormRow(grid, "trAssigneeRow", Tr("Assigned to"), whose);

    if (!help) {
        release_ = CreateTextInput("trRelease", 0, 0, 0, Ui::kControlHeight);
        release_->SetText(item.releaseTarget);
        release_->SetPlaceholder(Tr("The release it is meant for - the roadmap shows it"));
        AddFormRow(grid, "trReleaseRow", Tr("Release"), release_);

        kind_ = CreateDropdown("trKindPick", 0, 0, 0, Ui::kControlHeight);
        for (size_t i = 0; i < Kinds().size(); ++i) {
            kind_->AddItem(KindLabel(Kinds()[i]), Kinds()[i]);
            if (Kinds()[i] == item.kind) kind_->SetSelectedIndex(static_cast<int>(i), false);
        }
        AddFormRow(grid, "trKindRow", Tr("Kind"), kind_);

        product_ = CreateDropdown("trProductPick", 0, 0, 0, Ui::kControlHeight);
        FillProducts(item.product);
        AddFormRow(grid, "trProductRow", TrC("feedback", "About"), product_);
        component_ = CreateDropdown("trComponentPick", 0, 0, 0, Ui::kControlHeight);
        AddFormRow(grid, "trComponentRow", Tr("Part"), component_);
        productOther_ = CreateTextInput("trProductOther", 0, 0, 0, Ui::kControlHeight);
        productOther_->SetText(item.productOther);
        productOther_->SetPlaceholder(Tr("What \"Other\" is"));
        AddFormRow(grid, "trProductOtherRow", Tr("Other"), productOther_);
        FillComponents();
        product_->onSelectionChanged = [this](int, const DropdownItem&) { FillComponents(); };

        private_ = Ui::MakeCheck("trPrivatePick", Tr("Private: only the sender and the team read it"), item.isPrivate);
        AddFormWideRow(grid, private_);
    }
    triage->AddChild(grid);

    for (UltraCanvasUIElement* control : {static_cast<UltraCanvasUIElement*>(status_.get()), static_cast<UltraCanvasUIElement*>(priority_.get()),
                                          static_cast<UltraCanvasUIElement*>(assignee_.get()), static_cast<UltraCanvasUIElement*>(release_.get()),
                                          static_cast<UltraCanvasUIElement*>(kind_.get()), static_cast<UltraCanvasUIElement*>(product_.get()),
                                          static_cast<UltraCanvasUIElement*>(private_.get())})
        if (control) control->SetDisabled(!mayWrite);
    // An inquiry is never on the board, and a merged item is closed where it went.
    if (private_ && item.kind == "inquiry") private_->SetDisabled(true);

    auto acts = Ui::MakeRow("trActs");
    if (!mayWrite) {
        auto reads = Ui::MakeWrapped("trReadOnly", Tr("Your role reads the feedback and changes nothing."), Ui::SizeSmall(), LabelVariant::Muted);
        reads->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        acts->AddChild(reads);
    } else {
        if (!help && item.kind != "inquiry" && item.status != "duplicate") {
            auto merge = Ui::MakePill("trMerge", Tr("Merge into another"), 150);
            merge->SetTooltip(Tr("This repeats another item: its votes move there and it is closed as a duplicate"));
            merge->onClick = std::move(actions.merge);
            acts->AddChild(merge);
        }
        if (!help) {
            auto forward = Ui::MakePill("trForward", Tr("Forward by email"), 140);
            forward->SetTooltip(Tr("Mail this item to a colleague, who answers its sender by email"));
            forward->onClick = std::move(actions.forward);
            acts->AddChild(forward);
        }
        acts->AddStretchSpacer(1);
        auto save = Ui::MakePill("trSave", Tr("Save"), 100, ButtonVariant::Primary);
        save->onClick = std::move(actions.save);
        acts->AddChild(save);
    }
    triage->AddChild(acts);
    pane.AddChild(triage);
}

void TriageBox::Clear() {
    status_.reset();
    priority_.reset();
    kind_.reset();
    product_.reset();
    component_.reset();
    assignee_.reset();
    release_.reset();
    productOther_.reset();
    private_.reset();
    item_ = Item{};
}

// Every product, the internal tools too - the team may file an item under one.
void TriageBox::FillProducts(const std::string& chosen) {
    int index = 0;
    product_->AddItem(Tr("Nothing in particular"), "");
    auto addGroup = [&](const std::string& heading, const std::string& kind) {
        bool first = true;
        for (const Product& p : products_) {
            if (p.kind != kind) continue;
            if (first) product_->AddItem(GroupHeading(heading));
            first = false;
            if (p.id == chosen) index = product_->GetItemCount();
            product_->AddItem(p.internal ? TrF("{0} (internal)", p.name) : p.retired ? TrF("{0} (retired)", p.name) : p.name, p.id);
        }
    };
    addGroup(Tr("Apps"), "app");
    addGroup(Tr("Framework and libraries"), "library");
    product_->AddSeparator();
    // One the list does not have - not read yet, or taken out: it stays what the item is about.
    if (!chosen.empty() && chosen != kOtherProduct && !FindProduct(products_, chosen)) {
        index = product_->GetItemCount();
        product_->AddItem(chosen, chosen);
    }
    if (chosen == kOtherProduct) index = product_->GetItemCount();
    product_->AddItem(Tr("Other"), kOtherProduct);
    product_->SetSelectedIndex(index, false);
}

void TriageBox::FillComponents() {
    if (!component_ || !product_) return;
    const std::string chosen = ValueOf(product_);
    const Product* product = FindProduct(products_, chosen);
    component_->ClearItems();
    component_->AddItem(Tr("No part named"), "");
    int index = 0;
    if (product)
        for (const std::string& c : product->components) {
            if (chosen == item_.product && c == item_.component) index = component_->GetItemCount();
            component_->AddItem(c, c);
        }
    component_->SetSelectedIndex(index, false);
    component_->SetDisabled(!mayWrite_ || !product || product->components.empty());
    if (productOther_) productOther_->SetDisabled(!mayWrite_ || chosen != kOtherProduct);
}

ItemChange TriageBox::Change() const {
    ItemChange change;
    if (!status_) return change;
    auto differs = [](const std::string& now, const std::string& before, std::optional<std::string>& into) {
        if (now != before) into = now;
    };
    if (kind_) differs(ValueOf(kind_), item_.kind, change.kind);
    // A kind that changed has statuses of its own: the service starts it at "new".
    if (!change.kind) differs(ValueOf(status_), item_.status, change.status);
    differs(ValueOf(priority_), item_.priority, change.priority);
    differs(TextOf(assignee_), item_.assignee, change.assignee);
    if (change.assignee) change.assigneeWas = item_.assignee;
    if (release_) differs(TextOf(release_), item_.releaseTarget, change.releaseTarget);
    if (product_) {
        const std::string product = ValueOf(product_);
        const std::string other = product == kOtherProduct ? TextOf(productOther_) : std::string();
        const std::string component = ValueOf(component_);
        if (product != item_.product || other != item_.productOther || component != item_.component) {
            change.product = product;
            change.productOther = other;
            change.component = component;
        }
    }
    if (private_ && private_->IsChecked() != item_.isPrivate && ValueOf(kind_) != "inquiry") change.isPrivate = private_->IsChecked();
    return change;
}

} // namespace UltraAdmin
