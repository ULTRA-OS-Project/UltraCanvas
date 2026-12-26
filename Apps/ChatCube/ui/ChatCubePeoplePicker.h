// Apps/ChatCube/ui/ChatCubePeoplePicker.h
// People to tick: a box of check boxes, one per person, five in sight and
// the rest scrolling - the members of a new group (the sidebar's form) and
// the people added to a group (its editor's Add members).
//
//   ┌──────────────────────────────┐
//   │ [x] Bob Smith                │
//   │ [ ] Carol Jones (Signal)     │
//   └──────────────────────────────┘
//
// A group is on one network: once someone is ticked, the people of other
// networks are greyed out until nobody of that network is ticked any more.
//
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasCheckbox;
class UltraCanvasContainer;
}

namespace ChatCube {

struct PickablePerson {
    std::string providerId;
    std::string contactId;      // the address the network adds them by
    std::string label;          // what the box says: the name, perhaps with the network
};

class PeoplePicker {
public:
    // `width`: the box's, in pixels.
    PeoplePicker(const std::string& id, int width);
    ~PeoplePicker();

    // The box, to place in a form; hidden while there is nobody in it.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Element() const { return box_; }

    // Everyone to offer, in this order, none ticked.
    void SetPeople(std::vector<PickablePerson> people);
    bool Empty() const { return rows_.empty(); }
    // The box's height for `people` rows (five, and the rest scroll).
    static int HeightFor(size_t people);
    // Those ticked, in the list's order.
    std::vector<PickablePerson> Ticked() const;
    // The network of those ticked ("" while nobody is).
    std::string Network() const;

    // After every tick or untick.
    std::function<void()> onChanged;

private:
    void Update();

    int width_ = 0;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> box_;
    struct Row {
        PickablePerson person;
        std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> box;
    };
    std::vector<Row> rows_;
};

} // namespace ChatCube
