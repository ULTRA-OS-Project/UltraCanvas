// Apps/UltraVerify/ui/VerifyGet.cpp
// Get verified: what can be asked for - one's identity, a phone number, an
// organisation - and one check step by step: the picture of a document,
// prepared here before anything is sent, the video call, the letter's code,
// the written authority, what the two sides write to each other.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "VerifyWindow.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <ctime>

using namespace UltraCanvas;

namespace UltraVerify {

namespace {

constexpr float kPictureHeight = 420.0f;

std::string Today() {
    const std::time_t now = std::time(nullptr);
    char text[16] = "";
    if (const std::tm* day = std::localtime(&now)) std::strftime(text, sizeof text, "%Y-%m-%d", day);
    return text;
}

} // namespace

// ===========================================================================
// What can be asked for
// ===========================================================================
void VerifyWindow::BuildGet() {
    UltraCanvasContainer& pane = NewPane(Tr("Get verified"));
    AddIdentity(pane);
    AddPhone(pane);
    AddApplication(pane);
}

void VerifyWindow::AddIdentity(UltraCanvasContainer& pane) {
    const Proof* identity = me_->Find("identity");
    const bool met = identity && identity->strength != "seen";
    auto section = Ui::MakeSection("uvIdentity", Tr("Your identity"));
    if (const CaseShort* open = me_->OpenCase(true)) {
        section->SetTrailing(MakeBadge("uvIdentityState", StateText(*open), StateVariant(*open)));
        section->AddContent(Ui::MakeWrapped("uvIdentityOpen", Tr("A check is open."), Ui::SizeBody()));
        section->AddActionButton("uvIdentityGo", Tr("Go on with it"), [this, id = open->id]() { OpenCase(id); }, 120.0f)->SetThemeVariant(ButtonVariant::Primary);
        pane.AddChild(section);
        return;
    }
    section->AddContent(Ui::MakeWrapped("uvIdentityText",
        met && !me_->endsSoon ? TrF("It is checked until {0}. There is nothing more to do.", DayText(identity->until))
        : met                 ? Tr("It ends soon. Ask for a new check, with your new document.")
        : identity            ? Tr("A video call makes it worth more: selling in the store, acting for an organisation and being paid need it.")
                              : TrF("You have to be {0} or older. It proves your age as well, and costs nothing. A picture of your document is the quicker way and worth less: some services want the call.", me_->youngest),
        Ui::SizeBody()));
    if (!met || me_->endsSoon) {
        const auto ask = [this](const std::string& way) {
            return [this, way]() {
                Ask<Case>([way](const Client& client, const std::string& token) { return client.AskForIdentity(token, way); }, [this](const Case& check) { GotCase(check); });
            };
        };
        section->AddActionButton("uvByCall", Tr("Meet us in a video call"), ask("call"), 170.0f)->SetThemeVariant(ButtonVariant::Primary);
        section->AddActionButton("uvByPicture", Tr("Send a picture of your document"), ask("picture"), 170.0f);
    }
    pane.AddChild(section);
}

void VerifyWindow::AddPhone(UltraCanvasContainer& pane) {
    const Proof* phone = me_->Find("phone");
    auto section = Ui::MakeSection("uvPhone", Tr("Your phone number"),
                                   phone ? TrF("The number that ends in {0} reaches you. We did not keep the number.", phone->ends) : Tr("The affiliate programme asks for it."));
    const auto add = [&section](const std::string& id, const std::string& hint, const std::string& caption, std::function<void(const std::string&)> press) {
        auto row = Ui::MakeRow(id + "Row");
        auto line = Ui::Grow(CreateTextInput(id, 0, 0, 0, Ui::kControlHeight));
        line->SetPlaceholder(hint);
        line->SetAccessibleName(hint);
        row->AddChild(line);
        auto button = Ui::MakePill(id + "Button", caption, 130);
        button->onClick = [weak = std::weak_ptr<UltraCanvasTextInput>(line), press = std::move(press)]() {
            const auto input = weak.lock();
            if (input && !Trimmed(input->GetText()).empty()) press(Trimmed(input->GetText()));
        };
        row->AddChild(button);
        section->AddContent(row);
    };
    if (!me_->textedEnds.empty())
        add("uvPhoneCode", TrF("The code from the text to the number that ends in {0}", me_->textedEnds), Tr("Confirm"), [this](const std::string& code) {
            ChangeMe([code](const Client& client, const std::string& token) { return client.ConfirmPhone(token, code); }, Tr("The number is proven."));
        });
    if (me_->canText)
        add("uvPhoneNumber", Tr("With the country's code: +49 170 1234567"), Tr("Text me a code"), [this](const std::string& number) {
            ChangeMe([number](const Client& client, const std::string& token) { return client.SendPhoneCode(token, number); }, Tr("The code is on its way."));
        });
    else if (!phone)
        section->AddContent(Ui::MakeWrapped("uvPhoneNone", Tr("We cannot send text messages at the moment."), Ui::SizeBody(), LabelVariant::Muted));
    pane.AddChild(section);
}

void VerifyWindow::AddApplication(UltraCanvasContainer& pane) {
    auto section = Ui::MakeSection("uvApplication", Tr("An organisation"),
                                   Tr("We look it up in its register, send a letter with a code to the address there, and check that you may act for it."));
    form_ = std::make_unique<Ui::Form>("uvForm");
    kind_ = CreateDropdown("uvKind", 0, 0, 0, Ui::kControlHeight);
    for (const auto& kind : KindChoices()) kind_->AddItem(kind.second, kind.first);
    kind_->SetSelectedIndex(0, false);
    kind_->SetAccessibleName(Tr("What is it?"));
    kind_->onSelectionChanged = [this](int, const DropdownItem&) { UpdateApplication(); };
    form_->AddRow("kind", Tr("What is it?"), kind_);
    form_->AddLine("name", Tr("Name"), Tr("As it is in its register, with its legal form."));
    form_->AddLine("country", Tr("Country"), Tr("Its two letters: DE, AT, FR, CH."), "DE");
    form_->AddLine("register", Tr("Register"), Tr("Where we find it: the court and its register, the school directory, the authority that gave the trade licence."));
    form_->AddLine("number", Tr("Number in the register"));
    form_->AddLine("vat_id", Tr("VAT number"), Tr("If you have one."));
    form_->AddLine("domain", Tr("Website"), Tr("If it has one: example.org. You can prove later that it is yours."));
    form_->AddLine("position", Tr("What are you there?"), Tr("Managing director, head teacher, board member, IT. Not for a sole trader."));
    how_ = CreateDropdown("uvHow", 0, 0, 0, Ui::kControlHeight);
    how_->AddItem(Tr("I am named in the register"), "register");
    how_->AddItem(Tr("A written authority, which I send"), "authority");
    how_->SetSelectedIndex(0, false);
    how_->SetAccessibleName(Tr("What shows that you may act for it?"));
    form_->AddRow("how", Tr("What shows that you may act for it?"), how_);
    section->AddContent(form_->Element());
    section->AddActionButton("uvApply", Tr("Ask for the check"), [this]() { SendApplication(); }, 130.0f)->SetThemeVariant(ButtonVariant::Primary);
    pane.AddChild(section);
}

void VerifyWindow::UpdateApplication() {
    if (kind_ && how_) how_->SetDisabled(KindChoices()[static_cast<size_t>(std::max(0, kind_->GetSelectedIndex()))].first == "trader");
}

void VerifyWindow::SendApplication() {
    if (!form_ || !kind_ || !how_) return;
    Application a;
    a.kind = KindChoices()[static_cast<size_t>(std::max(0, kind_->GetSelectedIndex()))].first;
    a.name = form_->Value("name");
    a.country = form_->Value("country");
    a.registerName = form_->Value("register");
    a.number = form_->Value("number");
    a.vatId = form_->Value("vat_id");
    a.domain = form_->Value("domain");
    if (a.kind != "trader") {
        a.position = form_->Value("position");
        a.how = how_->GetSelectedIndex() == 1 ? "authority" : "register";
    }
    form_->ShowErrors({});
    SetNotice("");
    const auto wrong = std::make_shared<FieldErrors>();
    Ask<Case>([a, wrong](const Client& client, const std::string& token) { return client.AskForOrganisation(token, a, wrong.get()); },
              [this](const Case& check) { GotCase(check); },
              [this, wrong](const Error&) {
                  if (form_) form_->ShowErrors(ForTheForm(*wrong));
              });
}

// ===========================================================================
// One check
// ===========================================================================
void VerifyWindow::OpenCase(const std::string& id) {
    SetNotice("");
    Ask<Case>([id](const Client& client, const std::string& token) { return client.GetCase(token, id); }, [this](const Case& check) { GotCase(check); });
}

void VerifyWindow::GotCase(const Case& check, const std::string& done) {
    const bool wasOpen = case_ && case_->open;
    case_ = check;
    ShowPage(Page::Get);
    SetNotice(done);
    if (!check.open && wasOpen) LoadMe();    // it is decided on: the proofs are others now
}

void VerifyWindow::ActOnCase(const std::string& action, const Fields& fields, const std::string& done) {
    if (!case_) return;
    SetNotice("");
    Ask<Case>([id = case_->id, action, fields](const Client& client, const std::string& token) { return client.Act(token, id, action, fields); },
              [this, done](const Case& check) {
                  GotCase(check, done);
                  LoadMe();
              });
}

void VerifyWindow::BuildCase() {
    const Case check = *case_;       // a copy: what is pressed replaces it
    UltraCanvasContainer& pane = NewPane(TitleOf(check));
    auto section = Ui::MakeSection("uvCase", Tr("Where it stands"));
    section->SetTrailing(MakeBadge("uvCaseState", StateText(check), StateVariant(check)));
    std::string text;
    if (check.state == "confirmed") text = check.aboutAPerson ? Tr("Your identity is checked, and your age with it.") : TrF("{0} is confirmed.", check.organisation);
    else if (check.state == "lapsed") text = Tr("This check is over: it was taken back, or it waited too long. You can start again at any time.");
    else if (check.state == "refused") text = check.mayReply ? Tr("This check was refused. You may reply once: somebody who did not decide before looks at it, and decides for good.")
                                                             : Tr("This check was refused. You can ask for a new one when something has changed.");
    else if (check.forYou.empty()) text = Tr("It is with us now. We write to you as soon as something changes.");
    else text = Tr("It waits for you: what to do is below.");
    section->AddContent(Ui::MakeWrapped("uvCaseText", text, Ui::SizeBody()));
    int n = 0;
    for (const Question& question : check.questions) {
        const std::string id = "uvQuestion" + std::to_string(++n);
        section->AddContent(MakeEntry(id, QuestionText(question), question.how,
                                      {MakeBadge(id + "State", question.answered ? Tr("Answered") : Tr("Open question"), question.answered ? BadgeVariant::Successful : BadgeVariant::Neutral)}));
    }
    pane.AddChild(section);

    AddSteps(pane, check);

    if (!check.messages.empty()) {
        auto talk = Ui::MakeSection("uvTalk", Tr("What was written"));
        int m = 0;
        for (const Message& message : check.messages)
            talk->AddContent(MakeEntry("uvMessage" + std::to_string(++m), (message.fromUs ? Tr("UltraVerify") : Tr("You")) + ", " + MomentText(message.at), message.text));
        pane.AddChild(talk);
    }

    auto row = Ui::MakeRow("uvCaseRow", Ui::kControlHeight + 4);
    const auto add = [&row](const std::string& id, const std::string& caption, std::function<void()> press) {
        auto button = Ui::MakePill(id, caption, 100);
        button->onClick = std::move(press);
        row->AddChild(button);
    };
    add("uvCaseBack", Tr("Back"), [this]() {
        app_.PostToUIThread([this]() {
            case_.reset();
            ShowPage(Page::Get);
        });
    });
    add("uvCaseAgain", Tr("Refresh"), [this, id = check.id]() { OpenCase(id); });
    if (!check.page.empty()) add("uvCasePage", Tr("On the web"), [page = check.page]() { OpenURL(page); });
    if (check.open && check.purpose != "renewal")
        add("uvCaseTakeBack", Tr("Take it back"), [this]() {
            UltraCanvasAlert::Confirm(Tr("Take the check back? What you sent for it is deleted."), Tr("Take it back"),
                                      WhenYes([this]() { ActOnCase("take_back", {}, ""); }),
                                      window_.get());
        });
    row->AddStretchSpacer(1);
    pane.AddChild(row);
}

void VerifyWindow::AddText(UltraCanvasContainer& pane, const std::string& id, const std::string& title, const std::string& text, const std::string& caption,
                           const std::string& button, const std::string& action, const std::string& field) {
    auto section = Ui::MakeSection(id, title);
    if (!text.empty()) section->AddContent(Ui::MakeWrapped(id + "Text", text, Ui::SizeBody()));
    auto area = Ui::MakeArea(id + "Area", caption);
    area->SetPlaceholder(caption);
    section->AddContent(area);
    section->AddActionButton(id + "Send", button, [this, weak = std::weak_ptr<UltraCanvasTextArea>(area), action, field]() {
        const auto input = weak.lock();
        if (input && !Trimmed(input->GetText()).empty()) ActOnCase(action, {{field, Trimmed(input->GetText())}}, Tr("It is sent."));
    }, 120.0f)->SetThemeVariant(ButtonVariant::Primary);
    pane.AddChild(section);
}

void VerifyWindow::AddSteps(UltraCanvasContainer& pane, const Case& check) {
    std::string lastFromUs;
    for (const Message& message : check.messages)
        if (message.fromUs) lastFromUs = message.text;

    if (check.Waits("answer")) AddText(pane, "uvAnswerStep", Tr("We have a question"), lastFromUs, Tr("Your answer"), Tr("Send"), "answer", "text");
    if (check.Waits("identity")) {
        auto section = Ui::MakeSection("uvAgain", Tr("An identity check that holds"));
        section->AddContent(Ui::MakeWrapped("uvAgainText", Tr("Nobody who acts for it has one any more: the documents have run out. Ask for a new check, with your new document."), Ui::SizeBody()));
        section->AddActionButton("uvAgainGo", Tr("Your identity"), [this]() {
            app_.PostToUIThread([this]() {
                case_.reset();
                ShowPage(Page::Get);
            });
        }, 120.0f);
        pane.AddChild(section);
    }
    if (check.Waits("code")) {
        auto section = Ui::MakeSection("uvLetter", Tr("The code from the letter"));
        section->AddContent(Ui::MakeWrapped("uvLetterText",
            TrF("We sent a letter on {0}, to the address of {1} in its register. The code in it is good until {2}.", DayText(check.letterSent), check.organisation, DayText(check.letterUntil)),
            Ui::SizeBody()));
        auto row = Ui::MakeRow("uvLetterRow");
        auto code = Ui::Grow(CreateTextInput("uvLetterCode", 0, 0, 0, Ui::kControlHeight));
        code->SetPlaceholder("ABCD-EFG-HJK");
        code->SetAccessibleName(Tr("The code from the letter"));
        row->AddChild(code);
        auto enter = Ui::MakePill("uvLetterEnter", Tr("Enter the code"), 130, ButtonVariant::Primary);
        enter->onClick = [this, weak = std::weak_ptr<UltraCanvasTextInput>(code)]() {
            const auto input = weak.lock();
            if (input && !Trimmed(input->GetText()).empty()) ActOnCase("code", {{"code", Trimmed(input->GetText())}}, Tr("The code is right."));
        };
        row->AddChild(enter);
        section->AddContent(row);
        section->AddActionButton("uvLetterAgain", Tr("The letter did not come"), [this]() { ActOnCase("letter", {}, Tr("Another letter goes out.")); }, 130.0f);
        pane.AddChild(section);
    } else if (check.Waits("letter")) {
        auto section = Ui::MakeSection("uvLetterNew", Tr("Another letter"));
        section->AddContent(Ui::MakeWrapped("uvLetterNewText", Tr("The code of the last letter is not good any more: it ran out, or it was entered wrongly too often."), Ui::SizeBody()));
        section->AddActionButton("uvLetterNewSend", Tr("Send another letter"), [this]() { ActOnCase("letter", {}, Tr("Another letter goes out.")); }, 130.0f);
        pane.AddChild(section);
    }
    if (check.takesPaper && check.Waits("paper")) {
        auto section = Ui::MakeSection("uvPaper", Tr("The written authority"));
        section->AddContent(Ui::MakeWrapped("uvPaperText",
            Tr("On the organisation's paper: that you may act for it at ULTRA OS, signed by somebody its register names, with their name and the date. We look at it and delete it, "
               "after 14 days at the latest. Never send a copy of an identity document here."),
            Ui::SizeBody()));
        section->AddActionButton("uvPaperSend", Tr("Choose the paper…"), [this]() { SendPaper(); }, 130.0f)->SetThemeVariant(ButtonVariant::Primary);
        pane.AddChild(section);
    }
    if (check.open && check.way == "picture") AddPicture(pane, check);
    if (check.Waits("call")) {
        AddText(pane, "uvCall", Tr("The video call"),
                Tr("One of us meets you, with your passport, identity card or residence permit. We write down your name, your birthday and until when the document is good - sealed. "
                   "The number of the document is not written down, and nothing is recorded."),
                Tr("When does it suit you? A few days and times, with your time zone."), Tr("Ask for the call"), "call", "wish");
    } else if (check.hasCall && check.open) {
        auto section = Ui::MakeSection("uvMeet", Tr("The video call"));
        section->AddContent(Ui::MakeWrapped("uvMeetText",
            check.callIsSet ? TrF("On {0}. Have your passport, identity card or residence permit with you.", MomentText(check.callAt))
                            : TrF("You said: {0}. We write to you with the time.", check.callWish),
            Ui::SizeBody()));
        if (!check.callLink.empty())
            section->AddActionButton("uvMeetOpen", Tr("Open the call"), [link = check.callLink]() { OpenURL(link); }, 120.0f)->SetThemeVariant(ButtonVariant::Primary);
        pane.AddChild(section);
    }
    if (check.mayReply) AddText(pane, "uvReply", Tr("Your reply"), lastFromUs, Tr("What we should know"), Tr("Send"), "reply", "text");
}

// ----- the picture of the document -----

void VerifyWindow::AddPicture(UltraCanvasContainer& pane, const Case& check) {
    auto section = Ui::MakeSection("uvDocument", check.papers > 0 ? Tr("Your picture is here") : Tr("The picture of your document"));
    if (check.papers > 0) {
        section->AddContent(Ui::MakeWrapped("uvDocumentHere", Tr("One of us looks at it, and it is deleted with the decision, after 14 days at the latest."), Ui::SizeBody()));
        section->AddActionButton("uvDocumentDelete", Tr("Delete"), [this, id = check.id]() {
            Ask<Case>([id](const Client& client, const std::string& token) { return client.DeleteEvidence(token, id); }, [this](const Case& now) { GotCase(now, Tr("It is deleted.")); });
        }, 90.0f);
        pane.AddChild(section);
        return;
    }
    section->AddContent(Ui::MakeWrapped("uvDocumentText",
        Tr("Your passport, identity card or residence permit: the side with your picture, your name and your birthday. Cover the document's number on it before it is sent - we do not "
           "want it, and nothing else that is not your name, your birthday, the country and the day the document ends."),
        Ui::SizeBody()));
    choosePicture_ = section->AddActionButton("uvDocumentChoose", Tr("Choose the picture…"), [this]() {
        ChooseFile(Tr("The picture of your document"), Tr("Pictures"), UltraCanvasFileLoader::GetSupportedLoadExtensions(MediaFormatCategory::Bitmap),
                   [this](std::vector<uint8_t> bytes, const std::string&) {
                       SetNotice("");
                       async_.Run([bytes = std::move(bytes)]() {
                                      std::string error;
                                      auto picture = DocumentPicture::FromBytes(bytes, error);
                                      return std::make_pair(picture, error);
                                  },
                                  [this](const std::pair<std::shared_ptr<DocumentPicture>, std::string>& made) {
                                      if (!made.first || !picture_) {
                                          SetNotice(made.second, true);
                                          return;
                                      }
                                      made.first->SetStamp((me_ && !me_->copyFor.empty() ? me_->copyFor : std::string("Copy for UltraVerify")) + ", " + Today());
                                      picture_->SetPicture(made.first);
                                      noNumber_->SetChecked(false);   // it was said of the picture before
                                      pictureRoom_->SetVisible(true);
                                      choosePicture_->SetThemeVariant(ButtonVariant::Standard);   // sending it is next
                                      picture_->SetFocus(true);
                                  },
                                  pane_alive_);
                   });
    }, 130.0f);
    choosePicture_->SetThemeVariant(ButtonVariant::Primary);

    pictureRoom_ = Ui::MakeColumn("uvDocumentRoom");
    pictureRoom_->AddChild(Ui::MakeWrapped("uvDocumentHow",
        Tr("Draw over the number with the mouse or a finger: what you cover is black, and it is covered before the picture leaves this device. With the keyboard: Enter puts a black box "
           "in the middle, the arrow keys move it, with Shift they change its size, Delete takes it away."),
        Ui::SizeSmall(), LabelVariant::Muted));
    picture_ = std::make_shared<CoverPicture>("uvDocumentPicture");
    picture_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kPictureHeight));
    picture_->layoutItem.SetFlexShrink(0);
    picture_->SetAccessibleName(Tr("Your picture. Enter adds a black box."));
    pictureRoom_->AddChild(picture_);
    auto row = Ui::MakeRow("uvDocumentRow", Ui::kControlHeight + 4);
    auto undo = Ui::MakePill("uvDocumentUndo", Tr("Take the last box away"), 150);
    undo->onClick = [this]() {
        if (picture_) picture_->RemoveLast();
    };
    row->AddChild(undo);
    noNumber_ = UltraCanvasCheckbox::CreateCheckbox("uvNoNumber", 0, 0, 260, Ui::kControlHeight, Tr("No number is to be seen on it"), false);
    row->AddChild(Ui::Grow(noNumber_));
    sendPicture_ = Ui::MakePill("uvDocumentSend", Tr("Send the picture"), 130, ButtonVariant::Primary);
    sendPicture_->onClick = [this]() { SendPicture(); };
    row->AddChild(sendPicture_);
    pictureRoom_->AddChild(row);
    pictureRoom_->SetVisible(false);
    section->AddContent(pictureRoom_);
    pane.AddChild(section);
}

