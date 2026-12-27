// Tests/TextAreaMarkdownListToggleTest.cpp
// ToggleMarkdownLineFormat in a real UltraCanvasTextArea, in a window - what a
// list button of UltraTexter's Markdown toolbar does to the selected lines:
//   - the second click takes the list off all of them again;
//   - the caret and the selection stay on their text, and one Undo is enough;
//   - only an empty line gets the sample text;
//   - a line stored in several pieces gets one marker, in front;
//   - two rows selected upwards show the same bullet: the first one, holding
//     the caret, showed its "-" as source.
// Runs headless under Xvfb; skips when there is no display.
// Version: 1.0.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"
#include "DisplayRequired.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;
using Format = MarkdownLineFormat;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

const Color kBackground(255, 255, 255);
const Color kSelection(0, 0, 255);

class Area : public UltraCanvasTextArea {
public:
    using UltraCanvasTextArea::UltraCanvasTextArea;
    using UltraCanvasTextArea::LineColumnToCursorPos;
};

void TestText(const std::string& name, const UltraCanvasTextArea& area, const std::string& expected) {
    TEST(name, area.GetText() == expected);
    if (area.GetText() != expected) std::cerr << "   got: [" << area.GetText() << "]" << std::endl;
}

void Mouse(Area& area, UCEventType type, int x, int y) {
    UCEvent event;
    event.type = type;
    event.button = UCMouseButton::Left;
    event.pointer = {x, y};
    event.pointerWindow = {x, y};
    area.OnEvent(event);
}

// The pixels left of the text of a line, where its bullet is.
std::vector<Color> MarkerPixels(UltraCanvasWindow& window, int top, int height, int width) {
    std::vector<Color> pixels;
    for (int y = top; y < top + height; ++y) {
        for (int x = 0; x < width; ++x) {
            Color pixel = kBackground;
            window.GetPixelColor(x, y, pixel);
            pixels.push_back(pixel);
        }
    }
    return pixels;
}

