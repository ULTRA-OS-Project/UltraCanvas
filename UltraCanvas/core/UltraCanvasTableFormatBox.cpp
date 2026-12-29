// core/UltraCanvasTableFormatBox.cpp
// The table tools of a word processor in one box (UltraCanvasTableFormatBox.h).
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
#include "UltraCanvasTableFormatBox.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>

namespace UltraCanvas {

    namespace {
        constexpr float kRowHeight = 24.0f;
        constexpr float kDesignHeight = 34.0f;
        constexpr int kDesignsInRow = 4;
        constexpr float kDesignGap = 2.0f;
        constexpr float kGap = 6.0f;
        constexpr float kPopupPadding = 10.0f;
        constexpr RichBorderStyle kStyles[] = {RichBorderStyle::Solid, RichBorderStyle::Dashed, RichBorderStyle::Dotted,
                                               RichBorderStyle::Double};
        constexpr RichTableScope kScopes[] = {RichTableScope::Cells, RichTableScope::Row, RichTableScope::Column,
                                              RichTableScope::Table};

        std::vector<Color> LinePalette() {
            return {Color(0, 0, 0),       Color(89, 89, 89),    Color(166, 166, 166), Color(255, 255, 255),
                    Color(192, 0, 0),     Color(237, 125, 49),  Color(255, 192, 0),   Color(112, 173, 71),
                    Color(68, 114, 196),  Color(0, 176, 240),   Color(112, 48, 160)};
        }

        // Fills text stays readable on, and a few strong ones for a header.
        std::vector<Color> BackgroundPalette() {
            return {Color(242, 242, 242), Color(231, 230, 230), Color(217, 226, 243), Color(226, 239, 217),
                    Color(255, 242, 204), Color(251, 228, 213), Color(248, 215, 218), Color(228, 223, 236),
                    Color(255, 255, 0),   Color(142, 170, 219), Color(68, 84, 106)};
        }

        std::string LineIcon(const std::string& name) {
            return GetResourcesDir() + "media/icons/table/borders-" + name + ".svg";
        }

        // A design as a button: a table of four rows drawn with the design's
        // lines and fills, on paper.
        class TableDesignButton : public UltraCanvasButton {
        public:
            TableDesignButton(const std::string& identifier, const RichTableDesign& shown)
                    : UltraCanvasButton(identifier, 0, 0, 0, kDesignHeight, std::string()), design(shown) {}

            void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override {
                UltraCanvasButton::Render(ctx, dirtyRect);
                constexpr int kRows = 4, kColumns = 3;
                const Rect2Dd paper(4.0, 4.0, GetWidth() - 8.0, GetHeight() - 8.0);
                if (paper.width < 12.0 || paper.height < 12.0) return;
                ctx->PushState();
                if (IsDisabled()) ctx->SetAlpha(0.45f);
                ctx->DrawFilledRectangle(paper, Color(255, 255, 255), 0.0f, Colors::Transparent, 2.0f);
                const double left = std::floor(paper.x + 4.0), top = std::floor(paper.y + 3.0);
                const double cellW = std::floor((paper.width - 8.0) / kColumns), cellH = std::floor((paper.height - 6.0) / kRows);
                const double right = left + cellW * kColumns;
                for (int r = 0; r < kRows; ++r) {
                    const bool header = design.headerRow && r == 0;
                    const int body = design.headerRow ? r - 1 : r;
                    const std::string& fill = header ? design.headerFill : design.bandFill;
                    if (fill.empty() || (!header && body % 2 != 0)) continue;
                    ctx->DrawFilledRectangle(Rect2Dd(left, top + r * cellH, right - left, cellH), ParseColor(fill), 0.0f,
                                             Colors::Transparent);
                }
                auto draw = [ctx](const RichBorder& border, const Point2Dd& from, const Point2Dd& to) {
                    const bool drawn = border.IsVisible();
                    // On the pixels' centres; an invisible line as a hint.
                    ctx->SetStrokeWidth(border.widthPt >= 1.5f ? 2.0f : 1.0f);
                    const double at = border.widthPt >= 1.5f ? 0.0 : 0.5;
                    const Color color = !drawn ? Color(0, 0, 0, 28)
                                      : border.color.empty() ? Color(70, 70, 70) : ParseColor(border.color);
                    if (from.y == to.y) ctx->DrawLine(Point2Dd(from.x, from.y + at), Point2Dd(to.x + 1.0, to.y + at), color);
                    else ctx->DrawLine(Point2Dd(from.x + at, from.y), Point2Dd(to.x + at, to.y), color);
                };
                for (int c = 0; c <= kColumns; ++c) {
                    const double x = left + c * cellW;
                    draw(c == 0 || c == kColumns ? design.outerSides : design.columns, Point2Dd(x, top), Point2Dd(x, top + kRows * cellH));
                }
                for (int r = 0; r <= kRows; ++r) {
                    const RichBorder& line = r == 0 ? design.outerTop : r == kRows ? design.outerBottom
                                           : r == 1 && design.headerRow && design.underHeader.IsVisible() ? design.underHeader : design.rows;
                    draw(line, Point2Dd(left, top + r * cellH), Point2Dd(right, top + r * cellH));
                }
                ctx->PopState();
            }

