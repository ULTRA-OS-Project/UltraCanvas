// Tests/ScrollbarShapeTest.cpp
// One scrollbar everywhere. Every element that scrolls is drawn into a
// surface, in every look and at each of the three widths, and its bar is
// measured in the picture: as wide as the theme says, two pixels off the
// edge, its thumb at 3:1 or more on its track, its ends round or square. The
// same bars are then pressed and dragged: a click on the track turns a page,
// a held thumb follows the pointer, whatever the element.
//
// Then the painter by itself (sharp on 125 % and 175 % screens, a style that
// states its own size), the bars shown only while pointing, and the three
// settings through Appearance.conf to the theme.
//
// Each element drew a bar of its own: seven widths, square and round, some in
// fixed greys, and three different answers to a click on the track.
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "UltraCanvasAppearanceSettings.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasScrollbar.h"
#include "UltraCanvasScrollbarPainter.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasTreeView.h"
#include "Plugins/Text/UltraCanvasMarkdown.h"
#if UC_TEST_HAS_ALBUM
#include "UltraCanvasAlbum.h"
#endif

#include <cairo/cairo.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

// ===== THE PICTURE =====

struct Canvas {
    std::unique_ptr<IRenderContext> ctx;
    cairo_surface_t* surface = nullptr;

    Canvas(int w, int h, const Color& ground) {
        ctx = CreateRenderContext(Size2Di(w, h), nullptr);
        cairo_t* cr = ctx ? static_cast<cairo_t*>(ctx->GetNativeContext()) : nullptr;
        if (!cr) return;
        surface = cairo_get_target(cr);
        cairo_save(cr);
        cairo_set_source_rgb(cr, ground.r / 255.0, ground.g / 255.0, ground.b / 255.0);
        cairo_paint(cr);
        cairo_restore(cr);
    }
    bool Good() const { return surface && cairo_image_surface_get_data(surface); }
    void Flush() { cairo_surface_flush(surface); }
    // ULTRACANVAS_SCREENSHOT_DIR=<dir> writes what was measured
    void Save(const std::string& name) const {
        if (const char* dir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR"))
            cairo_surface_write_to_png(surface, (std::string(dir) + "/scrollbar-" + name + ".png").c_str());
    }
    Color At(int x, int y) const {
        const unsigned char* data = cairo_image_surface_get_data(surface);
        const uint32_t p = reinterpret_cast<const uint32_t*>(data + y * cairo_image_surface_get_stride(surface))[x];
        return Color((p >> 16) & 255, (p >> 8) & 255, p & 255);
    }
};

Color Over(const Color& c, const Color& ground) {
    return ground.Blend(Color(c.r, c.g, c.b), static_cast<float>(c.a) / 255.0f);
}
bool Near(const Color& a, const Color& b, int by = 4) {
    return std::abs(a.r - b.r) <= by && std::abs(a.g - b.g) <= by && std::abs(a.b - b.b) <= by;
}

// ===== THE ELEMENTS =====

constexpr int kWidth = 420, kHeight = 240;

// Stands in for the window: it lays out, and has a context to measure with.
struct Page : UltraCanvasContainer {
    Page() : UltraCanvasContainer("Page", 0, 0, kWidth, kHeight) {
        renderContext = CreateRenderContext(Size2Di(kWidth, kHeight), nullptr);
        size.width = CSSLayout::Dimension::Px(kWidth);
        size.height = CSSLayout::Dimension::Px(kHeight);
        layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    }
    void LayOut() {
        InvalidateLayout();
        CSSLayout::LayoutContext in;
        in.viewportWidth = kWidth;
        in.viewportHeight = kHeight;
        CSSLayout::MeasureConstraints exact{{CSSLayout::ConstraintMode::Exact, kWidth}, {CSSLayout::ConstraintMode::Exact, kHeight}};
        Measure(exact, in);
        Arrange(Rect2Df(0, 0, kWidth, kHeight), in);
    }
};

struct Scene {
    std::shared_ptr<Page> parent;
    std::shared_ptr<UltraCanvasUIElement> element;
    std::unique_ptr<Canvas> Draw() const {
        parent->LayOut();
        std::unique_ptr<Canvas> canvas;
        for (int pass = 0; pass < 2; ++pass) {   // the first tells some elements how much there is
            canvas = std::make_unique<Canvas>(kWidth, kHeight, UltraCanvasTheme::Current().roles.ground);
            parent->Render(canvas->ctx.get(), Rect2Df(0, 0, kWidth, kHeight));
        }
        canvas->Flush();
        return canvas;
    }
    // `y` in the element
    void Send(UCEventType type, double x, double y) const {
        UCEvent event;
        event.type = type;
        event.button = UCMouseButton::Left;
        event.pointer = Point2Df(static_cast<float>(x), static_cast<float>(y));
        event.pointerWindow = event.pointer;
        event.pointerGlobal = event.pointer;
        element->OnEvent(event);
    }
};

struct Kind {
    const char* name;
    std::function<std::shared_ptr<UltraCanvasUIElement>()> make;
    int edge = 2;    // what the element keeps between its bar and its own edge
    int foot = 14;   // ... and under it: a line of status, of sheets, of buttons
};

std::string Lines(int n) {
    std::string s;
    for (int i = 1; i <= n; ++i) s += "Line " + std::to_string(i) + "\n";
    return s;
}

std::filesystem::path g_folder;

const std::vector<Kind>& Kinds() {
    static const std::vector<Kind> kinds = {
        {"container", [] {
            auto box = CreateScrollableContainer("box", 0, 0, kWidth, kHeight);
            box->layout.SetFlexColumn();
            for (int i = 1; i <= 60; ++i) {
                auto label = std::make_shared<UltraCanvasLabel>("l" + std::to_string(i), 0, 0, 100, 24, "Label");
                label->layoutItem.SetFlexShrink(0);
                box->AddChild(label);
            }
            return box;
        }},
        {"list view", [] {
            auto model = std::make_shared<UltraCanvasSimpleListModel>();
            for (int i = 1; i <= 80; ++i) model->AddItem("Row " + std::to_string(i));
            auto list = std::make_shared<UltraCanvasListView>("list", 0, 0, kWidth, kHeight);
            list->SetModel(model);
            return list;
        }},
        {"tree view", [] {
            auto tree = std::make_shared<UltraCanvasTreeView>("tree", 0, 0, kWidth, kHeight);
            TreeNodeData root;
            root.nodeId = "root";
            root.text = "Root";
            tree->SetRootNode(root);
            for (int i = 1; i <= 60; ++i) {
                TreeNodeData node;
                node.nodeId = "n" + std::to_string(i);
                node.text = "Folder";
                tree->AddNode("root", node);
            }
            tree->ExpandAll();
            return tree;
        }},
        {"text area", [] {
            auto area = std::make_shared<UltraCanvasTextArea>("area", 0, 0, kWidth, kHeight);
            area->SetText(Lines(90));
            return area;
        }},
        {"text area, hex", [] {
            auto area = std::make_shared<UltraCanvasTextArea>("hex", 0, 0, kWidth, kHeight);
            area->SetText(Lines(150));
            area->SetEditingMode(TextAreaEditingMode::Hex);
            return area;
        }},
        {"rich text edit", [] {
            auto edit = std::make_shared<UltraCanvasRichTextEdit>("rich", 0, 0, kWidth, kHeight);
            std::string text;
            for (int i = 1; i <= 50; ++i) text += "Paragraph " + std::to_string(i) + "\n\n";
            edit->SetMarkdown(text);
            return edit;
        }},
        {"spreadsheet", [] {
            auto sheet = std::make_shared<UltraCanvasSpreadsheet>("sheet", 0, 0, kWidth, kHeight);
            for (int row = 0; row < 90; ++row) sheet->SetCellValue(row, 0, static_cast<double>(row + 1));
            return sheet;
        }, 2, 50},
        {"Markdown view", [] {
            auto view = CreateMarkdownDisplay("markdown", 0, 0, kWidth, kHeight);
            std::string text;
            for (int i = 1; i <= 50; ++i) text += "Paragraph " + std::to_string(i) + "\n\n";
            view->SetMarkdownText(text);
            return view;
        }},
        {"calendar, scrolling", [] {
            auto calendar = std::make_shared<UltraCanvasCalendarView>("calendar", 0, 0, kWidth, kHeight);
            calendar->SetNavigationMode(CalendarNavMode::Scrolling);
            return calendar;
        }, 10, 50},   // its own padding round it
        {"file view", [] {
            auto filer = std::make_shared<UltraCanvasFilerWidget>("filer", 0, 0, kWidth, kHeight);
            filer->SetViewType(FilerViewType::ThumbnailsSmall);   // no header line under the bar
            filer->SetThumbnailKinds(0);   // they come from another thread, between two pictures that are compared
            filer->SetPath(g_folder.string());
            return filer;
        }, 2, 50},
#if UC_TEST_HAS_ALBUM
        {"album", [] {
            auto album = std::make_shared<UltraCanvasAlbum>("album", 0, 0, kWidth, kHeight);
            std::vector<AlbumItem> items;
            for (int i = 1; i <= 90; ++i) {
                AlbumItem item;
                item.title = std::to_string(i);
                items.push_back(item);
            }
            album->SetItems(items);
            return album;
        }},
#endif
    };
    return kinds;
}

Scene Make(const Kind& kind) {
    Scene scene;
    scene.parent = std::make_shared<Page>();
    scene.element = kind.make();
    scene.element->layoutItem.SetFlexGrow(1);
    scene.element->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
    scene.parent->AddChild(scene.element);
    return scene;
}

// ===== THE MEASUREMENT =====

// What is seen of a bar down the element's right edge.
struct Seen {
    int edge = -1;           // from the bar to the element's edge; -1: no bar found
    int width = 0;           // the thumb's
    int thumbFrom = 0, thumbTo = 0, trackRows = 0;
    bool squareEnds = false; // the thumb's first row is as wide as the rest
    double contrast = 0.0;   // the thumb on its track
    int Middle() const { return (thumbFrom + thumbTo) / 2; }
};

// `thumb` and `track` are translucent, over whatever the element has under
// its bar: the pixel between the bar and the edge says what that is. (Not the
// one at its left: a marked row ends there.)
Seen Measure(const Canvas& canvas, const Color& thumb, const Color& track) {
    Seen best;
    for (int width : {6, 8, 12}) {
        for (int edge = 1; edge <= 12; ++edge) {
            const int right = kWidth - 1 - edge, left = right - width + 1;
            Seen seen;
            seen.edge = edge;
            seen.width = width;
            int first = -1, last = -1;
            for (int y = 0; y < kHeight; ++y) {
                const Color ground = canvas.At(right + 1, y);
                const Color trackHere = Over(track, ground), thumbHere = Over(thumb, trackHere);
                bool allThumb = true, allTrack = true;
                for (int x = left; x <= right; ++x) {
                    allThumb = allThumb && Near(canvas.At(x, y), thumbHere);
                    allTrack = allTrack && Near(canvas.At(x, y), trackHere);
                }
                // ... and no wider than that
                const bool ends = !Near(canvas.At(left - 1, y), thumbHere) &&
                                  !Near(canvas.At(right + 1, y), thumbHere);
                if (allThumb && ends) {
                    if (first < 0) first = y;
                    last = y;
                    seen.contrast = UltraCanvasTheme::Contrast(thumbHere, trackHere);
                } else if (allTrack && !Near(trackHere, ground, 1)) {
                    ++seen.trackRows;
                }
            }
            if (first < 0) continue;
            seen.thumbFrom = first;
            seen.thumbTo = last;
            // The row above the first whole one: a square thumb has nothing
            // of itself there, a round one its narrowing end.
            const int middle = (left + right) / 2;
            const Color above = canvas.At(middle, std::max(0, first - 1));
            const Color trackThere = Over(track, canvas.At(right + 1, std::max(0, first - 1)));
            seen.squareEnds = !Near(above, Over(thumb, trackThere), 60);
            if (last - first > best.thumbTo - best.thumbFrom) best = seen;
        }
    }
    return best;
}

struct Named { const char* name; UltraCanvasTheme theme; };
std::vector<Named> Themes() {
    return {{"light", UltraCanvasTheme::Light()}, {"dark", UltraCanvasTheme::Dark()},
            {"light, high contrast", UltraCanvasTheme::LightHighContrast()},
            {"dark, high contrast", UltraCanvasTheme::DarkHighContrast()}};
}

// The theme with the choices a person made.
UltraCanvasTheme With(UltraCanvasTheme theme, ScrollbarWidth width, CornerStyle corners = CornerStyle::Soft,
                      ScrollbarShow show = ScrollbarShow::Shown) {
    HostAppearance host;
    host.scrollbarWidth = width;
    host.scrollbarShow = show;
    host.corners = corners;
    theme.TakeHostShape(host);
    return theme;
}

int Pixels(ScrollbarWidth width) { return width == ScrollbarWidth::Slim ? 6 : width == ScrollbarWidth::Wide ? 12 : 8; }

// The Markdown view keeps its light page whatever the theme is: its bar is
// the light theme's.
bool KeepsLightPage(const Kind& kind) { return std::string(kind.name) == "Markdown view"; }

ScrollbarStyle BarOf(const Kind& kind) {
    return ScrollbarStyle::FromTheme(KeepsLightPage(kind) ? UltraCanvasTheme::Light() : UltraCanvasTheme::Current());
}

// ===== THE CHECKS =====

void TestOneBarEverywhere() {
    for (const Named& look : Themes()) {
        std::cout << "\nEvery element's bar, " << look.name << "\n";
        for (const Kind& kind : Kinds()) {
            // One element through all of it: a setting changes bars that exist.
            UltraCanvasTheme::SetCurrent(With(look.theme, ScrollbarWidth::Normal));
            const Scene scene = Make(kind);
            std::string told;
            bool right = true;
            for (ScrollbarWidth width : {ScrollbarWidth::Normal, ScrollbarWidth::Slim, ScrollbarWidth::Wide}) {
                UltraCanvasTheme::SetCurrent(With(look.theme, width));
                const auto canvas = scene.Draw();
                const ScrollbarStyle style = BarOf(kind);
                const Seen seen = Measure(*canvas, style.thumbColor, style.trackColor);
                canvas->Save(std::string(look.name) + "-" + kind.name + "-" + NameOf(width));
                // Two pixels to the edge, and the element's own border
                const bool good = seen.width == Pixels(width) && seen.edge >= kind.edge && seen.edge <= kind.edge + 2 &&
                                  seen.thumbTo - seen.thumbFrom >= 8 && seen.trackRows >= 20 && seen.contrast >= 3.0;
                right = right && good;
                told += (told.empty() ? "" : ", ") + std::to_string(seen.width) + " px";
                if (!good) told += " (asked for " + std::to_string(Pixels(width)) + "; edge " + std::to_string(seen.edge) + ", thumb " +
                                   std::to_string(seen.thumbFrom) + "-" + std::to_string(seen.thumbTo) + ", track rows " +
                                   std::to_string(seen.trackRows) + ", " + std::to_string(seen.contrast).substr(0, 4) + " : 1)";
            }
            Check(right, std::string(kind.name) + ": " + told);
        }
    }
}

void TestEnds() {
    std::cout << "\nThe ends: round, square where the person asked for square corners\n";
    for (const Kind& kind : Kinds()) {
        UltraCanvasTheme::SetCurrent(With(UltraCanvasTheme::Light(), ScrollbarWidth::Wide, CornerStyle::Soft));
        const Scene scene = Make(kind);
        const ScrollbarStyle style = BarOf(kind);
        const Seen round = Measure(*scene.Draw(), style.thumbColor, style.trackColor);
        UltraCanvasTheme::SetCurrent(With(UltraCanvasTheme::Light(), ScrollbarWidth::Wide, CornerStyle::Square));
        const Seen square = Measure(*scene.Draw(), style.thumbColor, style.trackColor);
        Check(round.width == 12 && !round.squareEnds && square.width == 12 && square.squareEnds, kind.name);
    }
}

void TestPressAndDrag() {
    std::cout << "\nThe same answer to the pointer\n";
    for (const Kind& kind : Kinds()) {
        const UltraCanvasTheme theme = With(UltraCanvasTheme::Light(), ScrollbarWidth::Normal);
        UltraCanvasTheme::SetCurrent(theme);
        const ScrollbarStyle style = BarOf(kind);

        Scene scene = Make(kind);
        const Seen start = Measure(*scene.Draw(), style.thumbColor, style.trackColor);
        const int x = kWidth - kind.edge - 4;
        const int last = kHeight - kind.foot, below = std::min(last, start.thumbTo + 40);
        scene.Send(UCEventType::MouseDown, x, below);
        scene.Send(UCEventType::MouseUp, x, below);
        scene.Send(UCEventType::MouseLeave, -1, -1);
        const Seen paged = Measure(*scene.Draw(), style.thumbColor, style.trackColor);
        const int page = paged.thumbFrom - start.thumbFrom;
        const int size = start.thumbTo - start.thumbFrom + 1;
        // 90 % of the view is 90 % of the thumb along the track - less where
        // the thumb is kept from being shorter: the calendar's page is one
        // month of ten years - and never to where was clicked.
        Check(page >= 1 && page <= size + 12, std::string(kind.name) + ": a click on the track turns a page (the thumb, " +
                                                      std::to_string(size) + " px, moves " + std::to_string(page) + ")");

        scene = Make(kind);
        scene.Draw();
        scene.Send(UCEventType::MouseMove, x, start.Middle());
        const Seen pointed = Measure(*scene.Draw(), style.thumbHoverColor, style.trackHoverColor);
        scene.Send(UCEventType::MouseDown, x, start.Middle());
        scene.Send(UCEventType::MouseMove, x, start.Middle() + 40);
        const Seen held = Measure(*scene.Draw(), style.thumbPressedColor, style.trackHoverColor);
        scene.Send(UCEventType::MouseUp, x, start.Middle() + 40);
        scene.Send(UCEventType::MouseLeave, -1, -1);
        const Seen after = Measure(*scene.Draw(), style.thumbColor, style.trackColor);
        Check(pointed.width == 8, std::string(kind.name) + ": pointed at, it is stronger");
        // Whole rows, months: the thumb stands where the view is, a little off.
        Check(held.width == 8 && std::abs(held.thumbFrom - start.thumbFrom - 40) <= 4 && after.width == 8 &&
                      std::abs(after.thumbFrom - held.thumbFrom) <= 1,
              std::string(kind.name) + ": held, it follows the pointer (40 px: " + std::to_string(held.thumbFrom - start.thumbFrom) +
                      ") and stays there");

        scene = Make(kind);
        scene.Draw();
        scene.Send(UCEventType::MouseDown, x, below);
        scene.Send(UCEventType::MouseUp, x, below);
        scene.Send(UCEventType::MouseDoubleClick, x, last);   // the second of two quick presses
        scene.Send(UCEventType::MouseUp, x, last);
        scene.Send(UCEventType::MouseLeave, -1, -1);
        const Seen twice = Measure(*scene.Draw(), style.thumbColor, style.trackColor);
        Check(twice.thumbFrom > paged.thumbFrom, std::string(kind.name) + ": a second quick click turns another page");
    }
}

// The timers, and where the pointer is, without a display.
struct App : UltraCanvasApplication {
    void PointAt(UltraCanvasUIElement* element) { hoveredElement = element; }
    void RunDueTimers() { ProcessTimers(); }
};

void TestWhilePointing() {
    std::cout << "\nShown only while pointing\n";
    App app;
    const UltraCanvasTheme always = With(UltraCanvasTheme::Light(), ScrollbarWidth::Normal);
    const UltraCanvasTheme pointing = With(UltraCanvasTheme::Light(), ScrollbarWidth::Normal, CornerStyle::Soft, ScrollbarShow::WhilePointing);
    std::vector<Scene> scenes;
    const auto shows = [&](const Scene& scene, const Kind& kind) {
        const ScrollbarStyle style = BarOf(kind);
        return Measure(*scene.Draw(), style.thumbColor, style.trackColor).width == 8;
    };
    for (const Kind& kind : Kinds()) {
        const ScrollbarStyle style = BarOf(kind);
        UltraCanvasTheme::SetCurrent(always);
        scenes.push_back(Make(kind));
        const Scene& scene = scenes.back();
        const auto with = scene.Draw();
        UltraCanvasTheme::SetCurrent(pointing);
        const auto without = scene.Draw();
        const bool gone = Measure(*with, style.thumbColor, style.trackColor).width == 8 &&
                          Measure(*without, style.thumbColor, style.trackColor).width == 0;
        // The content keeps its place: whatever changed is in the bars' room,
        // at the right and, for a bar that lies, along the bottom.
        const int room = style.Gutter() + kind.edge;
        int moved = 0;
        for (int y = 0; y < kHeight - kind.foot - room; ++y) {
            for (int x = 0; x < kWidth - room; ++x) moved += !Near(with->At(x, y), without->At(x, y), 0);
        }
        app.PointAt(scene.element.get());
        const bool pointed = shows(scene, kind);
        app.PointAt(nullptr);
        const bool left = !shows(scene, kind);
        UCEvent wheel;
        wheel.type = UCEventType::MouseWheel;
        wheel.wheelDelta = -1;
        wheel.pointer = Point2Df(100, 100);
        wheel.pointerWindow = wheel.pointerGlobal = wheel.pointer;
        scene.element->OnEvent(wheel);
        const bool scrolled = shows(scene, kind);
        Check(gone && moved == 0 && pointed && left && scrolled,
              std::string(kind.name) + ": away " + (gone ? "gone" : "still there") + ", " + std::to_string(moved) +
                      " px of the content moved; pointed at " + (pointed ? "there" : "missing") + "; left " +
                      (left ? "gone" : "still there") + "; scrolled " + (scrolled ? "there" : "missing"));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    app.RunDueTimers();
    std::string still;
    for (size_t i = 0; i < scenes.size(); ++i) {
        if (shows(scenes[i], Kinds()[i])) still += std::string(still.empty() ? "" : ", ") + Kinds()[i].name;
    }
    Check(still.empty(), "a second after the last movement every bar is gone" + (still.empty() ? "" : " but: " + still));
    scenes.clear();
}

void TestPainter() {
    std::cout << "\nThe painter\n";
    UltraCanvasTheme::SetCurrent(With(UltraCanvasTheme::Light(), ScrollbarWidth::Normal));
    const ScrollbarStyle style;
    Check(style.Gutter() == 12, "the room beside the content is 12: the bar's 8 and 2 on each side");
    const Rect2Dd area(10, 20, 200, 100);
    const Rect2Dd down = ScrollbarPainter::Strip(area, style, false, true), along = ScrollbarPainter::Strip(area, style, true, true);
    Check(down.x == 198 && down.y == 20 && down.width == 12 && down.height == 88 && along.x == 10 && along.y == 108 && along.width == 188 && along.height == 12,
          "two bars leave the corner between them empty");
    ScrollbarGeometry bar = ScrollbarPainter::Layout(style, down, false, 100, 400, 300);
    Check(bar.active && bar.thumb.y + bar.thumb.height == bar.track.y + bar.track.height && bar.thumb.height == 30 && bar.page == 90,
          "at the end the thumb is at the track's end, never shorter than 30, and a page is 90 % of the view");
    Check(std::abs(ScrollbarPainter::OffsetForThumb(bar, bar.thumb.y) - 300) < 1e-9 && ScrollbarPainter::OffsetForThumb(bar, 0) == 0,
          "a place of the thumb gives back its offset");
    Check(!ScrollbarPainter::Layout(style, down, false, 100, 100, 0).active, "nothing to scroll: no bar");
    using Part = ScrollbarPart;
    Check(ScrollbarPainter::PartAt(bar, {198, 60}) == Part::TrackBefore && ScrollbarPainter::PartAt(bar, {209, 100}) == Part::Thumb &&
                  ScrollbarPainter::PartAt(bar, {197, 60}) == Part::Outside,
          "the whole strip answers, not the bar's 8 pixels alone");

    // A bar that says how wide it is
    ScrollbarStyle own;
    own.trackSize = 20;
    UltraCanvasTheme::SetCurrent(With(UltraCanvasTheme::Light(), ScrollbarWidth::Slim));
    Check(own.Gutter() == 20 && ScrollbarStyle().Gutter() == 10 && ScrollbarStyle::Classic().Gutter() == 16,
          "a bar with a width of its own keeps it, the others follow the setting");
    ThemeScrollbar stated;
    stated.thumb = 12;
    Check(ScrollbarStyle().WithShape(stated).Gutter() == 16, "a shape can be stated for a preview");
    for (const ScrollbarStyle& preset : {ScrollbarStyle::Default(), ScrollbarStyle::Modern(), ScrollbarStyle::Minimal(), ScrollbarStyle::DropDown()}) {
        const ScrollbarStyle theme = ScrollbarStyle::FromTheme(UltraCanvasTheme::Current());
        if (preset.Gutter() != theme.Gutter() || !Near(preset.thumbColor, theme.thumbColor, 0) || preset.thumbColor.a != theme.thumbColor.a)
            Check(false, "a preset that is not the theme's bar");
    }

    // The long edges are on whole pixels at any scale: across the bar there
    // is no half-covered column.
    for (double scale : {1.0, 1.25, 1.5, 1.75, 2.0}) {
        for (double at : {0.0, 0.3, 0.5}) {
            Canvas canvas(80, 120, Colors::White);
            cairo_t* cr = static_cast<cairo_t*>(canvas.ctx->GetNativeContext());
            cairo_scale(cr, scale, scale);
            UltraCanvasTheme::SetCurrent(With(UltraCanvasTheme::Light(), ScrollbarWidth::Normal));
            const ScrollbarStyle now;
            const ScrollbarGeometry g = ScrollbarPainter::Layout(now, Rect2Dd(10 + at, 2, 12, 50), false, 10, 11, 0);
            ScrollbarPainter::DrawThumb(canvas.ctx.get(), g, now, ScrollbarLook::Rest);
            canvas.Flush();
            const int row = static_cast<int>(25 * scale);
            const Color full = Over(now.thumbColor, Colors::White);
            int whole = 0, half = 0;
            for (int x = 0; x < 80; ++x) {
                const Color c = canvas.At(x, row);
                if (Near(c, full, 1)) ++whole;
                else if (!Near(c, Colors::White, 1)) ++half;
            }
            if (whole != static_cast<int>(std::lround(8 * scale)) || half != 0)
                Check(false, "at " + std::to_string(static_cast<int>(scale * 100)) + " % and " + std::to_string(at).substr(0, 3) + " px: " +
                                     std::to_string(whole) + " whole columns, " + std::to_string(half) + " soft");
        }
    }
    Check(true, "drawn at 100, 125, 150, 175 and 200 %, off the pixels too");
}

void TestSettings() {
    std::cout << "\nThe three settings\n";
    AppearanceSettings s = AppearanceSettings::Parse("look=dark\nscrollbar=wide\nscrollbarshow=pointing\ncorners=square\nfrom-tomorrow=yes\n");
    Check(s.scrollbar == "wide" && s.scrollbarShow == "pointing" && s.corners == "square" && s.look == "dark", "read from Appearance.conf");
    const AppearanceSettings again = AppearanceSettings::Parse(s.Serialize());
    Check(again == s && s.Serialize().find("from-tomorrow=yes") != std::string::npos, "written back the same, a line of a later version with them");
    HostAppearance host;
    s.ApplyTo(host);
    const ThemeShape shape = UltraCanvasTheme::FromHost(host).shape;
    Check(shape.scrollbar.thumb == 12 && !shape.scrollbar.alwaysShown && !shape.scrollbar.round && shape.corners == CornerStyle::Square,
          "and in the theme: 12 px, while pointing, square ends");
    const AppearanceSettings wrong = AppearanceSettings::Parse("scrollbar=huge\nscrollbarshow=never\ncorners=pointed\n");
    HostAppearance plain;
    wrong.ApplyTo(plain);
    Check(UltraCanvasTheme::FromHost(plain).shape == ThemeShape(), "values that do not exist change nothing: 8 px, always shown, soft corners");
    for (bool hidden : {false, true}) {
        HostAppearance desktop;
        desktop.overlayScrollbars = hidden;
        Check(ThemeShape::FromHost(desktop).scrollbar.alwaysShown, std::string("shown, though the desktop ") + (hidden ? "hides" : "shows") + " its own");
        desktop.scrollbarShow = ScrollbarShow::AsDesktop;
        Check(ThemeShape::FromHost(desktop).scrollbar.alwaysShown == !hidden, "as the desktop does, when that is chosen");
    }
}

// 120 files: more than the view shows
bool MakeFolder() {
    std::error_code ec;
    g_folder = std::filesystem::temp_directory_path(ec) / "ultracanvas-scrollbar-shape-test";
    std::filesystem::remove_all(g_folder, ec);
    std::filesystem::create_directories(g_folder, ec);
    for (int i = 0; i < 120; ++i) std::ofstream(g_folder / ("file" + std::to_string(i) + ".txt")) << i;
    return std::filesystem::exists(g_folder / "file119.txt", ec);
}

} // namespace

int main() {
    std::cout << "One scrollbar everywhere\n";
    Canvas probe(10, 10, Colors::White);
    if (!probe.Good()) {
        std::cout << "  [FAIL] no offscreen surface\n";
        return 1;
    }
    if (!MakeFolder()) {
        std::cout << "  [FAIL] no folder of files to show\n";
        return 1;
    }
    SetSmoothScrollingEnabled(false);
    UltraCanvasUIElement::SetFollowThemeByDefault(true);   // as an application's policy does
    TestPainter();
    TestSettings();
    TestOneBarEverywhere();
    TestEnds();
    TestPressAndDrag();
    TestWhilePointing();
    std::error_code ec;
    std::filesystem::remove_all(g_folder, ec);
    std::cout << (g_failures ? "\nFAILED: " : "\nAll passed: ") << g_failures << " failure(s)\n";
    return g_failures ? 1 : 0;
}
