// Tests/DropdownFitWidthTest.cpp
// A dropdown with SetFitWidthToItems on is as wide as its widest item needs.
// UltraFiler's toolbar dropdowns had fixed widths sized for the English
// entries, and German "Automatisch abspielen" read "Automatisch al…". The
// width given stays the least the button takes: short entries keep it, a
// long one widens the button, adding or removing items moves it, and
// turning the switch off returns to the width given. In a row too narrow for
// it a button that may shrink ends its text in "…", and stops at the least
// width it is given.
//
// Usage: DropdownFitWidthTest
// Exit code is the number of failed checks.
// Version: 1.2.0 - a button narrower than its text
// Version: 1.1.0 - an item's picture from memory in a wide box (DropdownItem::picture, iconWidth)
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasDropdown.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasRenderContext.h"
#include "CSSLayout/CSSLayout.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvas::CSSLayout;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

// A dropdown that measures its items against its own offscreen context, as
// one on a window measures against the window's.
class MeasuredDropdown : public UltraCanvasDropdown {
public:
    MeasuredDropdown(const std::string& id, float w, float h)
        : UltraCanvasDropdown(id, 0, 0, w, h) {
        renderContext = CreateRenderContext(Size2Di(16, 16), nullptr);
    }
    // The width one text needs on the button, as RenderButton lays it out.
    float NeededFor(const std::string& text) {
        IRenderContext* rc = GetRenderContext();
        rc->PushState();
        rc->SetFontFace(GetStyle().fontFamily, FontWeight::Normal, FontSlant::Normal);
        rc->SetFontSize(GetStyle().fontSize);
        const float w = static_cast<float>(rc->GetTextLineDimensions(text).width);
        rc->PopState();
        return GetStyle().paddingLeft + w + GetStyle().arrowSize * 2 + 2;
    }
};

void LayOut(const std::shared_ptr<Element>& root, float w, float h) {
    LayoutContext ctx;
    ctx.viewportWidth = w;
    ctx.viewportHeight = h;
    MeasureConstraints mc{ { ConstraintMode::Exact, w }, { ConstraintMode::Exact, h } };
    root->Measure(mc, ctx);
    root->Arrange(Rect2Df{ 0, 0, w, h }, ctx);
}

// A toolbar-like row: the dropdown, then a fixed box after it.
struct Row {
    std::shared_ptr<Element> row = std::make_shared<Element>();
    std::shared_ptr<MeasuredDropdown> dropdown;
    std::shared_ptr<Element> after = std::make_shared<Element>();

    explicit Row(float declaredWidth) {
        row->box.boxSizing = BoxSizing::BorderBox;
        row->layout.SetFlexDirection(FlexDirection::Row);
        dropdown = std::make_shared<MeasuredDropdown>("dd", declaredWidth, 26);
        dropdown->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        after->size.width = Dimension::Px(30);
        after->size.height = Dimension::Px(26);
        after->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->AddChild(dropdown);
        row->AddChild(after);
    }
    void LayOut(float width = 1000) { ::LayOut(row, width, 40); }
};

const char* kLong = "Automatisch abspielen mit Ton";

// The button's pixels, with `text` chosen.
std::vector<uint32_t> Drawn(MeasuredDropdown& dropdown, const std::string& text) {
    dropdown.ClearItems();
    dropdown.AddItem(text);
    dropdown.SetSelectedIndex(0, false);
    const int w = static_cast<int>(dropdown.GetWidth());
    std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(w, 26), nullptr);
    ctx->Clear(Color(255, 255, 255, 255));
    dropdown.Render(ctx.get(), Rect2Df(0, 0, static_cast<float>(w), 26));
    std::vector<uint32_t> pixels;
    UCPixmap shot;
    if (!shot.Init(w, 26)) return pixels;
    ctx->FlushToSurface(shot.GetSurface(), Point2Dd(0, 0));
    shot.MarkDirty();
    for (int y = 0; y < 26; ++y)
        for (int x = 0; x < w; ++x) pixels.push_back(shot.GetPixel(x, y));
    return pixels;
}

} // namespace

