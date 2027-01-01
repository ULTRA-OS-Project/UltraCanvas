// Tests/CSSLayoutFormGridTest.cpp
// The two-column form grid every dialog is built from (UltraCanvasFormLayout):
// columns [auto, 1fr], a caption and a control per row, plus rows that span
// both columns (a checkbox, a section heading, a note).
//
// The rule this guards is CSS Grid §12.5: an item whose span crosses a
// flexible track contributes nothing to the base size of the intrinsic tracks
// it also spans. Without it a single wide full-width row drags the `auto`
// caption column out to its own width, and every control in the dialog is
// pushed across the window - which is exactly what the image export dialog
// looked like.
//
// No UI stack: the layout engine is pure geometry, so the leaf stand-ins below
// publish the intrinsic sizes UltraCanvasLabel publishes at runtime without
// needing a render context to measure real text.
//
// Also: the grid asks for its horizontal stretch, as CreateFormGrid does,
// since the engine stretches nothing by default - and a control with a set
// width keeps it.
//
// And: a form in a dialog's column is asked for its height at "at most this
// wide" before it is given its width. It has to count a wrapping note at the
// lines it will have there; counted as one line, the form came out short and
// its last field was cut off or lay under the buttons.
//
// Version: 1.4.0 - a wrapping note's lines in the height of a form measured by its column
// Version: 1.3.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "CSSLayout/CSSLayout.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvas::CSSLayout;

static int g_failures = 0;

static void CheckTrue(bool ok, const char* what) {
    if (!ok) {
        std::printf("  FAIL: %s\n", what);
        ++g_failures;
    } else {
        std::printf("  ok:   %s\n", what);
    }
}

static void CheckNear(float actual, float expected, const char* what, float tol = 0.01f) {
    if (std::fabs(actual - expected) > tol) {
        std::printf("  FAIL: %s = %.2f (expected %.2f)\n", what, actual, expected);
        ++g_failures;
    } else {
        std::printf("  ok:   %s = %.2f\n", what, actual);
    }
}

// A label-like leaf: its max-content width is its text width, and it reports
// that through the intrinsic-sizing protocol the way UltraCanvasLabel does.
struct TextStub : Element {
    float textWidth = 0.0f;
    float textHeight = 20.0f;

    explicit TextStub(float width, float height = 20.0f) : textWidth(width), textHeight(height) {}

    void ComputeIntrinsicSizes(const LayoutContext&) override {
        intrinsic.valid = true;
        intrinsic.maxContentWidth = textWidth;
        intrinsic.minContentWidth = std::min(textWidth, 20.0f);
        intrinsic.maxContentHeight = textHeight;
        intrinsic.minContentHeight = textHeight;
    }

    Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth, const LayoutContext&) override {
        const float w = definiteContentWidth.value_or(textWidth);
        return { w, textHeight };
    }
};

static std::shared_ptr<TextStub> Text(float width, float height = 20.0f) {
    return std::make_shared<TextStub>(width, height);
}

// Text that wraps, as a label with WrapWord: `length` is what it would take on
// one line, and it needs as many 20 px lines as the width it gets asks for.
struct WrappingStub : Element {
    float length = 0.0f;

    explicit WrappingStub(float unwrapped) : length(unwrapped) {}

    void ComputeIntrinsicSizes(const LayoutContext&) override {
        intrinsic.valid = true;
        intrinsic.maxContentWidth = length;
        intrinsic.minContentWidth = 40.0f;
        intrinsic.maxContentHeight = 20.0f;
        intrinsic.minContentHeight = 20.0f;
    }

    Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth, const LayoutContext&) override {
        const float w = definiteContentWidth.value_or(length);
        return { std::min(w, length), 20.0f * std::ceil(length / std::max(1.0f, w)) };
    }
};

static std::shared_ptr<WrappingStub> Note(float length) { return std::make_shared<WrappingStub>(length); }

