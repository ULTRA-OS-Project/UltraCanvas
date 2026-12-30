// Apps/UltraCloudAdmin/ui/CloudPlans.cpp
// The plans people buy - made, changed, ended and deleted -, and what holds
// for everybody: the free storage, the currency, ChatCube's large files.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "CloudAdminWindow.h"
#include "CloudFormDialog.h"

#include "UltraCanvasCard.h"
#include "UltraCanvasCheckbox.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace UltraCloudAdmin {

using UltraAffiliates::DayText;
using UltraAffiliates::Trimmed;

namespace {
std::string PlanPrice(const std::string& price, const std::string& currency) {
    if (price.empty()) return "-";
    Money amount = Money::Invalid(currency);
    return Money::TryParse(price, amount, currency, MoneyStyle::Plain) ? UltraAffiliates::MoneyText(amount) : price;
}

std::string PlanDay(const std::string& iso) { return iso.empty() ? std::string("-") : DayText(iso); }

std::string PlanName(const Plan& plan) { return plan.title.empty() ? plan.size : plan.title + ", " + plan.size; }

std::string StateText(Plan::State state) {
    switch (state) {
        case Plan::State::OnSale: return TrC("a plan", "On sale");
        case Plan::State::Coming: return TrC("a plan", "Planned");
        case Plan::State::Over: return TrC("a plan", "Ended");
        case Plan::State::Off: return TrC("a plan", "Switched off");
        case Plan::State::TooSmall: return TrC("a plan", "Not shown");
    }
    return {};
}

std::string StateTip(Plan::State state) {
    switch (state) {
        case Plan::State::OnSale: return Tr("People see this plan and can buy it.");
        case Plan::State::Coming: return Tr("It goes on sale on its first day.");
        case Plan::State::Over: return Tr("Its last day has passed. Who has it keeps it.");
        case Plan::State::Off: return Tr("It is not offered. Who has it keeps it.");
        case Plan::State::TooSmall: return Tr("Nobody sees it: everybody has as much storage without paying.");
    }
    return {};
}

// A price as the service takes it; an empty field is none, not nought.
std::optional<std::string> PriceTyped(const std::string& text) { return Trimmed(text).empty() ? std::optional<std::string>("") : NumberTyped(text); }

std::shared_ptr<UltraCanvasDatePicker> PlanDayPicker(const std::string& id, const std::string& iso, const std::string& whenEmpty) {
    auto picker = CreateDatePicker(id, 0, 0, 170, Ui::kControlHeight);
    picker->SetFollowTheme(true);
    picker->SetPlaceholder(whenEmpty);
    if (const std::optional<UCDate> day = DayOfIso(iso)) picker->SetSelectedDate(*day);
    return picker;
}

std::string DayPicked(const UltraCanvasDatePicker& picker) {
    const UCDate day = picker.GetSelectedDate();
    return day.IsValid() ? IsoDay(day) : std::string();
}
} // namespace

// ===========================================================================
// The page
// ===========================================================================
void CloudAdminWindow::BuildPlans() {
    if (plans_) {
        ShowPlans();
        return;
    }
    ShowText(Tr("Loading…"));
}

void CloudAdminWindow::LoadPlans() {
    const int turn = ++plansTurn_;
    refresh_->SetDisabled(true);
    async_.Run([service = Service()]() { return service.GetPlans(); },
               [this, turn](const Result<Plans>& plans) {
                   if (turn != plansTurn_) return;
                   refresh_->SetDisabled(!SignedIn());
                   if (!plans) {
                       Failed(plans.error);
                       return;
                   }
                   plans_ = plans.Value();
                   if (page_ == Page::Plans) ShowPlans();
               });
}

