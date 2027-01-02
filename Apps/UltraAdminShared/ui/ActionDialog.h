// Apps/UltraAdminShared/ui/ActionDialog.h
// A dialog that asks for what an action needs - a reason, an amount, the
// operator's second factor - and does it: the call runs on the window's
// worker while the dialog stays, a refusal is read in the dialog with
// everything still filled in, and it closes when the thing is done. It does
// not close before the answer is there: what was done is never left unsaid.
// A dialog with more in it than fields is built by hand, on the same foot.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAADMIN_ACTIONDIALOG_H
#define ULTRAADMIN_ACTIONDIALOG_H

#include "../../UltraFeedback/ui/FeedbackUi.h"

#include "UltraCanvasModalDialog.h"
#include "UltraCanvasWindow.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraAdmin {

using UltraFeedback::Async;
using UltraFeedback::Error;
using UltraFeedback::Result;

std::string Trimmed(const std::string& text);

enum class FieldKind { Line, Email, Password, Area, Check, Choice, Day, Moment };

struct Field {
    std::string name, caption;
    FieldKind kind = FieldKind::Line;
    std::string text;                                          // what it starts with, written as it is read; "1" for a check that is set
    std::string hint;                                          // in the empty field; for a check, its own words
    std::string missing;                                       // what to say when it is left empty; empty: it may be
    std::vector<std::pair<std::string, std::string>> choices;  // value and text
};

// What was filled in, by the fields' names, without blanks around it; a
// check is "1" or "", a day "2027-03-02" or "", a moment - a day and a time
// where this machine is - "2027-03-02T09:30:00Z" or "".
using Values = std::map<std::string, std::string>;

struct Action {
    std::string id;                       // for the elements' names
    std::string title, intro, button;
    std::string about;                    // what it is done to, in bold over the intro, when the title does not say
    std::vector<Field> fields;
    std::string helpText, helpUrl;        // a link at the left of the buttons, when there is one
    bool dangerous = false;               // it cannot be undone: the button says so in the danger colour
};

// `work` runs on the worker and answers what was refused, or an error
// without a code for done; `done` runs in the window then.
void Ask(UltraCanvas::UltraCanvasWindowBase* parent, Async& async, const Action& action, std::function<Error(const Values&)> work,
         std::function<void()> done);

// The same for a call that answers something.
template <typename T>
void AskFor(UltraCanvas::UltraCanvasWindowBase* parent, Async& async, const Action& action, std::function<Result<T>(const Values&)> work,
            std::function<void(const T&)> done) {
    auto answer = std::make_shared<std::optional<T>>();
    Ask(
        parent, async, action,
        [answer, work = std::move(work)](const Values& values) {
            const Result<T> result = work(values);
            if (!result) return result.error.code.empty() ? Error{"error", result.error.message, result.error.status} : result.error;
            *answer = result.Value();
            return Error{};
        },
        [answer, done = std::move(done)]() {
            if (*answer && done) done(**answer);
        });
}

// The operator's second factor, asked for again where something cannot be undone.
Field CodeField();

// An empty dialog of that size; what is in it goes one under the other.
std::shared_ptr<UltraCanvas::UltraCanvasModalDialog> MakeDialog(const std::string& title, int width, int height);

// The foot of a dialog: the line a refusal is read in, and under it "Cancel"
// and the buttons that do something. What a button does runs on the window's
// worker; until the answer is there nothing else is pressed and the dialog
// does not close. Without a refusal it closes then, with "OK".
class DialogFoot : public std::enable_shared_from_this<DialogFoot> {
public:
    using Work = std::function<Error()>;    // on the worker: what was refused, or an error without a code for done
    // In the window, when the button is pressed: the work, with what was
    // filled in - or none, and in `missing` what to say instead.
    using Begin = std::function<Work(std::string& missing)>;

    DialogFoot(const std::shared_ptr<UltraCanvas::UltraCanvasModalDialog>& dialog, Async& async, const std::string& id);
    // `left`: at the other end, away from the button the dialog is there for.
    std::shared_ptr<UltraCanvas::UltraCanvasButton> Add(const std::string& id, const std::string& text, UltraCanvas::ButtonVariant variant,
                                                        Begin begin, bool left = false);
    void AddLink(const std::string& id, const std::string& text, const std::string& url);
    void Say(const std::string& text);
    void Show(UltraCanvas::UltraCanvasWindowBase* parent, UltraCanvas::UltraCanvasUIElement* first, std::function<void()> done);
    // Hears of a refusal as well, beside the line in the dialog: the window asks for the sign-in again when the session is over.
    std::function<void(const Error&)> onRefused;
    // Off when the dialog is gone: a call made for it beside the buttons takes it along (Async::Run).
    const std::shared_ptr<bool>& Open() const { return open_; }

private:
    void Run(const Begin& begin);
    void SetRunning(bool running);

    std::weak_ptr<UltraCanvas::UltraCanvasModalDialog> dialog_;
    Async& async_;
    std::shared_ptr<bool> open_ = std::make_shared<bool>(true);
    bool running_ = false;
    // The dialog's own: they are there as long as it is, and hold this.
    UltraCanvas::UltraCanvasLabel* error_ = nullptr;
    UltraCanvas::UltraCanvasContainer *left_ = nullptr, *right_ = nullptr;
    std::vector<UltraCanvas::UltraCanvasButton*> buttons_;
};

} // namespace UltraAdmin

#endif // ULTRAADMIN_ACTIONDIALOG_H
