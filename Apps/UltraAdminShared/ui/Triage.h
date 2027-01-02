// Apps/UltraAdminShared/ui/Triage.h
// What the team decides about an item of the feedback service: its status,
// how urgent it is, whose it is, and - of what the board knows - the release
// it is meant for, its kind, what it is about and whether the board shows it.
// A question to the team has only the first three.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAADMIN_TRIAGE_H
#define ULTRAADMIN_TRIAGE_H

#include "../../UltraFeedback/ui/FeedbackUi.h"

#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasTextInput.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraAdmin {

// An item's title, its marks (number, kind, status, priority, whether the
// board shows it) and the line of where it comes from.
void AddHeading(UltraCanvas::UltraCanvasContainer& pane, const UltraFeedback::Item& item, const std::vector<UltraFeedback::Product>& products);

class TriageBox {
public:
    struct Actions {
        std::function<void()> save, merge, forward;
    };
    // `me`: the name "Take it" puts in. Without `mayWrite` everything is
    // there to read.
    void Build(UltraCanvas::UltraCanvasContainer& pane, const UltraFeedback::Item& item, const std::vector<UltraFeedback::Product>& products,
               const std::string& me, bool mayWrite, Actions actions);
    void Clear();                                 // the item is closed: the elements are gone
    UltraFeedback::ItemChange Change() const;     // what is different from the item now

private:
    void FillProducts(const std::string& chosen);
    void FillComponents();

    UltraFeedback::Item item_;
    std::vector<UltraFeedback::Product> products_;
    bool mayWrite_ = false;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> status_, priority_, kind_, product_, component_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> assignee_, release_, productOther_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> private_;
};

} // namespace UltraAdmin

#endif // ULTRAADMIN_TRIAGE_H
