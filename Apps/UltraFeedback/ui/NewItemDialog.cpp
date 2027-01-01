// Apps/UltraFeedback/ui/NewItemDialog.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "NewItemDialog.h"

#include "FeedbackFiles.h"
#include "UltraAccountClient.h"

#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <atomic>
#include <thread>

using namespace UltraCanvas;

namespace UltraFeedback {

namespace {

// The questions a form can ask, in the order they are asked.
struct FieldSpec {
    const char* name;
    bool multiline;
};
const FieldSpec kFields[] = {
    {"steps", true},      {"expected", false}, {"actual", false},   {"severity", false},     {"app_version", false},
    {"lib_version", false}, {"platform", false}, {"code", true},    {"output", true},        {"system", false},
    {"problem", true},    {"importance", false}, {"api", true},     {"audience", false},     {"alternatives", false},
    {"platforms", false}, {"deadline", false}, {"budget", false},   {"contact", false},
};

// Whether a kind of item about an app (or a library) asks this question.
bool Asks(const std::string& kind, bool library, const std::string& field) {
    auto oneOf = [&field](std::initializer_list<const char*> names) {
        for (const char* name : names)
            if (field == name) return true;
        return false;
    };
    if (kind == "error")
        return library ? oneOf({"expected", "actual", "lib_version", "platform", "code", "output"})
                       : oneOf({"steps", "expected", "actual", "severity", "app_version", "system"});
    if (kind == "feature") return library ? oneOf({"problem", "importance", "api"}) : oneOf({"problem", "importance"});
    if (kind == "proposal") return oneOf({"audience", "alternatives"});
    if (kind == "inquiry") return oneOf({"platforms", "deadline", "budget", "contact"});
    return false;
}

std::string BodyCaption(const std::string& kind) {
    if (kind == "error") return Tr("What goes wrong");
    if (kind == "feature") return Tr("What you would like");
    if (kind == "proposal") return Tr("What it does");
    if (kind == kHelp) return Tr("Your question");
    return Tr("The task");
}

std::string Trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

// One question: its caption and the element that takes the answer.
struct FieldRow {
    std::string name;
    std::shared_ptr<UltraCanvasLabel> caption;
    std::shared_ptr<UltraCanvasTextInput> input;
    std::shared_ptr<UltraCanvasTextArea> area;
    std::shared_ptr<UltraCanvasDropdown> choice;
    std::vector<Choice> choices;

    UltraCanvasUIElement* Control() const {
        if (input) return input.get();
        if (area) return area.get();
        return choice.get();
    }
    void Show(bool on) const {
        caption->SetVisible(on);
        Control()->SetVisible(on);
    }
    std::string Value() const {
        if (input) return Trimmed(input->GetText());
        if (area) return Trimmed(area->GetText());
        const int index = choice->GetSelectedIndex();
        return index >= 0 && static_cast<size_t>(index) < choices.size() ? choices[static_cast<size_t>(index)].value : std::string();
    }
};

// Everything the dialog's callbacks share. It lives as long as the dialog's
// close handler holds it; nothing in here owns the dialog.
struct Form {
    std::vector<Product> products;
    std::shared_ptr<UltraCanvasDropdown> kind, about, product, component;
    std::shared_ptr<UltraCanvasLabel> aboutCaption, productCaption, otherCaption, componentCaption, bodyCaption, similar, visibility, error, fileNames;
    std::shared_ptr<UltraCanvasContainer> answers;   // what may answer a question already
    int64_t continues = 0;
    std::shared_ptr<UltraCanvasButton> clearFiles, send;
    std::vector<PickedFile> files;         // what goes with the item
    std::string problem;                   // the files that did not go with it
    std::shared_ptr<UltraCanvasTextInput> other, title;
    std::shared_ptr<UltraCanvasTextArea> body;
    std::shared_ptr<UltraCanvasCheckbox> hidden;
    std::vector<FieldRow> fields;
    std::shared_ptr<bool> open = std::make_shared<bool>(true);              // switched off when the dialog closes
    std::shared_ptr<std::atomic<int>> typed = std::make_shared<std::atomic<int>>(0);   // counts the title's changes
    Item sent;

