// Apps/ChatCube/ui/ChatCubeReportWindow.cpp
// A report to the people who run the relay - see the header.
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeReportWindow.h"
#include "ChatCubeControls.h"
#include "ChatCubeFit.h"
#include "ChatCubeRules.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasRadio.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr int kWindowWidth = 480;
constexpr int kWindowHeight = 610;
constexpr int kPadding = 20;
constexpr int kContentWidth = kWindowWidth - 2 * kPadding - 12;     // clear of a scrollbar
constexpr const char* kOther = "other";                             // the reason that needs words

std::shared_ptr<UltraCanvasLabel> Paragraph(const std::string& id, const std::string& text, float size, LookRole role) {
    auto label = MakeLabel(id, text, size, role);
    label->SetWrap(TextWrap::WrapWord);
    label->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    return label;
}

} // namespace

ChatCubeReportWindow::~ChatCubeReportWindow() {
    *alive_ = false;
    Close();
}

void ChatCubeReportWindow::Close() {
    if (window_) {
        // Closed from its own button, the window is still handling that
        // click: it is let go once the click is over.
        std::shared_ptr<UltraCanvasWindow> old = std::move(window_);
        if (!closed_) old->Close();
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread([old]() {});
    }
    page_.reset();
    builtWidths_.clear();
    reasons_.clear();
    note_.reset();
    status_.reset();
    go_.reset();
    closed_ = true;
}

void ChatCubeReportWindow::Show(UltraCanvasWindowBase* host, const About& about,
                                std::function<void(const std::string&, const std::string&, Answer)> send) {
    Close();
    about_ = about;
    send_ = std::move(send);
    chosen_ = -1;
    sending_ = false;
    ++round_;
    Build(host);
    if (window_) window_->Show();
}

void ChatCubeReportWindow::Build(UltraCanvasWindowBase* host) {
    const std::string heading = TrF("Report {0}", about_.name);
    WindowConfig wc;
    wc.title = heading + " - ChatCube";
    wc.width = kWindowWidth;
    wc.height = kWindowHeight;
    wc.resizable = true;
    wc.type = WindowType::Dialog;
    wc.backgroundColor = L().ground;
    wc.parentWindow = host;         // over it, centred on it
    window_ = CreateWindow(wc);
    if (!window_ || !window_->IsCreated()) {
        window_.reset();
        return;
    }
    closed_ = false;
    window_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window_->onWindowClosed = [this]() { closed_ = true; };
    // A phone, a window made narrow: as wide as there is room for.
    window_->onWindowResize = [this](int width, int) { FitToWidth(width); };
    // Escape closes, as in ChatCube's other secondary windows.
    window_->eventCallback = [this](const UCEvent& event) {
        if (event.type != UCEventType::KeyUp || event.virtualKey != UCKeys::Escape) return false;
        Close();
        return true;
    };

    auto page = MakeScrollPage("cc-report-page", 6);
    page->layout.SetFlexAlignItems(CSSLayout::AlignItems::Start);
    page->SetPadding(18, kPadding, 12, kPadding);
    window_->AddChild(page);
    page_ = page;
    auto title = Paragraph("cc-report-title", heading, 15.0f, &Look::ink);
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto why = Paragraph("cc-report-why", Tr("What is wrong?"), kTextFont, &Look::inkMuted);
    why->SetMargin(0, 0, 4, 0);
    page->AddChild(why);

    const std::vector<ReportReason> list = ReportReasons();
    for (size_t i = 0; i < list.size(); ++i) {
        auto choice = MakeChoice("cc-report-" + list[i].id, list[i].text, false, kContentWidth);
        choice->onChecked = [this, i]() { Choose(i); };
        page->AddChild(choice);
        reasons_.push_back(choice);
    }

    note_ = std::make_shared<UltraCanvasTextArea>("cc-report-note");
    note_->SetEditingMode(TextAreaEditingMode::PlainText);
    note_->SetWordWrap(true);
    note_->SetShowLineNumbers(false);
    note_->SetHighlightCurrentLine(false);
    note_->SetFontSize(kTextFont);
    note_->SetPlaceholder(Tr("What happened? (You may leave this empty.)"));
    note_->SetAccessibleName(Tr("What happened? (You may leave this empty.)"));
    note_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    note_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    note_->size.height = CSSLayout::Dimension::Px(72);
    note_->SetMargin(6, 0, 6, 0);
    OnLook(note_, [](UltraCanvasTextArea& area) {
        TextAreaStyle st = area.GetStyle();
        st.placeholderColor = L().inkFaint;
        st.cursorColor = L().ink;
        area.SetStyle(st);
        area.SetBackgroundColor(L().panel);
        area.SetTextColor(L().ink);
        area.SetBorders(1.0f, L().line, kControlRadius);
    });
    page->AddChild(note_);

    // What goes with it, before it goes.
    page->AddChild(Paragraph("cc-report-sent",
        about_.messages > 0
            ? TrN("{n} message goes with the report: its text, who wrote it and when. Pictures and files are never sent.",
                  "{n} messages go with the report: their text, who wrote them and when. Pictures and files are never sent.",
                  static_cast<int64_t>(about_.messages))
        : about_.isGroup
            ? Tr("The group and your words go with the report, no messages. To show what was written, open the menu of a "
                 "message and choose Report there.")
            : Tr("Their ChatCube ID and your words go with the report, no messages. To show what was written, open the "
                 "menu of a message and choose Report there."),
        9.0f, &Look::inkMuted));
    page->AddChild(Paragraph("cc-report-who",
                             about_.isGroup
                                 ? Tr("It goes to the people who run the relay. Nobody in the group is told.")
                                 : TrF("It goes to the people who run the relay. {0} is not told.", about_.name),
                             9.0f, &Look::inkMuted));
    page->AddChild(Paragraph("cc-report-danger", Tr("Is somebody in danger? Call the police first."), 9.0f, &Look::ink));

    auto bottom = MakeRow("cc-report-bottom", 8);
    bottom->SetPadding(10, kPadding, 14, kPadding);
    status_ = MakeLabel("cc-report-status", "", 9.0f, &Look::inkMuted);
    status_->SetWrap(TextWrap::WrapWord);
    status_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    bottom->AddChild(status_);
    auto cancel = MakeButton("cc-report-cancel", Tr("Cancel"), 90);
    cancel->SetOnClick([this]() { Close(); });
    bottom->AddChild(cancel);
    go_ = MakeButton("cc-report-send", Tr("Send report"), 130, true);
    go_->SetDisabled(true);
    go_->SetOnClick([this]() { Send(); });
    bottom->AddChild(go_);
    window_->AddChild(bottom);

    OnLook(window_, [](UltraCanvasWindow& w) {
        w.SetBackgroundColor(L().ground);
        w.RequestRedraw();
    });
    FitToWidth(static_cast<int>(window_->GetWidth()));
}

