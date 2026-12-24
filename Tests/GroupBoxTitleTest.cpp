// Tests/GroupBoxTitleTest.cpp
// A group box's title in a box too narrow for it: it ends in "…" before the
// frame, or before the first button at its right, in every frame style and
// alignment; one that fits is drawn whole, and GetTitle is the whole title
// either way. Drawn without a window; no display. (The whole title as the
// tooltip under the pointer: UltraMail/MessageListTest.cpp, which has one.)
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasRenderContext.h"

#include <cstdio>
#include <functional>
#include <memory>
#include <string>

using namespace UltraCanvas;

static int testCount = 0, failCount = 0;
static void Check(bool ok, const std::string& what) {
    ++testCount;
    if (!ok) { ++failCount; std::printf("FAIL: %s\n", what.c_str()); }
}

static const std::string kTitle = "Posteingang \xE2\x80\x94 81 Nachrichten, 17 ungelesen";

static bool EndsInEllipsis(const std::string& s) {
    static const std::string mark = "\xE2\x80\xA6";
    return s.size() > mark.size() && s.compare(s.size() - mark.size(), mark.size(), mark) == 0;
}

int main() {
    auto ctx = CreateRenderContext(Size2Di(800, 80), nullptr);
    if (!ctx) { std::printf("FAIL: no render context\n"); return 1; }

    // What a box of this width shows of the title, and how wide that is.
    float shownWidth = 0.0f;
    const auto shown = [&](float width, const std::function<void(UltraCanvasGroupBox&)>& with) {
        auto box = std::make_shared<UltraCanvasGroupBox>("box", 0, 0, width, 70, kTitle);
        box->SetBounds(Rect2Df(0, 0, width, 70));
        with(*box);
        box->Render(ctx.get(), Rect2Df(0, 0, width, 70));
        ctx->SetFontStyle(box->GetVisualStyle().titleFont);
        shownWidth = static_cast<float>(ctx->GetTextLineWidth(box->GetShownTitle()));
        Check(box->GetTitle() == kTitle, "GetTitle stays the whole title");
        return box->GetShownTitle();
    };

    for (GroupBoxFrameStyle frame : {GroupBoxFrameStyle::Framed, GroupBoxFrameStyle::Header, GroupBoxFrameStyle::Flat}) {
        for (GroupBoxTitleAlignment align : {GroupBoxTitleAlignment::Left, GroupBoxTitleAlignment::Center, GroupBoxTitleAlignment::Right}) {
            const std::string which = " (frame style " + std::to_string(static_cast<int>(frame)) + ", alignment "
                                      + std::to_string(static_cast<int>(align)) + ")";
            const auto styled = [&](UltraCanvasGroupBox& box) { box.SetFrameStyle(frame); box.SetTitleAlignment(align); };
            Check(shown(700, styled) == kTitle, "a title that fits is whole" + which);
            const std::string cut = shown(200, styled);
            Check(EndsInEllipsis(cut) && cut.compare(0, 8, kTitle, 0, 8) == 0, "a long one is its start and an ellipsis" + which);
            Check(shownWidth <= 200 - 8, "... inside the frame" + which);
            Check(shownWidth > 200 * 0.7f, "... and uses the room there is" + which);
        }
    }

    // The buttons at the right take their room from it.
    const auto plain  = shown(200, [](UltraCanvasGroupBox&) {});
    const float plainWidth = shownWidth;
    const auto closed = shown(200, [](UltraCanvasGroupBox& box) { box.SetCloseButton(true); });
    Check(EndsInEllipsis(closed) && shownWidth < plainWidth - 8, "it ends before the close button");
    shown(200, [](UltraCanvasGroupBox& box) { box.SetHelpText("Help"); });
    Check(shownWidth < plainWidth - 8, "... before the info icon");
    shown(200, [](UltraCanvasGroupBox& box) { box.EnableActivatorSwitch(); });
    Check(shownWidth < plainWidth - 8, "... before a switch");
    shown(200, [](UltraCanvasGroupBox& box) { box.SetHeaderChip("8"); });
    Check(shownWidth < plainWidth - 8, "... before the chip");
    shown(200, [](UltraCanvasGroupBox& box) { box.SetMoreButton(true); });
    Check(shownWidth < plainWidth - 8, "... before the \"more\" button");

    // A box that grows shows all of it again; one with no room draws nothing wrong.
    auto box = std::make_shared<UltraCanvasGroupBox>("box", 0, 0, 200, 70, kTitle);
    for (const float width : {200.0f, 700.0f, 200.0f, 6.0f}) {
        box->SetBounds(Rect2Df(0, 0, width, 70));
        box->Render(ctx.get(), Rect2Df(0, 0, width, 70));
        if (width == 700.0f) Check(box->GetShownTitle() == kTitle, "a box that grows shows the whole title again");
        else Check(box->GetShownTitle() != kTitle, "a narrow one does not");
    }
    box->SetTitle("");
    box->SetBounds(Rect2Df(0, 0, 200, 70));
    box->Render(ctx.get(), Rect2Df(0, 0, 200, 70));
    Check(box->GetShownTitle().empty(), "no title, nothing shown");

    std::printf("GroupBoxTitleTest: %d checks, %d failed\n", testCount, failCount);
    return failCount == 0 ? 0 : 1;
}