        private:
            RichTableDesign design;
        };

        std::shared_ptr<UltraCanvasContainer> PlainColumn(const std::string& identifier, float gap) {
            auto column = std::make_shared<UltraCanvasContainer>(identifier, 0, 0, 0, 0);
            column->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            column->layoutItem.SetFlexShrink(0);
            column->SetBackgroundColor(Colors::Transparent);
            DisableScrollbars(column);
            return column;
        }
    }

    // ===== CONSTRUCTION =====

    UltraCanvasTableFormatBox::UltraCanvasTableFormatBox(const std::string& identifier, float width)
            : UltraCanvasContainer(identifier, 0, 0, std::max(0.0f, width), 0), line(UCRichDocumentEditor::DefaultTableLine()),
              designs(RichTableDesigns()) {
        layout.SetFlexColumn().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        layoutItem.SetFlexShrink(0);
        ContainerStyle plain = GetContainerStyle();
        plain.autoShowScrollbars = false;
        plain.autoShowHorizontalScrollbar = false;
        SetContainerStyle(plain);
        SetAccessibleName(Tr("Table design and borders"));
        Build();
        DressAsPopup(false);
        Sync();
    }

    std::shared_ptr<UltraCanvasTableFormatBox> CreateTableFormatBox(const std::string& identifier,
                                                                    const std::shared_ptr<UltraCanvasRichTextEdit>& editor) {
        auto box = std::make_shared<UltraCanvasTableFormatBox>(identifier);
        box->SetEditor(editor);
        return box;
    }

    std::string UltraCanvasTableFormatBox::GetDesignName(const std::string& designId) {
        if (designId == "grid") return Tr("Grid");
        if (designId == "none") return Tr("Invisible lines");
        if (designId == "frame") return Tr("Frame only");
        if (designId == "rows") return Tr("Lines between the rows");
        if (designId == "header") return Tr("Grid with a header row");
        if (designId == "threelines") return Tr("Three lines");
        if (designId == "bands") return Tr("Shaded rows");
        if (designId == "blue") return Tr("Blue grid");
        return designId;
    }