void ChatCubeReportWindow::FitToWidth(int width) {
    if (!page_ || width <= 0) return;
    FitRule rule;
    rule.column = static_cast<float>(kContentWidth);
    rule.wideFrom = static_cast<float>(kContentWidth - 20);
    FitWidths(*page_, static_cast<float>(std::max(0, kWindowWidth - width)), rule, builtWidths_);
    page_->InvalidateLayout();
}

void ChatCubeReportWindow::Choose(size_t reason) {
    chosen_ = static_cast<int>(reason);
    for (size_t i = 0; i < reasons_.size(); ++i) {
        if (i != reason && reasons_[i]->IsChecked()) reasons_[i]->SetChecked(false);
    }
    SetStatus(std::string(), false);
    if (go_) go_->SetDisabled(sending_);
}

void ChatCubeReportWindow::SetStatus(const std::string& text, bool problem) {
    if (!status_) return;
    status_->SetText(text);
    SetInk(status_, problem ? &Look::danger : &Look::inkMuted);
    if (window_) window_->RequestRedraw();
}

void ChatCubeReportWindow::Send() {
    const std::vector<ReportReason> list = ReportReasons();
    if (sending_ || chosen_ < 0 || static_cast<size_t>(chosen_) >= list.size() || !send_) return;
    const std::string reason = list[static_cast<size_t>(chosen_)].id;
    const std::string note = Trim(note_->GetText());
    if (reason == kOther && note.empty()) {
        SetStatus(Tr("Say in a few words what is wrong."), true);
        note_->SetFocus(true);
        return;
    }
    sending_ = true;
    go_->SetDisabled(true);
    SetStatus(Tr("Sending the report\xE2\x80\xA6"), false);
    send_(reason, note, [this, alive = alive_, round = round_](const std::string& problem) {
        if (!*alive || round != round_ || closed_) return;
        sending_ = false;
        if (problem.empty()) return Close();
        if (go_) go_->SetDisabled(false);
        SetStatus(problem, true);
    });
}

} // namespace ChatCube