void CloudAdminWindow::ShowPlans() {
    if (!plans_) return;
    UltraCanvasContainer& pane = NewPane();
    const bool change = me_ && me_->mayChange;
    auto head = Ui::MakeRow("clHead");
    head->AddChild(Ui::Grow(Ui::MakeLine("clTitle", TrC("subscriptions for sale", "Plans"), Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold)));
    if (change) {
        auto add = Ui::MakePill("clAdd", Tr("New plan…"), 110, ButtonVariant::Primary);
        add->onClick = [this]() { EditPlan(Plan{}); };
        head->AddChild(add);
    }
    pane.AddChild(head);
    pane.AddChild(Ui::MakeWrapped("clText",
                                  Tr("What people can buy. Every change here is for new buyers: whoever has a plan keeps its size, its name and its price until they cancel it."),
                                  Ui::SizeBody(), LabelVariant::Muted));
    if (me_ && !change)
        pane.AddChild(Ui::MakeWrapped("clReads", TrF("Your role, {0}, reads the plans. An administrator changes them.", RoleLabel(me_->role)), Ui::SizeBody()));
    if (!plans_->selling)
        pane.AddChild(Ui::MakeWrapped("clNotSelling", Tr("The store sells no plan at the moment: its storage or its payment provider is not set up yet."), Ui::SizeBody()));
    AddPlansSection(pane);
    AddSettingsSection(pane);
}

void CloudAdminWindow::AddPlansSection(UltraCanvasContainer& pane) {
    auto section = Ui::MakeSection("clPlans", Tr("All plans"), Tr("On one day a size is on sale once. For a new price from a day on, give the plan a last day and add a copy that begins after it."));
    if (plans_->plans.empty()) {
        section->AddContent(Ui::MakeWrapped("clNone", Tr("There is no plan yet: nobody can buy more than the free storage."), Ui::SizeBody(), LabelVariant::Muted));
        pane.AddChild(section);
        return;
    }
    auto table = std::make_shared<Ui::Table>("clTable",
                                             std::vector<Ui::Column>{{TrC("subscriptions for sale", "Plan")}, {Tr("Size"), true}, {Tr("Per month"), true}, {Tr("Per year"), true}, {Tr("First day")},
                                                                     {Tr("Last day")}, {Tr("Status")}, {Tr("Subscriptions"), true}},
                                             0, 14);
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> tips;
    for (const Plan& plan : plans_->plans) {
        rows.push_back({plan.title.empty() ? plan.size : plan.title, plan.size, PlanPrice(plan.monthly, plans_->settings.currency), PlanPrice(plan.yearly, plans_->settings.currency),
                        PlanDay(plan.starts), PlanDay(plan.ends), StateText(plan.state), UltraLocalisation::FormatInteger(plan.subscribers)});
        tips.push_back(StateTip(plan.state));
    }
    table->SetRows(rows, tips);
    section->AddContent(table);
    if (me_ && me_->mayChange) {
        // What a button does is done to the row that is selected.
        const auto chosen = [this, row = std::weak_ptr<Ui::Table>(table)]() -> std::optional<Plan> {
            const auto rows = row.lock();
            const int at = rows ? rows->SelectedRow() : -1;
            if (at >= 0 && plans_ && static_cast<size_t>(at) < plans_->plans.size()) return plans_->plans[static_cast<size_t>(at)];
            SetNotice(Tr("Select a plan in the table first."), true);
            return std::nullopt;
        };
        const auto edit = [this, chosen]() {
            if (const std::optional<Plan> plan = chosen()) EditPlan(*plan);
        };
        table->onItemDoubleClicked = [edit](int) { edit(); };
        section->AddActionButton("clEdit", Tr("Change…"), edit, 90.0f);
        section->AddActionButton("clCopy", Tr("Copy…"),
                                 [this, chosen]() {
                                     std::optional<Plan> plan = chosen();
                                     if (!plan) return;
                                     // A copy is what comes next: it begins the day after the plan's last one.
                                     const std::optional<UCDate> last = DayOfIso(plan->ends);
                                     plan->id = plan->subscribers = 0;
                                     plan->starts = last ? IsoDay(last->AddDays(1)) : std::string();
                                     plan->ends.clear();
                                     plan->active = true;
                                     EditPlan(*plan);
                                 },
                                 90.0f)
            ->SetTooltip(Tr("A new plan that starts from the one selected, on the day after its last one"));
        section->AddActionButton("clDelete", Tr("Delete…"),
                                 [this, chosen]() {
                                     if (const std::optional<Plan> plan = chosen()) RemovePlan(*plan);
                                 },
                                 90.0f);
    }
    pane.AddChild(section);
}