// Lays a grid out at an exact width, the way a dialog's flex column does.
static void LayOut(const std::shared_ptr<Element>& grid, float width) {
    LayoutContext ctx;
    ctx.viewportWidth = width;
    ctx.viewportHeight = 600.0f;
    MeasureConstraints mc{ { ConstraintMode::Exact, width },
                           { ConstraintMode::AtMost, 600.0f } };
    grid->Measure(mc, ctx);
    grid->Arrange(Rect2Df{ 0, 0, width, grid->measured.measuredHeight }, ctx);
}

// The form grid itself: [auto, 1fr].
static std::shared_ptr<Element> FormGrid(float rowGap, float columnGap) {
    auto grid = std::make_shared<Element>();
    grid->layout.SetGrid();
    GridTrackSize caption;                       // auto
    GridTrackSize control;
    control.kind = GridTrackSizeKind::Fr;
    control.value = Dimension::Fr(1);
    grid->layout.SetGridColumns({caption, control});
    grid->layout.SetGridGap(rowGap, columnGap);
    grid->layout.SetGridJustifyItems(JustifyItems::Stretch);   // as CreateFormGrid
    return grid;
}

// A control stand-in: a definite box, the way a text input or a dropdown
// built with an explicit control height reaches the layout.
static std::shared_ptr<Element> Box(float width, float height) {
    auto box = std::make_shared<Element>();
    if (width  > 0) box->size.width  = Dimension::Px(width);
    if (height > 0) box->size.height = Dimension::Px(height);
    return box;
}

// Lays a dialog's flex column out at an exact size - the case that matters is
// the one where that height is less than the column's children need.
static void LayOutBox(const std::shared_ptr<Element>& element, float width, float height) {
    LayoutContext ctx;
    ctx.viewportWidth = width;
    ctx.viewportHeight = height;
    MeasureConstraints mc{ { ConstraintMode::Exact, width },
                           { ConstraintMode::Exact, height } };
    element->Measure(mc, ctx);
    element->Arrange(Rect2Df{ 0, 0, width, height }, ctx);
}

static void SpanBothColumns(const std::shared_ptr<Element>& element) {
    GridLine autoStart;
    GridLine spanTwo;
    spanTwo.type = GridLineKind::Span;
    spanTwo.index = 2;
    element->layoutItem.SetGridColumn(autoStart, spanTwo);
}

