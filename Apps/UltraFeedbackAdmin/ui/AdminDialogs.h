// Apps/UltraFeedbackAdmin/ui/AdminDialogs.h
// UltraFeedback Admin's dialogs: the sign-in with an operator account (or the
// service's staff token), an item merged into the one it repeats, and an app
// or a library of the list the form offers, and a standard reply with its
// text in each language.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAFEEDBACKADMIN_ADMINDIALOGS_H
#define ULTRAFEEDBACKADMIN_ADMINDIALOGS_H

#include "../../UltraFeedback/ui/FeedbackUi.h"

#include "UltraCanvasWindow.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraFeedback {

// The texts of what only the team sets.
std::string PriorityLabel(const std::string& priority);   // "Urgent"; "No priority" for ""
UltraCanvas::BadgeVariant PriorityVariant(const std::string& priority);
std::string RoleLabel(const std::string& role);           // "Support"
std::string LanguageName(const std::string& language);    // "Deutsch" for "de"; the tag itself for what has no name

namespace AdminDialogs {

// The services' addresses, then an operator account's email, password and
// second factor - or the service's staff token. `onSignedIn` gets the
// settings with the session in them; they are not saved here.
void SignIn(UltraCanvas::UltraCanvasWindowBase* parent, const AdminSettings& settings,
            std::function<void(const AdminSettings&)> onSignedIn);

// The item `duplicate` repeats another: the open items that resemble it are
// offered, or a number is typed. `onMerged` gets the item it went into.
void Merge(UltraCanvas::UltraCanvasWindowBase* parent, Async& async, const AdminClient& service, const Item& duplicate,
           const std::vector<Product>& products, std::function<void(const Item&)> onMerged);

// The item mailed to a colleague outside the feedback team, who answers its
// sender by email: an address and a line for them. `onForwarded` gets the
// item as it is after - forwarded.
void Forward(UltraCanvas::UltraCanvasWindowBase* parent, const AdminClient& service, const Item& item,
             std::function<void(const Item&)> onForwarded);

// An app or a library of the form's list, changed or new.
void EditProduct(UltraCanvas::UltraCanvasWindowBase* parent, const AdminClient& service, const Product& product, bool isNew,
                 std::function<void(const Product&)> onSaved);

// A standard reply, changed, new or removed: its English text and the same
// in the other languages, one shown at a time. `taken` are the ids there are,
// so a new one gets its own. `onChanged` runs after a save or a removal.
void EditReply(UltraCanvas::UltraCanvasWindowBase* parent, const AdminClient& service, const StandardReply& reply, bool isNew,
               const std::vector<std::string>& taken, std::function<void()> onChanged);

} // namespace AdminDialogs
} // namespace UltraFeedback

#endif // ULTRAFEEDBACKADMIN_ADMINDIALOGS_H