void CloudAdminWindow::AddSettingsSection(UltraCanvasContainer& pane) {
    auto section = Ui::MakeSection("clSettings", Tr("For everybody"), Tr("A change here counts at once, for the accounts there are, too."));
    const bool change = me_ && me_->mayChange;
    const CloudSettings& now = plans_->settings;
    Ui::Form form("clSet");
    auto free = form.AddLine("free", Tr("Free storage, GB"), Tr("What every account has without paying."), NumberShown(now.freeGigabytes));
    auto currency = form.AddLine("currency", Tr("Currency"), Tr("Of the prices of all plans, as its three letters."), now.currency);
    auto paid = form.AddLine("chatcube_paid", Tr("ChatCube file with a plan, MB"), Tr("The largest file ChatCube sends through the storage of somebody who pays. 1024 MB are 1 GB; 0 is none."),
                             NumberShown(now.chatcubePaid));
    auto unpaid = form.AddLine("chatcube_free", Tr("ChatCube file without a plan, MB"), Tr("The same for somebody with the free storage."), NumberShown(now.chatcubeFree));
    for (const auto& field : {free, currency, paid, unpaid}) {
        field->size.width = CSSLayout::Dimension::Px(140);
        field->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
        field->SetDisabled(!change);
    }
    section->AddContent(form.Element());
    if (change)
        section->AddActionButton("clSetSave", Tr("Save"),
                                 [this, freeIn = std::weak_ptr<UltraCanvasTextInput>(free), currencyIn = std::weak_ptr<UltraCanvasTextInput>(currency),
                                  paidIn = std::weak_ptr<UltraCanvasTextInput>(paid), unpaidIn = std::weak_ptr<UltraCanvasTextInput>(unpaid)]() {
                                     const auto freeField = freeIn.lock(), currencyField = currencyIn.lock(), paidField = paidIn.lock(), unpaidField = unpaidIn.lock();
                                     if (!freeField || !currencyField || !paidField || !unpaidField) return;
                                     const std::optional<std::string> gigabytes = NumberTyped(freeField->GetText()), largest = NumberTyped(paidField->GetText()),
                                                                      smaller = NumberTyped(unpaidField->GetText());
                                     if (!gigabytes || !largest || !smaller) {
                                         SetNotice(Tr("The free storage and the file sizes are numbers from 0 up."), true);
                                         return;
                                     }
                                     Change([service = Service(), settings = CloudSettings{*gigabytes, Trimmed(currencyField->GetText()), *largest, *smaller}]() {
                                                return service.SaveSettings(settings);
                                            },
                                            Tr("What holds for everybody is saved."));
                                 },
                                 90.0f);
    pane.AddChild(section);
}