    void UltraCanvasTableFormatBox::Build() {
        const std::string id = GetIdentifier();

        // The whole table's look.
        designRow = std::make_shared<UltraCanvasContainer>(id + ".designs", 0, 0, 0, 0);
        designRow->layout.SetGrid();
        CSSLayout::GridTrackSize equal;
        equal.kind = CSSLayout::GridTrackSizeKind::Fr;
        equal.value = CSSLayout::Dimension::Fr(1);
        designRow->layout.SetGridColumns(std::vector<CSSLayout::GridTrackSize>(kDesignsInRow, equal));
        designRow->layout.SetGridGap(kDesignGap, kDesignGap);
        designRow->layout.SetGridJustifyItems(CSSLayout::JustifyItems::Stretch);
        designRow->layoutItem.SetFlexShrink(0);
        designRow->SetBackgroundColor(Colors::Transparent);
        DisableScrollbars(designRow);
        AddChild(designRow);
        BuildDesigns();

        headerRow = std::make_shared<UltraCanvasCheckbox>(id + ".header", 0.0f, kRowHeight, Tr("Header row"));
        headerRow->SetTooltip(Tr("The first row is a header row: bold on grey, and again at the top of every page the table runs on to"));
        headerRow->onStateChanged = [this](CheckedState, CheckedState now) {
            if (!syncing) SetHeaderRow(now == CheckedState::Checked);
        };
        AddChild(headerRow);

        // What the rest is for.
        auto choice = PlainColumn(id + ".scope-row", 2.0f);
        choice->AddChild(CreateFormCaption(id + ".scope-caption", Tr("Borders and background")));
        scopeChoice = std::make_shared<UltraCanvasSegmentedControl>(id + ".scope", 0.0f, kRowHeight);
        scopeChoice->SetAccessibleName(Tr("Borders and background"));
        // Four words of any language side by side in a narrow panel.
        SegmentedControlStyle narrow = scopeChoice->GetStyle();
        narrow.paddingHorizontal = 4;
        narrow.minFontSize = 8.0f;
        scopeChoice->SetStyle(narrow);
        scopeChoice->SetFollowTheme(true);
        scopeChoice->SetWidthMode(SegmentWidthMode::FitContent);
        const std::pair<std::string, std::string> scopes[] = {
            {Tr("Cells"), Tr("The selected cells, or the one the caret is in")},
            {Tr("Row"), Tr("The rows of the selected cells")},
            {Tr("Column"), Tr("The columns of the selected cells")},
            {Tr("Table"), Tr("The whole table")}};
        for (const auto& [name, tooltip] : scopes)
            scopeChoice->SetSegmentTooltip(scopeChoice->AddSegment(name), tooltip);
        scopeChoice->SetSelectedIndex(0);
        scopeChoice->onSegmentSelected = [this](int index) {
            if (!syncing && index >= 0 && index < static_cast<int>(std::size(kScopes))) SetScope(kScopes[index]);
        };
        choice->AddChild(scopeChoice);
        AddChild(choice);

        // The lines: the sets and the ones between the cells, then the sides.
        lineButtons = CreateToolButtonRow(id + ".lines");
        sideButtons = CreateToolButtonRow(id + ".sides");
        AddLineButton(*lineButtons, "all", Tr("All borders"), RichTableLines::All());
        AddLineButton(*lineButtons, "outside", Tr("Outside borders"), RichTableLines::Outside());
        AddLineButton(*lineButtons, "inside", Tr("Inside borders"), RichTableLines::Inside());
        {
            ToolRowButton none;
            none.id = id + ".line-none";
            none.iconPath = LineIcon("none");
            none.name = Tr("No borders: invisible lines");
            none.isChecked = [this]() { return hasTable && !state.anyDrawn; };
            none.setChecked = [this](bool) { SetLines(RichTableLines::All(), false); };
            lineButtons->AddButton(none);
        }
        lineButtons->AddGap(6.0f);
        auto addOne = [this](UltraCanvasToolButtonRow& row, const std::string& name, const std::string& label,
                             bool RichTableLines::*side) {
            RichTableLines one;
            one.*side = true;
            AddLineButton(row, name, label, one);
        };
        addOne(*lineButtons, "horizontal", Tr("Lines between the rows"), &RichTableLines::insideHorizontal);
        addOne(*lineButtons, "vertical", Tr("Lines between the columns"), &RichTableLines::insideVertical);
        addOne(*sideButtons, "top", Tr("Top border"), &RichTableLines::top);
        addOne(*sideButtons, "bottom", Tr("Bottom border"), &RichTableLines::bottom);
        addOne(*sideButtons, "left", Tr("Left border"), &RichTableLines::left);
        addOne(*sideButtons, "right", Tr("Right border"), &RichTableLines::right);
        auto lineRows = PlainColumn(id + ".line-rows", 2.0f);
        lineRows->AddChild(lineButtons);
        lineRows->AddChild(sideButtons);
        AddChild(lineRows);

        // How a line is drawn.
        auto drawn = CreateToolValueRows(id + ".line");
        styleChoice = std::make_shared<UltraCanvasDropdown>(id + ".style", 0.0f, kRowHeight);
        for (const std::string& name : {Tr("Solid"), Tr("Dashed"), Tr("Dotted"), Tr("Double")}) styleChoice->AddItem(name);
        styleChoice->SetPlaceholderText("-");
        styleChoice->SetAccessibleName(Tr("Border style"));
        styleChoice->onSelectionChanged = [this](int index, const DropdownItem&) {
            if (!syncing && index >= 0 && index < static_cast<int>(std::size(kStyles))) SetLineStyle(kStyles[index]);
        };
        drawn->AddRow(id + ".style", Tr("Border style"), styleChoice);
        widthValue = CreateDecimalSpinner(id + ".width", 0, 0, 0, kRowHeight, 0.25, 12.0, 0.5, 0.25, 2);
        widthValue->SetSnapToStep(false);
        widthValue->SetSuffix(" " + Tr("pt"));
        widthValue->SetAccessibleName(Tr("Border width"));
        widthValue->onValueChanged = [this](double to) {
            if (!syncing) SetLineWidth(static_cast<float>(to));
        };
        drawn->AddRow(id + ".width", Tr("Border width"), widthValue);
        AddChild(drawn);

        auto swatches = [this, &id](const std::string& name, const std::string& caption, const std::vector<Color>& colors) {
            auto block = PlainColumn(id + "." + name + "-row", 2.0f);
            block->AddChild(CreateFormCaption(id + "." + name + "-caption", caption));
            auto bar = std::make_shared<UltraCanvasColorSwatchBar>(id + "." + name, 0, 0, 0, kRowHeight);
            bar->size.height = CSSLayout::Dimension::Px(kRowHeight);
            bar->SetColors(colors);
            bar->SetAccessibleName(caption);
            block->AddChild(bar);
            AddChild(block);
            return bar;
        };
        lineColors = swatches("colour", Tr("Border colour"), LinePalette());
        lineColors->SetShowAutoEntry(true);
        lineColors->SetTooltip(Tr("The colour of the lines; the first one is automatic: the colour of the text"));
        lineColors->onAutoSelected = [this]() { SetLineColor(std::string()); };
        lineColors->onColorSelected = [this](const Color& color) { SetLineColor(color.ToHexString()); };
        backgrounds = swatches("background", Tr("Cell background"), BackgroundPalette());
        backgrounds->SetShowCheckeredEntry(true);
        backgrounds->SetTooltip(Tr("The background of the cells; the first one is none"));
        backgrounds->onCheckeredSelected = [this]() { SetBackground(std::string()); };
        backgrounds->onColorSelected = [this](const Color& color) { SetBackground(color.ToHexString()); };
    }