int main() {
    std::printf("=== CSSLayout form grid ===\n");

    constexpr float kGridWidth = 500.0f;
    constexpr float kColumnGap = 10.0f;

    // ----- captions and controls -----
    auto grid = FormGrid(8.0f, kColumnGap);

    auto shortCaption = Text(50.0f);     // "Size:"
    auto shortControl = Text(120.0f);
    auto longCaption  = Text(96.0f);     // "Transparency:" — the widest caption
    auto longControl  = Text(120.0f);
    grid->AddChild(shortCaption);
    grid->AddChild(shortControl);
    grid->AddChild(longCaption);
    grid->AddChild(longControl);

    // A full-width note far wider than any caption — the case that used to
    // wreck the layout.
    auto note = Text(420.0f);
    SpanBothColumns(note);
    grid->AddChild(note);

    LayOut(grid, kGridWidth);

    CheckNear(shortCaption->finalBounds.width, 96.0f,
              "caption column is as wide as the widest caption");
    CheckNear(longCaption->finalBounds.width, 96.0f,
              "both captions get that same column width");
    CheckNear(shortControl->finalBounds.x, 96.0f + kColumnGap,
              "control starts where the caption column ends");
    CheckNear(longControl->finalBounds.x, shortControl->finalBounds.x,
              "every control starts at the same x");
    CheckNear(shortControl->finalBounds.width, kGridWidth - 96.0f - kColumnGap,
              "the control column takes the rest of the row");
    CheckNear(note->finalBounds.width, kGridWidth,
              "a spanning row covers both columns");
    CheckNear(note->finalBounds.x, 0.0f, "a spanning row starts at the grid's left edge");

    // ----- a control with a set width keeps it -----
    auto sizedGrid = FormGrid(8.0f, kColumnGap);
    auto sizedCaption = Text(50.0f);
    auto sizedControl = Box(150.0f, 28.0f);
    sizedGrid->AddChild(sizedCaption);
    sizedGrid->AddChild(sizedControl);
    LayOut(sizedGrid, kGridWidth);
    CheckNear(sizedControl->finalBounds.width, 150.0f, "a control with a set width keeps it");
    CheckNear(sizedControl->finalBounds.x, 50.0f + kColumnGap, "at the start of its column");

    // ----- a hidden row leaves the grid entirely -----
    auto hiddenGrid = FormGrid(8.0f, kColumnGap);
    auto visibleCaption = Text(50.0f);
    auto visibleControl = Text(120.0f);
    auto hiddenCaption = Text(300.0f);    // would dominate the column if counted
    auto hiddenControl = Text(120.0f);
    hiddenGrid->AddChild(visibleCaption);
    hiddenGrid->AddChild(visibleControl);
    hiddenGrid->AddChild(hiddenCaption);
    hiddenGrid->AddChild(hiddenControl);
    hiddenCaption->layout.Hide();
    hiddenControl->layout.Hide();
    LayOut(hiddenGrid, kGridWidth);

    CheckNear(visibleCaption->finalBounds.width, 50.0f,
              "a hidden row does not size the caption column");
    CheckNear(visibleControl->finalBounds.x, 50.0f + kColumnGap,
              "nor push the controls across");

    // ----- no flexible track: a spanning item may still grow the columns -----
    // (The §12.5 exemption is about flexible tracks; a grid of two auto
    // columns still distributes a wide spanning item over them.)
    auto autoGrid = std::make_shared<Element>();
    autoGrid->layout.SetGrid();
    GridTrackSize autoColumn;
    autoGrid->layout.SetGridColumns({autoColumn, autoColumn});
    autoGrid->layout.SetGridGap(0.0f, 0.0f);
    autoGrid->layout.SetGridJustifyItems(JustifyItems::Stretch);   // read the columns off the items
    auto a = Text(40.0f);
    auto b = Text(40.0f);
    auto wide = Text(400.0f);
    autoGrid->AddChild(a);
    autoGrid->AddChild(b);
    SpanBothColumns(wide);
    autoGrid->AddChild(wide);
    LayOut(autoGrid, kGridWidth);
    CheckNear(a->finalBounds.width, 200.0f,
              "with no fr track the spanning item shares itself over the auto columns");

    // ----- hidden rows and a spanning row in the same grid -----
    // UltraSocial's account wizard: the network dropdown, a wide hint under it,
    // then four fields of which the chosen network uses only some. The rest are
    // hidden, and what must not happen is a hole where they were or the wide
    // hint losing a column because auto-placement re-flowed around them.
    auto wizard = FormGrid(8.0f, kColumnGap);
    auto networkCaption = Text(60.0f);          // "Network"
    auto networkControl = Text(120.0f);
    auto wideHint       = Text(430.0f);
    auto usedCaption    = Text(80.0f);          // "Instance"
    auto usedControl    = Text(120.0f);
    auto unusedCaption  = Text(300.0f);         // would dominate the column
    auto unusedControl  = Text(120.0f);
    auto lastCaption    = Text(70.0f);
    auto lastControl    = Text(120.0f);
    wizard->AddChild(networkCaption);
    wizard->AddChild(networkControl);
    SpanBothColumns(wideHint);
    wizard->AddChild(wideHint);
    wizard->AddChild(usedCaption);
    wizard->AddChild(usedControl);
    wizard->AddChild(unusedCaption);
    wizard->AddChild(unusedControl);
    wizard->AddChild(lastCaption);
    wizard->AddChild(lastControl);
    unusedCaption->layout.Hide();
    unusedControl->layout.Hide();
    LayOut(wizard, kGridWidth);

    CheckNear(wideHint->finalBounds.width, kGridWidth,
              "the spanning hint still covers both columns beside hidden rows");
    CheckNear(usedCaption->finalBounds.width, 80.0f,
              "the caption column ignores the hidden row's wider caption");
    // Rows are 20 high with an 8 px gap: network 0, hint 28, first field 56,
    // and the last field at 84 only because the hidden row left no track.
    CheckNear(wideHint->finalBounds.y, 28.0f, "the hint sits in the second row");
    CheckNear(usedCaption->finalBounds.y, 56.0f, "the first field follows the hint");
    CheckNear(lastCaption->finalBounds.y, 84.0f,
              "a hidden row leaves no empty track behind it");
    CheckNear(lastCaption->finalBounds.x, 0.0f,
              "and the row after it still starts in the caption column");

    // ----- a dialog too short for its form does not squeeze the rows -----
    // What this guards, from UltraCloud's add-account dialog: the form was a
    // flex container per field, and the dialog's column was two pixels short
    // of the rows it held. Every row was shrunk below the 32 px control inside
    // it, so every row raised a vertical scrollbar; that narrowed the viewport
    // enough to raise a horizontal one as well, and the pair was painted
    // straight across the caption and the field. A form grid is flex-shrink: 0
    // (CreateFormGrid), so its rows keep their own height and the dialog is
    // what has to be tall enough.
    constexpr float kControlHeight = 32.0f;
    constexpr float kShortDialog   = 280.0f;   // 7 rows + buttons need 318

    auto dialog = std::make_shared<Element>();
    dialog->layout.SetFlexColumn().SetFlexGap(10.0f);

    auto tightForm = FormGrid(8.0f, kColumnGap);
    tightForm->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    std::vector<std::shared_ptr<Element>> fields;
    for (int i = 0; i < 7; ++i) {
        tightForm->AddChild(Text(70.0f));
        auto field = Box(0.0f, kControlHeight);
        fields.push_back(field);
        tightForm->AddChild(field);
    }
    dialog->AddChild(tightForm);
    auto buttonRow = Box(0.0f, 36.0f);
    buttonRow->layoutItem.SetFlexShrink(0);
    dialog->AddChild(buttonRow);

    LayOutBox(dialog, kGridWidth, kShortDialog);

    bool everyFieldKeptItsHeight = true;
    for (const auto& field : fields)
        if (std::fabs(field->finalBounds.height - kControlHeight) > 0.01f)
            everyFieldKeptItsHeight = false;
    CheckTrue(everyFieldKeptItsHeight,
              "a dialog shorter than its form leaves every row at its own height");

    // The shape it replaced, for the contrast: a flex row per field, shrinking
    // with the column until it is shorter than the control it contains.
    auto oldDialog = std::make_shared<Element>();
    oldDialog->layout.SetFlexColumn().SetFlexGap(10.0f);
    std::vector<std::shared_ptr<Element>> oldRows;
    for (int i = 0; i < 7; ++i) {
        auto row = Box(0.0f, kControlHeight);
        row->layout.SetFlexRow().SetFlexGap(8.0f);
        row->AddChild(Text(70.0f));
        row->AddChild(Box(0.0f, kControlHeight));
        oldRows.push_back(row);
        oldDialog->AddChild(row);
    }
    oldDialog->AddChild(Box(0.0f, 36.0f));
    LayOutBox(oldDialog, kGridWidth, kShortDialog);

    bool someRowWasSqueezed = false;
    for (const auto& row : oldRows)
        if (row->finalBounds.height < kControlHeight - 0.01f) someRowWasSqueezed = true;
    CheckTrue(someRowWasSqueezed,
              "a flex row per field is squeezed below the control inside it");

    // ----- a note of several lines, in a form in a dialog's column -----
    // The column asks the form for its height before it gives it its width.
    // Rows: field 32, note over both columns 1200 / 500 = 3 lines, field 32,
    // caption beside a note of its own 1200 / (500 - 60 - 10) = 3 lines,
    // field 32, with 8 px between them.
    auto noteDialog = std::make_shared<Element>();
    noteDialog->layout.SetFlexColumn().SetFlexGap(10.0f).SetFlexAlignItems(AlignItems::Stretch);
    auto noteForm = FormGrid(8.0f, kColumnGap);
    noteForm->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    auto addField = [&]() {
        noteForm->AddChild(Text(60.0f));
        auto field = Box(0.0f, kControlHeight);
        noteForm->AddChild(field);
        return field;
    };
    addField();
    auto wideNote = Note(1200.0f);
    SpanBothColumns(wideNote);
    noteForm->AddChild(wideNote);
    auto afterNote = addField();
    noteForm->AddChild(Text(60.0f));
    auto besideNote = Note(1200.0f);
    noteForm->AddChild(besideNote);
    auto lastField = addField();
    noteDialog->AddChild(noteForm);
    auto noteButtons = Box(0.0f, 36.0f);
    noteButtons->layoutItem.SetFlexShrink(0);
    noteDialog->AddChild(noteButtons);
    LayOutBox(noteDialog, kGridWidth, 600.0f);

    CheckNear(wideNote->finalBounds.height, 60.0f, "the note over both columns has its three lines");
    CheckNear(afterNote->finalBounds.y, 32.0f + 8.0f + 60.0f + 8.0f, "the field after it stands below them");
    CheckNear(besideNote->finalBounds.height, 60.0f, "a note in the control column has its three lines");
    CheckNear(noteForm->finalBounds.height, 3 * 32.0f + 2 * 60.0f + 4 * 8.0f, "the form is as tall as its rows");
    CheckTrue(lastField->finalBounds.y + lastField->finalBounds.height <= noteForm->finalBounds.height + 0.01f,
              "its last field is in it");
    CheckNear(noteButtons->finalBounds.y, noteForm->finalBounds.height + 10.0f, "and the buttons stand under it");

    // The same in a plain block of the column, as a section of a dialog is.
    auto sectionDialog = std::make_shared<Element>();
    sectionDialog->layout.SetFlexColumn().SetFlexAlignItems(AlignItems::Stretch);
    auto section = std::make_shared<Element>();
    section->layoutItem.SetFlexShrink(0);
    auto sectionForm = FormGrid(8.0f, kColumnGap);
    auto sectionNote = Note(1200.0f);
    SpanBothColumns(sectionNote);
    sectionForm->AddChild(sectionNote);
    section->AddChild(sectionForm);
    sectionDialog->AddChild(section);
    LayOutBox(sectionDialog, kGridWidth, 600.0f);
    CheckNear(section->finalBounds.height, 60.0f, "a section is as tall as the form's wrapped note");

    // ----- cards in equal columns -----
    // 300 long in a third of 500 less the gaps, 160: two lines.
    auto cardsColumn = std::make_shared<Element>();
    cardsColumn->layout.SetFlexColumn().SetFlexAlignItems(AlignItems::Stretch);
    auto cards = std::make_shared<Element>();
    cards->layout.SetGrid();
    GridTrackSize share;
    share.kind = GridTrackSizeKind::Fr;
    share.value = Dimension::Fr(1);
    cards->layout.SetGridColumns({share, share, share});
    cards->layout.SetGridGap(8.0f, 10.0f);
    cards->layout.SetGridJustifyItems(JustifyItems::Stretch);
    cards->layoutItem.SetFlexShrink(0);
    for (int i = 0; i < 6; ++i) cards->AddChild(Note(300.0f));
    cardsColumn->AddChild(cards);
    LayOutBox(cardsColumn, kGridWidth, 600.0f);
    CheckNear(cards->finalBounds.height, 2 * 40.0f + 8.0f, "cards in equal columns count the lines at a column's width");

    // ----- with no width at all, nothing is wrapped -----
    auto freeForm = FormGrid(8.0f, kColumnGap);
    auto freeNote = Note(1200.0f);
    SpanBothColumns(freeNote);
    freeForm->AddChild(freeNote);
    freeForm->Measure({ { ConstraintMode::Unbounded, INFINITY }, { ConstraintMode::Unbounded, INFINITY } }, LayoutContext{});
    CheckNear(freeForm->measured.measuredHeight, 20.0f, "a form asked with no width at all takes the note as one line");

    std::printf(g_failures == 0 ? "=== PASSED ===\n" : "=== FAILED ===\n");
    return g_failures == 0 ? 0 : 1;
}
