// Apps/UltraAdminSupport/ui/SupportDialogs.h
// The window's larger dialogs: an item merged into the one it repeats or
// forwarded to a colleague, a standard reply, an app or a library of the
// form's list.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAADMINSUPPORT_SUPPORTDIALOGS_H
#define ULTRAADMINSUPPORT_SUPPORTDIALOGS_H

#include "FeedbackClient.h"

#include "../../UltraFeedback/ui/FeedbackUi.h"

#include "UltraCanvasWindow.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraAdminSupport::Dialogs {

// The item `duplicate` repeats another: the open items that resemble it are
// offered, or a number is typed. `onMerged` gets the item it went into.
void Merge(UltraCanvas::UltraCanvasWindowBase* parent, UltraFeedback::Async& async, const UltraFeedback::AdminClient& service,
           const UltraFeedback::Item& duplicate, const std::vector<UltraFeedback::Product>& products,
           std::function<void(const UltraFeedback::Item&)> onMerged);

// The item mailed to a colleague outside the team, who answers its sender by
// email: an address and a line for them. `onForwarded` gets the item as it is
// after - forwarded.
void Forward(UltraCanvas::UltraCanvasWindowBase* parent, UltraFeedback::Async& async, const UltraFeedback::AdminClient& service,
             const UltraFeedback::Item& item, std::function<void(const UltraFeedback::Item&)> onForwarded);

// An app or a library of the form's list, changed or new. `taken` are the ids
// there are: a new one does not take the place of another.
void EditProduct(UltraCanvas::UltraCanvasWindowBase* parent, UltraFeedback::Async& async, const UltraFeedback::AdminClient& service,
                 const UltraFeedback::Product& product, bool isNew, const std::vector<std::string>& taken,
                 std::function<void(const UltraFeedback::Product&)> onSaved);

// A standard reply, changed, new or removed: its English text and the same
// in the other languages, one shown at a time. `taken` are the ids there are,
// so a new one gets its own. `onChanged` runs after a save or a removal.
// It can stand open for long: `service` is asked for when a button is
// pressed, with the session there is then, and `onRefused` hears of a
// refusal - the session may be over, and what was written is kept.
void EditReply(UltraCanvas::UltraCanvasWindowBase* parent, UltraFeedback::Async& async, std::function<UltraFeedback::AdminClient()> service,
               const UltraFeedback::StandardReply& reply, bool isNew, const std::vector<std::string>& taken, std::function<void()> onChanged,
               std::function<void(const UltraFeedback::Error&)> onRefused);

} // namespace UltraAdminSupport::Dialogs

#endif // ULTRAADMINSUPPORT_SUPPORTDIALOGS_H
