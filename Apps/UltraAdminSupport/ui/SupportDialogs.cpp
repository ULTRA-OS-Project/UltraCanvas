// Apps/UltraAdminSupport/ui/SupportDialogs.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportDialogs.h"

#include "../../UltraAdminShared/ui/ActionDialog.h"
#include "../../UltraAdminShared/ui/Conversation.h"

#include "UltraCanvasCard.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>
#include <utility>

using namespace UltraCanvas;
using namespace UltraAdmin;
using namespace UltraFeedback;

namespace UltraAdminSupport::Dialogs {

namespace {

std::shared_ptr<UltraCanvasTextInput> MakeInput(const std::string& id, const std::string& text = {}) {
    auto input = CreateTextInput(id, 0, 0, 0, Ui::kControlHeight);
    input->SetText(text);
    return input;
}

// What a call answers, kept for when its dialog is closed.
template <typename T>
Error Keep(const Result<T>& answer, const std::shared_ptr<T>& kept) {
    if (!answer) return answer.error.code.empty() ? Error{"error", answer.error.message, answer.error.status} : answer.error;
    if (kept) *kept = answer.Value();
    return Error{};
}

// Whether a text has a {name}, {title} or {product} in it.
bool HasToFillIn(const std::string& text) {
    for (const char* name : {"{name}", "{title}", "{product}"})
        if (text.find(name) != std::string::npos) return true;
    return false;
}

} // namespace

// ===========================================================================
// A duplicate merged
// ===========================================================================
void Merge(UltraCanvasWindowBase* parent, Async& async, const AdminClient& service, const Item& duplicate, const std::vector<Product>& products,
           std::function<void(const Item&)> onMerged) {
    auto dialog = MakeDialog(Tr("Merge into another item"), 600, 520);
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
    found->layoutItem.SetFlexGrow(1000);   // all the room there is: the foot's spacer takes none of it
    dialog->AddChild(found);

    auto foot = std::make_shared<DialogFoot>(dialog, async, "mg");
    auto target = std::make_shared<Item>();
    UltraCanvasTextInput* numberIn = number.get();
    UltraCanvasContainer* foundOut = found.get();
    foot->Add("mgGo", Tr("Merge"), ButtonVariant::Primary, [service, id = duplicate.id, numberIn, target](std::string& missing) -> DialogFoot::Work {
        const long long into = std::atoll(Trimmed(numberIn->GetText()).c_str());
        if (into <= 0) {
            missing = Tr("Choose the item this one repeats, or type its number.");
            return nullptr;
        }
        return [service, id, into, target]() { return Keep(service.Merge(id, into), target); };
    });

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
            if (!page)
                foundOut->AddChild(Ui::MakeWrapped("mgNone", page.error.message, Ui::SizeBody(), LabelVariant::Faint));
            else if (shown == 0)
                foundOut->AddChild(Ui::MakeWrapped("mgNone", Tr("Nothing resembles it by its title. Type the number of the item it repeats."),
                                                   Ui::SizeBody(), LabelVariant::Faint));
        },
        foot->Open());

    foot->Show(parent, number.get(), [target, onMerged = std::move(onMerged)]() {
        if (onMerged) onMerged(*target);
    });
}

// ===========================================================================
// An item mailed to a colleague
// ===========================================================================
void Forward(UltraCanvasWindowBase* parent, Async& async, const AdminClient& service, const Item& item, std::function<void(const Item&)> onForwarded) {
    Action action;
    action.id = "fw";
    action.title = Tr("Forward by email");
    action.intro = TrF("\"{0}\" is mailed to a colleague with everything its sender wrote. Their answer to that mail goes "
                       "to the sender, and the item is closed as forwarded.", item.title);
    action.button = TrC("mail", "Forward");
    action.fields = {
        {"to", Tr("To"), FieldKind::Email, {}, Tr("name@example.org"), Tr("Give the email address of the colleague."), {}},
        {"note", Tr("Note"), FieldKind::Area, {}, Tr("A line for the colleague - the sender does not read it"), {}, {}},
    };
    AskFor<Item>(
        parent, async, action,
        [service, id = item.id](const Values& values) {
            if (values.at("to").find('@') == std::string::npos)
                return Result<Item>::Fail(Error{"bad_address", Tr("Give the email address of the colleague."), 0});
            Result<Item> answer = service.Forward(id, values.at("to"), values.at("note"));
            if (!answer && answer.error.code == "no_mail")
                answer.error.message = Tr("This feedback service has no mail server set up, so nothing can be forwarded.");
            return answer;
        },
        std::move(onForwarded));
}