    void UltraCanvasTableFormatBox::BuildDesigns() {
        designRow->ClearChildren();
        const int rows = (static_cast<int>(designs.size()) + kDesignsInRow - 1) / kDesignsInRow;
        designRow->size.height = CSSLayout::Dimension::Px(rows > 0 ? rows * (kDesignHeight + kDesignGap) - kDesignGap : 0.0f);
        for (size_t i = 0; i < designs.size(); ++i) {
            const RichTableDesign& design = designs[i];
            auto button = std::make_shared<TableDesignButton>(GetIdentifier() + ".design-" + design.id, design);
            button->SetThemeVariant(ButtonVariant::Ghost);
            button->size.height = CSSLayout::Dimension::Px(kDesignHeight);
            const std::string name = GetDesignName(design.id);
            button->SetTooltip(name);
            button->SetAccessibleName(name);
            button->onClick = [this, i]() { if (i < designs.size()) ApplyDesign(designs[i]); };
            designRow->AddChild(button);
        }
    }

    void UltraCanvasTableFormatBox::AddLineButton(UltraCanvasToolButtonRow& row, const std::string& name,
                                                  const std::string& label, const RichTableLines& lines) {
        ToolRowButton button;
        button.id = GetIdentifier() + ".line-" + name;
        button.iconPath = LineIcon(name);
        button.name = label;
        // Of the lines the button names, those the cells have: one cell has
        // none inside it.
        auto each = [this, lines](bool wantDrawn) {
            const std::pair<bool, std::pair<bool, bool>> sides[] = {
                {lines.top, {state.present.top, state.drawn.top}},
                {lines.bottom, {state.present.bottom, state.drawn.bottom}},
                {lines.left, {state.present.left, state.drawn.left}},
                {lines.right, {state.present.right, state.drawn.right}},
                {lines.insideHorizontal, {state.present.insideHorizontal, state.drawn.insideHorizontal}},
                {lines.insideVertical, {state.present.insideVertical, state.drawn.insideVertical}}};
            bool some = false;
            for (const auto& [named, has] : sides) {
                if (!named || !has.first) continue;
                some = true;
                if (wantDrawn && !has.second) return false;
            }
            return some;
        };
        button.isChecked = [this, each]() { return hasTable && each(true); };
        button.setChecked = [this, lines](bool on) { SetLines(lines, on); };
        button.isEnabled = [this, each]() { return hasTable && each(false); };
        row.AddButton(button);
    }

    // ===== THE TABLE =====

