// Tests/ColumnsTreeSortHeaderTest.cpp
// UltraCanvasColumnsTreeView's header for rows sorted by a column: a click on
// a title reaches onHeaderClicked with the column's index, a drag of a
// boundary, another button and a release elsewhere do not, the selection
// stays; the triangle of SetSortIndicator is beside its title, inside the
// column, and points the way it says. No window; no display.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#include "UltraCanvasColumnsTreeView.h"
#include "UltraCanvasRenderContext.h"

#include <cairo.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int testCount = 0, failCount = 0;
static void Check(bool ok, const std::string& what) {
    ++testCount;
    if (!ok) { ++failCount; std::printf("FAIL: %s\n", what.c_str()); }
}

namespace {

constexpr int kWidth = 600, kHeight = 160, kHeader = 24, kRow = 24;
constexpr int kLast = 150;                      // the two columns after the tree's own
constexpr int kTitle = kHeader / 2;             // a y in the header
constexpr int kInRows = kHeader + kRow / 2;     // and one on the first row

// Says how far from its edges the view keeps its columns.
class View : public UltraCanvasColumnsTreeView {
public:
    using UltraCanvasColumnsTreeView::UltraCanvasColumnsTreeView;
    int Padding() const { return GetTextPadding(); }
};

// The columns: "Name" (the tree's, what is left), "Files" at the left of its
// column and "Size" at the right.
void Fill(UltraCanvasColumnsTreeView& tree) {
    tree.SetBounds(Rect2Df(0, 0, kWidth, kHeight));
    TreeColumnStyle style;
    style.columnGap = 8;
    style.headerHeight = kHeader;
    style.headerBackground = style.headerBorderColor = Colors::White;
    style.headerTextColor = Colors::Black;
    tree.SetColumnStyle(style);
    tree.SetRowHeight(kRow);
    tree.SetBackgroundColor(Colors::White);
    tree.SetBorders(0);
    tree.SetColumns({{"name", "Name", 0, 0, 1.0f, TextAlignment::Left, Colors::Transparent, Colors::Transparent, 0, true},
                     {"files", "Files", kLast, 0, 1.0f, TextAlignment::Left},
                     {"size", "Size", kLast, 0, 1.0f, TextAlignment::Right}});
    tree.SetShowColumnHeader(true);
    tree.SetRootVisible(false);
    tree.SetRootNode(TreeNodeData("root", ""));
    tree.AddNode("root", TreeNodeData("a", "a"));
    tree.AddNode("root", TreeNodeData("b", "b"));
}

bool Send(UltraCanvasColumnsTreeView& tree, UCEventType type, int x, int y, UCMouseButton button = UCMouseButton::Left) {
    UCEvent event;
    event.type = type;
    event.button = button;
    event.pointer = Point2Di(x, y);
    return tree.OnEvent(event);
}
void Click(UltraCanvasColumnsTreeView& tree, int x, int y, UCMouseButton button = UCMouseButton::Left) {
    Send(tree, UCEventType::MouseDown, x, y, button);
    Send(tree, UCEventType::MouseUp, x, y, button);
}

// The header as drawn, dark where there is ink.
struct Header {
    bool ink[kHeader][kWidth] = {};
    int Width(int y, int left, int right) const {
        int n = 0;
        for (int x = left; x < right; ++x) n += ink[y][x];
        return n;
    }
    // The first and the last inked x in [left, right).
    int First(int left, int right) const {
        for (int x = left; x < right; ++x)
            for (int y = 0; y < kHeader; ++y) if (ink[y][x]) return x;
        return -1;
    }
    int Last(int left, int right) const {
        for (int x = right - 1; x >= left; --x)
            for (int y = 0; y < kHeader; ++y) if (ink[y][x]) return x;
        return -1;
    }
};

Header Draw(UltraCanvasColumnsTreeView& tree) {
    Header header;
    auto ctx = CreateRenderContext(Size2Di(kWidth, kHeight), nullptr);
    if (!ctx) { Check(false, "a render context"); return header; }
    auto* cr = static_cast<cairo_t*>(ctx->GetNativeContext());
    cairo_save(cr);
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_paint(cr);
    cairo_restore(cr);
    tree.Render(ctx.get(), Rect2Df(0, 0, kWidth, kHeight));
    cairo_surface_t* surface = cairo_get_target(cr);
    cairo_surface_flush(surface);
    const unsigned char* data = cairo_image_surface_get_data(surface);
    const int stride = cairo_image_surface_get_stride(surface);
    for (int y = 0; y < kHeader; ++y)
        for (int x = 0; x < kWidth; ++x)
            header.ink[y][x] = ((*reinterpret_cast<const uint32_t*>(data + y * stride + x * 4) >> 8) & 0xFF) < 128;
    return header;
}

// The triangle in [left, right): wider at its foot when it points up.
bool PointsUp(const Header& h, int left, int right) {
    int top = -1, bottom = -1;
    for (int y = 0; y < kHeader; ++y)
        if (h.Width(y, left, right) > 0) { if (top < 0) top = y; bottom = y; }
    return top >= 0 && bottom > top && h.Width(top, left, right) < h.Width(bottom, left, right);
}

}  // namespace