    std::string Kind() const {
        const DropdownItem* item = kind->GetSelectedItem();
        return item ? item->value : Kinds().front();
    }
    bool IsHelp() const { return Kind() == kHelp; }
    // What is typed of a question, for the answers that may fit it.
    std::string Question() const { return Trimmed(Trimmed(title->GetText()) + "\n" + Trimmed(body->GetText())); }
    std::string ProductId() const {
        const DropdownItem* item = product->GetSelectedItem();
        return item ? item->value : std::string();
    }
    const Product* ChosenProduct() const { return FindProduct(products, ProductId()); }

    // The rows that belong to the kind and the product chosen, and no others.
    void Arrange() {
        const std::string kindNow = Kind();
        // A question names what it is about; an app or a library only when it is nothing of the list.
        const bool help = kindNow == kHelp;
        aboutCaption->SetVisible(help);
        about->SetVisible(help);
        const DropdownItem* topic = about->GetSelectedItem();
        const bool asksProduct = !help || (topic && topic->value.empty());
        productCaption->SetText(help ? Tr("App or library") : TrC("feedback", "About"));
        productCaption->SetVisible(asksProduct);
        product->SetVisible(asksProduct);
        const Product* chosen = asksProduct ? ChosenProduct() : nullptr;
        const bool library = chosen && chosen->kind == "library";
        const bool isOther = asksProduct && ProductId() == kOtherProduct;
        otherCaption->SetVisible(isOther);
        other->SetVisible(isOther);
        const bool hasParts = chosen && !chosen->components.empty();
        component->ClearItems();
        if (hasParts) {
            component->AddItem(Tr("The whole of it"), "");
            for (const std::string& part : chosen->components) component->AddItem(part, part);
            component->SetSelectedIndex(0, false);
        }
        componentCaption->SetVisible(hasParts);
        component->SetVisible(hasParts);
        for (const FieldRow& row : fields) row.Show(Asks(kindNow, library, row.name));
        bodyCaption->SetText(BodyCaption(kindNow));
        hidden->SetVisible(kindNow == "error");
        visibility->SetText(help ? Tr("Only you and the team read this. The answer comes to \"My items\" here.")
                            : kindNow == "inquiry" ? Tr("Only you and the team read an inquiry.")
                            : kindNow == "error" ? Tr("A report is on the public board under your display name. What your machine says "
                                                      "about itself and any output are read by the team only.")
                                                 : Tr("This goes on the public board under your display name, where others can vote for it."));
    }