// ===========================================================================
// Changing
// ===========================================================================
void CloudAdminWindow::EditPlan(const Plan& plan) {
    SetNotice("");
    const std::string currency = plans_ ? plans_->settings.currency : std::string("EUR");
    Ui::Form form("clP");
    if (plan.subscribers > 0)
        form.AddRow("note", "", Ui::MakeWrapped("clPNote", TrN("{n} subscription runs on this plan. It keeps the size, the name and the price it was bought with.",
                                                               "{n} subscriptions run on this plan. They keep the size, the name and the price they were bought with.", plan.subscribers),
                                                Ui::SizeBody()));
    auto title = form.AddLine("title", Tr("Name"), {}, plan.title);
    auto size = form.AddLine("size", Tr("Size, GB"), Tr("All the storage of the account, the free storage included. 1024 GB are 1 TB."),
                             plan.gigabytes.empty() ? std::string() : NumberShown(plan.gigabytes));
    const std::string none = Tr("Empty: it is not sold this way.");
    auto monthly = form.AddLine("monthly", TrF("Price per month, {0}", currency), none, plan.monthly.empty() ? std::string() : NumberShown(plan.monthly));
    auto yearly = form.AddLine("yearly", TrF("Price per year, {0}", currency), none, plan.yearly.empty() ? std::string() : NumberShown(plan.yearly));
    auto starts = PlanDayPicker("clP_starts", plan.starts, Tr("At once"));
    form.AddRow("starts", Tr("First day"), starts, Tr("From when it is sold."));
    auto ends = PlanDayPicker("clP_ends", plan.ends, Tr("No end"));
    form.AddRow("ends", Tr("Last day"), ends, Tr("The last day somebody can buy it. Who has it keeps it."));
    auto active = UltraCanvasCheckbox::CreateCheckbox("clP_active", 0, 0, 0, Ui::kControlHeight, Tr("Offer this plan"), plan.active);
    active->SetFollowTheme(true);
    form.AddRow("active", "", active);

    FormDialog parts = MakeFormDialog("clPlan", plan.id == 0 ? Tr("New plan") : TrF("Change {0}", PlanName(plan)), 580, 610, form, true);
    parts.save->onClick = [this, before = plan, dlg = parts.dialog.get(), open = parts.open, errorOut = parts.error.get(), titleIn = title.get(), sizeIn = size.get(),
                           monthlyIn = monthly.get(), yearlyIn = yearly.get(), startsIn = starts.get(), endsIn = ends.get(), activeIn = active.get()]() {
        const auto refuse = [errorOut](const std::string& why) { errorOut->SetText(why); };
        Plan next = before;
        next.title = Trimmed(titleIn->GetText());
        const std::optional<std::string> gigabytes = NumberTyped(sizeIn->GetText());
        if (!gigabytes || *gigabytes == "0" || gigabytes->find('.') != std::string::npos) {
            refuse(Tr("The size is a whole number of GB from 1 up."));
            return;
        }
        next.gigabytes = *gigabytes;
        const std::optional<std::string> month = PriceTyped(monthlyIn->GetText()), year = PriceTyped(yearlyIn->GetText());
        if (!month || !year) {
            refuse(Tr("A price is a number, or empty."));
            return;
        }
        next.monthly = *month;
        next.yearly = *year;
        next.starts = DayPicked(*startsIn);
        next.ends = DayPicked(*endsIn);
        next.active = activeIn->IsChecked();
        if (next.active && next.monthly.empty() && next.yearly.empty()) {
            refuse(Tr("A plan needs a price per month, a price per year, or both."));
            return;
        }
        if (!next.starts.empty() && !next.ends.empty() && next.ends < next.starts) {
            refuse(Tr("The last day is before the first."));
            return;
        }
        errorOut->SetText("");
        Change([service = Service(), next]() { return service.SavePlan(next); }, Tr("The plan is saved."),
               [dlg, open]() {
                   if (*open) dlg->CloseDialog(DialogResult::OK);
               },
               [refuse, open](const std::string& why) {
                   if (*open) refuse(why);
               });
    };
    ShowFormDialog(parts, window_.get());
    parts.dialog->SetFocusedElement(title.get());
}

void CloudAdminWindow::RemovePlan(const Plan& plan) {
    if (plan.bought) {
        SetNotice(TrF("{0} was bought, so it stays in the books. Give it a last day, or do not offer it any more.", PlanName(plan)), true);
        return;
    }
    SetNotice("");
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Delete {0}? Nobody has bought it.", PlanName(plan)), Tr("Delete the plan"),
        [this, id = plan.id](bool confirmed) {
            if (confirmed) Change([service = Service(), id]() { return service.DeletePlan(id); }, Tr("The plan is deleted."));
        },
        window_.get());
}

} // namespace UltraCloudAdmin
