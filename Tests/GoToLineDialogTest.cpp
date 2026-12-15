// Tests/GoToLineDialogTest.cpp
// UltraCanvasGoToLineDialog::ParseLineColumn: what the Go to Line field reads.
#include "UltraCanvasGoToLineDialog.h"
#include <cstdio>
#include <string>

using namespace UltraCanvas;

static int failures = 0;

static void Expect(const std::string& text, bool ok, int line = 0, int column = 0) {
    int l = -1, c = -1;
    const bool got = UltraCanvasGoToLineDialog::ParseLineColumn(text, l, c);
    if (got != ok || (ok && (l != line || c != column))) {
        std::printf("FAIL \"%s\": got %s %d:%d, want %s %d:%d\n", text.c_str(),
                    got ? "true" : "false", l, c, ok ? "true" : "false", line, column);
        ++failures;
    }
}

int main() {
    Expect("27", true, 27, 0);
    Expect("  27  ", true, 27, 0);
    Expect("27:5", true, 27, 5);
    Expect("27 : 5", true, 27, 5);
    Expect("27 5", true, 27, 5);
    Expect("27,5", true, 27, 5);
    Expect("1", true, 1, 0);
    Expect("", false);
    Expect("   ", false);
    Expect("abc", false);
    Expect("0", false);
    Expect("27:0", false);
    Expect("27:", false);
    Expect(":5", false);
    Expect("27x", false);
    Expect("27:5:3", false);
    Expect("-3", false);
    Expect("1234567890", false);   // too long to be a line
    if (failures == 0) std::printf("GoToLineDialogTest: all passed\n");
    return failures == 0 ? 0 : 1;
}