int main() {
    UCImage::InitializeImageSubsysterm("DropdownFitWidthTest");
    std::printf("=== Dropdown width from its items ===\n");

    std::printf("\n-- off (the default): the width given --\n");
    {
        Row r(104);
        r.dropdown->AddItem(kLong);
        r.LayOut();
        Check(!r.dropdown->GetFitWidthToItems(), "off by default");
        Check(r.dropdown->GetWidth() == 104.f, "a long item does not widen it");
    }

    std::printf("\n-- on: a long item widens the button --\n");
    {
        Row r(104);
        r.dropdown->AddItem("Autoplay");
        r.dropdown->AddItem(kLong);
        r.dropdown->SetSelectedIndex(0, false);
        r.dropdown->SetFitWidthToItems(true);
        r.LayOut();
        const float need = r.dropdown->NeededFor(kLong);
        std::printf("  (the long item needs %.1f px, the button given 104)\n", need);
        Check(need > 104.f, "the long item needs more than the 104 px given");
        Check(r.dropdown->GetWidth() >= need - 0.5f, "the button is as wide as the long item needs");
        Check(r.dropdown->GetWidth() <= need + 4.f, "and not much wider");
        Check(r.after->finalBounds.x >= r.dropdown->GetX() + r.dropdown->GetWidth() - 0.5f,
              "the next control moves along rather than being overlapped");

        r.dropdown->RemoveItem(1);
        r.LayOut();
        Check(r.dropdown->GetWidth() == 104.f, "removing it returns to the 104 px given");

        r.dropdown->AddItem(kLong);
        r.LayOut();
        Check(r.dropdown->GetWidth() >= need - 0.5f, "adding it again widens it again");

        r.dropdown->SetFitWidthToItems(false);
        r.LayOut();
        Check(r.dropdown->GetWidth() == 104.f, "turning it off returns to the width given");
    }

    std::printf("\n-- on, with short items: the width given is the least --\n");
    {
        Row r(150);
        r.dropdown->AddItem("A");
        r.dropdown->AddItem("B");
        r.dropdown->SetFitWidthToItems(true);
        r.LayOut();
        Check(r.dropdown->GetWidth() == 150.f, "150 px for one-letter items stays 150 px");
    }

    std::printf("\n-- on: a larger font widens it --\n");
    {
        Row r(60);
        r.dropdown->AddItem("Date modified");
        r.dropdown->SetFitWidthToItems(true);
        r.LayOut();
        const float small = r.dropdown->GetWidth();
        DropdownStyle s = r.dropdown->GetStyle();
        s.fontSize *= 2;
        r.dropdown->SetStyle(s);
        r.LayOut();
        std::printf("  (%.1f px at the first font, %.1f px at twice its size)\n", small, r.dropdown->GetWidth());
        Check(r.dropdown->GetWidth() > small + 10.f, "twice the font size widens the button");
    }

    std::printf("\n-- in a row too narrow for it --\n");
    {
        Row r(104);
        r.dropdown->AddItem(kLong);
        r.dropdown->SetSelectedIndex(0, false);
        r.dropdown->SetFitWidthToItems(true);
        r.dropdown->layoutItem.SetFlexShrink(1);
        BoxConstraints least;
        least.minWidth = Dimension::Px(84);
        r.dropdown->boxConstraints = least;
        r.LayOut();
        Check(r.dropdown->GetWidth() >= r.dropdown->NeededFor(kLong) - 0.5f, "with room it is as wide as its text");
        r.LayOut(150);
        Check(r.dropdown->GetWidth() == 120.f, "150 px less the 30 of the next control leave it 120");
        r.LayOut(60);
        Check(r.dropdown->GetWidth() == 84.f, "and it stops at the least width given");

        r.LayOut(150);
        const std::vector<uint32_t> narrow = Drawn(*r.dropdown, kLong);
        std::string readsAs;
        for (size_t n = std::string(kLong).size() - 1; n > 0 && readsAs.empty(); --n) {
            const std::string cut = std::string(kLong).substr(0, n) + "\xE2\x80\xA6";
            if (Drawn(*r.dropdown, cut) == narrow) readsAs = cut;
        }
        std::printf("  (it reads \"%s\")\n", readsAs.c_str());
        Check(!narrow.empty() && !readsAs.empty(), "the text it has no room for ends in an ellipsis");
    }

    std::printf("\n-- a picture from memory, in a wide box --\n");
    {
        // 112 x 32 pixels of red: a sample twice as fine as the 56 x 16 box
        // it is shown in.
        std::vector<uint8_t> red(112 * 32 * 4);
        for (size_t k = 0; k < red.size(); k += 4) { red[k] = 220; red[k + 1] = 30; red[k + 2] = 30; red[k + 3] = 255; }
        auto picture = UCImage::FromRgba(red.data(), 112, 32);
        Check(picture != nullptr, "a picture made from pixels");

        Row r(40);
        DropdownStyle s = r.dropdown->GetStyle();
        s.iconWidth = 56;
        s.buttonShowsText = false;
        s.listShowsText = false;
        r.dropdown->SetStyle(s);
        DropdownItem plain("Solid");
        DropdownItem pictured("Dashed");
        pictured.picture = picture;
        Check(!plain.HasIcon() && pictured.HasIcon(), "an item with a picture has an icon, one without neither has");
        r.dropdown->AddItem(pictured);
        r.dropdown->AddItem(plain);
        r.dropdown->SetSelectedIndex(0, false);
        r.dropdown->SetFitWidthToItems(true);
        r.LayOut();
        const DropdownStyle& st = r.dropdown->GetStyle();
        const float need = 56 + st.paddingLeft + st.arrowSize * 2 + 2;
        Check(r.dropdown->GetWidth() >= need - 0.5f && r.dropdown->GetWidth() <= need + 4.f,
              "the button is as wide as the picture's box, its text left out");

        // Drawn: the picture's red in its box on the button, not a 16 px square of it.
        std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(120, 30), nullptr);
        ctx->Clear(Color(255, 255, 255, 255));
        r.dropdown->Render(ctx.get(), Rect2Df(0, 0, 120, 30));
        UCPixmap shot;
        if (shot.Init(120, 30)) {
            ctx->FlushToSurface(shot.GetSurface(), Point2Dd(0, 0));
            shot.MarkDirty();
            auto isRed = [&shot](int x, int y) {
                const uint32_t p = shot.GetPixel(x, y);
                return ((p >> 16) & 0xFF) > 180 && ((p >> 8) & 0xFF) < 90 && (p & 0xFF) < 90;
            };
            const int left = static_cast<int>((r.dropdown->GetWidth() - (st.arrowSize * 2 + 2) - 56) / 2);
            Check(isRed(left + 4, 13) && isRed(left + 51, 13), "the picture fills its 56 px box on the button");
            Check(!isRed(left + 28, 2), "and is 16 px high in it");
        }

        // As a mask it is the text colour's, not its own.
        r.dropdown->SetIconsAsMask(true);
        ctx->Clear(Color(255, 255, 255, 255));
        r.dropdown->Render(ctx.get(), Rect2Df(0, 0, 120, 30));
        if (shot.Init(120, 30)) {
            ctx->FlushToSurface(shot.GetSurface(), Point2Dd(0, 0));
            shot.MarkDirty();
            const int left = static_cast<int>((r.dropdown->GetWidth() - (st.arrowSize * 2 + 2) - 56) / 2);
            const uint32_t p = shot.GetPixel(left + 28, 13);
            const Color ink = st.normalTextColor;
            Check(static_cast<int>((p >> 16) & 0xFF) == ink.r && static_cast<int>((p >> 8) & 0xFF) == ink.g &&
                  static_cast<int>(p & 0xFF) == ink.b, "as a mask the picture is drawn in the text colour");
        }
    }

    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}
