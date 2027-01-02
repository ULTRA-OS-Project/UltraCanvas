// Tests/FieldNaturalHeightTest.cpp
// A field given no height is as tall as its text needs. A text input, a
// dropdown, a spinner and a text area built from their identifier alone - as
// the forms in Docs/UltraCanvas/UltraCanvasLayoutExamples.md build them -
// reported no height to the layout and were laid out 0 px tall, so the form
// showed its captions and no fields. Now the single-line ones are one row
// (ThemeRowHeight of their own text), the text area a few lines, in every
// layout; a height that is given, a stretch and a grow still decide.
//
// Usage: FieldNaturalHeightTest
// Exit code is the number of failed checks.
// Author: UltraCanvas Framework

#include "UltraCanvasAutoComplete.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "CSSLayout/CSSLayout.h"

#include <cmath>
#include <cstdio>
#include <functional>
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

void CheckSize(float got, float want, const std::string& what) {
    Check(std::fabs(got - want) < 0.5f,
          what + " (" + std::to_string(got) + ", expected " + std::to_string(want) + ")");
}

void LayOut(Element& root, float w, float h) {
    LayoutContext ctx;
    ctx.viewportWidth = w;
    ctx.viewportHeight = h;
    MeasureConstraints mc{ { ConstraintMode::Exact, w }, { ConstraintMode::Exact, h } };
    root.Measure(mc, ctx);
    root.Arrange(Rect2Df{ 0, 0, w, h }, ctx);
}

struct Kind {
    std::string name;
    std::function<std::shared_ptr<UltraCanvasUIElement>()> make;   // from an identifier alone
    std::function<float(UltraCanvasUIElement&)> natural;           // the height it should have
    std::function<void(UltraCanvasUIElement&, float)> setFontSize;
};

template <typename T>
float RowOf(UltraCanvasUIElement& e) {
    return static_cast<float>(ThemeRowHeight(static_cast<T&>(e).GetStyle().fontStyle.fontSize));
}

template <typename T>
void FontSizeOf(UltraCanvasUIElement& e, float points) { static_cast<T&>(e).SetFontSize(points); }

std::vector<Kind> Kinds() {
    return {
        { "text input", [] { return std::make_shared<UltraCanvasTextInput>("f"); },
          RowOf<UltraCanvasTextInput>, FontSizeOf<UltraCanvasTextInput> },
        { "auto-complete", [] { return std::make_shared<UltraCanvasAutoComplete>("f"); },
          RowOf<UltraCanvasAutoComplete>, FontSizeOf<UltraCanvasTextInput> },
        { "dropdown", [] { return std::make_shared<UltraCanvasDropdown>("f"); },
          [](UltraCanvasUIElement& e) {
              return static_cast<float>(ThemeRowHeight(static_cast<UltraCanvasDropdown&>(e).GetStyle().fontSize));
          }, FontSizeOf<UltraCanvasDropdown> },
        { "spinner", [] { return std::make_shared<UltraCanvasSpinner>("f"); },
          RowOf<UltraCanvasSpinner>, FontSizeOf<UltraCanvasSpinner> },
        { "text area", [] { return std::make_shared<UltraCanvasTextArea>("f"); },
          [](UltraCanvasUIElement& e) {
              const TextAreaStyle& style = static_cast<UltraCanvasTextArea&>(e).GetStyle();
              return static_cast<float>(std::ceil(UltraCanvasTextArea::kRowsWithoutHeight
                         * ThemeLineHeight(style.fontStyle.fontSize) * style.lineHeight)) + 2.f * style.textPadding;
          }, FontSizeOf<UltraCanvasTextArea> },
    };
}

void TestEveryLayout(const Kind& kind) {
    {
        auto column = std::make_shared<UltraCanvasContainer>("column");
        column->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(AlignItems::Stretch);
        auto field = kind.make();
        column->AddChild(field);
        LayOut(*column, 320, 400);
        Check(field->GetHeight() > 15.f, kind.name + ": seen in a column");
        CheckSize(field->GetHeight(), kind.natural(*field), kind.name + ": its natural height in a column");
        CheckSize(field->GetWidth(), 320, kind.name + ": stretched to the column's width");
    }
    {
        auto row = std::make_shared<UltraCanvasContainer>("row");
        row->layout.SetFlexRow().SetFlexAlignItems(AlignItems::Center);
        auto field = kind.make();
        field->layoutItem.SetFlexGrow(1);
        row->AddChild(field);
        LayOut(*row, 320, 200);
        CheckSize(field->GetHeight(), kind.natural(*field), kind.name + ": its natural height in a row");
        CheckSize(field->GetWidth(), 320, kind.name + ": takes the row's free width");
    }
    {
        auto block = std::make_shared<UltraCanvasContainer>("block");
        auto field = kind.make();
        block->AddChild(field);
        LayOut(*block, 320, 400);
        CheckSize(field->GetHeight(), kind.natural(*field), kind.name + ": its natural height in a block");
    }
}

