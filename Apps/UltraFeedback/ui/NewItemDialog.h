// Apps/UltraFeedback/ui/NewItemDialog.h
// The form: what kind of item it is, what it is about - any ULTRA OS app, the
// framework or one of its libraries, or "Other" with a name typed in - a
// title, and the questions that kind asks. While the title is typed, the
// items already on the board that resemble it are named under it.
//
// The fifth kind is Help: a question only the person and the team read. Its
// form asks what it is about - the account, the storage, a purchase, one's
// own app, a decision - and shows the answers of the team's that may fit
// while the question is written.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAFEEDBACK_NEWITEMDIALOG_H
#define ULTRAFEEDBACK_NEWITEMDIALOG_H

#include "FeedbackUi.h"

#include "UltraCanvasWindow.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraFeedback {

// What the form opens with: another application's "Report a problem" names
// itself and its version (UltraFeedback --kind error --product app.texter
// --app-version 1.70), and its "Get help" what the question is about
// (UltraFeedback --about order:<its number>).
struct NewItemPreset {
    std::string kind = "error";
    std::string product;
    std::string appVersion;
    // Of a question to the team (kHelp): what it is about, with the one it
    // is where the caller knows it ("order:k3...", "account"), the solved
    // question it goes on with, and what was typed there already.
    std::string about;
    int64_t continues = 0;
    std::string title, body;
};

class NewItemDialog {
public:
    // `onSent` runs once, with the item the service made of the form and,
    // in `problem`, the files that did not go with it ("" when all did).
    static void Show(UltraCanvas::UltraCanvasWindowBase* parent, Async& async, const Client& client, const std::string& token,
                     const std::vector<Product>& products, const NewItemPreset& preset, std::function<void(const Item&, const std::string& problem)> onSent);
};

} // namespace UltraFeedback

#endif // ULTRAFEEDBACK_NEWITEMDIALOG_H
