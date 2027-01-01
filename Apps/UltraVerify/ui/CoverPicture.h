// Apps/UltraVerify/ui/CoverPicture.h
// The picture of a document as it will be sent, to draw over what nobody is to
// see: dragging with the mouse or a finger makes a black box. With the
// keyboard Enter puts one in the middle, the arrow keys move the last one,
// with Shift they change its size, and Delete takes it away.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAVERIFY_COVERPICTURE_H
#define ULTRAVERIFY_COVERPICTURE_H

#include "../core/DocumentPicture.h"

#include "UltraCanvasUIElement.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraVerify {

class CoverPicture : public UltraCanvas::UltraCanvasUIElement {
public:
    explicit CoverPicture(const std::string& id);

    void SetPicture(std::shared_ptr<DocumentPicture> picture);
    const std::shared_ptr<DocumentPicture>& Picture() const { return picture_; }
    void RemoveLast();

    std::function<void()> onChanged;   // a box was added or taken away

    bool AcceptsFocus() const override { return picture_ != nullptr; }
    UltraCanvas::AccessibleRole GetAccessibleRole() const override { return UltraCanvas::AccessibleRole::Image; }
    // A finger on the picture draws; it does not scroll the page.
    bool ClaimsTouchDrag(const UltraCanvas::Point2Di&, int, int) const override { return picture_ != nullptr; }
    void Render(UltraCanvas::IRenderContext* ctx, const UltraCanvas::Rect2Df& dirtyRect) override;
    bool OnEvent(const UltraCanvas::UCEvent& event) override;

private:
    UltraCanvas::Rect2Dd Where() const;                       // the picture's place in the element
    UltraCanvas::Point2Dd InPicture(const UltraCanvas::Point2Di& at) const;
    UltraCanvas::Rect2Dd Drawn() const;                       // the box between where the drag began and now
    void Changed();

    std::shared_ptr<DocumentPicture> picture_;
    bool dragging_ = false;
    UltraCanvas::Point2Dd from_, to_;
};

} // namespace UltraVerify

#endif // ULTRAVERIFY_COVERPICTURE_H
