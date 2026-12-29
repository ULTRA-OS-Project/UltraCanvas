// Tests/CollapsiblePanelTest.cpp
// UltraCanvasCollapsiblePanel's switches take effect: folded and unfolded,
// collapsible or a fixed header, and - what failed - resizable or not.
// SetResizable assigned its parameter to itself, so the top edge of every
// panel stayed a resize grip however it was called; a list of foldable
// sections (UltraPaint's Adjust panel) cannot have one.
//
// Usage: CollapsiblePanelTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "UltraCanvasCollapsiblePanel.h"

#include <cstdio>
#include <string>

using namespace UltraCanvas;

namespace {
int failures = 0;
void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}
} // namespace

int main() {
    auto panel = CreateCollapsiblePanel("panel", "Downloads");
    Check(panel->GetTitle() == "Downloads", "the title is the header's text");
    Check(panel->IsExpanded() && panel->IsCollapsible() && panel->IsResizable(),
          "a new panel is unfolded, collapsible and resizable");

    panel->SetResizable(false);
    Check(!panel->IsResizable(), "SetResizable(false): its top edge is no grip");
    panel->SetResizable(true);
    Check(panel->IsResizable(), "SetResizable(true): it is one again");

    int told = 0;
    bool last = true;
    panel->onExpandedChanged = [&](bool expanded) { ++told; last = expanded; };
    panel->SetExpanded(false);
    Check(!panel->IsExpanded() && told == 1 && !last, "SetExpanded(false) folds it and says so");
    panel->Toggle();
    Check(panel->IsExpanded() && told == 2 && last, "Toggle unfolds it again");

    panel->SetDetail("3 running");
    Check(panel->GetDetail() == "3 running", "the detail text beside the title");
    auto button = panel->AddHeaderButton("panel-clear", "Clear", []() {});
    Check(button && button->GetText() == "Clear" && panel->GetBody() != nullptr, "a header button and the body are there");

    std::printf("%s (%d failed)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures;
}