// The size an application states still decides.
void TestStatedSizes(const Kind& kind) {
    auto column = std::make_shared<UltraCanvasContainer>("column");
    column->layout.SetFlexColumn().SetFlexAlignItems(AlignItems::Stretch);
    auto stated = kind.make();
    stated->size.height = Dimension::Px(50);
    auto grows = kind.make();
    grows->layoutItem.SetFlexGrow(1);
    column->AddChild(stated);
    column->AddChild(grows);
    LayOut(*column, 320, 400);
    CheckSize(stated->GetHeight(), 50, kind.name + ": a given height is kept");
    CheckSize(grows->GetHeight(), 350, kind.name + ": a growing one takes the rest");

    // Back to automatic: the row again, not the last height.
    stated->size.height = Dimension::Auto();
    stated->InvalidateLayout();
    LayOut(*column, 320, 400);
    CheckSize(stated->GetHeight(), kind.natural(*stated), kind.name + ": automatic again after a given height");

    // A larger text takes a taller field, without anyone saying so again.
    const float before = stated->GetHeight();
    kind.setFontSize(*stated, 24);
    LayOut(*column, 320, 400);
    Check(stated->GetHeight() > before + 8.f, kind.name + ": grows with its text");
    CheckSize(stated->GetHeight(), kind.natural(*stated), kind.name + ": the larger text's height");
}

// A width alone, in an automatic grid column: the column is that wide. (The
// grid takes a child's published max-content for both axes when it has one,
// so a height published there without a width would close the column.)
void TestWidthAloneInGrid(const Kind& kind) {
    auto grid = std::make_shared<UltraCanvasContainer>("grid");
    grid->layout.SetGrid().SetGridColumns({ GridTrackSize{} });
    auto field = kind.make();
    field->size.width = Dimension::Px(200);
    grid->AddChild(field);
    LayOut(*grid, 400, 300);
    CheckSize(field->GetWidth(), 200, kind.name + ": its width in an automatic grid column");
    CheckSize(field->GetHeight(), kind.natural(*field), kind.name + ": its natural height there");
}

// "A form" in UltraCanvasLayoutExamples.md, both ways it is written there.
void TestTheDocumentedForms() {
    auto form = CreateFormGrid("account-form");
    std::vector<std::shared_ptr<UltraCanvasUIElement>> fields;
    for (const Kind& kind : Kinds()) {
        auto field = kind.make();
        AddFormRow(form, kind.name + "-row", "Caption:", field);
        fields.push_back(field);
    }
    auto page = std::make_shared<UltraCanvasContainer>("page");
    page->AddChild(form);
    LayOut(*page, 480, 600);
    float bottom = -1.f;
    size_t index = 0;
    for (const Kind& kind : Kinds()) {
        const auto& field = fields[index++];
        CheckSize(field->GetHeight(), kind.natural(*field), "the form grid's " + kind.name);
        Check(field->GetWidth() > 200.f, "the form grid's " + kind.name + " fills its column");
        Check(field->GetBounds().y >= bottom, "the form grid's " + kind.name + " lies below the row before it");
        bottom = field->GetBounds().y + field->GetHeight();
    }
    Check(form->GetHeight() >= bottom, "the form is as tall as its rows");

    auto contact = std::make_shared<UltraCanvasContainer>("contact");
    contact->SetPadding(10);
    contact->layout.SetGrid()
                   .SetGridColumns({ GridTrackSize{}, GridTrackSize{ GridTrackSizeKind::Fr, Dimension::Fr(1) } })
                   .SetGridGap(10)
                   .SetGridJustifyItems(JustifyItems::Stretch)
                   .SetGridAlignItems(AlignItems::Center);
    auto byHand = std::make_shared<UltraCanvasTextInput>("ct-field0");
    byHand->layoutItem.SetGridRowColSimplified(0, 1);
    contact->AddChild(byHand);
    LayOut(*contact, 480, 300);
    CheckSize(byHand->GetHeight(), RowOf<UltraCanvasTextInput>(*byHand), "the grid by hand: the text input");
}

void TestFieldsAgree() {
    const float body = static_cast<float>(UltraCanvasTheme::Current().RowHeight());
    CheckSize(static_cast<float>(ThemeRowHeight(UltraCanvasTheme::Current().FontSize(ThemeTextRole::Body))), body,
              "ThemeRowHeight of the body text is RowHeight()");

    // A style with more room round its text than a row gives keeps it.
    auto roomy = std::make_shared<UltraCanvasTextInput>("roomy");
    TextInputStyle style = roomy->GetStyle();
    style.paddingTop = style.paddingBottom = 20;
    roomy->SetStyle(style);
    auto column = std::make_shared<UltraCanvasContainer>("column");
    column->layout.SetFlexColumn();
    column->AddChild(roomy);
    // A dropdown as wide as its items, with no height either.
    auto fitted = std::make_shared<UltraCanvasDropdown>("fitted");
    fitted->AddItem("One");
    fitted->SetFitWidthToItems(true);
    column->AddChild(fitted);
    LayOut(*column, 320, 400);
    Check(roomy->GetHeight() >= 40.f + ThemeLineHeight(style.fontStyle.fontSize),
          "a text input's own larger padding is kept");
    CheckSize(fitted->GetHeight(), static_cast<float>(ThemeRowHeight(fitted->GetStyle().fontSize)),
              "a dropdown fitted to its items");
}

} // namespace

int main() {
    for (const Kind& kind : Kinds()) {
        TestEveryLayout(kind);
        TestStatedSizes(kind);
        TestWidthAloneInGrid(kind);
    }
    TestTheDocumentedForms();
    TestFieldsAgree();
    std::printf("%d failure(s)\n", failures);
    return failures;
}