// ===========================================================================
// An app or a library
// ===========================================================================
void EditProduct(UltraCanvasWindowBase* parent, Async& async, const AdminClient& service, const Product& product, bool isNew,
                 const std::vector<std::string>& taken, std::function<void(const Product&)> onSaved) {
    Action action;
    action.id = "pd";
    action.title = isNew ? Tr("Add an app or a library") : TrF("Change {0}", product.name);
    action.button = Tr("Save");
    if (isNew) {
        action.fields.push_back({"kind", Tr("Kind"), FieldKind::Choice, "app", {}, {}, {{"app", Tr("App")}, {"library", Tr("Framework or library")}}});
        // The id without its "app." or "lib.": the kind says which.
        action.fields.push_back({"id", Tr("Short name"), FieldKind::Line, {}, Tr("Lower-case letters and digits, as in ultramail"),
                                 Tr("The short name is lower-case letters and digits, with nothing between them."), {}});
    }
    std::string parts;
    for (const std::string& component : product.components) parts += component + "\n";
    const std::vector<Field> rest = {
        {"name", Tr("Name"), FieldKind::Line, product.name, {}, Tr("Give it the name people know it by."), {}},
        {"description", Tr("Description"), FieldKind::Line, product.description, Tr("A few words the form shows beside the name"), {}, {}},
        {"assignee", Tr("Maintainer"), FieldKind::Line, product.assignee, Tr("Who looks after it"), {}, {}},
        {"components", Tr("Parts"), FieldKind::Area, parts, Tr("One part a line - the form then asks which part"), {}, {}},
        {"internal", {}, FieldKind::Check, product.internal ? "1" : "", Tr("An internal tool: the form does not offer it"), {}, {}},
        {"retired", {}, FieldKind::Check, product.retired ? "1" : "", Tr("No longer shipped: kept for its old items, not offered for new ones"), {}, {}},
    };
    action.fields.insert(action.fields.end(), rest.begin(), rest.end());
    AskFor<Product>(
        parent, async, action,
        [service, product, isNew, taken](const Values& values) {
            Product next = product;
            if (isNew) {
                const std::string& shortName = values.at("id");
                for (unsigned char c : shortName)
                    if (!std::islower(c) && !std::isdigit(c))
                        return Result<Product>::Fail(Error{"bad_id", Tr("The short name is lower-case letters and digits, with nothing between them."), 0});
                next.kind = values.at("kind");
                next.id = (next.kind == "app" ? "app." : "lib.") + shortName;
                if (std::find(taken.begin(), taken.end(), next.id) != taken.end())
                    return Result<Product>::Fail(Error{"taken", Tr("There is one with this short name already. Change that one in the list."), 0});
            }
            next.name = values.at("name");
            next.description = values.at("description");
            next.assignee = values.at("assignee");
            next.internal = values.at("internal") == "1";
            next.retired = values.at("retired") == "1";
            next.components.clear();
            std::istringstream in(values.at("components"));
            for (std::string line; std::getline(in, line);)
                if (!Trimmed(line).empty()) next.components.push_back(Trimmed(line));
            return service.PutProduct(next);
        },
        std::move(onSaved));
}

// ===========================================================================
// A standard reply
// ===========================================================================
namespace {

// The statuses every one of these kinds has, without the two nobody sets by
// an answer; no kind is every kind but the questions to the team.
std::vector<std::string> StatusesFor(const std::vector<std::string>& kinds) {
    std::vector<std::string> common;
    const std::vector<std::string>& all = kinds.empty() ? Kinds() : kinds;
    for (const std::string& status : StatusesOf(all.front())) {
        if (status == "new" || status == "duplicate") continue;
        const bool everywhere = std::all_of(all.begin(), all.end(), [&status](const std::string& kind) {
            const std::vector<std::string>& has = StatusesOf(kind);
            return std::find(has.begin(), has.end(), status) != has.end();
        });
        if (everywhere) common.push_back(status);
    }
    return common;
}

} // namespace