    // The form as the service takes it, or the reason it is not ready.
    bool Collect(NewItem& out, std::string& problem) const {
        out.kind = Kind();
        const bool help = out.kind == kHelp;
        if (help) {
            const DropdownItem* topic = about->GetSelectedItem();
            if (!topic) {
                problem = Tr("Choose what your question is about.");
                return false;
            }
            out.about = topic->value;
            out.continues = continues;
        }
        if (product->IsVisible()) out.product = ProductId();
        out.productOther = out.product == kOtherProduct ? Trimmed(other->GetText()) : std::string();
        if (const DropdownItem* part = component->IsVisible() ? component->GetSelectedItem() : nullptr) out.component = part->value;
        out.title = Trimmed(title->GetText());
        out.body = Trimmed(body->GetText());
        out.language = UltraLocalisation::CurrentLanguage();
        out.isPrivate = help || out.kind == "inquiry" || (out.kind == "error" && hidden->IsChecked());
        const Product* chosen = ChosenProduct();
        const bool library = chosen && chosen->kind == "library";
        for (const FieldRow& row : fields)
            if (Asks(out.kind, library, row.name)) out.fields.emplace_back(row.name, row.Value());
        if (out.product.empty() && (out.kind == "error" || out.kind == "feature")) {
            problem = Tr("Choose the app or library this is about, or Other.");
            return false;
        }
        if (out.product == kOtherProduct && out.productOther.empty()) {
            problem = Tr("Name the app, library or service this is about.");
            return false;
        }
        if (out.title.size() < 4) {
            problem = Tr("Say in a few words what this is about.");
            return false;
        }
        if (out.body.empty()) {
            problem = Tr("Describe it in a sentence or two.");
            return false;
        }
        return true;
    }
};

std::shared_ptr<UltraCanvasTextArea> MakeArea(const std::string& id, float height) {
    auto area = std::make_shared<UltraCanvasTextArea>(id, 0, 0, 0, height);
    area->SetWordWrap(true);
    area->SetShowLineNumbers(false);
    area->SetHighlightSyntax(false);
    return area;
}

// A heading inside the product list: it cannot be chosen.
DropdownItem GroupHeading(const std::string& text) {
    DropdownItem heading;
    heading.text = text;
    heading.enabled = false;
    return heading;
}

// The answers that may fit a question, each in a frame of its own.
void ShowAnswers(Form& form, const std::vector<FittingAnswer>& found) {
    form.answers->ClearChildren();
    if (!found.empty())
        form.answers->AddChild(Ui::MakeWrapped("nfAnswersCaption", Tr("This may answer it already:"), Ui::SizeBody(), LabelVariant::Body, FontWeight::Bold));
    for (size_t i = 0; i < found.size(); ++i) {
        const std::string id = "nfAnswer" + std::to_string(i);
        auto box = Ui::MakeColumn(id, 2);
        box->SetPadding(8, 10, 8, 10);
        box->SetBorders(1, Ui::Roles().line, 8);
        box->AddChild(Ui::MakeWrapped(id + "Text", found[i].text, Ui::SizeBody()));
        form.answers->AddChild(box);
    }
    form.answers->SetVisible(!found.empty());
}

} // namespace

void NewItemDialog::Show(UltraCanvasWindowBase* parent, Async& async, const Client& client, const std::string& token,
                         const std::vector<Product>& products, const NewItemPreset& preset, std::function<void(const Item&, const std::string& problem)> onSent) {
    DialogConfig config;
    config.title = Tr("New feedback");
    config.width = 720;
    config.height = 700;
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    auto* dlg = dialog.get();
    dialog->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(18);

    auto form = std::make_shared<Form>();
    form->products = products;

    auto scroll = Ui::MakeScrollColumn("nfScroll");
    auto grid = CreateFormGrid("nfGrid");
    if (preset.continues > 0)
        scroll->AddChild(Ui::MakeWrapped("nfContinues", Tr("Your question was solved a while ago. This starts a new one, and the team sees which one it goes on with."),
                                         Ui::SizeBody(), LabelVariant::Muted));
    scroll->AddChild(grid);
    dialog->AddChild(scroll);

    // ----- what kind of item -----
    form->kind = CreateDropdown("nfKind", 0, 0, 0, Ui::kControlHeight);
    std::vector<std::string> kinds = Kinds();
    kinds.push_back(kHelp);   // the board does not know it: nobody else reads it
    int kindIndex = 0;
    for (size_t i = 0; i < kinds.size(); ++i) {
        form->kind->AddItem(KindLabel(kinds[i]), kinds[i]);
        if (kinds[i] == preset.kind) kindIndex = static_cast<int>(i);
    }
    form->kind->SetSelectedIndex(kindIndex, false);
    AddFormRow(grid, "nfKindCaption", Tr("This is"), form->kind);

    // ----- what a question is about; the one the person came from first -----
    form->continues = preset.continues;
    form->about = CreateDropdown("nfAbout", 0, 0, 0, Ui::kControlHeight);
    form->about->SetPlaceholderText(Tr("Choose what it is about"));
    const std::string topic = preset.about.substr(0, preset.about.find(':'));
    if (topic.size() < preset.about.size() && (topic == "order" || topic == "app" || topic == "decision")) {
        form->about->AddItem(topic == "order" ? Tr("The purchase you came from") : topic == "app" ? Tr("The app you came from") : Tr("The decision you came from"),
                             preset.about);
        form->about->SetSelectedIndex(0, false);
    }
    for (const Choice& choice : AboutChoices()) {
        form->about->AddItem(choice.label, choice.value);
        if (!preset.about.empty() && choice.value == preset.about) form->about->SetSelectedIndex(form->about->GetItemCount() - 1, false);
    }
    form->aboutCaption = AddFormRow(grid, "nfAboutCaption", TrC("feedback", "About"), form->about);

    // ----- what it is about: the apps, the framework and the libraries, Other -----
    form->product = CreateDropdown("nfProduct", 0, 0, 0, Ui::kControlHeight);
    form->product->SetPlaceholderText(Tr("Choose an app or a library"));
    int productIndex = -1;
    auto addGroup = [&](const std::string& heading, const std::string& kind) {
        bool first = true;
        for (const Product& p : products) {
            if (p.kind != kind) continue;
            if (first) form->product->AddItem(GroupHeading(heading));
            first = false;
            if (p.id == preset.product) productIndex = form->product->GetItemCount();
            form->product->AddItem(p.description.empty() ? p.name : p.name + "  -  " + p.description, p.id);
        }
    };
    addGroup(Tr("Apps"), "app");
    addGroup(Tr("Framework and libraries"), "library");
    form->product->AddSeparator();
    if (preset.product == kOtherProduct) productIndex = form->product->GetItemCount();
    form->product->AddItem(Tr("Other"), kOtherProduct);
    if (productIndex >= 0) form->product->SetSelectedIndex(productIndex, false);
    form->productCaption = AddFormRow(grid, "nfProductCaption", TrC("feedback", "About"), form->product);

    form->other = CreateTextInput("nfOther", 0, 0, 0, Ui::kControlHeight);
    form->other->SetPlaceholder(Tr("The app, library or service"));
    form->otherCaption = AddFormRow(grid, "nfOtherCaption", Tr("Which one"), form->other);

    form->component = CreateDropdown("nfComponent", 0, 0, 0, Ui::kControlHeight);
    form->componentCaption = AddFormRow(grid, "nfComponentCaption", Tr("Which part"), form->component);

    // ----- the title, and what resembles it -----
    form->title = CreateTextInput("nfTitle", 0, 0, 0, Ui::kControlHeight);
    form->title->SetPlaceholder(Tr("In a few words"));
    form->title->SetText(preset.title);
    AddFormRow(grid, "nfTitleCaption", Tr("Title"), form->title);
    form->similar = Ui::MakeWrapped("nfSimilar", "", Ui::SizeSmall(), LabelVariant::Muted);
    form->similar->SetVisible(false);
    AddFormWideRow(grid, form->similar);

    form->body = MakeArea("nfBody", 110);
    form->body->SetText(preset.body, false);
    form->bodyCaption = AddFormRow(grid, "nfBodyCaption", BodyCaption(preset.kind), form->body);
    form->answers = Ui::MakeColumn("nfAnswers");
    form->answers->SetVisible(false);
    AddFormWideRow(grid, form->answers);

    // ----- the kind's own questions -----
    for (const FieldSpec& spec : kFields) {
        FieldRow row;
        row.name = spec.name;
        const std::string id = std::string("nfField_") + spec.name;
        row.choices = ChoicesOf(spec.name);
        if (!row.choices.empty()) {
            row.choice = CreateDropdown(id, 0, 0, 0, Ui::kControlHeight);
            for (const Choice& choice : row.choices) row.choice->AddItem(choice.label, choice.value);
            row.choice->SetSelectedIndex(1, false);
        } else if (spec.multiline) {
            row.area = MakeArea(id, 84);
        } else {
            row.input = CreateTextInput(id, 0, 0, 0, Ui::kControlHeight);
        }
        row.caption = CreateFormCaption(id + "Caption", FieldLabel(spec.name));
        // A caption with "(only the team reads this)" is long: it wraps rather than widen the column.
        row.caption->SetWrap(TextWrap::WrapWord);
        UltraCanvas::CSSLayout::BoxConstraints limits = row.caption->boxConstraints.value_or(UltraCanvas::CSSLayout::BoxConstraints{});
        limits.maxWidth = CSSLayout::Dimension::Px(210);
        row.caption->boxConstraints = limits;
        AddFormRow(grid, row.caption, std::shared_ptr<UltraCanvasUIElement>(row.input ? std::static_pointer_cast<UltraCanvasUIElement>(row.input)
                                                                           : row.area ? std::static_pointer_cast<UltraCanvasUIElement>(row.area)
                                                                                      : std::static_pointer_cast<UltraCanvasUIElement>(row.choice)));
        if (row.name == "system") row.input->SetText(SystemText());
        if (row.name == "app_version") row.input->SetText(preset.appVersion);
        form->fields.push_back(std::move(row));
    }

    form->hidden = UltraCanvasCheckbox::CreateCheckbox("nfHidden", 0, 0, 0, Ui::kControlHeight,
                                                       Tr("Keep this report between me and the team (a security problem)"), false);
    form->hidden->SetLabelWrap(true);   // longer than the line in Greek and Russian
    form->hidden->size.height = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints hiddenLimits = form->hidden->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    hiddenLimits.minHeight = CSSLayout::Dimension::Px(Ui::kControlHeight);
    form->hidden->boxConstraints = hiddenLimits;
    AddFormWideRow(grid, form->hidden);
    form->visibility = Ui::MakeWrapped("nfVisibility", "", Ui::SizeSmall(), LabelVariant::Muted);
    AddFormWideRow(grid, form->visibility);

    // ----- a screenshot, a log: under the form, always in sight -----
    auto fileRow = Ui::MakeRow("nfFiles");
    fileRow->size.height = CSSLayout::Dimension::Auto();
    auto attach = Ui::MakePill("nfAttach", Tr("Attach files"), 110);
    attach->SetTooltip(Tr("A screenshot, a log, a file that shows the problem"));
    fileRow->AddChild(attach);
    form->clearFiles = Ui::MakePill("nfClearFiles", Tr("Remove them"), 100);
    form->clearFiles->SetVisible(false);
    fileRow->AddChild(form->clearFiles);
    form->fileNames = Ui::MakeWrapped("nfFileNames", Tr("Only you and the team can open the files you attach."), Ui::SizeSmall(),
                                      LabelVariant::Muted);
    form->fileNames->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    fileRow->AddChild(form->fileNames);
    dialog->AddChild(fileRow);

    // ----- the foot -----
    form->error = Ui::MakeWrapped("nfError", "", Ui::SizeBody());
    form->error->SetTextColor(Ui::Roles().danger);
    dialog->AddChild(form->error);

    auto buttons = Ui::MakeRow("nfButtons", Ui::kControlHeight + 4);
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill("nfCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto send = Ui::MakePill("nfSend", Tr("Send"), 110, ButtonVariant::Primary);
    form->send = send;
    buttons->AddChild(send);
    dialog->AddChild(buttons);

    form->Arrange();
    // The callbacks hold the form weakly: the form owns the elements they sit on.
    std::weak_ptr<Form> weak = form;
    form->about->onSelectionChanged = [weak](int, const DropdownItem&) {
        if (auto f = weak.lock()) f->Arrange();
    };
    form->product->onSelectionChanged = [weak](int, const DropdownItem&) {
        if (auto f = weak.lock()) f->Arrange();
    };

    // While a question is written: once it has rested for a moment, the
    // service is asked which of the team's answers may fit it. The board is
    // not searched for it, and what is typed of anything else is not sent here.
    auto findAnswers = [weak, &async, client]() {
        auto f = weak.lock();
        if (!f) return;
        const int turn = ++*f->typed;
        const std::string question = f->Question();
        if (question.size() < 8) {
            ShowAnswers(*f, {});
            return;
        }
        async.Run(
            [client, question, typed = f->typed, turn]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(700));
                if (*typed != turn) return std::vector<FittingAnswer>{};
                const auto found = client.Answers(question, UltraLocalisation::CurrentLanguage());
                return found ? found.Value() : std::vector<FittingAnswer>{};
            },
            [weak, turn](const std::vector<FittingAnswer>& found) {
                if (auto f = weak.lock(); f && *f->typed == turn) ShowAnswers(*f, found);
            },
            f->open);
    };
    form->body->onTextChanged = [weak, findAnswers](const std::string&) {
        if (auto f = weak.lock(); f && f->IsHelp()) findAnswers();
    };
    form->kind->onSelectionChanged = [weak, findAnswers](int, const DropdownItem&) {
        auto f = weak.lock();
        if (!f) return;
        ++*f->typed;   // what was looked up for the other kind is not shown any more
        f->similar->SetVisible(false);
        ShowAnswers(*f, {});
        f->Arrange();
        if (f->IsHelp()) findAnswers();
    };

