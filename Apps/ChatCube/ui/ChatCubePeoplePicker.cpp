// Apps/ChatCube/ui/ChatCubePeoplePicker.cpp
// See ChatCubePeoplePicker.h.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubePeoplePicker.h"
#include "ChatCubeControls.h"
#include "ChatCubeTheme.h"

#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"

#include <algorithm>

using namespace UltraCanvas;

namespace ChatCube {

namespace {
constexpr int kRow = 26;
constexpr int kRowsShown = 5;       // more scroll
constexpr int kPaddingV = 4, kPaddingH = 8;
constexpr int kScrollRoom = 18;     // the scrollbar, beside the names
}

PeoplePicker::PeoplePicker(const std::string& id, int width) : width_(width) {
    box_ = std::make_shared<UltraCanvasContainer>(id);
    OnLook(box_, [](UltraCanvasContainer& c) {
        ContainerStyle st = ContainerStyle::FromTheme(UltraCanvasTheme::Current(), c.GetContainerStyle());
        st.autoShowScrollbars = true;
        st.autoShowHorizontalScrollbar = false;
        c.SetContainerStyle(st);
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, kControlRadius);
    });
    box_->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    box_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    box_->size.width = CSSLayout::Dimension::Px(static_cast<float>(width));
    box_->SetPadding(kPaddingV, kPaddingH, kPaddingV, kPaddingH);
    box_->SetVisible(false);
}

PeoplePicker::~PeoplePicker() {
    // The boxes call back into this picker: not after it is gone.
    for (Row& row : rows_) row.box->onStateChanged = nullptr;
}

void PeoplePicker::SetPeople(std::vector<PickablePerson> people) {
    for (Row& row : rows_) row.box->onStateChanged = nullptr;
    box_->ClearChildren();
    rows_.clear();
    for (PickablePerson& person : people) {
        auto box = std::make_shared<UltraCanvasCheckbox>(box_->GetIdentifier() + "-person", 0, 0,
                                                         static_cast<float>(width_ - 2 * kPaddingH - kScrollRoom),
                                                         static_cast<float>(kRow), person.label);
        box->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        OnLook(box, [](UltraCanvasCheckbox& b) {
            CheckboxVisualStyle st = CheckboxVisualStyle::FromTheme(UltraCanvasTheme::Current(), b.GetVisualStyle());
            st.base.fontSize = kTextFont;
            st.base.textColor = L().ink;
            st.boxColor = L().panel;
            st.boxBorderColor = L().lineStrong;
            st.boxHoverColor = L().hover;
            st.checkmarkColor = L().accent;
            st.checkmarkHoverColor = L().accent;
            b.SetVisualStyle(st);
        });
        box->SetTooltip(person.contactId);
        box->onStateChanged = [this](CheckedState, CheckedState) {
            Update();
            if (onChanged) onChanged();
        };
        box_->AddChild(box);
        rows_.push_back({std::move(person), box});
    }
    box_->size.height = CSSLayout::Dimension::Px(static_cast<float>(HeightFor(rows_.size())));
    box_->SetVisible(!rows_.empty());
    box_->ScrollToVertical(0);
    Update();
}

int PeoplePicker::HeightFor(size_t people) {
    // As tall as its rows, up to five; the padding and the border around them.
    const int shown = static_cast<int>(std::min<size_t>(people, kRowsShown));
    return shown * kRow + 2 * kPaddingV + 4;
}

std::vector<PickablePerson> PeoplePicker::Ticked() const {
    std::vector<PickablePerson> ticked;
    for (const Row& row : rows_)
        if (row.box->IsChecked()) ticked.push_back(row.person);
    return ticked;
}

std::string PeoplePicker::Network() const {
    for (const Row& row : rows_)
        if (row.box->IsChecked()) return row.person.providerId;
    return std::string();
}

void PeoplePicker::Update() {
    const std::string network = Network();
    for (const Row& row : rows_) row.box->SetDisabled(!network.empty() && row.person.providerId != network);
}

} // namespace ChatCube