    void UltraCanvasTableFormatBox::SetEditor(const std::shared_ptr<UltraCanvasRichTextEdit>& edit) {
        editor = edit;
        Sync();
    }

    void UltraCanvasTableFormatBox::Sync() {
        syncing = true;
        auto edit = editor.lock();
        RichTableProperties table;
        state = RichCellBorderState();
        hasTable = edit && !edit->IsReadOnly() && edit->GetTableProperties(table) && edit->GetCellBorders(scope, state);
        if (IsDisabled() == hasTable) SetDisabled(!hasTable);
        if (hasTable && state.anyDrawn) line = state.line;

        headerRow->SetChecked(hasTable && table.headerRow);
        for (size_t i = 0; i < std::size(kScopes); ++i)
            if (kScopes[i] == scope && scopeChoice->GetSelectedIndex() != static_cast<int>(i)) scopeChoice->SetSelectedIndex(static_cast<int>(i));
        lineButtons->Sync();
        sideButtons->Sync();

        int styleIndex = -1;
        for (size_t i = 0; i < std::size(kStyles); ++i)
            if (!state.styleMixed && kStyles[i] == line.style) styleIndex = static_cast<int>(i);
        styleChoice->SetSelectedIndex(styleIndex, false);
        // Widths that differ show none, and step from the thinnest.
        const bool blank = state.widthMixed;
        widthValue->SetFormatter(blank ? std::function<std::string(double)>([](double) { return std::string("-"); }) : nullptr);
        widthValue->SetValue(blank ? widthValue->GetMinValue() : static_cast<double>(line.widthPt));
        widthValue->RequestRedraw();
        if (state.colorMixed) lineColors->ClearSelection();
        else if (line.color.empty()) lineColors->SelectAuto(false);
        else lineColors->SelectColor(ParseColor(line.color), false);

        std::string fill;
        if (!hasTable || !edit->GetCellShading(scope, fill)) backgrounds->ClearSelection();
        else if (fill.empty()) backgrounds->SelectCheckered(false);
        else backgrounds->SelectColor(ParseColor(fill), false);
        syncing = false;
    }

    void UltraCanvasTableFormatBox::SetScope(RichTableScope to) {
        if (scope == to) return;
        scope = to;
        Sync();
    }

    void UltraCanvasTableFormatBox::SetDesigns(const std::vector<RichTableDesign>& to) {
        designs = to;
        BuildDesigns();
        InvalidateLayout();
    }

    void UltraCanvasTableFormatBox::SetPalette(const std::vector<Color>& colors) {
        lineColors->SetColors(colors);
        backgrounds->SetColors(colors);
        Sync();
    }

    // ===== CHANGES =====

    bool UltraCanvasTableFormatBox::Changed(bool changed, bool done) {
        // In step also when nothing changed: a toggle pressed for nothing is
        // drawn pressed otherwise.
        Sync();
        if (changed && onChanged) onChanged();
        if (done && !IsOpen())
            if (auto edit = editor.lock()) edit->SetFocus(true);
        return changed;
    }

    bool UltraCanvasTableFormatBox::SetLines(const RichTableLines& lines, bool drawn) {
        auto edit = editor.lock();
        return edit && Changed(edit->SetCellBorders(scope, lines, drawn ? line : RichBorder()));
    }

    bool UltraCanvasTableFormatBox::SetLineWidth(float widthPt) {
        auto edit = editor.lock();
        if (!edit || !(widthPt > 0.0f)) return false;
        line.widthPt = widthPt;
        // The keyboard stays in the value: it is being typed or stepped.
        return Changed(edit->RestyleCellBorders(scope, line, true, false, false), false);
    }

    bool UltraCanvasTableFormatBox::SetLineStyle(RichBorderStyle lineStyle) {
        auto edit = editor.lock();
        if (!edit) return false;
        line.style = lineStyle;
        return Changed(edit->RestyleCellBorders(scope, line, false, true, false));
    }

    bool UltraCanvasTableFormatBox::SetLineColor(const std::string& hex) {
        auto edit = editor.lock();
        if (!edit) return false;
        line.color = hex;
        return Changed(edit->RestyleCellBorders(scope, line, false, false, true));
    }

    bool UltraCanvasTableFormatBox::SetBackground(const std::string& hex) {
        auto edit = editor.lock();
        return edit && Changed(edit->SetCellShading(scope, hex));
    }

