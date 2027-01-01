// Apps/UltraAdminShared/ui/ActionDialog.h
// A dialog that asks for what an action needs - a reason, an amount, the
// operator's second factor - and does it: the call runs on the window's
// worker while the dialog stays, a refusal is read in the dialog with
// everything still filled in, and it closes when the thing is done. It does
// not close before the answer is there: what was done is never left unsaid.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAADMIN_ACTIONDIALOG_H
#define ULTRAADMIN_ACTIONDIALOG_H

#include "../../UltraFeedback/ui/FeedbackUi.h"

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

enum class FieldKind { Line, Email, Password, Area, Check, Choice, Day };

struct Field {
    std::string name, caption;
    FieldKind kind = FieldKind::Line;
    std::string text;                                          // what it starts with; "1" for a check that is set
    std::string hint;                                          // in the empty field; for a check, its own words
    std::string missing;                                       // what to say when it is left empty; empty: it may be
    std::vector<std::pair<std::string, std::string>> choices;  // value and text
};

// What was filled in, by the fields' names, without blanks around it; a check is "1" or "", a day "2027-03-02" or "".
using Values = std::map<std::string, std::string>;

struct Action {
    std::string id;                       // for the elements' names
    std::string title, intro, button;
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

} // namespace UltraAdmin

#endif // ULTRAADMIN_ACTIONDIALOG_H
