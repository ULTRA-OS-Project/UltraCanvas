// Apps/UltraFeedbackAdmin/ui/AdminDialogs.h
// The dialogs of an item's triage: an item merged into the one it repeats or
// forwarded by email, and for UltraFeedback Admin an app or a library of the
// list the form offers, and a standard reply with its text in each language.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAFEEDBACKADMIN_ADMINDIALOGS_H
#define ULTRAFEEDBACKADMIN_ADMINDIALOGS_H

#include "../../UltraAdminShared/ui/Conversation.h"
#include "../../UltraFeedback/ui/FeedbackUi.h"

#include "UltraCanvasWindow.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraFeedback {

using UltraAdmin::LanguageName;
using UltraAdmin::PriorityLabel;
using UltraAdmin::PriorityVariant;

namespace AdminDialogs {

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
