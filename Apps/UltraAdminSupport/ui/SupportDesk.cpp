// Apps/UltraAdminSupport/ui/SupportDesk.cpp
// The desk: what the team decides beside people's questions - publishers,
// releases and products, affiliates and ads, payouts and tax, UltraVerify's
// checks - and the audit log. The portal describes every list and page of it
// and what somebody may do there (Server/UltraStorePortal, desk/sheets.py);
// this shows them, asks for what an act needs and says what became of it.
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportWindow.h"

#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>

using namespace UltraCanvas;

namespace UltraAdminSupport {

bool SupportWindow::HasDesk(const std::string& kind) const {
    return std::any_of(kinds_.begin(), kinds_.end(), [&kind](const DeskKind& known) { return known.kind == kind; });
}

std::string SupportWindow::AreaOf(const std::string& kind) const {
    for (const DeskKind& known : kinds_)
        if (known.kind == kind) return known.area;
    return {};
}

DeskView SupportWindow::OfDesk() {
    return {window_.get(), async_, Store(), [this](const Target& target) { return Here(target).has_value(); },
            [this](const Target& target) {
                if (const std::optional<Opened> what = Here(target)) OpenFrom(*what);
            },
            [this](const std::string& text) { SetNotice(text); }};
}

// ===========================================================================
// A list
// ===========================================================================
// What stands over it: its filter, words to look for, and what may be done
// there. It stays as it is while that is the same, with the keyboard in it.
void SupportWindow::FillDeskHead() {
    std::string now = deskList_.kind;
    for (const DeskAct& act : deskList_.acts) {   // and what its fields hold by now: the policy in force, the shops without places
        now += "\n" + act.act + act.name + act.intro;
        for (const DeskField& field : act.fields) {
            now += "\n" + field.name + "=" + field.value;
            for (const auto& option : field.options) now += "|" + option.first + CellText(option.second);
        }
    }
    if (!deskList_.blocks.empty()) now += "\n-";
    if (now == deskHead_) return;
    deskHead_ = now;
    listHead_->ClearChildren();
    filter_.reset();
    if (deskList_.searches) {
        auto words = CreateTextInput("suDeskWords", 0, 0, 0, Ui::kControlHeight);
        words->SetPlaceholder(Tr("Look for a name"));
        words->SetText(deskWords_);
        words->onEnterPressed = [this](const std::string& text) {
            deskWords_ = Trimmed(text);
            newList_ = true;
            pages_ = 1;
            Reload();
            return true;
        };
        listHead_->AddChild(words);
    }
    if (deskList_.filters.size() > 1) {
        filter_ = CreateDropdown("suDeskFilter", 0, 0, 0, Ui::kControlHeight);
        filter_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        int index = 0;
        for (const auto& choice : deskList_.filters) {
            if (choice.first == deskList_.filter) index = filter_->GetItemCount();
            filter_->AddItem(CellText(choice.second), choice.first);
        }
        filter_->SetSelectedIndex(index, false);
        filter_->onSelectionChanged = [this](int, const DropdownItem& item) {
            deskFilter_[desk_] = item.value;
            newList_ = true;
            pages_ = 1;
            Reload();
        };
        auto row = Ui::MakeRow("suDeskFilterRow");
        row->AddChild(filter_);
        listHead_->AddChild(row);
    }
    const Opened over{Opened::Kind::Desk, {}, {}, deskList_.kind};
    std::vector<Act> acts = DeskActs(deskList_.acts, over, {}, {});
    if (!deskList_.blocks.empty())
        acts.insert(acts.begin(), {"suDeskOver", Tr("Overview"), [this, over]() {
                                       trail_.clear();
                                       Open(over);
                                   }});
    AddActs(listHead_, "suDeskActs", acts);
    listHead_->SetVisible(deskList_.searches || filter_ || !acts.empty());
}

void SupportWindow::ShowDeskList(const DeskList& list) {
    deskList_ = list;
    FillDeskHead();
    ClearList("");
    for (const DeskRow& row : list.rows) {
        const Opened what{Opened::Kind::Desk, row.id, {}, list.kind};
        std::string line;
        for (const DeskCell& cell : row.line) {
            const std::string text = CellText(cell);
            if (!text.empty()) line += (line.empty() ? "" : "  ·  ") + text;
        }
        const std::string id = "suRow" + std::to_string(cards_.size());
        auto card = MakeEntry(id, CellText(row.title), line, [this, what]() {
            trail_.clear();
            Open(what);
        });
        // Under the line: in most languages they are too long to stand beside a name.
        if (!row.badges.empty()) card->AddContent(MakeBadges(id + ".badges", row.badges));
        card->SetSelected(what == open_);
        cards_.emplace_back(what, card.get());
        list_->AddChild(card);
    }
    const int shown = static_cast<int>(list.rows.size());
    ListFilled(shown, list.total);
    if (list.rows.empty()) listInfo_->SetText(Tr("Nothing here."));
    else if (list.total > shown) listInfo_->SetText(TrF("The first {0} of {1}.", shown, list.total));
    else listInfo_->SetText(TrN("{n} entry", "{n} entries", shown));

    // The figures of all of them are read first, until one is opened.
    const Opened over{Opened::Kind::Desk, {}, {}, list.kind};
    const bool entered = std::exchange(deskEntered_, false) && !list.blocks.empty() && !(open_.kind == Opened::Kind::Desk && open_.desk == list.kind);
    if (entered) trail_.clear();
    if (entered || open_ == over) Open(over, true);
}

// ===========================================================================
// A page
// ===========================================================================
void SupportWindow::LoadDeskSheet(const Opened& what) {
    if (what.id.empty() && deskList_.kind == what.desk) {
        ShowDeskOverview();
        return;
    }
    if (what.id.empty()) {   // "Back" led to it from another list
        ShowView(View::Desk, what.desk);
        return;
    }
    async_.Run([store = Store(), what]() { return store.GetDeskSheet(what.desk, what.id); },
               [this, turn = openTurn_](const Result<DeskSheet>& sheet) {
                   if (turn != openTurn_) return;
                   if (sheet) {
                       ShowDeskSheet(sheet.Value());
                       return;
                   }
                   ShowNothing(sheet.error.message);
                   if (sheet.error.status == 401) Failed(sheet.error);
               });
}

void SupportWindow::ShowDeskOverview() {
    StartDetail();
    detailPane_->AddChild(Ui::MakeWrapped("suDeskTitle", DeskText(deskList_.name), Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));
    AddBlocks(detailPane_, "suDeskOver", deskList_.blocks, OfDesk());
}

void SupportWindow::ShowDeskSheet(const DeskSheet& sheet) {
    const int place = shownSheet_ == open_ ? detailPane_->GetVerticalScrollPosition() : 0;   // the same page again, after something was done
    StartDetail();
    shownSheet_ = open_;
    auto head = Ui::MakeRow("suDeskHead");
    head->size.height = CSSLayout::Dimension::Auto();
    head->layout.SetFlexAlignItems(CSSLayout::AlignItems::Start);
    auto title = Ui::MakeWrapped("suDeskTitle", CellText(sheet.title), Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold);
    title->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    head->AddChild(title);
    if (!sheet.badges.empty()) head->AddChild(MakeBadges("suDeskBadges", sheet.badges));
    detailPane_->AddChild(head);
    std::string about;
    for (const DeskKind& kind : kinds_)
        if (kind.kind == sheet.kind) about = DeskText(kind.name);
    if (const std::string more = CellText(sheet.about); !more.empty()) about += "  ·  " + more;
    detailPane_->AddChild(Ui::MakeWrapped("suDeskAbout", about, Ui::SizeSmall(), LabelVariant::Muted));

    std::vector<Act> acts = DeskActs(sheet.acts, open_, CellText(sheet.title), sheet.version);
    if (OfTheWeb(sheet.page)) acts.push_back({"suDeskPage", Tr("Open its page"), [url = sheet.page]() { OpenURL(url); }, ButtonVariant::Ghost});
    AddActs(detailPane_, "suDeskSheetActs", acts);
    AddBlocks(detailPane_, "suDesk", sheet.blocks, OfDesk());
    if (place > 0) detailPane_->ScrollToVertical(place);
}

// ===========================================================================
// What is done there
// ===========================================================================
std::vector<Act> SupportWindow::DeskActs(const std::vector<DeskAct>& acts, const Opened& at, const std::string& about, const std::string& version) {
    std::vector<Act> buttons;
    for (const DeskAct& act : acts) {
        const bool asks = !act.fields.empty() || !act.intro.empty() || act.code;
        buttons.push_back({"suDo-" + act.act, asks ? TrF("{0}...", DeskText(act.name)) : DeskText(act.name),
                           [this, act, at, about, version]() {
                               if (!act.code) {
                                   DoDeskAct(act, at, about, version);
                                   return;
                               }
                               // Whether the factor is on may have to be asked first, and something else be open by then.
                               WithFactor([this, act, at, about, version]() {
                                   if ((at.id.empty() || open_ == at) && !app_.HasActiveModalWindow()) DoDeskAct(act, at, about, version);
                               });
                           },
                           act.tone == "main" ? ButtonVariant::Primary : ButtonVariant::Standard});
    }
    return buttons;
}

void SupportWindow::DoDeskAct(const DeskAct& act, const Opened& at, const std::string& about, const std::string& version) {
    if (act.fields.empty() && act.intro.empty() && !act.code) {
        async_.Run([store = Store(), act, at, version]() { return store.DoAtDesk(at.desk, at.id, act.act, {}, version); },
                   [this, act, at](const Result<DeskDone>& done) {
                       if (done) DidDeskAct(act, at, done.Value());
                       else Failed(done.error);
                   });
        return;
    }
    UltraAdmin::Action action = ActionOf(act);
    action.about = about;
    UltraAdmin::AskFor<DeskDone>(
        window_.get(), async_, action,
        [store = Store(), act, at, version](const UltraAdmin::Values& values) {
            const auto code = values.find("code");
            return store.DoAtDesk(at.desk, at.id, act.act, FieldsOf(act, values), version, act.code && code != values.end() ? code->second : std::string());
        },
        [this, act, at](const DeskDone& done) { DidDeskAct(act, at, done); });
}

// What is shown this one time first: a page that cannot be read again now
// does not take it away.
void SupportWindow::DidDeskAct(const DeskAct& act, const Opened& at, const DeskDone& done) {
    const std::string said = CellText(done.said);
    SetNotice(said);
    if (done.letter) ShowLetter(window_.get(), said, *done.letter);
    else if (!done.shown.empty()) ShowOnce(window_.get(), DeskText(act.name), said, done.shown, OfDesk());
    RefreshWaiting();
    if (view_ == View::Desk) Reload();
    if (open_ == at && !at.id.empty()) Open(open_, true);
}

} // namespace UltraAdminSupport