void EditReply(UltraCanvasWindowBase* parent, Async& async, std::function<AdminClient()> service, const StandardReply& reply, bool isNew,
               const std::vector<std::string>& taken, std::function<void()> onChanged, std::function<void(const Error&)> onRefused) {
    auto dialog = MakeDialog(isNew ? Tr("Add a standard reply") : TrF("Change \"{0}\"", reply.title), 640, 680);
    auto grid = CreateFormGrid("rpGrid");
    auto title = MakeInput("rpTitle", reply.title);
    title->SetPlaceholder(Tr("What the team picks it by"));
    AddFormRow(grid, "rpTitleRow", Tr("Name"), title);

    // The kinds it is offered for, two a row; none ticked is every kind but
    // the questions to the team, whose statuses are their own.
    struct KindBox {
        std::string kind;
        UltraCanvasCheckbox* box;
    };
    auto boxes = std::make_shared<std::vector<KindBox>>();
    auto kinds = Ui::MakeColumn("rpKinds", 2);
    std::vector<std::string> offered = Kinds();
    offered.push_back(kHelp);
    std::shared_ptr<UltraCanvasContainer> pair;
    for (const std::string& kind : offered) {
        if (boxes->size() % 2 == 0) {
            pair = Ui::MakeRow("rpKindRow" + std::to_string(boxes->size() / 2));
            kinds->AddChild(pair);
        }
        auto box = UltraCanvasCheckbox::CreateCheckbox("rpKind_" + kind, 0, 0, 0, Ui::kControlHeight, KindPlural(kind),
                                                       !reply.kinds.empty() && reply.For(kind));
        box->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        boxes->push_back({kind, box.get()});
        pair->AddChild(box);
    }
    auto none = Ui::MakeWrapped("rpKindsHint", Tr("None ticked: everything but Help"), Ui::SizeSmall(), LabelVariant::Muted);
    none->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    pair->AddChild(none);
    AddFormRow(grid, "rpKindsRow", Tr("Only for"), kinds);
    const auto ticked = [boxes]() {
        std::vector<std::string> chosen;
        for (const KindBox& box : *boxes)
            if (box.box->IsChecked()) chosen.push_back(box.kind);
        return chosen;
    };

    auto status = CreateDropdown("rpStatus", 0, 0, 0, Ui::kControlHeight);
    AddFormRow(grid, "rpStatusRow", Tr("Sets the status"), status);
    auto shown = Ui::MakeCheck("rpShown", Tr("Offer it to people whose question has the same words, before they send it"), reply.shown);
    AddFormWideRow(grid, shown);
    // What can be chosen follows the kinds; what was chosen is there again when they allow it again.
    auto wanted = std::make_shared<std::string>(reply.status);
    status->onSelectionChanged = [wanted](int, const DropdownItem& item) { *wanted = item.value; };
    const auto forHelp = [](const std::vector<std::string>& chosen) { return std::find(chosen.begin(), chosen.end(), kHelp) != chosen.end(); };
    const auto follow = [ticked, forHelp, wanted, statusIn = status.get(), shownIn = shown.get()]() {
        const std::vector<std::string> now = ticked();
        shownIn->SetDisabled(!forHelp(now));   // only a question to the team is answered before it is sent
        const bool help = now.size() == 1 && now.front() == kHelp;
        statusIn->ClearItems();
        statusIn->AddItem(Tr("Leave the status"), "");
        int index = 0;
        for (const std::string& name : StatusesFor(now)) {
            if (name == *wanted) index = statusIn->GetItemCount();
            statusIn->AddItem(help ? HelpStatusLabel(name, true) : StatusLabel(name), name);
        }
        statusIn->SetSelectedIndex(index, false);
    };
    follow();
    for (const KindBox& box : *boxes) box.box->onStateChanged = [follow](CheckedState, CheckedState) { follow(); };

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

    auto foot = std::make_shared<DialogFoot>(dialog, async, "rp");
    foot->onRefused = std::move(onRefused);
    auto asked = std::make_shared<std::string>();   // what the dialog held when "Remove" was pressed the first time
    if (!isNew) {
        const auto holds = [ticked, titleIn = title.get(), statusIn = status.get(), languageIn = language.get(), shownIn = shown.get(), bodyIn = body.get()]() {
            std::string all = titleIn->GetText() + '\n' + bodyIn->GetText() + '\n' + (shownIn->IsChecked() ? '1' : '0');
            for (const std::string& kind : ticked()) all += '\n' + kind;
            for (const UltraCanvasDropdown* list : {statusIn, languageIn}) all += '\n' + std::to_string(list->GetSelectedIndex());
            return all;
        };
        auto remove = foot->Add(
            "rpRemove", Tr("Remove"), ButtonVariant::Standard,
            [service, id = reply.id, asked, holds](std::string& missing) -> DialogFoot::Work {
                const std::string now = holds();
                if (std::exchange(*asked, now) != now) {
                    missing = Tr("Press \"Remove\" again to take it off the list, with its texts in every language. What was already sent with it stays.");
                    return nullptr;
                }
                return [talk = service(), id]() { return Keep(talk.DeleteReply(id), {}); };
            },
            true);
        remove->SetTooltip(Tr("Take it off the list; what was already sent with it stays"));
    }
    foot->Add("rpSave", Tr("Save"), ButtonVariant::Primary,
              [service, reply, isNew, taken, ticked, forHelp, titleIn = title.get(), statusIn = status.get(), shownIn = shown.get(), bodyIn = body.get(),
               texts, asked](std::string& missing) -> DialogFoot::Work {
                  asked->clear();
                  StandardReply next = reply;
                  next.title = Trimmed(titleIn->GetText());
                  texts->byLanguage[texts->shown] = bodyIn->GetText();
                  next.body = Trimmed(texts->byLanguage["en"]);
                  if (next.title.empty() || next.body.empty()) {
                      missing = Tr("Give it a name and the English text: a sender whose language has no text reads that one.");
                      return nullptr;
                  }
                  next.kinds = ticked();
                  next.shown = shownIn->IsChecked() && forHelp(next.kinds);
                  next.texts.clear();
                  bool toFillIn = HasToFillIn(next.body);
                  for (const auto& text : texts->byLanguage) {
                      if (text.first == "en" || Trimmed(text.second).empty()) continue;
                      next.texts[text.first] = Trimmed(text.second);
                      toFillIn = toFillIn || HasToFillIn(text.second);
                  }
                  if (next.shown && toFillIn) {
                      missing = Tr("What is offered before a question is sent has nothing to fill in yet: take {name}, {title} and {product} out of its texts.");
                      return nullptr;
                  }
                  if (next.kinds == Kinds()) next.kinds.clear();   // all four of them is what no tick says
                  const DropdownItem* chosen = statusIn->GetSelectedItem();
                  next.status = chosen ? chosen->value : std::string();
                  if (isNew) {
                      // Its id from its name: "Needs a log" is needs-a-log, with a number when that is taken.
                      std::string slug;
                      for (unsigned char c : next.title) {
                          if (std::isalnum(c) && c < 0x80) slug += static_cast<char>(std::tolower(c));
                          else if (!slug.empty() && slug.back() != '-') slug += '-';
                      }
                      slug = slug.substr(0, 32);
                      while (!slug.empty() && slug.back() == '-') slug.pop_back();
                      if (slug.empty()) slug = "reply";
                      next.id = slug;
                      for (int n = 2; std::find(taken.begin(), taken.end(), next.id) != taken.end(); ++n) next.id = slug + "-" + std::to_string(n);
                  }
                  return [talk = service(), next]() { return Keep(talk.PutReply(next), {}); };
              });
    foot->Show(parent, title.get(), std::move(onChanged));
}

} // namespace UltraAdminSupport::Dialogs