int main() {
    // The columns' places: the last two are fixed, at the right of the view.
    View tree("tree", 0, 0, kWidth, kHeight);
    Fill(tree);
    const int sizeRight = kWidth - 1 - tree.Padding(), sizeLeft = sizeRight - kLast;
    const int filesRight = sizeLeft - 8, filesLeft = filesRight - kLast;
    const int inName = 60, inFiles = (filesLeft + filesRight) / 2, inSize = (sizeLeft + sizeRight) / 2;

    std::vector<int> clicked;
    tree.onHeaderClicked = [&clicked](int column) { clicked.push_back(column); };

    // ----- clicks -----
    Click(tree, inName, kTitle);
    Click(tree, inFiles, kTitle);
    Click(tree, inSize, kTitle);
    Check(clicked == std::vector<int>({0, 1, 2}), "a click on each title gives its column");

    clicked.clear();
    Send(tree, UCEventType::MouseDown, inFiles, kTitle);
    Check(clicked.empty(), "the press alone is no click");
    Send(tree, UCEventType::MouseUp, inSize, kTitle);
    Check(clicked.empty(), "released on another title: none");
    Send(tree, UCEventType::MouseUp, inSize, kTitle);
    Check(clicked.empty(), "a release without a press: none");
    Send(tree, UCEventType::MouseDown, inFiles, kTitle);
    Send(tree, UCEventType::MouseUp, inFiles, kInRows);
    Check(clicked.empty(), "released on the rows: none");
    Send(tree, UCEventType::MouseDown, inFiles, kTitle);
    Send(tree, UCEventType::MouseLeave, inFiles, -5);
    Send(tree, UCEventType::MouseUp, inFiles, kTitle);
    Check(clicked.empty(), "the pointer left in between: none");
    Send(tree, UCEventType::MouseDown, inFiles, kInRows);
    Send(tree, UCEventType::MouseUp, inFiles, kTitle);
    Check(clicked.empty(), "pressed on the rows: none");
    Click(tree, inFiles, kTitle, UCMouseButton::Right);
    Check(clicked.empty(), "the right button: none");

    // Two quick clicks: the second press comes as a double-click.
    Click(tree, inFiles, kTitle);
    Send(tree, UCEventType::MouseDoubleClick, inFiles, kTitle);
    Send(tree, UCEventType::MouseUp, inFiles, kTitle);
    Check(clicked == std::vector<int>({1, 1}), "two quick clicks are two");

    // ----- the boundary between two columns is the resize's -----
    clicked.clear();
    const int boundary = filesRight + 4;
    Send(tree, UCEventType::MouseDown, boundary, kTitle);
    Send(tree, UCEventType::MouseMove, boundary - 30, kTitle);
    Send(tree, UCEventType::MouseUp, boundary - 30, kTitle);
    Check(clicked.empty(), "a drag of a boundary sorts nothing");
    Check(tree.GetColumns()[1].width == kLast - 30, "... and makes the column narrower");
    Fill(tree);
    tree.SetColumnsResizable(false);
    Click(tree, filesRight + 1, kTitle);
    Click(tree, sizeLeft - 1, kTitle);
    Check(clicked == std::vector<int>({1, 2}), "without resizing the gap belongs to the columns beside it");
    tree.SetColumnsResizable(true);

    // ----- the rows -----
    clicked.clear();
    Click(tree, inName, kInRows);
    Check(tree.GetFirstSelectedNode() && tree.GetFirstSelectedNode()->data.nodeId == "a", "a click on a row selects it");
    Check(clicked.empty(), "... and is none on the header");
    Click(tree, inFiles, kTitle);
    Check(tree.GetFirstSelectedNode() && tree.GetFirstSelectedNode()->data.nodeId == "a", "a click on a title leaves the selection");
    Check(clicked.size() == 1, "... and is one");
    tree.onHeaderClicked = nullptr;
    Click(tree, inFiles, kTitle);
    Check(tree.GetFirstSelectedNode() != nullptr, "also without a handler");

    clicked.clear();
    tree.onHeaderClicked = [&clicked](int column) { clicked.push_back(column); };
    tree.SetDisabled(true);
    Click(tree, inFiles, kTitle);
    Check(clicked.empty(), "a disabled view takes no click");
    tree.SetDisabled(false);
    tree.SetShowColumnHeader(false);
    Click(tree, inFiles, kTitle);
    Check(clicked.empty(), "without a header there is none to click");
    tree.SetShowColumnHeader(true);

    // The handler sorts and says so.
    tree.onHeaderClicked = [&tree](int column) {
        tree.SetSortIndicator(column, column != tree.GetSortIndicatorColumn() || !tree.GetSortIndicatorAscending());
    };
    Check(tree.GetSortIndicatorColumn() == -1, "no column is the sorted one at first");
    Click(tree, inSize, kTitle);
    Check(tree.GetSortIndicatorColumn() == 2 && tree.GetSortIndicatorAscending(), "a click sorts");
    Click(tree, inSize, kTitle);
    Check(tree.GetSortIndicatorColumn() == 2 && !tree.GetSortIndicatorAscending(), "a second the other way round");
    tree.ClearSortIndicator();
    Check(tree.GetSortIndicatorColumn() == -1, "none again");

    // ----- the triangle -----
    tree.SetColumnsResizable(false);   // no grip lines in the picture
    const Header plain = Draw(tree);
    const int filesEnd = plain.Last(filesLeft, filesRight), sizeStart = plain.First(sizeLeft, sizeRight);
    const int sizeEnd = plain.Last(sizeLeft, sizeRight);
    Check(filesEnd > filesLeft && sizeStart > sizeLeft && sizeEnd > sizeStart, "the titles are drawn");
    for (const bool ascending : {true, false}) {
        const std::string way = ascending ? "ascending" : "descending";
        tree.SetSortIndicator(1, ascending);
        const Header left = Draw(tree);
        const int mark = left.First(filesEnd + 1, filesRight), markEnd = left.Last(filesEnd + 1, filesRight);
        Check(mark > filesEnd + 2 && mark < filesEnd + 14, way + ": after the title of a left-aligned column");
        Check(markEnd - mark >= 5 && markEnd - mark <= 9, way + ": as wide as the style says");
        Check(PointsUp(left, filesEnd + 1, filesRight) == ascending, way + ": points the right way");
        Check(left.First(sizeLeft, sizeRight) == sizeStart, way + ": no other column has one");

        tree.SetSortIndicator(2, ascending);
        const Header right = Draw(tree);
        const int before = right.First(sizeLeft, sizeStart), beforeEnd = right.Last(sizeLeft, sizeStart);
        Check(before > sizeStart - 18 && beforeEnd < sizeStart - 2, way + ": before the title of a right-aligned column");
        Check(right.Last(sizeLeft, sizeRight) == sizeEnd, way + ": ... whose title stays over its numbers");
        Check(PointsUp(right, sizeLeft, sizeStart - 1) == ascending, way + ": ... and points the right way");
        Check(right.Last(filesLeft, filesRight) == filesEnd, way + ": the column sorted before has none any more");
    }

    // A title as long as its column is shortened for the triangle, which
    // stays in the column; a column with no room for it has the title alone.
    std::vector<TreeViewColumn> columns = tree.GetColumns();
    columns[2].title = "A title much longer than the column it is in";
    for (const TextAlignment alignment : {TextAlignment::Left, TextAlignment::Center, TextAlignment::Right}) {
        columns[2].alignment = alignment;
        tree.SetColumns(columns);
        tree.SetSortIndicator(2, true);
        const Header full = Draw(tree);
        Check(full.First(filesRight, kWidth) >= sizeLeft - 4 && full.Last(filesRight, kWidth) <= sizeRight,
              "a long title and its triangle stay in the column");
        const bool atRight = alignment == TextAlignment::Right;
        const int side = atRight ? full.First(sizeLeft - 4, sizeRight) : full.Last(sizeLeft - 4, sizeRight);
        Check(PointsUp(full, atRight ? side : side - 8, atRight ? side + 9 : side + 1), "... the triangle whole");
    }
    TreeColumnStyle style = tree.GetColumnStyle();
    columns[2] = {"size", "Size", kLast, 0, 1.0f, TextAlignment::Right};
    tree.SetColumns(columns);
    style.sortIndicatorSize = 0;
    tree.SetColumnStyle(style);
    Check(Draw(tree).First(sizeLeft, sizeRight) == sizeStart, "a size of 0 draws none");

    std::printf("ColumnsTreeSortHeaderTest: %d checks, %d failed\n", testCount, failCount);
    return failCount == 0 ? 0 : 1;
}
