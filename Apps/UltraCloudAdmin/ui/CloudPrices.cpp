// Apps/UltraCloudAdmin/ui/CloudPrices.cpp
// The storage hosters with their prices, and what the payment provider keeps
// of a payment: what the dashboard's costs are reckoned from.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "CloudAdminWindow.h"

#include "UltraCanvasCard.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasModalDialog.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace UltraCloudAdmin {

using UltraAffiliates::DayText;
using UltraAffiliates::Trimmed;

namespace {
constexpr int64_t kThousand = 1000000000, kBinary = 1073741824;

// "0,015 USD" - a price can be finer than a cent, so it is no Money.
std::string Told(const std::string& number, const std::string& currency) { return NumberShown(number) + "\xC2\xA0" + currency; }

bool IsNothing(const std::string& number) { return number.find_first_not_of("0.") == std::string::npos; }

std::string CountOf(const std::string& number) {
    double value = 0;
    if (!TryParseFloat(number, value)) return number;
    return UltraLocalisation::FormatNumber(value, -1);
}

// A dialog with a form, a line for what is wrong, and two buttons. `Close`
// ends it; an answer that arrives after that finds `open` off.
struct FormDialog {
    std::shared_ptr<UltraCanvasModalDialog> dialog;
    std::shared_ptr<UltraCanvasLabel> error;
    std::shared_ptr<UltraCanvasButton> save;
    std::shared_ptr<bool> open = std::make_shared<bool>(true);
};
FormDialog MakeFormDialog(const std::string& id, const std::string& title, int width, int height, const Ui::Form& form, bool scrolls) {
    DialogConfig config;
    config.title = title;
    config.width = width;
    config.height = height;
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    FormDialog out;
    out.dialog = UltraCanvasDialogManager::CreateDialog(config);
    out.dialog->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    out.dialog->SetPadding(18);
    out.dialog->SetFollowTheme(true);
    form.Element()->size.width = CSSLayout::Dimension::Pct(100);   // known before the hints are measured, so that all their lines have room
    if (scrolls) {
        auto column = Ui::MakeScrollColumn(id + "Fields");
        column->SetPadding(2, 12, 2, 2);
        column->AddChild(form.Element());
        out.dialog->AddChild(column);
    } else {
        out.dialog->AddChild(form.Element());
    }
    out.error = Ui::MakeWrapped(id + "Error", "", Ui::SizeBody());
    out.error->SetTextColor(Ui::Roles().danger);
    out.dialog->AddChild(out.error);
    if (!scrolls) out.dialog->AddChild(Ui::Grow(CreateContainer(id + "Space", 0, 0, 0, 0)));
    auto buttons = Ui::MakeRow(id + "Buttons", Ui::kControlHeight + 4);
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill(id + "Cancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg = out.dialog.get()]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    out.save = Ui::MakePill(id + "Save", Tr("Save"), 110, ButtonVariant::Primary);
    buttons->AddChild(out.save);
    out.dialog->AddChild(buttons);
    return out;
}

void ShowFormDialog(const FormDialog& parts, UltraCanvasWindowBase* parent) {
    UltraCanvasDialogManager::ShowDialog(parts.dialog, [open = parts.open](DialogResult) { *open = false; }, parent);
}
} // namespace

// ===========================================================================
// The page
// ===========================================================================
void CloudAdminWindow::BuildPrices() {
    if (prices_) {
        ShowPrices();
        return;
    }
    ShowText(Tr("Loading…"));
}

void CloudAdminWindow::LoadPrices() {
    const int turn = ++pricesTurn_;
    refresh_->SetDisabled(true);
    async_.Run([service = Service()]() { return service.GetPrices(); },
               [this, turn](const Result<Prices>& prices) {
                   if (turn != pricesTurn_) return;
                   refresh_->SetDisabled(!SignedIn());
                   if (!prices) {
                       Failed(prices.error);
                       return;
                   }
                   prices_ = prices.Value();
                   if (page_ == Page::Prices) ShowPrices();
               });
}

void CloudAdminWindow::ShowPrices() {
    if (!prices_) return;
    UltraCanvasContainer& pane = NewPane();
    const bool change = me_ && me_->mayChange;
    auto head = Ui::MakeRow("cpHead");
    head->AddChild(Ui::Grow(Ui::MakeLine("cpTitle", Tr("Storage hosters"), Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold)));
    if (change) {
        auto add = Ui::MakePill("cpAdd", Tr("Add a hoster…"), 130);
        add->onClick = [this]() { EditHoster(Hoster{}); };
        head->AddChild(add);
    }
    pane.AddChild(head);
    pane.AddChild(Ui::MakeWrapped("cpText",
                                  Tr("The dashboard reckons the costs from these prices. A price has the day it begins: a new one leaves the days before as they were."),
                                  Ui::SizeBody(), LabelVariant::Muted));
    if (me_ && !change)
        pane.AddChild(Ui::MakeWrapped("cpReads", TrF("Your role, {0}, reads the prices. An administrator changes them.", RoleLabel(me_->role)), Ui::SizeBody()));
    for (const Hoster& hoster : prices_->hosters) AddHosterSection(pane, hoster);
    if (prices_->hosters.empty()) pane.AddChild(Ui::MakeWrapped("cpNone", Tr("No hoster is entered yet."), Ui::SizeBody(), LabelVariant::Muted));
    AddPaymentsSection(pane);
}

void CloudAdminWindow::AddHosterSection(UltraCanvasContainer& pane, const Hoster& hoster) {
    const std::string id = "cpHoster" + std::to_string(hoster.id);
    std::string note = hoster.inUse ? Tr("The files are stored here now.") : hoster.keptFiles ? Tr("Files were stored here.") : Tr("Nothing has been stored here.");
    if (!hoster.address.empty()) note += "  ·  " + hoster.address;
    auto section = Ui::MakeSection(id, hoster.name, note);
    const bool change = me_ && me_->mayChange;

    std::shared_ptr<Ui::Table> table;
    if (hoster.prices.empty()) {
        section->AddContent(Ui::MakeWrapped(id + "None", Tr("No price is entered: what is stored here is missing from the costs."), Ui::SizeBody(), LabelVariant::Muted));
    } else {
        table = std::make_shared<Ui::Table>(id + "Table",
                                            std::vector<Ui::Column>{{Tr("From")}, {Tr("Per GB and month"), true}, {Tr("Free GB"), true}, {Tr("Per million writes"), true},
                                                                    {Tr("Per million reads"), true}, {Tr("Per GB fetched"), true}, {Tr("Fixed per month"), true},
                                                                    {Tr("Exchange rate"), true}},
                                            0, 8);
        std::vector<std::vector<std::string>> rows;
        std::vector<std::string> tips;
        for (const Price& price : hoster.prices) {
            rows.push_back({DayText(price.validFrom), Told(price.perGigabyte, price.currency), CountOf(price.freeGigabytes), Told(price.perMillionWrites, price.currency),
                            Told(price.perMillionReads, price.currency), Told(price.perGigabyteOut, price.currency), Told(price.monthly, price.currency),
                            price.currency == prices_->currency ? std::string("-") : Told(price.rate, price.currency)});
            std::string tip = TrF("Free every month: {0} GB, {1} writes, {2} reads", CountOf(price.freeGigabytes), CountOf(price.freeWrites), CountOf(price.freeReads));
            if (!IsNothing(price.freeGigabytesOut)) tip += ", " + TrF("{0} GB fetched", CountOf(price.freeGigabytesOut));
            tip += "\n" + TrF("One GB is {0} bytes.", UltraLocalisation::FormatInteger(price.gigabyte));
            tips.push_back(tip);
        }
        table->SetRows(rows, tips);
        section->AddContent(table);
    }
    if (change) {
        // The next price starts from the latest one: most of it stays.
        const auto next = [hoster]() {
            Price price = hoster.prices.empty() ? Price{} : hoster.prices.front();
            price.id = 0;
            price.validFrom = IsoDay(TodayUtc());
            return price;
        };
        section->AddActionButton(id + "Add", Tr("New price…"), [this, hoster, next]() { EditPrice(hoster, next()); }, 110.0f);
        if (table) {
            // The row that is selected, the latest without one.
            const auto chosen = [hoster, row = std::weak_ptr<Ui::Table>(table)]() {
                const auto rows = row.lock();
                const int at = rows ? rows->SelectedRow() : -1;
                return hoster.prices[at >= 0 && static_cast<size_t>(at) < hoster.prices.size() ? static_cast<size_t>(at) : 0];
            };
            section->AddActionButton(id + "Edit", Tr("Change…"), [this, hoster, chosen]() { EditPrice(hoster, chosen()); }, 90.0f)
                ->SetTooltip(Tr("The price that is selected in the table; the latest when none is"));
            section->AddActionButton(id + "Delete", Tr("Delete…"), [this, hoster, chosen]() { RemovePrice(hoster, chosen()); }, 90.0f)
                ->SetTooltip(Tr("The price that is selected in the table; the latest when none is"));
        }
        section->AddActionButton(id + "Name", Tr("Name and address…"), [this, hoster]() { EditHoster(hoster); }, 150.0f);
        if (!hoster.keptFiles && !hoster.inUse) section->AddActionButton(id + "Remove", Tr("Remove the hoster…"), [this, hoster]() { RemoveHoster(hoster); }, 150.0f);
    }
    pane.AddChild(section);
}

void CloudAdminWindow::AddPaymentsSection(UltraCanvasContainer& pane) {
    auto section = Ui::MakeSection("cpPayments", Tr("Payment provider"), Tr("What it keeps of every payment. It keeps it of a payment that is paid back, too."));
    const bool change = me_ && me_->mayChange;
    Ui::Form form("cpPay");
    auto percent = form.AddLine("percent", Tr("Percentage of the payment"), {}, NumberShown(prices_->payments.percent));
    auto fixed = form.AddLine("fixed", TrF("Fixed amount per payment, {0}", prices_->currency), {}, NumberShown(prices_->payments.fixed));
    for (const auto& field : {percent, fixed}) {
        field->size.width = CSSLayout::Dimension::Px(140);
        field->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
        field->SetDisabled(!change);
    }
    section->AddContent(form.Element());
    if (change)
        section->AddActionButton("cpPaySave", Tr("Save"),
                                 [this, percentIn = std::weak_ptr<UltraCanvasTextInput>(percent), fixedIn = std::weak_ptr<UltraCanvasTextInput>(fixed)]() {
                                     const auto percentField = percentIn.lock();
                                     const auto fixedField = fixedIn.lock();
                                     if (!percentField || !fixedField) return;
                                     const std::optional<std::string> share = NumberTyped(percentField->GetText()), amount = NumberTyped(fixedField->GetText());
                                     if (!share || !amount) {
                                         SetNotice(Tr("Both are numbers from 0 up."), true);
                                         return;
                                     }
                                     Change([service = Service(), payments = Payments{*share, *amount}]() { return service.SavePayments(payments); },
                                            Tr("What the payment provider keeps is saved."));
                                 },
                                 90.0f);
    pane.AddChild(section);
}

// ===========================================================================
// Changing
// ===========================================================================
void CloudAdminWindow::Change(std::function<Result<Done>()> change, const std::string& notice, std::function<void()> done,
                              std::function<void(const std::string&)> refused) {
    async_.Run(std::move(change), [this, notice, done = std::move(done), refused = std::move(refused)](const Result<Done>& made) {
        if (!made) {
            if (refused) refused(made.error.message);
            if (!refused || made.error.status == 401) Failed(made.error);
            return;
        }
        if (done) done();
        SetNotice(notice);
        figures_.reset();   // reckoned with the prices before
        LoadPrices();
    });
}

void CloudAdminWindow::EditHoster(const Hoster& hoster) {
    Ui::Form form("cpH");
    auto name = form.AddLine("name", Tr("Name"), {}, hoster.name);
    auto address = form.AddLine("address", Tr("Address"),
                                Tr("What the hoster's endpoints end with, such as r2.cloudflarestorage.com: the store knows by it where the files are."), hoster.address);
    FormDialog parts = MakeFormDialog("cpHoster", hoster.id == 0 ? Tr("Add a hoster") : Tr("Name and address"), 540, 270, form, false);
    parts.save->onClick = [this, id = hoster.id, dlg = parts.dialog.get(), open = parts.open, errorOut = parts.error.get(), nameIn = name.get(), addressIn = address.get()]() {
        const std::string named = Trimmed(nameIn->GetText());
        if (named.empty()) {
            errorOut->SetText(Tr("A hoster needs a name."));
            return;
        }
        errorOut->SetText("");
        Change([service = Service(), id, named, at = Trimmed(addressIn->GetText())]() { return service.SaveHoster(id, named, at); }, Tr("The hoster is saved."),
               [dlg, open]() {
                   if (*open) dlg->CloseDialog(DialogResult::OK);
               },
               [errorOut, open](const std::string& why) {
                   if (*open) errorOut->SetText(why);
               });
    };
    ShowFormDialog(parts, window_.get());
    parts.dialog->SetFocusedElement(name.get());
}

void CloudAdminWindow::EditPrice(const Hoster& hoster, const Price& price) {
    Ui::Form form("cpP");
    const std::string own = prices_ ? prices_->currency : std::string("EUR");
    auto from = CreateDatePicker("cpP_from", 0, 0, 150, Ui::kControlHeight);
    from->SetFollowTheme(true);
    from->SetSelectedDate(DayOfIso(price.validFrom).value_or(TodayUtc()));
    form.AddRow("valid_from", Tr("Valid from"), from);
    auto currency = form.AddLine("currency", Tr("Currency"), Tr("The one the hoster bills in, as its three letters."), price.currency);
    auto rate = form.AddLine("rate", Tr("Exchange rate"), TrF("How much of that currency one {0} buys; 1 for {0} itself.", own), NumberShown(price.rate));
    auto gigabyte = CreateDropdown("cpP_gigabyte", 0, 0, 0, Ui::kControlHeight);
    gigabyte->AddItem(TrF("{0} bytes", UltraLocalisation::FormatInteger(kThousand)), std::to_string(kThousand));
    gigabyte->AddItem(TrF("{0} bytes", UltraLocalisation::FormatInteger(kBinary)), std::to_string(kBinary));
    gigabyte->SetSelectedIndex(price.gigabyte == kBinary ? 1 : 0, false);
    gigabyte->SetAccessibleName(Tr("One GB is"));
    form.AddRow("gigabyte", Tr("One GB is"), gigabyte);

    // The numbers, each with what is free of it right under it.
    struct Line {
        std::string caption, hint;
        std::string Price::*value;
        std::shared_ptr<UltraCanvasTextInput> field;
    };
    auto lines = std::make_shared<std::vector<Line>>(std::vector<Line>{
        {Tr("Storage, per GB and month"), {}, &Price::perGigabyte, nullptr},
        {Tr("GB free every month"), {}, &Price::freeGigabytes, nullptr},
        {Tr("Per million writes"), Tr("Requests that store something; Cloudflare calls them Class A."), &Price::perMillionWrites, nullptr},
        {Tr("Writes free every month"), {}, &Price::freeWrites, nullptr},
        {Tr("Per million reads"), Tr("Requests that fetch something or look; Cloudflare calls them Class B."), &Price::perMillionReads, nullptr},
        {Tr("Reads free every month"), {}, &Price::freeReads, nullptr},
        {Tr("Traffic, per GB fetched"), {}, &Price::perGigabyteOut, nullptr},
        {Tr("Fetched GB free every month"), {}, &Price::freeGigabytesOut, nullptr},
        {Tr("Fixed amount per month"), {}, &Price::monthly, nullptr},
    });
    int number = 0;
    for (Line& line : *lines) line.field = form.AddLine("n" + std::to_string(number++), line.caption, line.hint, NumberShown(price.*line.value));

    FormDialog parts = MakeFormDialog("cpPrice", TrF("Prices of {0}", hoster.name), 620, 640, form, true);
    // The fields are held by the dialog, which holds this click: by a plain pointer, not a second time.
    std::vector<std::pair<UltraCanvasTextInput*, std::string Price::*>> numbers;
    for (const Line& line : *lines) numbers.emplace_back(line.field.get(), line.value);
    parts.save->onClick = [this, id = hoster.id, before = price, numbers, dlg = parts.dialog.get(), open = parts.open, errorOut = parts.error.get(), fromIn = from.get(),
                           currencyIn = currency.get(), rateIn = rate.get(), gigabyteIn = gigabyte.get()]() {
        Price next = before;
        const UCDate day = fromIn->GetSelectedDate();
        if (!day.IsValid()) {
            errorOut->SetText(Tr("Choose the day the price begins."));
            return;
        }
        next.validFrom = IsoDay(day);
        next.currency = Trimmed(currencyIn->GetText());
        next.gigabyte = gigabyteIn->GetSelectedIndex() == 1 ? kBinary : kThousand;
        bool good = true;
        const auto read = [&good](UltraCanvasTextInput* field, std::string& out) {
            const std::optional<std::string> typed = NumberTyped(field->GetText());
            if (typed) out = *typed;
            else good = false;
        };
        read(rateIn, next.rate);
        for (const auto& [field, value] : numbers) read(field, next.*value);
        if (!good) {
            errorOut->SetText(Tr("Every price and every amount is a number from 0 up."));
            return;
        }
        errorOut->SetText("");
        // Another day is another price: the one that was opened goes when it was moved.
        const int64_t moved = before.id != 0 && before.validFrom != next.validFrom ? before.id : 0;
        Change(
            [service = Service(), id, next, moved]() {
                const Result<Done> saved = service.SavePrice(id, next);
                return saved && moved != 0 ? service.DeletePrice(id, moved) : saved;
            },
            Tr("The price is saved."),
            [dlg, open]() {
                if (*open) dlg->CloseDialog(DialogResult::OK);
            },
            [errorOut, open](const std::string& why) {
                if (*open) errorOut->SetText(why);
            });
    };
    ShowFormDialog(parts, window_.get());
}

void CloudAdminWindow::RemoveHoster(const Hoster& hoster) {
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Remove {0} with its prices? Nothing has been stored there.", hoster.name), Tr("Remove the hoster"),
        [this, id = hoster.id](bool confirmed) {
            if (confirmed) Change([service = Service(), id]() { return service.DeleteHoster(id); }, Tr("The hoster is removed."));
        },
        window_.get());
}

void CloudAdminWindow::RemovePrice(const Hoster& hoster, const Price& price) {
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Delete the price of {0} from {1}? The days from then on take the price before it, or have none.", hoster.name, DayText(price.validFrom)),
        Tr("Delete the price"),
        [this, id = hoster.id, row = price.id](bool confirmed) {
            if (confirmed) Change([service = Service(), id, row]() { return service.DeletePrice(id, row); }, Tr("The price is deleted."));
        },
        window_.get());
}

} // namespace UltraCloudAdmin
