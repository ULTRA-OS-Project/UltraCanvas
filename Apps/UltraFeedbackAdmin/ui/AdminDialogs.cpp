// Apps/UltraFeedbackAdmin/ui/AdminDialogs.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AdminDialogs.h"

#include "UltraCanvasCard.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <map>
#include <cctype>
#include <cstdlib>
#include <sstream>

using namespace UltraCanvas;

namespace UltraFeedback {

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

std::string RoleLabel(const std::string& role) {
    if (role == "admin") return Tr("Administrator");
    if (role == "support") return Tr("Support");
    if (role == "reviewer") return Tr("Reviewer");
    if (role == "auditor") return Tr("Auditor");
    return role;
}

namespace {

std::string Trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::shared_ptr<UltraCanvasModalDialog> MakeDialog(const std::string& title, int width, int height) {
    DialogConfig config;
    config.title = title;
    config.width = width;
    config.height = height;
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    dialog->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(18);
    dialog->SetFollowTheme(true);
    return dialog;
}

std::shared_ptr<UltraCanvasLabel> MakeError(const std::string& id) {
    auto error = Ui::MakeWrapped(id, "", Ui::SizeBody());
    error->SetTextColor(Ui::Roles().danger);
    return error;
}

std::shared_ptr<UltraCanvasTextInput> MakeInput(const std::string& id, const std::string& text = {}) {
    auto input = CreateTextInput(id, 0, 0, 0, Ui::kControlHeight);
    input->SetText(text);
    return input;
}

} // namespace

namespace AdminDialogs {

// ===========================================================================
// The sign-in
// ===========================================================================
void SignIn(UltraCanvasWindowBase* parent, const AdminSettings& settings, std::function<void(const AdminSettings&)> onSignedIn) {
    auto dialog = MakeDialog(Tr("Sign in to UltraFeedback Admin"), 560, 470);
    auto* dlg = dialog.get();

    dialog->AddChild(Ui::MakeWrapped("siIntro",
                                     Tr("Sign in with your operator account - the one UltraStore Operator uses. The role it has there decides "
                                        "what you may do here: an auditor reads, everyone else also answers and changes."),
                                     Ui::SizeBody(), LabelVariant::Muted));

    auto grid = CreateFormGrid("siGrid");
    auto email = MakeInput("siEmail", settings.email);
    email->SetInputType(TextInputType::Email);
    AddFormRow(grid, "siEmailRow", Tr("Email"), email);
    auto password = MakeInput("siPassword");
    password->SetInputType(TextInputType::Password);
    AddFormRow(grid, "siPasswordRow", Tr("Password"), password);
    auto code = MakeInput("siCode");
    code->SetPlaceholder(Tr("Only when the account has two-factor sign-in"));
    AddFormRow(grid, "siCodeRow", Tr("Code"), code);
    auto token = MakeInput("siToken");
    token->SetInputType(TextInputType::Password);
    token->SetPlaceholder(Tr("Instead of an account: the service's staff token"));
    AddFormRow(grid, "siTokenRow", Tr("Staff token"), token);
    auto url = MakeInput("siUrl", settings.url);
    AddFormRow(grid, "siUrlRow", Tr("Feedback service"), url);
    auto signInUrl = MakeInput("siSignInUrl", settings.signInUrl);
    AddFormRow(grid, "siSignInUrlRow", Tr("Sign-in service"), signInUrl);
    dialog->AddChild(grid);

    auto error = MakeError("siError");
    dialog->AddChild(error);
    auto spacer = CreateContainer("siSpace", 0, 0, 0, 0);
    spacer->layoutItem.SetFlexGrow(1);
    dialog->AddChild(spacer);

    auto buttons = Ui::MakeRow("siButtons", Ui::kControlHeight + 4);
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill("siCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto go = Ui::MakePill("siGo", Tr("Sign in"), 110, ButtonVariant::Primary);
    buttons->AddChild(go);
    dialog->AddChild(buttons);

    auto result = std::make_shared<AdminSettings>(settings);
    UltraCanvasTextInput* emailIn = email.get();
    UltraCanvasTextInput* passwordIn = password.get();
    UltraCanvasTextInput* codeIn = code.get();
    UltraCanvasTextInput* tokenIn = token.get();
    UltraCanvasTextInput* urlIn = url.get();
    UltraCanvasTextInput* signInUrlIn = signInUrl.get();
    UltraCanvasLabel* errorOut = error.get();
    auto attempt = [dlg, result, emailIn, passwordIn, codeIn, tokenIn, urlIn, signInUrlIn, errorOut]() {
        AdminSettings next = *result;
        next.url = Trimmed(urlIn->GetText());
        next.signInUrl = Trimmed(signInUrlIn->GetText());
        if (next.url.empty()) {
            errorOut->SetText(Tr("Name the feedback service."));
            return;
        }
        const std::string staffToken = Trimmed(tokenIn->GetText());
        if (!staffToken.empty()) {
            next.token = staffToken;
        } else {
            next.email = Trimmed(emailIn->GetText());
            if (next.email.empty() || passwordIn->GetText().empty()) {
                errorOut->SetText(Tr("Enter the email and the password of your operator account."));
                return;
            }
            const auto session = AdminClient::SignIn(next.signInUrl, next.email, passwordIn->GetText(), Trimmed(codeIn->GetText()));
            if (!session) {
                errorOut->SetText(session.error.code == "two_factor_required"
                                      ? Tr("This account has two-factor sign-in: enter the code from your authenticator.")
                                      : session.error.message);
                return;
            }
            next.token = session.Value().token;
        }
        // The feedback service has the last word on the token.
        const auto me = AdminClient(next.url, next.token).Me();
        if (!me) {
            errorOut->SetText(me.error.message);
            return;
        }
        *result = next;
        dlg->CloseDialog(DialogResult::OK);
    };
    go->onClick = attempt;
    password->onEnterPressed = [attempt](const std::string&) {
        attempt();
        return true;
    };

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [result, onSignedIn](DialogResult answer) {
            if (answer == DialogResult::OK && onSignedIn) onSignedIn(*result);
        },
        parent);
    dlg->SetFocusedElement(settings.email.empty() ? email.get() : password.get());
}

// ===========================================================================
// A duplicate merged
// ===========================================================================
void Merge(UltraCanvasWindowBase* parent, Async& async, const AdminClient& service, const Item& duplicate,
           const std::vector<Product>& products, std::function<void(const Item&)> onMerged) {
    auto dialog = MakeDialog(Tr("Merge into another item"), 600, 520);
    auto* dlg = dialog.get();

    dialog->AddChild(Ui::MakeWrapped("mgIntro",
                                     TrF("\"{0}\" says what another item already says. Its votes and followers move to that item, and it "
                                         "is closed as a duplicate; its sender is told.", duplicate.title),
                                     Ui::SizeBody(), LabelVariant::Muted));

    auto row = Ui::MakeRow("mgRow");
    row->AddChild(Ui::MakeLine("mgCaption", Tr("Into item number"), Ui::SizeBody()));
    auto number = MakeInput("mgNumber");
    number->SetInputType(TextInputType::Integer);
    number->SetElementSize(Size2Df(120, Ui::kControlHeight));
    number->layoutItem.SetFlexShrink(0);
    row->AddChild(number);
    row->AddStretchSpacer(1);
    dialog->AddChild(row);

    dialog->AddChild(Ui::MakeWrapped("mgFoundCaption", Tr("Items that resemble it"), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
    auto found = Ui::MakeScrollColumn("mgFound");
    found->AddChild(Ui::MakeWrapped("mgSearching", Tr("Looking…"), Ui::SizeBody(), LabelVariant::Faint));
    dialog->AddChild(found);

    auto error = MakeError("mgError");
    dialog->AddChild(error);
    auto buttons = Ui::MakeRow("mgButtons", Ui::kControlHeight + 4);
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill("mgCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto go = Ui::MakePill("mgGo", Tr("Merge"), 110, ButtonVariant::Primary);
    buttons->AddChild(go);
    dialog->AddChild(buttons);

    auto open = std::make_shared<bool>(true);
    auto target = std::make_shared<Item>();
    UltraCanvasTextInput* numberIn = number.get();
    UltraCanvasLabel* errorOut = error.get();
    UltraCanvasContainer* foundOut = found.get();

    // The items whose titles share words with this one: the same search the
    // board does, over the open items of the same kind.
    AdminListing asked;
    asked.listing.kind = duplicate.kind;
    asked.listing.sort = "top";
    asked.listing.limit = 200;
    async.Run(
        [service, asked]() { return service.Items(asked); },
        [foundOut, numberIn, duplicate, products](const Result<ItemPage>& page) {
            foundOut->ClearChildren();
            // The words of the title that say something (four letters and more).
            std::vector<std::string> words;
            std::istringstream in(duplicate.title);
            for (std::string word; in >> word;) {
                std::string lower;
                for (unsigned char c : word)
                    if (std::isalnum(c) || c >= 0x80) lower += static_cast<char>(std::tolower(c));
                if (lower.size() >= 4) words.push_back(lower);
            }
            int shown = 0;
            if (page) {
                for (const Item& item : page.Value().items) {
                    if (item.id == duplicate.id || item.status == "duplicate" || item.isPrivate != duplicate.isPrivate) continue;
                    std::string title;
                    for (unsigned char c : item.title) title += static_cast<char>(std::tolower(c));
                    int hits = 0;
                    for (const std::string& word : words)
                        if (title.find(word) != std::string::npos) ++hits;
                    if (hits == 0) continue;
                    const std::string id = "mgItem" + std::to_string(item.id);
                    std::string line = TrF("Number {0}", item.id) + "  ·  " + StatusLabel(item.status);
                    const std::string product = ProductText(products, item);
                    if (!product.empty()) line += "  ·  " + product;
                    line += "  ·  " + TrN("{n} vote", "{n} votes", item.votes);
                    auto card = CreateCard(id, item.title, line);
                    card->layoutItem.SetFlexShrink(0);
                    Ui::QuietCard(card);
                    card->onClick = [numberIn, number = item.id]() { numberIn->SetText(std::to_string(number)); };
                    foundOut->AddChild(card);
                    if (++shown >= 12) break;
                }
            }
            if (shown == 0)
                foundOut->AddChild(Ui::MakeWrapped("mgNone", Tr("Nothing resembles it by its title. Type the number of the item it repeats."),
                                                   Ui::SizeBody(), LabelVariant::Faint));
        },
        open);

    go->onClick = [dlg, service, id = duplicate.id, numberIn, errorOut, target]() {
        const long long into = std::atoll(Trimmed(numberIn->GetText()).c_str());
        if (into <= 0) {
            errorOut->SetText(Tr("Choose the item this one repeats, or type its number."));
            return;
        }
        const auto merged = service.Merge(id, into);
        if (!merged) {
            errorOut->SetText(merged.error.message);
            return;
        }
        *target = merged.Value();
        dlg->CloseDialog(DialogResult::OK);
    };

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [open, target, onMerged](DialogResult answer) {
            *open = false;
            if (answer == DialogResult::OK && onMerged) onMerged(*target);
        },
        parent);
    dlg->SetFocusedElement(number.get());
}

// ===========================================================================
// An app or a library
// ===========================================================================
void Forward(UltraCanvasWindowBase* parent, const AdminClient& service, const Item& item, std::function<void(const Item&)> onForwarded) {
    auto dialog = MakeDialog(Tr("Forward by email"), 580, 400);
    auto* dlg = dialog.get();
    dialog->AddChild(Ui::MakeWrapped("fwIntro",
                                     TrF("\"{0}\" is mailed to a colleague with everything its sender wrote. Their answer to that mail goes "
                                         "to the sender, and the item is closed as forwarded.", item.title),
                                     Ui::SizeBody(), LabelVariant::Muted));
    auto grid = CreateFormGrid("fwGrid");
    auto to = MakeInput("fwTo");
    to->SetPlaceholder(Tr("name@example.org"));
    AddFormRow(grid, "fwToRow", Tr("To"), to);
    auto note = std::make_shared<UltraCanvasTextArea>("fwNote", 0, 0, 0, 110);
    note->SetWordWrap(true);
    note->SetShowLineNumbers(false);
    note->SetHighlightSyntax(false);
    note->SetPlaceholder(Tr("A line for the colleague - the sender does not read it"));
    AddFormRow(grid, "fwNoteRow", Tr("Note"), note);
    dialog->AddChild(grid);

    auto error = MakeError("fwError");
    dialog->AddChild(error);
    auto spacer = CreateContainer("fwSpace", 0, 0, 0, 0);
    spacer->layoutItem.SetFlexGrow(1);
    dialog->AddChild(spacer);
    auto buttons = Ui::MakeRow("fwButtons", Ui::kControlHeight + 4);
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill("fwCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto go = Ui::MakePill("fwGo", TrC("mail", "Forward"), 110, ButtonVariant::Primary);
    buttons->AddChild(go);
    dialog->AddChild(buttons);

    auto forwarded = std::make_shared<Item>();
    go->onClick = [dlg, service, id = item.id, forwarded, toIn = to.get(), noteIn = note.get(), errorOut = error.get()]() {
        const std::string address = Trimmed(toIn->GetText());
        if (address.find('@') == std::string::npos) {
            errorOut->SetText(Tr("Give the email address of the colleague."));
            return;
        }
        const auto answer = service.Forward(id, address, Trimmed(noteIn->GetText()));
        if (!answer) {
            errorOut->SetText(answer.error.code == "no_mail" ? Tr("This feedback service has no mail server set up, so nothing can be forwarded.")
                                                             : answer.error.message);
            return;
        }
        *forwarded = answer.Value();
        dlg->CloseDialog(DialogResult::OK);
    };
    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [forwarded, onForwarded](DialogResult answer) {
            if (answer == DialogResult::OK && onForwarded) onForwarded(*forwarded);
        },
        parent);
    dlg->SetFocusedElement(to.get());
}

void EditProduct(UltraCanvasWindowBase* parent, const AdminClient& service, const Product& product, bool isNew,
                 std::function<void(const Product&)> onSaved) {
    auto dialog = MakeDialog(isNew ? Tr("Add an app or a library") : TrF("Change {0}", product.name), 600, 560);
    auto* dlg = dialog.get();

    auto grid = CreateFormGrid("pdGrid");
    auto kind = CreateDropdown("pdKind", 0, 0, 0, Ui::kControlHeight);
    kind->AddItem(Tr("App"), "app");
    kind->AddItem(Tr("Framework or library"), "library");
    kind->SetSelectedIndex(product.kind == "library" ? 1 : 0, false);
    kind->SetDisabled(!isNew);
    AddFormRow(grid, "pdKindRow", Tr("Kind"), kind);
    // The id without its "app." or "lib.": the kind says which.
    const auto dot = product.id.find('.');
    auto id = MakeInput("pdId", dot == std::string::npos ? product.id : product.id.substr(dot + 1));
    id->SetPlaceholder(Tr("Lower-case letters and digits, as in ultramail"));
    id->SetDisabled(!isNew);
    AddFormRow(grid, "pdIdRow", Tr("Short name"), id);
    auto name = MakeInput("pdName", product.name);
    AddFormRow(grid, "pdNameRow", Tr("Name"), name);
    auto description = MakeInput("pdDescription", product.description);
    description->SetPlaceholder(Tr("A few words the form shows beside the name"));
    AddFormRow(grid, "pdDescriptionRow", Tr("Description"), description);
    auto assignee = MakeInput("pdAssignee", product.assignee);
    assignee->SetPlaceholder(Tr("Who looks after it"));
    AddFormRow(grid, "pdAssigneeRow", Tr("Maintainer"), assignee);
    auto components = std::make_shared<UltraCanvasTextArea>("pdComponents", 0, 0, 0, 120);
    components->SetShowLineNumbers(false);
    components->SetHighlightSyntax(false);
    std::string lines;
    for (const std::string& c : product.components) lines += c + "\n";
    components->SetText(lines, false);
    components->SetPlaceholder(Tr("One part a line - the form then asks which part"));
    AddFormRow(grid, "pdComponentsRow", Tr("Parts"), components);
    auto internal = UltraCanvasCheckbox::CreateCheckbox("pdInternal", 0, 0, 0, Ui::kControlHeight,
                                                        Tr("An internal tool: the form does not offer it"), product.internal);
    AddFormWideRow(grid, internal);
    auto retired = UltraCanvasCheckbox::CreateCheckbox("pdRetired", 0, 0, 0, Ui::kControlHeight,
                                                       Tr("No longer shipped: kept for its old items, not offered for new ones"),
                                                       product.retired);
    AddFormWideRow(grid, retired);
    dialog->AddChild(grid);

    auto error = MakeError("pdError");
    dialog->AddChild(error);
    auto spacer = CreateContainer("pdSpace", 0, 0, 0, 0);
    spacer->layoutItem.SetFlexGrow(1);
    dialog->AddChild(spacer);
    auto buttons = Ui::MakeRow("pdButtons", Ui::kControlHeight + 4);
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill("pdCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto save = Ui::MakePill("pdSave", Tr("Save"), 110, ButtonVariant::Primary);
    buttons->AddChild(save);
    dialog->AddChild(buttons);

    auto saved = std::make_shared<Product>(product);
    UltraCanvasDropdown* kindIn = kind.get();
    UltraCanvasTextInput* idIn = id.get();
    UltraCanvasTextInput* nameIn = name.get();
    UltraCanvasTextInput* descriptionIn = description.get();
    UltraCanvasTextInput* assigneeIn = assignee.get();
    UltraCanvasTextArea* componentsIn = components.get();
    UltraCanvasCheckbox* internalIn = internal.get();
    UltraCanvasCheckbox* retiredIn = retired.get();
    UltraCanvasLabel* errorOut = error.get();
    save->onClick = [dlg, service, saved, isNew, kindIn, idIn, nameIn, descriptionIn, assigneeIn, componentsIn, internalIn, retiredIn,
                     errorOut]() {
        Product next = *saved;
        if (isNew) {
            const DropdownItem* chosen = kindIn->GetSelectedItem();
            next.kind = chosen ? chosen->value : "app";
            const std::string shortName = Trimmed(idIn->GetText());
            bool plain = !shortName.empty();
            for (unsigned char c : shortName) plain = plain && (std::islower(c) || std::isdigit(c));
            if (!plain) {
                errorOut->SetText(Tr("The short name is lower-case letters and digits, with nothing between them."));
                return;
            }
            next.id = (next.kind == "app" ? "app." : "lib.") + shortName;
        }
        next.name = Trimmed(nameIn->GetText());
        if (next.name.empty()) {
            errorOut->SetText(Tr("Give it the name people know it by."));
            return;
        }
        next.description = Trimmed(descriptionIn->GetText());
        next.assignee = Trimmed(assigneeIn->GetText());
        next.internal = internalIn->IsChecked();
        next.retired = retiredIn->IsChecked();
        next.components.clear();
        std::istringstream in(componentsIn->GetText());
        for (std::string line; std::getline(in, line);)
            if (!Trimmed(line).empty()) next.components.push_back(Trimmed(line));
        const auto answer = service.PutProduct(next);
        if (!answer) {
            errorOut->SetText(answer.error.message);
            return;
        }
        *saved = answer.Value();
        dlg->CloseDialog(DialogResult::OK);
    };

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [saved, onSaved](DialogResult answer) {
            if (answer == DialogResult::OK && onSaved) onSaved(*saved);
        },
        parent);
    dlg->SetFocusedElement(isNew ? id.get() : name.get());
}

// ===========================================================================
// A standard reply
// ===========================================================================
void EditReply(UltraCanvasWindowBase* parent, const AdminClient& service, const StandardReply& reply, bool isNew,
               const std::vector<std::string>& taken, std::function<void()> onChanged) {
    auto dialog = MakeDialog(isNew ? Tr("Add a standard reply") : TrF("Change \"{0}\"", reply.title), 620, 640);
    auto* dlg = dialog.get();

    auto grid = CreateFormGrid("rpGrid");
    auto title = MakeInput("rpTitle", reply.title);
    title->SetPlaceholder(Tr("What the team picks it by"));
    AddFormRow(grid, "rpTitleRow", Tr("Name"), title);

    // The kinds it is offered for; none ticked is every kind.
    auto kinds = Ui::MakeColumn("rpKinds", 2);
    std::vector<std::pair<std::string, UltraCanvasCheckbox*>> kindBoxes;
    std::shared_ptr<UltraCanvasContainer> pair;
    for (const std::string& kind : Kinds()) {
        // Two a row: four beside each other are wider than the dialog.
        if (!pair || kindBoxes.size() % 2 == 0) {
            pair = Ui::MakeRow("rpKindRow" + std::to_string(kindBoxes.size() / 2));
            kinds->AddChild(pair);
        }
        auto box = UltraCanvasCheckbox::CreateCheckbox("rpKind_" + kind, 0, 0, 0, Ui::kControlHeight, KindPlural(kind),
                                                       !reply.kinds.empty() && reply.For(kind));
        box->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        kindBoxes.emplace_back(kind, box.get());
        pair->AddChild(box);
    }
    AddFormRow(grid, "rpKindsRow", Tr("Only for"), kinds);

    auto status = CreateDropdown("rpStatus", 0, 0, 0, Ui::kControlHeight);
    status->AddItem(Tr("Leave the status"), "");
    int statusIndex = 0;
    for (const std::string& name : AllStatuses()) {
        if (name == "new" || name == "duplicate") continue;
        if (name == reply.status) statusIndex = status->GetItemCount();
        status->AddItem(StatusLabel(name), name);
    }
    status->SetSelectedIndex(statusIndex, false);
    AddFormRow(grid, "rpStatusRow", Tr("Sets the status"), status);

    // One language's text at a time: English, which every reply has, then
    // the languages the applications speak and any the reply is written in.
    struct Texts {
        std::map<std::string, std::string> byLanguage;   // "en" is the reply's body
        std::string shown = "en";
    };
    auto texts = std::make_shared<Texts>();
    texts->byLanguage = reply.texts;
    texts->byLanguage["en"] = reply.body;
    std::vector<std::string> languages = {"en"};
    auto offer = [&languages](const std::string& tag) {
        if (!tag.empty() && std::find(languages.begin(), languages.end(), tag) == languages.end()) languages.push_back(tag);
    };
    for (const auto& text : reply.texts) offer(text.first);
    for (const std::string& tag : UltraLocalisation::AvailableLanguages()) offer(tag);
    auto language = CreateDropdown("rpLanguage", 0, 0, 0, Ui::kControlHeight);
    for (const std::string& tag : languages) language->AddItem(LanguageName(tag), tag);
    language->SetSelectedIndex(0, false);
    AddFormRow(grid, "rpLanguageRow", Tr("Language"), language);

    auto body = std::make_shared<UltraCanvasTextArea>("rpBody", 0, 0, 0, 170);
    body->SetWordWrap(true);
    body->SetShowLineNumbers(false);
    body->SetHighlightSyntax(false);
    body->SetText(reply.body, false);
    body->SetPlaceholder(Tr("What the sender reads"));
    AddFormRow(grid, "rpBodyRow", Tr("Text"), body);
    dialog->AddChild(grid);
    dialog->AddChild(Ui::MakeWrapped("rpHint", Tr("{name} becomes the sender's name, {title} the item's title, {product} what it is about."),
                                     Ui::SizeSmall(), LabelVariant::Muted));
    auto written = Ui::MakeWrapped("rpWritten", "", Ui::SizeSmall(), LabelVariant::Muted);
    dialog->AddChild(written);
    auto showWritten = [](UltraCanvasLabel* label, const Texts& t) {
        std::string names = LanguageName("en");   // English first: it is the one every reply has
        for (const auto& text : t.byLanguage)
            if (text.first != "en" && !Trimmed(text.second).empty()) names += ", " + LanguageName(text.first);
        label->SetText(TrF("Written in: {0}. A sender whose language has no text gets the English one.", names));
    };
    showWritten(written.get(), *texts);
    language->onSelectionChanged = [texts, showWritten, bodyArea = body.get(), writtenOut = written.get()](int, const DropdownItem& chosen) {
        texts->byLanguage[texts->shown] = bodyArea->GetText();
        texts->shown = chosen.value;
        bodyArea->SetText(texts->byLanguage[texts->shown], false);
        showWritten(writtenOut, *texts);
    };

    auto error = MakeError("rpError");
    dialog->AddChild(error);
    auto spacer = CreateContainer("rpSpace", 0, 0, 0, 0);
    spacer->layoutItem.SetFlexGrow(1);
    dialog->AddChild(spacer);
    auto buttons = Ui::MakeRow("rpButtons", Ui::kControlHeight + 4);
    UltraCanvasLabel* errorOut = error.get();
    if (!isNew) {
        auto remove = Ui::MakePill("rpRemove", Tr("Remove"), 100);
        remove->SetTooltip(Tr("Take it off the list; what was already sent with it stays"));
        remove->onClick = [dlg, service, id = reply.id, errorOut]() {
            const auto gone = service.DeleteReply(id);
            if (!gone) {
                errorOut->SetText(gone.error.message);
                return;
            }
            dlg->CloseDialog(DialogResult::OK);
        };
        buttons->AddChild(remove);
    }
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill("rpCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto save = Ui::MakePill("rpSave", Tr("Save"), 110, ButtonVariant::Primary);
    buttons->AddChild(save);
    dialog->AddChild(buttons);

    UltraCanvasTextInput* titleIn = title.get();
    UltraCanvasDropdown* statusIn = status.get();
    UltraCanvasTextArea* bodyIn = body.get();
    save->onClick = [dlg, service, reply, isNew, taken, kindBoxes, titleIn, statusIn, bodyIn, errorOut, texts]() {
        StandardReply next = reply;
        next.title = Trimmed(titleIn->GetText());
        texts->byLanguage[texts->shown] = bodyIn->GetText();
        next.body = Trimmed(texts->byLanguage["en"]);
        if (next.title.empty() || next.body.empty()) {
            errorOut->SetText(Tr("Give it a name and the English text: a sender whose language has no text reads that one."));
            return;
        }
        next.texts.clear();
        for (const auto& text : texts->byLanguage)
            if (text.first != "en" && !Trimmed(text.second).empty()) next.texts[text.first] = Trimmed(text.second);
        next.kinds.clear();
        for (const auto& box : kindBoxes)
            if (box.second->IsChecked()) next.kinds.push_back(box.first);
        if (next.kinds.size() == kindBoxes.size()) next.kinds.clear();   // all of them is every kind
        const DropdownItem* chosen = statusIn->GetSelectedItem();
        next.status = chosen ? chosen->value : std::string();
        if (isNew) {
            // Its id from its name: "Needs a log" is needs-a-log, with a number when that is taken.
            std::string slug;
            for (unsigned char c : next.title) {
                if (std::isalnum(c) && c < 0x80) slug += static_cast<char>(std::tolower(c));
                else if (!slug.empty() && slug.back() != '-') slug += '-';
            }
            while (!slug.empty() && slug.back() == '-') slug.pop_back();
            if (slug.empty()) slug = "reply";
            slug = slug.substr(0, 32);
            std::string id = slug;
            for (int n = 2; std::find(taken.begin(), taken.end(), id) != taken.end(); ++n) id = slug + "-" + std::to_string(n);
            next.id = id;
        }
        const auto answer = service.PutReply(next);
        if (!answer) {
            errorOut->SetText(answer.error.message);
            return;
        }
        dlg->CloseDialog(DialogResult::OK);
    };

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [onChanged](DialogResult answer) {
            if (answer == DialogResult::OK && onChanged) onChanged();
        },
        parent);
    dlg->SetFocusedElement(title.get());
}

} // namespace AdminDialogs
} // namespace UltraFeedback
