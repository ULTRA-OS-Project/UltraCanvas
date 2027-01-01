// Apps/UltraAdminShared/ui/Conversation.h
// An item of the feedback service as the team reads and answers it - an
// error report, a wish, an inquiry, a question to the team: what the sender
// wrote with the files, the thread with the team's notes in it, and the box
// for the answer with the standard replies and the status that goes with one.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAADMIN_CONVERSATION_H
#define ULTRAADMIN_CONVERSATION_H

#include "../../UltraFeedback/ui/FeedbackFiles.h"
#include "../../UltraFeedback/ui/FeedbackUi.h"

#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasTextArea.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraAdmin {

// The texts of what only the team sets and sees.
std::string PriorityLabel(const std::string& priority);   // "Urgent"; "No priority" for ""
UltraCanvas::BadgeVariant PriorityVariant(const std::string& priority);
std::string LanguageName(const std::string& language);    // "Deutsch" for "de"; the tag itself for what has no name

using Notice = std::function<void(const std::string&)>;

// What the sender wrote: the text, the form as it was filled in with the
// private answers, and the files. `notice` gets what became of a file.
void AddQuestion(UltraCanvas::UltraCanvasContainer& pane, UltraCanvas::UltraCanvasWindowBase* window, UltraFeedback::Async& async,
                 const UltraFeedback::Item& item, UltraFeedback::Files::Fetch fetch, Notice notice);

// What was written since, the team's notes and the changes of the status in it.
void AddThread(UltraCanvas::UltraCanvasContainer& pane, const UltraFeedback::Item& item);

// The answer: a standard reply fills it in, in the sender's language, and
// picks the status that goes with it; a note is only for the team.
class AnswerBox {
public:
    void Build(UltraCanvas::UltraCanvasContainer& pane, const UltraFeedback::Item& item, const std::string& product,
               const std::vector<UltraFeedback::StandardReply>& replies, Notice notice, std::function<void()> send);
    void SetReplies(const std::vector<UltraFeedback::StandardReply>& replies);
    void Clear();                              // the item is closed: the elements are gone
    void SetBusy(bool busy);                   // an answer is on its way: not sent twice

    std::string Text() const;                  // "" when there is no box, or nothing in it
    void SetText(const std::string& text);     // what was written before the thread was read anew
    bool IsNote() const;
    std::string ThenStatus() const;            // the status that goes with it; "": left as it is

private:
    void FillReplies();
    void UseReply();

    UltraFeedback::Item item_;
    std::string product_;
    std::vector<UltraFeedback::StandardReply> replies_;
    Notice notice_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> reply_, status_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> text_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> note_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> send_;
};

} // namespace UltraAdmin

#endif // ULTRAADMIN_CONVERSATION_H