    bool UltraCanvasTableFormatBox::SetHeaderRow(bool on) {
        auto edit = editor.lock();
        RichTableProperties table;
        if (!edit || !edit->GetTableProperties(table)) return false;
        const bool other = table.headerRow != on;
        table.headerRow = on;
        return Changed(other && edit->SetTableProperties(table));
    }

    bool UltraCanvasTableFormatBox::ApplyDesign(const RichTableDesign& design) {
        auto edit = editor.lock();
        return edit && Changed(edit->ApplyTableDesign(design));
    }

    // ===== AS A POPUP =====

    void UltraCanvasTableFormatBox::DressAsPopup(bool popup) {
        const ThemeRoles& roles = UltraCanvasTheme::Current().roles;
        SetBackgroundColor(popup ? roles.panel : Colors::Transparent);
        SetBorders(popup ? 1.0f : 0.0f, popup ? roles.lineStrong : Colors::Transparent, popup ? 6.0f : 0.0f);
        SetPadding(popup ? kPopupPadding : 0.0f);
    }

    void UltraCanvasTableFormatBox::OpenBelow(UltraCanvasUIElement& anchor) {
        UltraCanvasWindowBase* win = anchor.GetWindow();
        if (!win) return;
        Close();
        // In the window before it is measured (OpenPopup would put it there
        // after): a caption measures its text against the drawing context of
        // what it is in, and would get no width without one.
        win->AddChild(shared_from_this());
        DressAsPopup(true);
        Sync();
        CSSLayout::LayoutContext lctx;
        lctx.viewportWidth = static_cast<float>(win->GetWidth());
        lctx.viewportHeight = static_cast<float>(win->GetHeight());
        const float width = std::min(popupWidth, lctx.viewportWidth);
        Measure(CSSLayout::MeasureConstraints{{CSSLayout::ConstraintMode::Exact, width},
                                              {CSSLayout::ConstraintMode::Unbounded, INFINITY}}, lctx);
        const float wanted = std::ceil(measured.measuredHeight);
        const Rect2Df at = anchor.GetBoundsInWindow();
        // Under the button, above it, or - the window has room for neither -
        // beside it, from the top as far down as it needs.
        const float below = lctx.viewportHeight - (at.y + at.height);
        const float height = std::min(wanted, lctx.viewportHeight);
        const float y = height <= below ? at.y + at.height : height <= at.y ? at.y - height : lctx.viewportHeight - height;
        const float x = std::clamp(at.x, 0.0f, std::max(0.0f, lctx.viewportWidth - width));
        ContainerStyle scroll = GetContainerStyle();
        scroll.autoShowScrollbars = height < wanted;
        scroll.autoShowHorizontalScrollbar = false;
        SetContainerStyle(scroll);
        SetElementSize(Size2Df(width, height));

        PopupElementSettings settings;
        settings.popupOwner = anchor.weak_from_this();
        settings.closeByEscapeKey = true;
        settings.closeByClickOutside = true;
        UltraCanvasTooltipManager::HideTooltip();
        win->OpenPopup(Point2Di(static_cast<int>(std::round(x)), static_cast<int>(std::round(y))), *this, settings);
        RequestRedraw();
    }

    void UltraCanvasTableFormatBox::Close() {
        if (!IsOpen()) return;
        if (UltraCanvasWindowBase* win = GetWindow()) win->ClosePopup(*this, ClosePopupReason::Manual);
    }

    void UltraCanvasTableFormatBox::Toggle(UltraCanvasUIElement& anchor) {
        if (IsOpen()) Close();
        else OpenBelow(anchor);
    }

    void UltraCanvasTableFormatBox::OnPopupClosed(ClosePopupReason reason) {
        UltraCanvasContainer::OnPopupClosed(reason);
        // The keyboard back in the text.
        if (auto edit = editor.lock())
            if (edit->GetWindow()) edit->SetFocus(true);
        if (onClosed) onClosed();
    }

    PopupShadow UltraCanvasTableFormatBox::GetPopupShadow() const {
        PopupShadow shadow;
        shadow.color = Color(0, 0, 0, 56);
        shadow.blur = 12;
        shadow.offset = Point2Di(0, 3);
        shadow.cornerRadius = 6.0f;
        return shadow;
    }

    void UltraCanvasTableFormatBox::ApplyTheme(const UltraCanvasTheme& theme) {
        UltraCanvasContainer::ApplyTheme(theme);
        DressAsPopup(IsOpen());
    }

} // namespace UltraCanvas