bool SamePixels(const std::vector<Color>& a, const std::vector<Color>& b) {
    if (a.size() != b.size()) return false;
    int different = 0, drawn = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        const auto off = [](uint8_t p, uint8_t q) { return std::abs(int(p) - int(q)) > 40; };
        if (off(a[i].r, b[i].r) || off(a[i].g, b[i].g) || off(a[i].b, b[i].b)) ++different;
        if (off(a[i].g, kBackground.g)) ++drawn;
    }
    std::cerr << "   " << drawn << " pixels drawn, " << different << " different" << std::endl;
    return drawn > 5 && different == 0;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   TextArea Markdown List Toggle Suite"   << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("TextAreaMarkdownListToggleTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "TextAreaMarkdownListToggleTest";
    cfg.width = 600;
    cfg.height = 300;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();

    auto area = std::make_shared<Area>("Markdown", 0, 0, 580, 280);
    window->AddChild(area);
    area->SetShowLineNumbers(false);
    area->SetHighlightCurrentLine(false);
    area->SetFontSize(24);
    area->GetStyle().selectionColor = kSelection;
    area->GetStyle().backgroundColor = kBackground;
    area->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
    area->SetFocus(true);

    std::cerr << "\n--- Two selected lines, on and off ---" << std::endl;
    area->SetText("title\none\ntwo\nend");
    area->SetSelection(LineColumnIndex{1, 0}, LineColumnIndex{2, 3});
    area->SetCursorPosition(LineColumnIndex{2, 3});
    area->ToggleMarkdownLineFormat(Format::BulletList, "list item");
    TestText("Bullets on both, no sample text", *area, "title\n- one\n- two\nend");
    TEST("...the button is pressed", area->HasMarkdownLineFormat(Format::BulletList));
    TEST("...both texts are still selected", area->GetSelectedText() == "one\n- two");
    area->ToggleMarkdownLineFormat(Format::NumberedList, "list item");
    TestText("Numbers instead", *area, "title\n1. one\n2. two\nend");
    TEST("...the caret stays at the end of its text",
         area->GetCursorPosition().lineIndex == 2 && area->GetCursorPosition().columnIndex == 6);
    area->ToggleMarkdownLineFormat(Format::NumberedList, "list item");
    TestText("The second click takes them off both", *area, "title\none\ntwo\nend");
    TEST("...and the selection is what it was", area->GetSelectedText() == "one\ntwo");
    TEST("...the button is up", !area->HasMarkdownLineFormat(Format::NumberedList));
    area->Undo();
    TestText("One undo brings the numbers back", *area, "title\n1. one\n2. two\nend");
    area->Undo();
    area->Undo();
    TestText("...and one step each the rest", *area, "title\none\ntwo\nend");

    std::cerr << "\n--- A selection that ends in front of a line ---" << std::endl;
    area->SetSelection(LineColumnIndex{1, 0}, LineColumnIndex{2, 0});
    area->ToggleMarkdownLineFormat(Format::BulletList, "list item");
    TestText("The line it ends in front of is not selected", *area, "title\n- one\ntwo\nend");

    std::cerr << "\n--- No selection ---" << std::endl;
    area->SetText("one\n\n1. two\nend");
    area->ClearSelection();
    area->SetCursorPosition(LineColumnIndex{0, 1});
    area->ToggleMarkdownLineFormat(Format::Checklist, "list item");
    TestText("The caret's line gets the marker, no sample text", *area, "- [ ] one\n\n1. two\nend");
    TEST("...nothing is selected", !area->HasSelection());
    TEST("...the caret stays behind its letter", area->GetCursorPosition().columnIndex == 7);
    area->SetCursorPosition(LineColumnIndex{3, 0});
    area->ToggleMarkdownLineFormat(Format::NumberedList, "list item");
    TestText("The number goes on from the list above", *area, "- [ ] one\n\n1. two\n2. end");

    std::cerr << "\n--- An empty line ---" << std::endl;
    const std::string sample = "\xD1\x8D\xD0\xBB\xD0\xB5\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x82";   // a translated one
    area->SetText("one\n\nend");
    area->ClearSelection();
    area->SetCursorPosition(LineColumnIndex{1, 0});
    area->ToggleMarkdownLineFormat(Format::BulletList, sample);
    TestText("It gets the sample text", *area, "one\n- " + sample + "\nend");
    TEST("...selected, to be typed over", area->GetSelectedText() == sample);
    area->ToggleMarkdownLineFormat(Format::BulletList, sample);
    TestText("The second click takes both away", *area, "one\n\nend");
    TEST("...with nothing left selected", !area->HasSelection());

    std::cerr << "\n--- A line stored in pieces ---" << std::endl;
    std::string longLine;
    while (longLine.size() < 40000) longLine += "word ";
    area->SetText("one\n" + longLine + "\nend");
    const int pieces = area->GetLineCount();
    area->SetSelection(LineColumnIndex{0, 0}, LineColumnIndex{pieces - 1, 3});
    area->SetCursorPosition(LineColumnIndex{pieces - 1, 3});
    area->ToggleMarkdownLineFormat(Format::BulletList);
    std::cerr << "   " << pieces << " lines stored" << std::endl;
    TEST("...it is in pieces", pieces > 3);
    TEST("One marker per line, not per piece", area->GetText() == "- one\n- " + longLine + "\n- end");
    TEST("...the selection reaches its end", area->GetSelectedText() == "one\n- " + longLine + "\n- end");
    area->ToggleMarkdownLineFormat(Format::BulletList);
    TEST("...and off again", area->GetText() == "one\n" + longLine + "\nend");

    std::cerr << "\n--- A marker that makes a line too long for its piece ---" << std::endl;
    {
        // A line is split past 12000 characters: the lengths around that.
        bool textKept = true, selectionKept = true, split = false;
        for (int length = 11990; length < 12004; ++length) {
            const std::string line(static_cast<size_t>(length), 'a');
            area->SetText(line + "\nend");
            const int stored = area->GetLineCount();
            area->SetSelection(LineColumnIndex{0, 0}, LineColumnIndex{stored - 1, 3});
            area->SetCursorPosition(LineColumnIndex{stored - 1, 3});
            area->ToggleMarkdownLineFormat(Format::Checklist);
            if (area->GetLineCount() != stored) split = true;
            if (area->GetText() != "- [ ] " + line + "\n- [ ] end") textKept = false;
            if (area->GetSelectedText() != line + "\n- [ ] end") selectionKept = false;
        }
        TEST("...one was split", split);
        TEST("The text is right", textKept);
        TEST("...and so is the selection", selectionKept);
    }

    std::cerr << "\n--- Read-only ---" << std::endl;
    area->SetText("one");
    area->SetReadOnly(true);
    area->ToggleMarkdownLineFormat(Format::BulletList, "list item");
    TestText("Nothing changes", *area, "one");
    area->SetReadOnly(false);

    std::cerr << "\n--- Two rows selected upwards ---" << std::endl;
    area->SetText("title\none\ntwo\n\nend");
    area->ClearSelection();
    window->UpdateAndRender();
    const Rect2Di first = area->LineColumnToCursorPos({1, 0});
    const Rect2Di second = area->LineColumnToCursorPos({2, 0});
    Mouse(*area, UCEventType::MouseDown, 200, second.y + second.height / 2);
    window->UpdateAndRender();
    Mouse(*area, UCEventType::MouseMove, 40, first.y + first.height / 2);
    window->UpdateAndRender();
    Mouse(*area, UCEventType::MouseMove, 1, first.y + first.height / 2);
    Mouse(*area, UCEventType::MouseUp, 1, first.y + first.height / 2);
    TEST("Both rows are selected, the caret on the first",
         area->GetSelectedText() == "one\ntwo" && area->GetCursorPosition().lineIndex == 1);
    area->ToggleMarkdownLineFormat(Format::BulletList);
    window->UpdateAndRender();
    const int markerWidth = area->LineColumnToCursorPos({1, 2}).x - 2;
    const auto firstMarker = MarkerPixels(*window, first.y, first.height, markerWidth);
    const auto secondMarker = MarkerPixels(*window, second.y, second.height, markerWidth);
    TEST("The first row's bullet looks like the second's", SamePixels(firstMarker, secondMarker));

    // Without the selection the caret's line is source again.
    area->ClearSelection();
    window->UpdateAndRender();
    const auto source = MarkerPixels(*window, first.y, first.height, markerWidth);
    TEST("...and is source again once nothing is selected", !SamePixels(source, secondMarker));

    std::cerr << "\n" << testCount - failCount << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