void VerifyWindow::SendPicture() {
    if (!picture_ || !picture_->Picture() || !case_) return;
    if (picture_->Picture()->Covers().empty() && !noNumber_->IsChecked()) {
        SetNotice(Tr("Cover the document's number first, or say that none is to be seen."), true);
        picture_->SetFocus(true);
        return;
    }
    std::string error;
    std::string jpeg = picture_->Picture()->Jpeg(error);
    if (jpeg.empty()) {
        SetNotice(error, true);
        return;
    }
    SetNotice("");
    sendPicture_->SetDisabled(true);
    Ask<Case>([id = case_->id, jpeg = std::move(jpeg)](const Client& client, const std::string& token) { return client.SendEvidence(token, id, jpeg, "image/jpeg"); },
              [this](const Case& check) { GotCase(check, Tr("The picture is here. It is deleted once it is decided on.")); },
              [this](const Error&) {
                  if (sendPicture_) sendPicture_->SetDisabled(false);
              });
}

void VerifyWindow::SendPaper() {
    ChooseFile(Tr("The written authority"), Tr("Documents"), {"pdf", "png", "jpg", "jpeg"}, [this](std::vector<uint8_t> bytes, const std::string&) {
        if (!case_) return;
        // What it is, its first bytes say; the service looks at them as well.
        const std::string type = bytes.size() > 4 && bytes[0] == '%' ? "application/pdf" : bytes.size() > 4 && bytes[0] == 0x89 ? "image/png" : "image/jpeg";
        Ask<Case>([id = case_->id, body = std::string(bytes.begin(), bytes.end()), type](const Client& client, const std::string& token) { return client.SendEvidence(token, id, body, type); },
                  [this](const Case& check) { GotCase(check, Tr("It is sent.")); });
    });
}

void VerifyWindow::ChooseFile(const std::string& title, const std::string& kind, const std::vector<std::string>& extensions,
                              std::function<void(std::vector<uint8_t> bytes, const std::string& path)> chosen) {
    FileDialogOptions open;
    open.SetTitle(title);
    open.AddFilter(kind, extensions);
    open.SetParentWindow(window_.get());
    open.registerAsRecent = false;      // a document is nothing for the desktop's list of recent files
    UltraCanvasFileLoader::OpenFileDialog(open, [this, guard = pane_alive_, chosen = std::move(chosen)](DialogResult result, const std::string& path) {
        if (!*guard || result != DialogResult::OK || path.empty()) return;
        FileBytesResult read = UltraCanvasFileLoader::LoadFile(path, false);
        if (!read.success || read.bytes.empty()) {
            SetNotice(read.error.empty() ? Tr("The file could not be read.") : read.error, true);
            return;
        }
        chosen(std::move(read.bytes), path);
    });
}

} // namespace UltraVerify