    // While the title is typed: once it has rested for a moment, the board is
    // asked what resembles it.
    form->title->onTextChanged = [weak, &async, client, findAnswers](const std::string& text) {
        auto f = weak.lock();
        if (!f) return;
        if (f->IsHelp()) {
            findAnswers();
            return;
        }
        const int turn = ++*f->typed;
        const std::string title = Trimmed(text);
        if (title.size() < 6) {
            f->similar->SetVisible(false);
            return;
        }
        async.Run(
            [client, title, kind = f->Kind(), typed = f->typed, turn]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(450));
                if (*typed != turn) return std::vector<Item>{};
                const auto found = client.Similar(title, kind == "inquiry" ? std::string() : kind);
                return found ? found.Value() : std::vector<Item>{};
            },
            [weak, turn](const std::vector<Item>& found) {
                auto f = weak.lock();
                if (!f || *f->typed != turn) return;
                std::string text;
                for (size_t i = 0; i < found.size() && i < 3; ++i)
                    text += "\n" + TrF("\"{0}\" - {1}", found[i].title, TrN("{n} vote", "{n} votes", found[i].votes));
                f->similar->SetText(found.empty() ? std::string()
                                                  : Tr("Already on the board - if it is one of these, vote for it instead:") + text);
                f->similar->SetVisible(!found.empty());
            },
            f->open);
    };

    auto showFiles = [](Form& f) {
        f.fileNames->SetText(f.files.empty() ? Tr("Only you and the team can open the files you attach.") : Files::Names(f.files));
        f.clearFiles->SetVisible(!f.files.empty());
    };
    attach->onClick = [weak, showFiles]() {
        auto f = weak.lock();
        if (!f) return;
        Files::Pick(f->open, [weak, showFiles](std::vector<PickedFile> picked, const std::string& problem) {
            auto f = weak.lock();
            if (!f) return;
            std::string refused = problem;
            for (PickedFile& file : picked) {
                if (static_cast<int>(f->files.size()) >= kMaxAttachments) {
                    refused += (refused.empty() ? "" : "\n") + TrF("An item carries at most {0} files.", kMaxAttachments);
                    break;
                }
                f->files.push_back(std::move(file));
            }
            f->error->SetText(refused);
            showFiles(*f);
        });
    };
    form->clearFiles->onClick = [weak, showFiles]() {
        auto f = weak.lock();
        if (!f) return;
        f->files.clear();
        showFiles(*f);
    };

    // The item, then its files one by one - off the UI thread: a screenshot takes a moment.
    struct Sent {
        Result<Item> item;
        std::string problem;
    };
    send->onClick = [dlg, weak, &async, client, token]() {
        auto f = weak.lock();
        if (!f) return;
        NewItem item;
        std::string problem;
        if (!f->Collect(item, problem)) {
            f->error->SetText(problem);
            return;
        }
        f->error->SetTextColor(Ui::Roles().inkMuted);
        f->error->SetText(f->files.empty() ? Tr("Sending") : Tr("Sending the item and its files"));
        f->send->SetDisabled(true);
        async.Run(
            [client, opened = token, item, files = f->files]() {
                // The access token of when the form opened may have run out since: the machine's session, renewed when it has.
                const auto session = UltraAccount::CurrentSession();
                const std::string token = session ? session.Value().token : opened;
                Sent out{client.AddItem(token, item), {}};
                if (!out.item) return out;
                for (const PickedFile& file : files) {
                    const auto added = client.AddAttachment(token, out.item.Value().id, file.name, file.bytes);
                    if (!added) out.problem += (out.problem.empty() ? "" : "\n") + TrF("{0} was not attached: {1}", file.name, added.error.message);
                }
                return out;
            },
            [dlg, weak](const Sent& sent) {
                auto f = weak.lock();
                if (!f) return;
                if (!sent.item) {
                    f->send->SetDisabled(false);
                    f->error->SetTextColor(Ui::Roles().danger);
                    const Error& error = sent.item.error;
                    f->error->SetText(f->IsHelp() && error.code == "bad_kind"   ? Tr("This service does not take questions yet.")
                                      : error.code == "no_such_thing" ? Tr("That is not on your account. Choose from the list what your question is about.")
                                                                      : error.message);
                    return;
                }
                f->sent = sent.item.Value();
                f->problem = sent.problem;
                dlg->CloseDialog(DialogResult::OK);
            },
            f->open);
    };

    dialog->SetFollowTheme(true);
    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [form, onSent](DialogResult result) {
            *form->open = false;
            if (result == DialogResult::OK && onSent) onSent(form->sent, form->problem);
        },
        parent);
    dlg->SetFocusedElement(form->title.get());
}

} // namespace UltraFeedback
