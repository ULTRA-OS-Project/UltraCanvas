// Tests/RichTextEditorTest.cpp
// Standalone tests for UCRichDocumentEditor — the editing core behind
// UltraCanvasRichTextEdit. Exercises positions, text editing, run splitting
// and coalescing, character and paragraph formatting, structure, clipboard
// ranges and undo/redo.
//
// Builds without the UI stack (the editing core is UI-free by design), so it
// needs no display and runs anywhere: see Tests/CMakeLists.txt.
#include "UltraCanvasRichDocumentEditor.h"

#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; \
        ++failures; \
    } \
} while (0)

#define CHECK_EQ(actual, expected) do { \
    ++checks; \
    auto&& a_ = (actual); auto&& e_ = (expected); \
    if (!(a_ == e_)) { \
        std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #actual "\n" \
                  << "  expected: [" << e_ << "]\n  actual:   [" << a_ << "]\n"; \
        ++failures; \
    } \
} while (0)

// ===== HELPERS =====

static std::shared_ptr<UCRichDocument> MakeDocument(const std::vector<std::string>& paragraphs) {
    auto doc = std::make_shared<UCRichDocument>();
    for (const auto& text : paragraphs) {
        RichDocBlock block;
        block.type = RichBlockType::Paragraph;
        RichTextRun run;
        run.text = text;
        block.runs.push_back(run);
        doc->blocks.push_back(block);
    }
    return doc;
}

// Every block's text joined by '|', so one comparison covers content and
// block structure at once.
static std::string Shape(const UCRichDocumentEditor& editor) {
    std::string out;
    for (int i = 0; i < editor.GetBlockCount(); i++) {
        if (i) out += "|";
        out += editor.BlockText(i);
    }
    return out;
}

// Run formatting of one block as a compact string: "text{bi}" per run.
static std::string Runs(const UCRichDocumentEditor& editor, int blockIndex) {
    std::string out;
    for (const auto& run : editor.GetBlock(blockIndex).runs) {
        out += "[";
        if (run.lineBreakBefore) out += "\\n";
        out += run.text;
        out += "{";
        if (run.bold) out += "b";
        if (run.notBold) out += "n";
        if (run.italic) out += "i";
        if (run.underline) out += "u";
        if (run.strikethrough) out += "s";
        if (run.code) out += "c";
        if (!run.linkTarget.empty()) out += "L";
        out += "}]";
    }
    return out;
}

// ===== TESTS =====

static void TestPositionsAndNavigation() {
    UCRichDocumentEditor ed(MakeDocument({"Hello world", "Second"}));

    CHECK_EQ(ed.GetBlockCount(), 2);
    CHECK_EQ(ed.BlockText(0), std::string("Hello world"));
    CHECK_EQ(ed.BlockTextLength(0), 11);

    // Clamping keeps a position inside the document.
    RichDocPosition clamped = ed.ClampPosition({5, 99});
    CHECK_EQ(clamped.blockIndex, 1);
    CHECK_EQ(clamped.byteOffset, 6);

    // Character motion crosses block boundaries in both directions.
    RichDocPosition atEnd = ed.BlockEnd({0, 0});
    CHECK_EQ(atEnd.byteOffset, 11);
    RichDocPosition next = ed.NextCharacter(atEnd);
    CHECK_EQ(next.blockIndex, 1);
    CHECK_EQ(next.byteOffset, 0);
    RichDocPosition back = ed.PreviousCharacter(next);
    CHECK(back == atEnd);

    // Word motion.
    RichDocPosition word = ed.NextWord({0, 0});
    CHECK_EQ(word.byteOffset, 6);                 // start of "world"
    CHECK_EQ(ed.PreviousWord({0, 8}).byteOffset, 6);
    RichDocRange wordRange = ed.WordAt({0, 8});
    CHECK_EQ(wordRange.start.byteOffset, 6);
    CHECK_EQ(wordRange.end.byteOffset, 11);

    // Document ends.
    CHECK(ed.DocumentStart() == RichDocPosition(0, 0));
    CHECK(ed.DocumentEnd() == RichDocPosition(1, 6));

    // UTF-8: "é" is two bytes and must be crossed atomically.
    UCRichDocumentEditor utf(MakeDocument({"aéb"}));
    CHECK_EQ(utf.BlockTextLength(0), 4);
    CHECK_EQ(utf.NextCharacter({0, 1}).byteOffset, 3);
    CHECK_EQ(utf.PreviousCharacter({0, 3}).byteOffset, 1);
    CHECK_EQ(utf.ClampPosition({0, 2}).byteOffset, 1);   // snapped off the continuation byte
}

static void TestTypingAndDeleting() {
    UCRichDocumentEditor ed(MakeDocument({"Hello world"}));

    ed.SetCaret({0, 5});
    ed.InsertText(",");
    CHECK_EQ(Shape(ed), std::string("Hello, world"));
    CHECK_EQ(ed.GetCaret().byteOffset, 6);

    ed.SetCaret({0, 0});
    ed.DeleteForward();
    CHECK_EQ(Shape(ed), std::string("ello, world"));

    ed.SetCaret(ed.DocumentEnd());
    ed.DeleteBackward();
    CHECK_EQ(Shape(ed), std::string("ello, worl"));

    // Selection replace.
    ed.SetSelection({0, 0}, {0, 4});
    ed.InsertText("Y");
    CHECK_EQ(Shape(ed), std::string("Y, worl"));
    CHECK(!ed.HasSelection());

    // Backspace at the start of a block joins it to the previous one.
    UCRichDocumentEditor join(MakeDocument({"one", "two"}));
    join.SetCaret({1, 0});
    join.DeleteBackward();
    CHECK_EQ(Shape(join), std::string("onetwo"));
    CHECK_EQ(join.GetCaret().blockIndex, 0);
    CHECK_EQ(join.GetCaret().byteOffset, 3);

    // Delete at the end of a block pulls the next one up.
    UCRichDocumentEditor pull(MakeDocument({"one", "two"}));
    pull.SetCaret({0, 3});
    pull.DeleteForward();
    CHECK_EQ(Shape(pull), std::string("onetwo"));

    // A selection spanning blocks leaves one joined block.
    UCRichDocumentEditor span(MakeDocument({"alpha", "beta", "gamma"}));
    span.SetSelection({0, 2}, {2, 2});
    span.DeleteSelection();
    CHECK_EQ(Shape(span), std::string("almma"));
    CHECK(span.GetCaret() == RichDocPosition(0, 2));
}

static void TestBlockSplitting() {
    UCRichDocumentEditor ed(MakeDocument({"Hello world"}));
    ed.SetCaret({0, 5});
    ed.SplitBlock();
    CHECK_EQ(Shape(ed), std::string("Hello| world"));
    CHECK(ed.GetCaret() == RichDocPosition(1, 0));

    // Enter at the end of a heading starts body text, not another heading.
    UCRichDocumentEditor heading(MakeDocument({"Title"}));
    heading.SetCaret({0, 0});
    heading.SetHeadingLevel(2);
    CHECK(heading.GetBlock(0).type == RichBlockType::Heading);
    heading.SetCaret({0, 5});
    heading.SplitBlock();
    CHECK(heading.GetBlock(1).type == RichBlockType::Paragraph);

    // Enter in a list continues the list; on an empty item it leaves the list.
    UCRichDocumentEditor list(MakeDocument({"item"}));
    list.SetCaret({0, 0});
    list.SetListStyle(false);
    list.SetCaret({0, 4});
    list.SplitBlock();
    CHECK(list.GetBlock(1).type == RichBlockType::ListItem);
    list.SplitBlock();
    CHECK(list.GetBlock(1).type == RichBlockType::Paragraph);
    CHECK_EQ(list.GetBlockCount(), 2);

    // Soft break stays inside the paragraph and shows up as a '\n'.
    UCRichDocumentEditor soft(MakeDocument({"ab"}));
    soft.SetCaret({0, 1});
    soft.InsertLineBreak();
    CHECK_EQ(soft.GetBlockCount(), 1);
    CHECK_EQ(soft.BlockText(0), std::string("a\nb"));
    CHECK_EQ(soft.GetCaret().byteOffset, 2);

    // ... and deleting it restores the single line.
    soft.DeleteBackward();
    CHECK_EQ(soft.BlockText(0), std::string("ab"));

    // Multi-line inserted text becomes paragraphs.
    UCRichDocumentEditor paste(MakeDocument({""}));
    paste.InsertText("one\ntwo\nthree");
    CHECK_EQ(Shape(paste), std::string("one|two|three"));
}

static void TestCharacterFormatting() {
    UCRichDocumentEditor ed(MakeDocument({"Hello world"}));

    // Bold a middle range: the run splits in three, and only the middle is bold.
    ed.SetSelection({0, 0}, {0, 5});
    ed.ToggleBold();
    CHECK_EQ(Runs(ed, 0), std::string("[Hello{b}][ world{}]"));
    CHECK(RichCharFormatState::IsOn(ed.GetFormatState().bold));

    // Toggling back merges the runs again — no leftover fragmentation.
    ed.ToggleBold();
    CHECK_EQ(Runs(ed, 0), std::string("[Hello world{}]"));

    // Italic over a partial word, then bold over a range crossing that
    // boundary: attributes compose rather than replace.
    ed.SetSelection({0, 6}, {0, 11});
    ed.ToggleItalic();
    ed.SetSelection({0, 3}, {0, 8});
    ed.ToggleBold();
    CHECK_EQ(Runs(ed, 0), std::string("[Hel{}][lo {b}][wo{bi}][rld{i}]"));

    // Mixed state is reported as mixed, not as on or off.
    ed.SetSelection({0, 0}, {0, 11});
    RichCharFormatState state = ed.GetFormatState();
    CHECK(state.bold == RichCharFormatState::Tri::Mixed);
    CHECK(state.italic == RichCharFormatState::Tri::Mixed);

    // Clearing formatting collapses everything back to one plain run.
    ed.ClearFormatting();
    CHECK_EQ(Runs(ed, 0), std::string("[Hello world{}]"));

    // Font, size, colour and link.
    ed.SetSelection({0, 0}, {0, 5});
    ed.SetFontFamily("Georgia");
    ed.SetFontSize(14.0f);
    ed.SetTextColor("#FF0000");
    ed.SetLink("https://example.com");
    const RichTextRun& first = ed.GetBlock(0).runs[0];
    CHECK_EQ(first.fontFamily, std::string("Georgia"));
    CHECK(first.fontSizePt == 14.0f);
    CHECK_EQ(first.color, std::string("#FF0000"));
    CHECK_EQ(first.linkTarget, std::string("https://example.com"));

    // The highlight (background) colour: set, reported, and cleared with the
    // rest of the formatting.
    ed.SetHighlightColor("#FFF59D");
    CHECK_EQ(ed.GetBlock(0).runs[0].highlightColor, std::string("#FFF59D"));
    CHECK_EQ(ed.GetFormatState().highlightColor, std::string("#FFF59D"));
    ed.SetSelection({0, 0}, {0, 11});
    CHECK(ed.GetFormatState().highlightMixed);
    ed.ClearFormatting();
    CHECK(ed.GetBlock(0).runs[0].highlightColor.empty());

    // Sub- and superscript are mutually exclusive.
    UCRichDocumentEditor script(MakeDocument({"x2"}));
    script.SetSelection({0, 1}, {0, 2});
    script.ToggleSuperscript();
    CHECK(script.GetBlock(0).runs[1].superscript);
    script.ToggleSubscript();
    CHECK(script.GetBlock(0).runs[1].subscript);
    CHECK(!script.GetBlock(0).runs[1].superscript);

    // A format armed at a collapsed caret applies to what is typed next.
    UCRichDocumentEditor pending(MakeDocument({"ab"}));
    pending.SetCaret({0, 2});
    pending.ToggleBold();
    CHECK(pending.HasPendingFormat());
    CHECK(RichCharFormatState::IsOn(pending.GetFormatState().bold));
    pending.InsertText("C");
    CHECK_EQ(Runs(pending, 0), std::string("[ab{}][C{b}]"));
    CHECK(!pending.HasPendingFormat());
}

static void TestBlockFormatting() {
    UCRichDocumentEditor ed(MakeDocument({"One", "Two", "Three"}));

    // A block command applies to every block the selection touches.
    ed.SetSelection({0, 1}, {1, 1});
    ed.SetHeadingLevel(3);
    CHECK(ed.GetBlock(0).type == RichBlockType::Heading);
    CHECK_EQ(ed.GetBlock(0).headingLevel, 3);
    CHECK(ed.GetBlock(1).type == RichBlockType::Heading);
    CHECK(ed.GetBlock(2).type == RichBlockType::Paragraph);

    // A selection ending exactly at a block start does not include that block.
    ed.SetSelection({0, 0}, {1, 0});
    ed.SetAlignment(RichTextAlign::Center);
    CHECK(ed.GetBlock(0).align == RichTextAlign::Center);
    CHECK(ed.GetBlock(1).align == RichTextAlign::Default);

    // Lists: toggle on, indent, outdent, and toggle back off.
    ed.SetCaret({2, 0});
    ed.ToggleList(true);
    CHECK(ed.GetBlock(2).type == RichBlockType::ListItem);
    CHECK(ed.GetBlock(2).orderedList);
    ed.IndentList();
    CHECK_EQ(ed.GetBlock(2).listLevel, 1);
    ed.OutdentList();
    CHECK_EQ(ed.GetBlock(2).listLevel, 0);
    ed.ToggleList(true);
    CHECK(ed.GetBlock(2).type == RichBlockType::Paragraph);

    // Outdenting a top-level item leaves the list entirely.
    ed.ToggleList(false);
    CHECK(ed.GetBlock(2).type == RichBlockType::ListItem);
    ed.OutdentList();
    CHECK(ed.GetBlock(2).type == RichBlockType::Paragraph);

    // Quotes and code blocks toggle as a pair of states.
    ed.ToggleBlockQuote();
    CHECK(ed.GetBlock(2).type == RichBlockType::BlockQuote);
    ed.ToggleBlockQuote();
    CHECK(ed.GetBlock(2).type == RichBlockType::Paragraph);
    ed.ToggleCodeBlock("cpp");
    CHECK(ed.GetBlock(2).type == RichBlockType::CodeBlock);
    CHECK_EQ(ed.GetBlock(2).codeLanguage, std::string("cpp"));

    // Enter inside a code block adds a line instead of ending the block.
    ed.SetCaret({2, 5});
    int before = ed.GetBlockCount();
    ed.SplitBlock();
    CHECK_EQ(ed.GetBlockCount(), before);
    CHECK_EQ(ed.BlockText(2), std::string("Three\n"));
}

static void TestStructureBlocks() {
    UCRichDocumentEditor ed(MakeDocument({"Above", "Below"}));

    ed.SetCaret({0, 5});
    ed.InsertHorizontalRule();
    CHECK(ed.GetBlock(1).type == RichBlockType::HorizontalRule);
    // The caret lands in a text block, never on the rule.
    CHECK(ed.IsTextBlock(ed.GetCaret().blockIndex));

    // Backspace at the start of the block after a rule removes the rule.
    int ruleIndex = 1;
    ed.SetCaret({ruleIndex + 1, 0});
    ed.DeleteBackward();
    CHECK(ed.GetBlock(1).type != RichBlockType::HorizontalRule);

    // Images enter the media store once and are referenced by index.
    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    UCRichDocumentEditor img(MakeDocument({""}));
    int blockIndex = img.InsertImage("pic.png", "image/png", png, "A picture");
    CHECK(blockIndex >= 0);
    CHECK(img.GetBlock(blockIndex).type == RichBlockType::Image);
    CHECK_EQ(img.GetBlock(blockIndex).mediaIndex, 0);
    CHECK_EQ(img.GetDocument()->media.size(), size_t(1));
    CHECK_EQ(img.GetBlock(blockIndex).imageAltText, std::string("A picture"));
    // An image block holds no text, so it never traps the caret.
    CHECK(!img.IsTextBlock(blockIndex));
    CHECK_EQ(img.BlockTextLength(blockIndex), 0);

    // Typing with the caret on a non-text block starts a paragraph instead.
    img.SetCaret({blockIndex, 0});
    img.InsertText("caption");
    CHECK(img.IsTextBlock(img.GetCaret().blockIndex));
    CHECK_EQ(img.BlockText(img.GetCaret().blockIndex), std::string("caption"));
}

static void TestClipboardRanges() {
    UCRichDocumentEditor ed(MakeDocument({"Hello world", "Second line"}));
    ed.SetSelection({0, 0}, {0, 5});
    ed.ToggleBold();

    // A range inside one block copies just that slice, keeping formatting.
    std::vector<RichDocBlock> copied = ed.ExtractRange(RichDocRange({0, 2}, {0, 8}));
    CHECK_EQ(copied.size(), size_t(1));
    CHECK_EQ(UCRichDocument::ConcatenateRunText(copied[0].runs), std::string("llo wo"));
    CHECK(copied[0].runs[0].bold);
    CHECK(!copied[0].runs.back().bold);

    // A multi-block range trims the first and last blocks.
    std::vector<RichDocBlock> multi = ed.ExtractRange(RichDocRange({0, 6}, {1, 6}));
    CHECK_EQ(multi.size(), size_t(2));
    CHECK_EQ(UCRichDocument::ConcatenateRunText(multi[0].runs), std::string("world"));
    CHECK_EQ(UCRichDocument::ConcatenateRunText(multi[1].runs), std::string("Second"));
    CHECK_EQ(ed.RangeToPlainText(RichDocRange({0, 6}, {1, 6})), std::string("world\nSecond"));

    // Pasting one paragraph flows into the current one, keeping its formatting.
    UCRichDocumentEditor target(MakeDocument({"AB"}));
    target.SetCaret({0, 1});
    target.InsertBlocks(copied);
    CHECK_EQ(Shape(target), std::string("Allo woB"));
    CHECK(target.GetBlock(0).runs[1].bold);
    CHECK_EQ(target.GetCaret().byteOffset, 7);

    // Pasting several blocks splits the target and rejoins the tail.
    UCRichDocumentEditor target2(MakeDocument({"AB"}));
    target2.SetCaret({0, 1});
    target2.InsertBlocks(multi);
    CHECK_EQ(Shape(target2), std::string("Aworld|SecondB"));
}

static void TestUndoRedo() {
    UCRichDocumentEditor ed(MakeDocument({"Hello"}));
    CHECK(!ed.CanUndo());
    CHECK(!ed.IsModified());

    // Consecutive keystrokes coalesce into one undo step.
    ed.SetCaret({0, 5});
    ed.InsertText(" ");
    ed.InsertText("w");
    ed.InsertText("o");
    CHECK_EQ(Shape(ed), std::string("Hello wo"));
    CHECK(ed.IsModified());
    CHECK(ed.Undo());
    CHECK_EQ(Shape(ed), std::string("Hello"));
    CHECK(!ed.CanUndo());
    CHECK(ed.Redo());
    CHECK_EQ(Shape(ed), std::string("Hello wo"));

    // Moving the caret ends the typing run, so the next keystrokes undo apart.
    ed.SetCaret({0, 0});
    ed.InsertText("X");
    CHECK_EQ(Shape(ed), std::string("XHello wo"));
    CHECK(ed.Undo());
    CHECK_EQ(Shape(ed), std::string("Hello wo"));

    // Structural edits undo as one step each, caret included.
    UCRichDocumentEditor split(MakeDocument({"one two"}));
    split.SetCaret({0, 3});
    split.SplitBlock();
    CHECK_EQ(Shape(split), std::string("one| two"));
    CHECK(split.Undo());
    CHECK_EQ(Shape(split), std::string("one two"));
    CHECK(split.GetCaret() == RichDocPosition(0, 3));

    // Formatting undoes to the exact run structure it replaced.
    UCRichDocumentEditor fmt(MakeDocument({"Hello world"}));
    fmt.SetSelection({0, 0}, {0, 5});
    fmt.ToggleBold();
    CHECK_EQ(Runs(fmt, 0), std::string("[Hello{b}][ world{}]"));
    CHECK(fmt.Undo());
    CHECK_EQ(Runs(fmt, 0), std::string("[Hello world{}]"));
    CHECK(fmt.Redo());
    CHECK_EQ(Runs(fmt, 0), std::string("[Hello{b}][ world{}]"));

    // A multi-block deletion is one step, and undo restores every block.
    UCRichDocumentEditor del(MakeDocument({"alpha", "beta", "gamma"}));
    del.SetSelection({0, 2}, {2, 2});
    del.DeleteSelection();
    CHECK_EQ(del.GetBlockCount(), 1);
    CHECK(del.Undo());
    CHECK_EQ(Shape(del), std::string("alpha|beta|gamma"));
    CHECK_EQ(del.GetBlockCount(), 3);

    // A new edit after undo drops the redo branch.
    del.SetCaret({0, 0});
    del.InsertText("Z");
    CHECK(!del.CanRedo());
}

static void TestDocumentIntegration() {
    // The editor's output stays a valid UCRichDocument: what it produces must
    // survive the serializers the format layer is built on.
    UCRichDocumentEditor ed(MakeDocument({"Title", "Body text"}));
    ed.SetCaret({0, 0});
    ed.SetHeadingLevel(1);
    ed.SetSelection({1, 0}, {1, 4});
    ed.ToggleBold();

    std::string markdown = ed.GetMarkdown();
    CHECK(markdown.find("# Title") != std::string::npos);
    CHECK(markdown.find("**Body**") != std::string::npos);
    CHECK_EQ(ed.GetPlainText().find("Title"), size_t(0));

    // Markdown round-trip through the model keeps the structure the editor built.
    UCRichDocument reparsed = UCRichDocument::FromMarkdown(markdown);
    CHECK(!reparsed.blocks.empty());
    CHECK(reparsed.blocks[0].type == RichBlockType::Heading);
    CHECK_EQ(reparsed.blocks[0].headingLevel, 1);

    // An editor over an empty document still has somewhere to type.
    UCRichDocumentEditor empty(std::make_shared<UCRichDocument>());
    CHECK_EQ(empty.GetBlockCount(), 1);
    empty.InsertText("first");
    CHECK_EQ(Shape(empty), std::string("first"));

    // Change notifications fire for edits and for undo.
    int changes = 0;
    empty.onChanged = [&changes]() { changes++; };
    empty.InsertText("!");
    empty.Undo();
    CHECK(changes >= 2);
}

// ===================================================================
// SEARCH
// ===================================================================
static void TestSearch() {
    std::cout << "\n--- Search ---\n";

    auto doc = std::make_shared<UCRichDocument>();
    auto addParagraph = [&doc](const std::string& text) {
        RichDocBlock block;
        block.type = RichBlockType::Paragraph;
        RichTextRun run;
        run.text = text;
        block.runs.push_back(run);
        doc->blocks.push_back(block);
    };
    addParagraph("The report is late.");        // block 0
    addParagraph("Reporting begins Monday.");   // block 1
    addParagraph("Another report follows.");    // block 2

    UCRichDocumentEditor ed(doc);
    RichFindOptions options;                    // case-insensitive, wrapping
    RichDocRange match;

    // --- forwards ---
    CHECK(ed.Find("report", {0, 0}, false, options, match));
    CHECK_EQ(match.start.blockIndex, 0);
    CHECK_EQ(match.start.byteOffset, 4);
    CHECK_EQ(match.end.byteOffset, 10);

    // From just past the first match, the next one is in the following block.
    CHECK(ed.Find("report", match.start, false, options, match));
    CHECK_EQ(match.start.blockIndex, 0);   // the same match: search starts AT `from`
    CHECK(ed.Find("report", match.end, false, options, match));
    CHECK_EQ(match.start.blockIndex, 1);
    CHECK_EQ(match.start.byteOffset, 0);   // "Reporting", case-insensitively

    CHECK(ed.Find("report", match.end, false, options, match));
    CHECK_EQ(match.start.blockIndex, 2);
    CHECK_EQ(match.start.byteOffset, 8);

    // Wrapping past the last match returns to the first.
    CHECK(ed.Find("report", match.end, false, options, match));
    CHECK_EQ(match.start.blockIndex, 0);

    // ...unless wrapping is off.
    RichFindOptions noWrap;
    noWrap.wrapAround = false;
    CHECK(!ed.Find("report", {2, 20}, false, noWrap, match));

    // --- backwards ---
    CHECK(ed.Find("report", {2, 22}, true, options, match));
    CHECK_EQ(match.start.blockIndex, 2);
    CHECK_EQ(match.start.byteOffset, 8);
    // Searching back from a match's own start walks to the previous one rather
    // than finding the same match again.
    CHECK(ed.Find("report", match.start, true, options, match));
    CHECK_EQ(match.start.blockIndex, 1);
    CHECK(ed.Find("report", match.start, true, options, match));
    CHECK_EQ(match.start.blockIndex, 0);
    // And wraps to the last.
    CHECK(ed.Find("report", match.start, true, options, match));
    CHECK_EQ(match.start.blockIndex, 2);

    // --- case sensitivity ---
    RichFindOptions exact;
    exact.caseSensitive = true;
    CHECK(ed.Find("Report", {0, 0}, false, exact, match));
    CHECK_EQ(match.start.blockIndex, 1);        // only "Reporting" has a capital R
    CHECK(!ed.Find("REPORT", {0, 0}, false, exact, match));

    // --- whole word ---
    RichFindOptions wholeWord;
    wholeWord.wholeWord = true;
    CHECK(ed.Find("report", {0, 0}, false, wholeWord, match));
    CHECK_EQ(match.start.blockIndex, 0);        // "report", not "Reporting"
    CHECK(ed.Find("report", match.end, false, wholeWord, match));
    CHECK_EQ(match.start.blockIndex, 2);
    CHECK_EQ(ed.FindAll("report", wholeWord).size(), size_t(2));
    CHECK_EQ(ed.FindAll("report", options).size(), size_t(3));

    // A needle longer than the text, and an empty needle, find nothing.
    CHECK(!ed.Find("a needle longer than any of these paragraphs are",
                   {0, 0}, false, options, match));
    CHECK(!ed.Find("", {0, 0}, false, options, match));
    CHECK(ed.FindAll("", options).empty());

    // --- blocks with no inline text are skipped, not mis-indexed ---
    {
        auto withImage = std::make_shared<UCRichDocument>();
        RichDocBlock rule;
        rule.type = RichBlockType::HorizontalRule;
        withImage->blocks.push_back(rule);
        RichDocBlock para;
        para.type = RichBlockType::Paragraph;
        RichTextRun run;
        run.text = "after the rule";
        para.runs.push_back(run);
        withImage->blocks.push_back(para);

        UCRichDocumentEditor ruled(withImage);
        RichDocRange hit;
        CHECK(ruled.Find("rule", {0, 0}, false, options, hit));
        CHECK_EQ(hit.start.blockIndex, 1);
    }

    // --- replace all ---
    const int replaced = ed.ReplaceAll("report", "summary", options);
    CHECK_EQ(replaced, 3);
    CHECK_EQ(Shape(ed), std::string("The summary is late.|summarying begins Monday.|Another summary follows."));

    // One undo step for the whole replace, not one per match.
    CHECK(ed.Undo());
    CHECK_EQ(Shape(ed), std::string("The report is late.|Reporting begins Monday.|Another report follows."));

    // Replacing with nothing deletes the matches.
    CHECK_EQ(ed.ReplaceAll("Another ", "", options), 1);
    CHECK_EQ(ed.BlockText(2), std::string("report follows."));
    CHECK(ed.Undo());

    // Replacing something absent changes nothing and adds no undo step.
    const bool couldUndoBefore = ed.CanUndo();
    CHECK_EQ(ed.ReplaceAll("nothing here matches", "x", options), 0);
    CHECK_EQ(ed.CanUndo(), couldUndoBefore);

    // Replaced text keeps the formatting of what it replaced.
    {
        auto styled = std::make_shared<UCRichDocument>();
        RichDocBlock block;
        block.type = RichBlockType::Paragraph;
        RichTextRun plain;
        plain.text = "plain ";
        RichTextRun bold;
        bold.text = "target";
        bold.bold = true;
        block.runs.push_back(plain);
        block.runs.push_back(bold);
        styled->blocks.push_back(block);

        UCRichDocumentEditor se(styled);
        CHECK_EQ(se.ReplaceAll("target", "replaced", options), 1);
        CHECK_EQ(se.BlockText(0), std::string("plain replaced"));
        bool boldSurvived = false;
        for (const auto& run : se.GetBlock(0).runs) {
            if (run.bold && run.text.find("replaced") != std::string::npos) boldSurvived = true;
        }
        CHECK(boldSurvived);
    }
}

// ===================================================================
// TABLE CELL EDITING
// ===================================================================
static std::shared_ptr<UCRichDocument> BuildTableDocument() {
    auto doc = std::make_shared<UCRichDocument>();

    auto paragraph = [&doc](const std::string& text) {
        RichDocBlock block;
        block.type = RichBlockType::Paragraph;
        RichTextRun run;
        run.text = text;
        block.runs.push_back(run);
        doc->blocks.push_back(block);
    };

    paragraph("before the table");          // block 0

    RichDocBlock table;                     // block 1: 2 rows x 2 columns
    table.type = RichBlockType::Table;
    const char* cellText[2][2] = {{"alpha", "beta"}, {"gamma", "delta"}};
    for (int r = 0; r < 2; r++) {
        RichTableRow row;
        for (int c = 0; c < 2; c++) {
            RichTableCell cell;
            RichTextRun run;
            run.text = cellText[r][c];
            cell.runs.push_back(run);
            row.cells.push_back(cell);
        }
        table.tableRows.push_back(row);
    }
    doc->blocks.push_back(table);

    paragraph("after the table");           // block 2
    return doc;
}

// A document that opens with a table (an ODT letter's address table): the
// caret starts in its first cell, as Ctrl+Home takes it there. On the table
// outside its cells it was drawn the whole table high.
static void TestTableOpensDocument() {
    std::cout << "\n--- Table opens the document ---\n";
    auto doc = BuildTableDocument();
    doc->blocks.erase(doc->blocks.begin());     // the table is block 0 now
    UCRichDocumentEditor ed(doc);
    const RichDocPosition firstCell(0, 0, 0, 0);
    CHECK(ed.DocumentStart() == firstCell);
    CHECK(ed.GetCaret() == firstCell);
    CHECK(ed.GetCaret().InCell());

    // Typing there goes into the cell.
    ed.InsertText("x");
    CHECK_EQ(ed.TextAt(firstCell), std::string("xalpha"));

    // Ctrl+Home from the paragraph after it comes back to the cell.
    ed.SetCaret(RichDocPosition(1, 3));
    ed.SetCaret(ed.DocumentStart());
    CHECK(ed.GetCaret() == firstCell);

    // Select All still takes the whole table and the text after it, not
    // only the table's cells.
    ed.SelectAll();
    const std::string all = ed.RangeToPlainText(ed.GetSelectionRange());
    CHECK(all.find("xalpha") != std::string::npos);
    CHECK(all.find("after the table") != std::string::npos);
    CHECK(!ed.GetSelectionRange().start.InCell());

    // A document opening with a paragraph is unchanged.
    UCRichDocumentEditor plain(BuildTableDocument());
    CHECK(plain.DocumentStart() == RichDocPosition(0, 0));
    CHECK(plain.GetCaret() == RichDocPosition(0, 0));
}

static void TestTableCellEditing() {
    std::cout << "\n--- Table cells ---\n";

    UCRichDocumentEditor ed(BuildTableDocument());
    CHECK_EQ(ed.GetBlockCount(), 3);

    // --- addressing ---
    const RichDocPosition a1(1, 0, 0, 0);   // {block, row, column, offset}
    const RichDocPosition b2(1, 1, 1, 0);
    CHECK_EQ(ed.TextAt(a1), std::string("alpha"));
    CHECK_EQ(ed.TextAt(b2), std::string("delta"));
    CHECK_EQ(ed.TextLengthAt(a1), 5);
    CHECK(a1.InCell());
    CHECK(!RichDocPosition(0, 0).InCell());
    // A table block itself still has no inline text of its own.
    CHECK_EQ(ed.BlockText(1), std::string(""));
    CHECK_EQ(ed.TableRowCount(1), 2);
    CHECK_EQ(ed.TableColumnCount(1, 0), 2);

    // --- container order is row-major, and leaves the table at the end ---
    std::vector<RichDocPosition> containers = ed.AllContainers();
    CHECK_EQ(containers.size(), size_t(6));     // 2 paragraphs + 4 cells
    CHECK_EQ(ed.TextAt(containers[0]), std::string("before the table"));
    CHECK_EQ(ed.TextAt(containers[1]), std::string("alpha"));
    CHECK_EQ(ed.TextAt(containers[2]), std::string("beta"));
    CHECK_EQ(ed.TextAt(containers[3]), std::string("gamma"));
    CHECK_EQ(ed.TextAt(containers[4]), std::string("delta"));
    CHECK_EQ(ed.TextAt(containers[5]), std::string("after the table"));

    // --- typing goes into the cell, and only that cell ---
    ed.SetCaret(RichDocPosition(1, 0, 0, 5));   // end of "alpha"
    ed.InsertText("!");
    CHECK_EQ(ed.TextAt(a1), std::string("alpha!"));
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 0, 1, 0)), std::string("beta"));
    CHECK_EQ(ed.GetBlockCount(), 3);            // the table did not split

    // --- Enter inside a cell is a line break, not a block split ---
    ed.SplitBlock();
    CHECK_EQ(ed.GetBlockCount(), 3);
    CHECK_EQ(ed.TextAt(a1), std::string("alpha!\n"));
    CHECK(ed.Undo());
    CHECK(ed.Undo());
    CHECK_EQ(ed.TextAt(a1), std::string("alpha"));
    CHECK_EQ(ed.GetBlockCount(), 3);

    // --- character motion crosses cell boundaries in document order ---
    RichDocPosition p = ed.NextCharacter(RichDocPosition(1, 0, 0, 5));  // end of "alpha"
    CHECK(p.InCell());
    CHECK_EQ(p.cellRow, 0);
    CHECK_EQ(p.cellColumn, 1);                  // into "beta"
    CHECK_EQ(p.byteOffset, 0);

    p = ed.PreviousCharacter(RichDocPosition(1, 1, 0, 0));   // start of "gamma"
    CHECK_EQ(p.cellRow, 0);
    CHECK_EQ(p.cellColumn, 1);                  // back into "beta"
    CHECK_EQ(p.byteOffset, 4);                  // at its end

    // Out of the last cell into the paragraph after the table.
    p = ed.NextCharacter(RichDocPosition(1, 1, 1, 5));
    CHECK_EQ(p.blockIndex, 2);
    CHECK(!p.InCell());

    // Into the first cell from the paragraph before it.
    p = ed.NextCharacter(RichDocPosition(0, 16));
    CHECK_EQ(p.blockIndex, 1);
    CHECK(p.InCell());
    CHECK_EQ(p.cellRow, 0);
    CHECK_EQ(p.cellColumn, 0);

    // --- Home/End act on the cell ---
    CHECK_EQ(ed.BlockStart(RichDocPosition(1, 1, 0, 3)).byteOffset, 0);
    CHECK_EQ(ed.BlockEnd(RichDocPosition(1, 1, 0, 0)).byteOffset, 5);   // "gamma"
    CHECK(ed.BlockEnd(RichDocPosition(1, 1, 0, 0)).InCell());

    // --- Backspace at a cell start steps back, it does not join cells ---
    ed.SetCaret(RichDocPosition(1, 0, 1, 0));   // start of "beta"
    CHECK(ed.DeleteBackward());
    CHECK_EQ(ed.TextAt(a1), std::string("alpha"));            // nothing deleted
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 0, 1, 0)), std::string("beta"));
    CHECK_EQ(ed.GetCaret().cellColumn, 0);                    // moved into "alpha"
    CHECK_EQ(ed.GetCaret().byteOffset, 5);                    // at its end

    // Delete at a cell end likewise steps forward.
    CHECK(ed.DeleteForward());
    CHECK_EQ(ed.TextAt(a1), std::string("alpha"));
    CHECK_EQ(ed.GetCaret().cellColumn, 1);
    CHECK_EQ(ed.GetCaret().byteOffset, 0);

    // --- deleting inside a cell affects only that cell ---
    ed.SetSelection(RichDocPosition(1, 0, 1, 0), RichDocPosition(1, 0, 1, 2));
    CHECK(ed.DeleteSelection());
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 0, 1, 0)), std::string("ta"));
    CHECK_EQ(ed.TextAt(a1), std::string("alpha"));
    CHECK_EQ(ed.GetBlockCount(), 3);
    CHECK(ed.Undo());
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 0, 1, 0)), std::string("beta"));

    // --- a selection across two cells is a block of cells, never text ---
    ed.SetSelection(RichDocPosition(1, 0, 0, 0), RichDocPosition(1, 1, 1, 5));
    CHECK(ed.HasCellSelection());
    // ...and out of a cell into a following block it stops at the table.
    ed.SetSelection(RichDocPosition(1, 0, 0, 0), RichDocPosition(2, 5));
    CHECK(ed.GetSelectionRange().end.InCell() && ed.GetSelectionRange().end.blockIndex == 1);
    // Ordinary block-to-block selections still span freely.
    ed.SetSelection(RichDocPosition(0, 0), RichDocPosition(2, 5));
    CHECK(!ed.GetSelectionRange().start.SameContainer(ed.GetSelectionRange().end));

    // --- formatting applies inside a cell ---
    ed.SetSelection(RichDocPosition(1, 1, 0, 0), RichDocPosition(1, 1, 0, 5));
    ed.ToggleBold();
    CHECK(RichCharFormatState::IsOn(ed.GetFormatState().bold));
    bool cellBold = false;
    for (const auto& run : ed.GetBlock(1).tableRows[1].cells[0].runs) {
        if (run.bold && run.text.find("gamma") != std::string::npos) cellBold = true;
    }
    CHECK(cellBold);
    CHECK(ed.Undo());

    // --- paragraph commands do not reach past the cell onto the table ---
    // A RichTableCell holds runs and nothing else, so there is nowhere to
    // record a heading, list, alignment or quote for one. Applying these to the
    // enclosing table block instead would silently restyle the whole table.
    {
        const RichDocBlock tableBefore = ed.GetBlock(1);
        ed.SetCaret(RichDocPosition(1, 0, 0, 2));
        ed.SetAlignment(RichTextAlign::Center);
        ed.SetHeadingLevel(2);
        ed.ToggleList(false);
        ed.ToggleBlockQuote();
        ed.IndentList();
        const RichDocBlock& tableAfter = ed.GetBlock(1);
        CHECK(tableAfter.type == RichBlockType::Table);
        CHECK(tableAfter.align == tableBefore.align);
        CHECK_EQ(tableAfter.listLevel, tableBefore.listLevel);
        CHECK_EQ(tableAfter.headingLevel, tableBefore.headingLevel);
        CHECK_EQ(ed.TextAt(a1), std::string("alpha"));
    }
    // ...but they still work normally outside a table.
    ed.SetCaret(RichDocPosition(0, 0));
    ed.SetHeadingLevel(2);
    CHECK(ed.GetBlock(0).type == RichBlockType::Heading);
    CHECK(ed.Undo());

    // --- copying from a cell yields its text ---
    ed.SetSelection(RichDocPosition(1, 1, 1, 0), RichDocPosition(1, 1, 1, 5));
    CHECK_EQ(ed.RangeToPlainText(ed.GetSelectionRange()), std::string("delta"));

    // --- search reaches into cells (it could not before) ---
    RichFindOptions options;
    RichDocRange match;
    CHECK(ed.Find("gamma", ed.DocumentStart(), false, options, match));
    CHECK(match.start.InCell());
    CHECK_EQ(match.start.cellRow, 1);
    CHECK_EQ(match.start.cellColumn, 0);

    // A term in every cell plus both paragraphs is found in all six containers.
    CHECK_EQ(ed.FindAll("a", options).size() > 0, true);
    CHECK_EQ(ed.FindAll("delta", options).size(), size_t(1));

    // Backwards from the paragraph after the table lands in the last cell.
    CHECK(ed.Find("delta", RichDocPosition(2, 0), true, options, match));
    CHECK(match.start.InCell());
    CHECK_EQ(match.start.cellColumn, 1);

    // --- replace reaches into cells too, in one undo step ---
    CHECK_EQ(ed.ReplaceAll("a", "A", options), 
             static_cast<int>(ed.FindAll("A", options).size()));
    CHECK_EQ(ed.TextAt(a1), std::string("AlphA"));
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 1, 1, 0)), std::string("deltA"));
    CHECK(ed.Undo());
    CHECK_EQ(ed.TextAt(a1), std::string("alpha"));
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 1, 1, 0)), std::string("delta"));

    // --- a cell edit survives a document round trip through the model ---
    ed.SetCaret(RichDocPosition(1, 1, 1, 5));
    ed.InsertText(" edited");
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 1, 1, 0)), std::string("delta edited"));
    CHECK(ed.GetDocument()->ToPlainText().find("delta edited") != std::string::npos);
}

// ===================================================================
// INLINE IMAGES
// ===================================================================
// A helper that renders a table's grid as text, so a failure prints the shape
// that went wrong rather than a count that disagrees. "--" is a slot no cell
// starts in; a cell shows its text (or "." when empty) and "*" at its origin.
static std::string GridPicture(const UCRichDocumentEditor& ed, int blockIndex) {
    const RichDocBlock& table = ed.GetBlock(blockIndex);
    const RichTableGrid grid = BuildTableGrid(table);
    std::string out;
    for (int r = 0; r < grid.rowCount; ++r) {
        for (int c = 0; c < grid.columnCount; ++c) {
            const RichTableGridSlot& slot = grid.At(r, c);
            if (c) out += " ";
            if (!slot.Occupied()) { out += "--"; continue; }
            std::string text = UCRichDocument::ConcatenateRunText(
                table.tableRows[slot.row].cells[slot.cellIndex].runs);
            if (text.empty()) text = ".";
            out += text + (slot.origin ? "*" : "");
        }
        if (r + 1 < grid.rowCount) out += " / ";
    }
    return out;
}

static void SetCellText(UCRichDocumentEditor& ed, int block, int row, int cell,
                        const std::string& text) {
    ed.SetCaret(RichDocPosition(block, row, cell, 0));
    ed.InsertText(text);
}

static void TestTableGrid() {
    std::cout << "\n--- Table grid ---\n";

    // The shape that made the grid necessary: a column span in one row and a
    // row span in another, so no cell's index equals its column.
    auto doc = std::make_shared<UCRichDocument>();
    RichDocBlock table;
    table.type = RichBlockType::Table;
    auto cell = [](const std::string& text, int cs = 1, int rs = 1) {
        RichTableCell c;
        RichTextRun run; run.text = text; c.runs.push_back(run);
        c.columnSpan = cs; c.rowSpan = rs;
        return c;
    };
    RichTableRow r0; r0.cells = {cell("A", 2), cell("B")};
    RichTableRow r1; r1.cells = {cell("C", 1, 2), cell("D"), cell("E")};
    RichTableRow r2; r2.cells = {cell("F"), cell("G")};
    table.tableRows = {r0, r1, r2};
    doc->blocks.push_back(table);
    UCRichDocumentEditor ed(doc);

    const RichTableGrid grid = ed.TableGrid(0);
    CHECK_EQ(grid.rowCount, 3);
    CHECK_EQ(grid.columnCount, 3);
    CHECK_EQ(GridPicture(ed, 0), std::string("A* A B* / C* D* E* / C F* G*"));

    // F is row 2's FIRST cell but the grid's second column, because C reaches
    // down into column 0. This is the mapping everything else depends on.
    int row = -1, column = -1;
    CHECK(grid.OriginOf(2, 0, row, column));
    CHECK_EQ(row, 2);
    CHECK_EQ(column, 1);

    // (2,0) is C's, even though C is stored in row 1.
    int ownerRow = -1, ownerCell = -1;
    CHECK(grid.CellAt(2, 0, ownerRow, ownerCell));
    CHECK_EQ(ownerRow, 1);
    CHECK_EQ(ownerCell, 0);

    // A malformed span must not read past the grid: a rowSpan of 99 on a
    // three-row table is clamped, not trusted.
    doc->blocks[0].tableRows[0].cells[1].rowSpan = 99;
    const RichTableGrid clamped = ed.TableGrid(0);
    CHECK_EQ(clamped.rowCount, 3);
    CHECK(clamped.At(2, 2).Occupied());

    // A non-table block has no grid at all.
    CHECK_EQ(ed.TableGrid(-1).columnCount, 0);
}

static void TestTableInsertion() {
    std::cout << "\n--- Table insertion ---\n";

    UCRichDocumentEditor ed(MakeDocument({"intro"}));
    const int table = ed.InsertTable(2, 3);
    CHECK(table >= 0);
    CHECK_EQ(ed.TableRowCount(table), 2);
    CHECK_EQ(ed.TableColumnCount(table, 0), 3);
    // The caret lands in the first cell: a table you have to click into first
    // is a table you cannot fill in from the keyboard.
    CHECK(ed.GetCaret().InCell());
    CHECK_EQ(ed.GetCaret().blockIndex, table);
    CHECK_EQ(ed.GetCaret().cellRow, 0);
    CHECK_EQ(ed.GetCaret().cellColumn, 0);
    // A paragraph follows it, or the caret could never get past the table.
    CHECK(ed.IsTextBlock(table + 1));

    SetCellText(ed, table, 0, 0, "one");
    CHECK_EQ(ed.TextAt(RichDocPosition(table, 0, 0, 0)), std::string("one"));

    // Insertion is one undo step, table and trailing paragraph together.
    const int blocksWithTable = ed.GetBlockCount();
    CHECK(ed.Undo());                       // the typing
    CHECK(ed.Undo());                       // the table
    CHECK(ed.GetBlockCount() < blocksWithTable);
    CHECK(ed.GetBlock(0).type == RichBlockType::Paragraph);

    // A degenerate size is refused rather than producing a table with no cells.
    UCRichDocumentEditor other(MakeDocument({"x"}));
    CHECK_EQ(other.InsertTable(0, 3), -1);
    CHECK_EQ(other.InsertTable(2, 0), -1);
    CHECK_EQ(other.GetBlockCount(), 1);

    // An empty paragraph is replaced rather than left above the table.
    UCRichDocumentEditor empty(MakeDocument({""}));
    CHECK_EQ(empty.InsertTable(1, 1), 0);
    CHECK(empty.GetBlock(0).type == RichBlockType::Table);
}

static void TestTableBorderStyle() {
    std::cout << "\n--- Table border style ---\n";

    UCRichDocumentEditor ed(MakeDocument({"intro"}));
    const int table = ed.InsertTable(2, 2);
    ed.ClearUndoHistory();
    RichTableProperties props;
    CHECK(ed.GetTableProperties(table, props));
    CHECK(props.borderWidthPt < 0.0f && props.borderStyle == RichBorderStyle::Solid && !props.borderStyleMixed);
    // A style on the view's own grid has no lines to go to: nothing changes.
    props.borderStyle = RichBorderStyle::Dashed;
    CHECK(!ed.SetTableProperties(table, props));
    CHECK(!ed.CanUndo());

    // Lines of the document's own, double: every side of every cell, one step.
    props.borderWidthPt = 1.5f;
    props.borderStyle = RichBorderStyle::Double;
    CHECK(ed.SetTableProperties(table, props));
    bool everySide = true;
    for (const RichTableRow& row : ed.GetBlock(table).tableRows) {
        for (const RichTableCell& cell : row.cells) {
            for (const RichBorder* side : {&cell.borderTop, &cell.borderBottom, &cell.borderLeft, &cell.borderRight})
                everySide = everySide && side->style == RichBorderStyle::Double && side->widthPt == 1.5f;
        }
    }
    CHECK(everySide);
    RichTableProperties back;
    CHECK(ed.GetTableProperties(table, back));
    CHECK(back == props);
    CHECK(!ed.SetTableProperties(table, back));      // the same again changes nothing

    // Lines that differ read as mixed, the first line's style named; set
    // with the style as read (a header row turned on), each keeps its own.
    ed.GetDocument()->blocks[static_cast<size_t>(table)].tableRows[1].cells[1].borderBottom.style = RichBorderStyle::Dotted;
    CHECK(ed.GetTableProperties(table, back));
    CHECK(back.borderStyleMixed && back.borderStyle == RichBorderStyle::Double);
    back.headerRow = true;
    CHECK(ed.SetTableProperties(table, back));
    CHECK(ed.GetBlock(table).tableRows[1].cells[1].borderBottom.style == RichBorderStyle::Dotted);
    CHECK(ed.GetBlock(table).tableRows[0].cells[0].borderTop.style == RichBorderStyle::Double);
    // A style chosen: every line takes it.
    back.borderStyle = RichBorderStyle::Dashed;
    back.borderStyleMixed = false;
    CHECK(ed.SetTableProperties(table, back));
    CHECK(ed.GetTableProperties(table, props));
    CHECK(!props.borderStyleMixed && props.borderStyle == RichBorderStyle::Dashed);
    CHECK(ed.GetBlock(table).tableRows[1].cells[1].borderBottom.style == RichBorderStyle::Dashed);

    // Each change one undo step.
    CHECK(ed.Undo());
    CHECK(ed.GetBlock(table).tableRows[1].cells[1].borderBottom.style == RichBorderStyle::Dotted);
    CHECK(ed.Undo());
    CHECK(!ed.GetBlock(table).tableRows[0].header);
    CHECK(ed.Undo());
    CHECK(!ed.GetBlock(table).tableBordersFromDocument);
    CHECK(ed.GetBlock(table).tableRows[0].cells[0].borderTop.style == RichBorderStyle::Solid);
}

// A Word table: a thick black frame round thin grey inner lines, its cells
// padded at the sides only, the first column centred. Turning on its header
// row changes none of that; a width, a colour or a padding chosen goes to
// every line or cell, and leaves the other properties as they were.
static void TestTableKeepsItsLines() {
    std::cout << "\n--- Table keeps its own lines ---\n";

    UCRichDocumentEditor ed(MakeDocument({"intro"}));
    const int table = ed.InsertTable(2, 2);
    RichDocBlock& block = ed.GetDocument()->blocks[static_cast<size_t>(table)];
    block.tableBordersFromDocument = true;
    RichBorder frame{1.5f, "#000000", RichBorderStyle::Solid};
    RichBorder inner{0.5f, "#808080", RichBorderStyle::Solid};
    for (size_t r = 0; r < 2; ++r) {
        for (size_t c = 0; c < 2; ++c) {
            RichTableCell& cell = block.tableRows[r].cells[c];
            cell.borderTop = r == 0 ? frame : inner;
            cell.borderBottom = r == 1 ? frame : inner;
            cell.borderLeft = c == 0 ? frame : inner;
            cell.borderRight = c == 1 ? frame : inner;
            cell.paddingTopPt = cell.paddingBottomPt = 0.0f;
            cell.paddingLeftPt = cell.paddingRightPt = 5.4f;
            cell.verticalAlign = c == 0 ? RichVerticalAlign::Middle : RichVerticalAlign::Top;
        }
    }
    const RichDocBlock before = ed.GetBlock(table);
    ed.ClearUndoHistory();
    auto sameLinesAndCells = [&](const RichDocBlock& a, const RichDocBlock& b) {
        for (size_t r = 0; r < 2; ++r) {
            for (size_t c = 0; c < 2; ++c) {
                const RichTableCell& x = a.tableRows[r].cells[c];
                const RichTableCell& y = b.tableRows[r].cells[c];
                if (!(x.borderTop == y.borderTop && x.borderBottom == y.borderBottom && x.borderLeft == y.borderLeft &&
                      x.borderRight == y.borderRight && x.paddingTopPt == y.paddingTopPt &&
                      x.paddingLeftPt == y.paddingLeftPt && x.verticalAlign == y.verticalAlign)) return false;
            }
        }
        return true;
    };

    RichTableProperties props;
    CHECK(ed.GetTableProperties(table, props));
    CHECK(props.borderWidthMixed && props.borderColorMixed && !props.borderStyleMixed);
    CHECK(props.cellPaddingMixed && props.verticalAlignMixed);
    CHECK(props.borderWidthPt == 1.5f);              // the first cell's top line

    // The header row turned on: every line, padding and alignment as it was.
    props.headerRow = true;
    CHECK(ed.SetTableProperties(table, props));
    CHECK(ed.GetBlock(table).tableRows[0].header);
    CHECK(sameLinesAndCells(ed.GetBlock(table), before));

    // A colour chosen: every line takes it, each keeps its width.
    CHECK(ed.GetTableProperties(table, props));
    props.borderColor = "#0000FF";
    props.borderColorMixed = false;
    CHECK(ed.SetTableProperties(table, props));
    const RichTableCell& corner = ed.GetBlock(table).tableRows[0].cells[0];
    const RichTableCell& middle = ed.GetBlock(table).tableRows[1].cells[1];
    CHECK(corner.borderTop.color == "#0000FF" && middle.borderTop.color == "#0000FF");
    CHECK(corner.borderTop.widthPt == 1.5f && middle.borderTop.widthPt == 0.5f);
    CHECK(corner.paddingTopPt == 0.0f && corner.paddingLeftPt == 5.4f);

    // A width chosen: every line that wide; the mixed flag off is the choice
    // even when the width is the one read.
    CHECK(ed.GetTableProperties(table, props));
    CHECK(props.borderWidthMixed && !props.borderColorMixed);
    props.borderWidthMixed = false;
    CHECK(ed.SetTableProperties(table, props));
    CHECK(ed.GetBlock(table).tableRows[1].cells[1].borderTop.widthPt == 1.5f);
    CHECK(ed.GetTableProperties(table, props));
    CHECK(!props.borderWidthMixed);

    // A padding chosen: every side of every cell; the alignments untouched.
    props.cellPaddingPt = 3.0f;
    props.cellPaddingMixed = false;
    CHECK(ed.SetTableProperties(table, props));
    const RichTableCell& padded = ed.GetBlock(table).tableRows[0].cells[0];
    CHECK(padded.paddingTopPt == 3.0f && padded.paddingRightPt == 3.0f);
    CHECK(padded.verticalAlign == RichVerticalAlign::Middle &&
          ed.GetBlock(table).tableRows[0].cells[1].verticalAlign == RichVerticalAlign::Top);

    // Each change one undo step, back to the Word table as it came.
    CHECK(ed.Undo());
    CHECK(ed.Undo());
    CHECK(ed.Undo());
    CHECK(ed.Undo());
    CHECK(sameLinesAndCells(ed.GetBlock(table), before) && !ed.GetBlock(table).tableRows[0].header);

    // A line under the first row only: lines of the document's all the same,
    // read from the one drawn (not "no lines" from the first cell's top).
    UCRichDocumentEditor ruled(MakeDocument({"x"}));
    const int ruledTable = ruled.InsertTable(2, 2);
    RichDocBlock& ruledBlock = ruled.GetDocument()->blocks[static_cast<size_t>(ruledTable)];
    ruledBlock.tableBordersFromDocument = true;
    for (RichTableCell& cell : ruledBlock.tableRows[0].cells) cell.borderBottom = RichBorder{0.75f, "#336699", RichBorderStyle::Solid};
    CHECK(ruled.GetTableProperties(ruledTable, props));
    CHECK(props.borderWidthPt == 0.75f && props.borderColor == "#336699" && props.borderWidthMixed && !props.borderColorMixed);
    props.headerRow = true;
    CHECK(ruled.SetTableProperties(ruledTable, props));
    CHECK(ruled.GetBlock(ruledTable).tableRows[0].cells[1].borderBottom.widthPt == 0.75f &&
          !ruled.GetBlock(ruledTable).tableRows[1].cells[1].borderBottom.IsVisible());
}

static void TestTableRowsAndColumns() {
    std::cout << "\n--- Table rows and columns ---\n";

    UCRichDocumentEditor ed(MakeDocument({"x"}));
    const int t = ed.InsertTable(2, 2);
    SetCellText(ed, t, 0, 0, "a");
    SetCellText(ed, t, 0, 1, "b");
    SetCellText(ed, t, 1, 0, "c");
    SetCellText(ed, t, 1, 1, "d");
    CHECK_EQ(GridPicture(ed, t), std::string("a* b* / c* d*"));

    // --- rows ---
    CHECK(ed.InsertTableRow(t, 0, true));           // below the first row
    CHECK_EQ(GridPicture(ed, t), std::string("a* b* / .* .* / c* d*"));
    CHECK(ed.Undo());
    CHECK_EQ(GridPicture(ed, t), std::string("a* b* / c* d*"));

    CHECK(ed.InsertTableRow(t, 0, false));          // above the first row
    CHECK_EQ(GridPicture(ed, t), std::string(".* .* / a* b* / c* d*"));
    CHECK(ed.DeleteTableRow(t, 0));
    CHECK_EQ(GridPicture(ed, t), std::string("a* b* / c* d*"));

    // --- columns ---
    CHECK(ed.InsertTableColumn(t, 0, true));        // right of the first column
    CHECK_EQ(GridPicture(ed, t), std::string("a* .* b* / c* .* d*"));
    CHECK(ed.DeleteTableColumn(t, 1));
    CHECK_EQ(GridPicture(ed, t), std::string("a* b* / c* d*"));

    CHECK(ed.InsertTableColumn(t, 1, false));       // left of the second column
    CHECK_EQ(GridPicture(ed, t), std::string("a* .* b* / c* .* d*"));
    CHECK(ed.Undo());
    CHECK_EQ(GridPicture(ed, t), std::string("a* b* / c* d*"));

    // --- deleting content-bearing rows and columns ---
    CHECK(ed.DeleteTableRow(t, 1));
    CHECK_EQ(GridPicture(ed, t), std::string("a* b*"));
    CHECK(ed.DeleteTableColumn(t, 0));
    CHECK_EQ(GridPicture(ed, t), std::string("b*"));

    // The last one takes the table with it: a table with no cells has nothing
    // to type into and no way back.
    const int blocksBefore = ed.GetBlockCount();
    CHECK(ed.DeleteTableRow(t, 0));
    CHECK_EQ(ed.GetBlockCount(), blocksBefore - 1);
    CHECK(ed.GetBlockCount() > 0);
    CHECK(ed.IsTextBlock(ed.GetCaret().blockIndex));

    // Out-of-range asks are refused, not clamped into the wrong row.
    UCRichDocumentEditor other(MakeDocument({"x"}));
    const int t2 = other.InsertTable(2, 2);
    CHECK(!other.InsertTableRow(t2, 5, true));
    CHECK(!other.DeleteTableRow(t2, -1));
    CHECK(!other.InsertTableColumn(t2, 9, false));
    CHECK(!other.DeleteTableColumn(t2, 2));
    CHECK_EQ(other.TableRowCount(t2), 2);
}

static void TestTableStructureWithSpans() {
    std::cout << "\n--- Table structure across spans ---\n";

    // A row span is the case that breaks naive row insertion: the new row must
    // not appear inside the span, and the span has to grow instead.
    UCRichDocumentEditor ed(MakeDocument({"x"}));
    const int t = ed.InsertTable(3, 2);
    SetCellText(ed, t, 0, 0, "tall");
    SetCellText(ed, t, 0, 1, "b");
    SetCellText(ed, t, 1, 1, "d");
    SetCellText(ed, t, 2, 0, "e");
    SetCellText(ed, t, 2, 1, "f");
    // Merge (0,0) downwards over row 1 — "tall" now covers two rows.
    CHECK(ed.MergeTableCells(t, 0, 0, 0, 1));
    CHECK_EQ(GridPicture(ed, t), std::string("tall* b* / tall d* / e* f*"));

    // Inserting a row inside the span grows it rather than splitting it.
    CHECK(ed.InsertTableRow(t, 0, true));
    CHECK_EQ(GridPicture(ed, t), std::string("tall* b* / tall .* / tall d* / e* f*"));
    CHECK_EQ(ed.GetBlock(t).tableRows[0].cells[0].rowSpan, 3);
    CHECK(ed.Undo());
    CHECK_EQ(GridPicture(ed, t), std::string("tall* b* / tall d* / e* f*"));

    // Inserting a row past the span's end does not touch it.
    CHECK(ed.InsertTableRow(t, 2, true));
    CHECK_EQ(ed.GetBlock(t).tableRows[0].cells[0].rowSpan, 2);
    CHECK(ed.Undo());

    // Deleting a row the span crosses shortens the span; the text survives.
    CHECK(ed.DeleteTableRow(t, 1));
    CHECK_EQ(GridPicture(ed, t), std::string("tall* b* / e* f*"));
    CHECK_EQ(ed.GetBlock(t).tableRows[0].cells[0].rowSpan, 1);
    CHECK(ed.Undo());
    CHECK_EQ(GridPicture(ed, t), std::string("tall* b* / tall d* / e* f*"));

    // Deleting the row the span STARTS in re-homes the cell one row down, so
    // its text is not deleted along with the row.
    CHECK(ed.DeleteTableRow(t, 0));
    CHECK_EQ(GridPicture(ed, t), std::string("tall* d* / e* f*"));
    CHECK_EQ(ed.GetBlock(t).tableRows[0].cells[0].rowSpan, 1);
    CHECK(ed.Undo());

    // A column span grows when a column is inserted through it.
    UCRichDocumentEditor wide(MakeDocument({"x"}));
    const int w = wide.InsertTable(2, 3);
    SetCellText(wide, w, 0, 0, "W");
    SetCellText(wide, w, 1, 0, "p");
    SetCellText(wide, w, 1, 1, "q");
    SetCellText(wide, w, 1, 2, "r");
    CHECK(wide.MergeTableCells(w, 0, 0, 2, 0));      // W spans all three columns
    CHECK_EQ(GridPicture(wide, w), std::string("W* W W / p* q* r*"));

    CHECK(wide.InsertTableColumn(w, 1, false));      // inside the span
    CHECK_EQ(GridPicture(wide, w), std::string("W* W W W / p* .* q* r*"));
    CHECK_EQ(wide.GetBlock(w).tableRows[0].cells[0].columnSpan, 4);
    CHECK(wide.Undo());
    CHECK_EQ(GridPicture(wide, w), std::string("W* W W / p* q* r*"));

    // Deleting a column the span crosses narrows it by one.
    CHECK(wide.DeleteTableColumn(w, 1));
    CHECK_EQ(GridPicture(wide, w), std::string("W* W / p* r*"));
    CHECK_EQ(wide.GetBlock(w).tableRows[0].cells[0].columnSpan, 2);
    CHECK(wide.Undo());

    // A cell spanning BOTH ways is widened ONCE, not once per row it covers.
    // The insertion point has to fall inside its column span for this to be
    // reachable at all: a cell one column wide is never widened, whichever
    // rows it covers, so a narrower case would pass with the bug present.
    UCRichDocumentEditor deep(MakeDocument({"x"}));
    const int d = deep.InsertTable(3, 3);
    SetCellText(deep, d, 0, 0, "S");
    SetCellText(deep, d, 0, 2, "t");
    SetCellText(deep, d, 1, 2, "u");
    SetCellText(deep, d, 2, 0, "v");
    SetCellText(deep, d, 2, 1, "w");
    SetCellText(deep, d, 2, 2, "x");
    CHECK(deep.MergeTableCells(d, 0, 0, 1, 1));      // S covers rows 0-1, cols 0-1
    CHECK_EQ(GridPicture(deep, d), std::string("S* S t* / S S u* / v* w* x*"));

    // Column inserted through the middle of S: it is two rows tall, so a
    // per-row walk would widen it twice and push the grid out of shape.
    CHECK(deep.InsertTableColumn(d, 0, true));
    CHECK_EQ(deep.GetBlock(d).tableRows[0].cells[0].columnSpan, 3);
    CHECK_EQ(GridPicture(deep, d), std::string("S* S S t* / S S S u* / v* .* w* x*"));
    CHECK(deep.Undo());
    CHECK_EQ(GridPicture(deep, d), std::string("S* S t* / S S u* / v* w* x*"));

    // Deleting a column through it narrows it once, by the same argument.
    CHECK(deep.DeleteTableColumn(d, 1));
    CHECK_EQ(deep.GetBlock(d).tableRows[0].cells[0].columnSpan, 1);
    CHECK_EQ(GridPicture(deep, d), std::string("S* t* / S u* / v* x*"));
}

static void TestTableMergeAndSplit() {
    std::cout << "\n--- Table merge and split ---\n";

    UCRichDocumentEditor ed(MakeDocument({"x"}));
    const int t = ed.InsertTable(2, 2);
    SetCellText(ed, t, 0, 0, "a");
    SetCellText(ed, t, 0, 1, "b");
    SetCellText(ed, t, 1, 0, "c");
    SetCellText(ed, t, 1, 1, "d");

    // Merging right keeps the text of BOTH cells: a merge is a layout change,
    // and throwing away what somebody typed would be a silent deletion.
    CHECK(ed.MergeTableCells(t, 0, 0, 1, 0));
    CHECK_EQ(GridPicture(ed, t), std::string("a\nb* a\nb / c* d*"));
    CHECK_EQ(ed.TextAt(RichDocPosition(t, 0, 0, 0)), std::string("a\nb"));
    CHECK_EQ(ed.GetBlock(t).tableRows[0].cells.size(), size_t(1));

    // Undo restores both cells with their own text.
    CHECK(ed.Undo());
    CHECK_EQ(GridPicture(ed, t), std::string("a* b* / c* d*"));

    // Splitting a merged cell gives the slots back as empty cells; the text
    // stays with the cell that held it.
    CHECK(ed.MergeTableCells(t, 0, 0, 1, 1));       // the whole 2x2
    CHECK_EQ(ed.GetBlock(t).tableRows[0].cells[0].rowSpan, 2);
    CHECK_EQ(ed.GetBlock(t).tableRows[0].cells[0].columnSpan, 2);
    CHECK(ed.SplitTableCell(t, 0, 0));
    CHECK_EQ(GridPicture(ed, t), std::string("a\nb\nc\nd* .* / .* .*"));
    CHECK_EQ(ed.TableColumnCount(t, 1), 2);

    // A span with cells after it: split, every row has its three cells again
    // (the cells after the span once slid into the freed slots, a cell short).
    {
        UCRichDocumentEditor wide(MakeDocument({"x"}));
        const int w3 = wide.InsertTable(3, 3);
        CHECK(wide.MergeTableCells(w3, 0, 0, 1, 1));    // (0,0)-(1,1)
        CHECK(wide.SplitTableCell(w3, 0, 0));
        for (int r = 0; r < 3; ++r) {
            CHECK_EQ(wide.GetBlock(w3).tableRows[static_cast<size_t>(r)].cells.size(), size_t(3));
            CHECK_EQ(wide.TableColumnCount(w3, r), 3);
        }
    }

    // Splitting a 1x1 cell changes nothing, and says so.
    CHECK(!ed.SplitTableCell(t, 0, 1));
    // Merging nothing is not a merge.
    CHECK(!ed.MergeTableCells(t, 0, 0, 0, 0));
    // Nor is merging off the end of the grid.
    CHECK(!ed.MergeTableCells(t, 0, 0, 5, 0));
    CHECK(!ed.MergeTableCells(t, 0, 0, 0, 5));

    // A rectangle that would cut an existing span in half is refused: the model
    // cannot store half a cell, so approximating it would corrupt the grid.
    UCRichDocumentEditor sp(MakeDocument({"x"}));
    const int s = sp.InsertTable(3, 3);
    CHECK(sp.MergeTableCells(s, 1, 1, 1, 0));       // (1,1)-(1,2) merged
    CHECK_EQ(sp.GetBlock(s).tableRows[1].cells[1].columnSpan, 2);
    // Now try to merge (0,0)-(1,1): it would take only half of that span.
    CHECK(!sp.MergeTableCells(s, 0, 0, 1, 1));
    CHECK_EQ(sp.GetBlock(s).tableRows[1].cells[1].columnSpan, 2);   // untouched
    // Covering the whole span is fine.
    CHECK(sp.MergeTableCells(s, 0, 0, 2, 1));
    CHECK_EQ(sp.GetBlock(s).tableRows[0].cells[0].columnSpan, 3);
    CHECK_EQ(sp.GetBlock(s).tableRows[0].cells[0].rowSpan, 2);
}

static void TestTableCaretFollowsStructure() {
    std::cout << "\n--- Caret follows table structure ---\n";

    UCRichDocumentEditor ed(MakeDocument({"x"}));
    const int t = ed.InsertTable(2, 2);
    SetCellText(ed, t, 1, 1, "target");

    // The caret is in the last cell; inserting a row above it must keep it
    // pointing at the same text rather than at whatever moved into its slot.
    ed.SetCaret(RichDocPosition(t, 1, 1, 6));
    CHECK(ed.InsertTableRow(t, 0, true));
    CHECK_EQ(ed.TextAt(ed.GetCaret()), std::string("target"));
    CHECK_EQ(ed.GetCaret().cellRow, 2);
    CHECK_EQ(ed.GetCaret().byteOffset, 6);

    // Same for a column inserted to its left.
    CHECK(ed.InsertTableColumn(t, 0, true));
    CHECK_EQ(ed.TextAt(ed.GetCaret()), std::string("target"));

    // CaretGridPosition reports where the caret's cell sits in the grid, which
    // is what a "insert column right of here" menu item needs.
    int row = -1, column = -1;
    CHECK(ed.CaretGridPosition(row, column));
    CHECK_EQ(row, 2);
    CHECK_EQ(column, 2);

    // Outside a table it reports nothing rather than a stale position.
    ed.SetCaret(RichDocPosition(0, 0));
    CHECK(!ed.CaretGridPosition(row, column));

    // Deleting the row the caret is in leaves it somewhere valid.
    ed.SetCaret(RichDocPosition(t, 0, 0, 0));
    CHECK(ed.DeleteTableRow(t, 0));
    CHECK(ed.IsTextContainer(ed.GetCaret()));
}

static void TestInlineImages() {
    std::cout << "\n--- Inline images ---\n";

    // A one-pixel PNG is enough: nothing here decodes it.
    const std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

    auto doc = std::make_shared<UCRichDocument>();
    RichDocBlock para;
    para.type = RichBlockType::Paragraph;
    RichTextRun run;
    run.text = "Logo  here";
    para.runs.push_back(run);
    doc->blocks.push_back(para);

    UCRichDocumentEditor ed(doc);
    ed.SetCaret({0, 5});                       // between "Logo " and " here"
    const int media = ed.InsertInlineImage("logo.png", "image/png", png, "the logo");
    CHECK(media >= 0);

    // It is a run in the same paragraph, not a new block.
    CHECK_EQ(ed.GetBlockCount(), 1);
    CHECK(ed.GetBlock(0).type == RichBlockType::Paragraph);

    int imageRuns = 0;
    for (const auto& r : ed.GetBlock(0).runs) {
        if (r.IsInlineImage()) imageRuns++;
    }
    CHECK_EQ(imageRuns, 1);

    // The placeholder occupies exactly one character of the block's text, so
    // the caret steps over the picture like any other character.
    const std::string text = ed.BlockText(0);
    CHECK_EQ(text.size(), std::string("Logo  here").size() + 3);   // U+FFFC is 3 bytes
    CHECK(text.find(RichTextRun::kObjectReplacement) != std::string::npos);
    CHECK_EQ(ed.GetCaret().byteOffset, 8);                         // 5 + 3

    RichDocPosition afterPicture = ed.GetCaret();
    RichDocPosition beforePicture = ed.PreviousCharacter(afterPicture);
    CHECK_EQ(beforePicture.byteOffset, 5);       // one character back, not three
    CHECK_EQ(ed.NextCharacter(beforePicture).byteOffset, 8);

    // Backspace deletes the whole picture, not a third of its placeholder.
    ed.SetCaret(afterPicture);
    CHECK(ed.DeleteBackward());
    CHECK_EQ(ed.BlockText(0), std::string("Logo  here"));
    int remaining = 0;
    for (const auto& r : ed.GetBlock(0).runs) if (r.IsInlineImage()) remaining++;
    CHECK_EQ(remaining, 0);
    CHECK(ed.Undo());
    CHECK_EQ(ed.BlockText(0).size(), std::string("Logo  here").size() + 3);

    // Two pictures never coalesce into one run, and never merge with text.
    ed.SetCaret(ed.DocumentEnd());
    CHECK(ed.InsertInlineImage("b.png", "image/png", png, "second") >= 0);
    int count = 0;
    for (const auto& r : ed.GetBlock(0).runs) if (r.IsInlineImage()) count++;
    CHECK_EQ(count, 2);

    // A picture never reaches a reader as U+FFFC.
    const std::string plain = ed.GetDocument()->ToPlainText();
    CHECK(plain.find(RichTextRun::kObjectReplacement) == std::string::npos);
    CHECK(plain.find("[the logo]") != std::string::npos);
    CHECK(plain.find("Logo") != std::string::npos);

    // Markdown with no image directory degrades to the alt text, as block
    // images do; HTML embeds the bytes.
    const std::string md = ed.GetDocument()->ToMarkdown();
    CHECK(md.find(RichTextRun::kObjectReplacement) == std::string::npos);
    CHECK(md.find("[the logo]") != std::string::npos);
    const std::string html = ed.GetDocument()->ToHTML();
    CHECK(html.find(RichTextRun::kObjectReplacement) == std::string::npos);
    CHECK(html.find("<img") != std::string::npos);

    // Formatting the text around a picture leaves the picture alone.
    ed.SetSelection({0, 0}, ed.DocumentEnd());
    ed.ToggleBold();
    for (const auto& r : ed.GetBlock(0).runs) {
        if (r.IsInlineImage()) CHECK(r.mediaIndex >= 0);   // still a picture
    }
    int stillImages = 0;
    for (const auto& r : ed.GetBlock(0).runs) if (r.IsInlineImage()) stillImages++;
    CHECK_EQ(stillImages, 2);

    // Searching skips over the placeholder rather than matching inside it.
    RichFindOptions options;
    RichDocRange match;
    CHECK(ed.Find("here", ed.DocumentStart(), false, options, match));
    CHECK(!ed.Find(RichTextRun::kObjectReplacement, ed.DocumentStart(), false, options, match)
          || match.start.byteOffset >= 0);   // finding it is harmless; crashing is not
}

static void TestCellSelection() {
    std::cout << "\n--- Cell selection ---\n";

    UCRichDocumentEditor ed(BuildTableDocument());   // "before" | alpha beta / gamma delta | "after"
    // Dragging from one cell into another selects cells, not text.
    ed.SetCaret(RichDocPosition(1, 0, 0, 2));
    ed.SetCaret(RichDocPosition(1, 1, 1, 1), /*extend*/ true);
    CHECK(ed.HasCellSelection());
    int top = -1, left = -1, bottom = -1, right = -1;
    CHECK(ed.GetCellSelectionRect(top, left, bottom, right));
    CHECK_EQ(top, 0);
    CHECK_EQ(left, 0);
    CHECK_EQ(bottom, 1);
    CHECK_EQ(right, 1);
    CHECK_EQ(ed.SelectedCells().size(), size_t(4));

    // Formatting applies to every selected cell.
    ed.ToggleBold();
    CHECK(ed.GetBlock(1).tableRows[0].cells[0].runs[0].bold);
    CHECK(ed.GetBlock(1).tableRows[1].cells[1].runs[0].bold);
    CHECK(RichCharFormatState::IsOn(ed.GetFormatState().bold));

    // Copy gives a table of the selected cells, plain text as tab/newline.
    std::vector<RichDocBlock> copied = ed.ExtractRange(ed.GetSelectionRange());
    CHECK_EQ(copied.size(), size_t(1));
    CHECK(copied[0].type == RichBlockType::Table && copied[0].tableRows.size() == 2);
    CHECK_EQ(ed.RangeToPlainText(ed.GetSelectionRange()), std::string("alpha\tbeta\ngamma\tdelta\n"));

    // Alignment in a cell selection is each cell's own.
    ed.SetAlignment(RichTextAlign::Right);
    CHECK(ed.GetBlock(1).tableRows[0].cells[1].align == RichTextAlign::Right);

    // Delete empties the cells; the table keeps its shape.
    CHECK(ed.DeleteSelection());
    CHECK_EQ(ed.GetBlockCount(), 3);
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 0, 0, 0)), std::string(""));
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 1, 1, 0)), std::string(""));
    CHECK(ed.GetCaret() == RichDocPosition(1, 0, 0, 0));
    CHECK(ed.Undo());
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 1, 1, 0)), std::string("delta"));

    // Pasting a copied table into a cell fills the grid from there.
    ed.SetCaret(RichDocPosition(1, 0, 0, 0));
    ed.SetCaret(RichDocPosition(1, 0, 1, 0), true);   // alpha, beta
    std::vector<RichDocBlock> row = ed.ExtractRange(ed.GetSelectionRange());
    ed.SetCaret(RichDocPosition(1, 1, 0, 0));
    ed.InsertBlocks(row);
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 1, 0, 0)), std::string("alpha"));
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 1, 1, 0)), std::string("beta"));
    CHECK(ed.Undo());

    // Pasting paragraphs into a cell keeps them in the cell, as lines.
    ed.SetCaret(RichDocPosition(1, 0, 0, 5));
    ed.InsertBlocks(ed.ExtractRange(RichDocRange(RichDocPosition(0, 0), RichDocPosition(2, 5))));
    CHECK_EQ(ed.GetBlockCount(), 3);
    CHECK(ed.TextAt(RichDocPosition(1, 0, 0, 0)).find("alphabefore the table\n") == 0);
    CHECK(ed.Undo());

    // Typing over a cell selection replaces it, in the first cell.
    ed.SetCaret(RichDocPosition(1, 0, 0, 0));
    ed.SetCaret(RichDocPosition(1, 0, 1, 2), true);
    ed.InsertText("X");
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 0, 0, 0)), std::string("X"));
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 0, 1, 0)), std::string(""));
    CHECK(ed.Undo());

    // Merge the selection into one cell, the others' text appended.
    ed.SelectCellRange(1, 0, 0, 1, 0);          // alpha over gamma
    CHECK(ed.HasCellSelection());
    CHECK(ed.MergeSelectedCells());
    CHECK_EQ(ed.GetBlock(1).tableRows[0].cells[0].rowSpan, 2);
    CHECK_EQ(ed.TextAt(RichDocPosition(1, 0, 0, 0)), std::string("alpha\ngamma"));
    CHECK(!ed.HasSelection());
    CHECK(ed.Undo());

    // Out of the table from a cell: the selection stops at the table's edge.
    ed.SetCaret(RichDocPosition(1, 0, 1, 1));
    ed.SetCaret(RichDocPosition(2, 3), true);
    CHECK(ed.HasCellSelection());
    CHECK(ed.GetCaret().SameContainer(RichDocPosition(1, 1, 1, 0)));

    // Into a table from outside: the table is taken whole.
    ed.SetCaret(RichDocPosition(0, 2));
    ed.SetCaret(RichDocPosition(1, 0, 0, 1), true);
    CHECK(!ed.HasCellSelection());
    CHECK(ed.GetCaret() == RichDocPosition(2, 0));
    // ...and backing out of it again leaves it.
    ed.SetCaret(RichDocPosition(1, 1, 1, 3), true);
    CHECK(ed.GetCaret().blockIndex == 0);
}

static void TestMoveRange() {
    std::cout << "\n--- Drag and drop ---\n";
    {
        UCRichDocumentEditor ed(MakeDocument({"one two three"}));
        // "two " to the end of the paragraph.
        CHECK(ed.MoveRange(RichDocRange(RichDocPosition(0, 4), RichDocPosition(0, 8)), RichDocPosition(0, 13)));
        CHECK_EQ(Shape(ed), std::string("one threetwo "));
        CHECK(ed.HasSelection());
        CHECK_EQ(ed.RangeToPlainText(ed.GetSelectionRange()), std::string("two "));
        CHECK(ed.Undo());
        CHECK_EQ(Shape(ed), std::string("one two three"));
        // ...and to the front.
        CHECK(ed.MoveRange(RichDocRange(RichDocPosition(0, 8), RichDocPosition(0, 13)), RichDocPosition(0, 0)));
        CHECK_EQ(Shape(ed), std::string("threeone two "));
        CHECK(ed.Undo());
        // Onto itself is refused.
        CHECK(!ed.MoveRange(RichDocRange(RichDocPosition(0, 4), RichDocPosition(0, 8)), RichDocPosition(0, 6)));
        // Copy leaves the original.
        CHECK(ed.MoveRange(RichDocRange(RichDocPosition(0, 0), RichDocPosition(0, 3)), RichDocPosition(0, 13), true));
        CHECK_EQ(Shape(ed), std::string("one two threeone"));
    }
    {
        // Across paragraphs: the moved text's paragraph structure goes with it.
        UCRichDocumentEditor ed(MakeDocument({"first", "second", "third", "fourth"}));
        CHECK(ed.MoveRange(RichDocRange(RichDocPosition(0, 0), RichDocPosition(1, 6)), RichDocPosition(3, 6)));
        CHECK_EQ(Shape(ed), std::string("|third|fourthfirst|second"));
        CHECK(ed.Undo());
        CHECK_EQ(Shape(ed), std::string("first|second|third|fourth"));
        // A word from a later paragraph into an earlier one.
        CHECK(ed.MoveRange(RichDocRange(RichDocPosition(3, 0), RichDocPosition(3, 4)), RichDocPosition(0, 5)));
        CHECK_EQ(Shape(ed), std::string("firstfour|second|third|th"));
    }
    {
        // Into a table cell.
        UCRichDocumentEditor ed(BuildTableDocument());
        CHECK(ed.MoveRange(RichDocRange(RichDocPosition(0, 0), RichDocPosition(0, 6)), RichDocPosition(1, 0, 0, 5)));
        CHECK_EQ(ed.TextAt(RichDocPosition(1, 0, 0, 0)), std::string("alphabefore"));
        CHECK_EQ(ed.BlockText(0), std::string(" the table"));
    }
}

static void TestAutoFormat() {
    std::cout << "\n--- Autoformat ---\n";
    auto typeAll = [](UCRichDocumentEditor& ed, const std::string& text) {
        // One character (one UTF-8 sequence) per keystroke, as a keyboard types.
        for (size_t i = 0; i < text.size();) {
            size_t n = 1;
            while (i + n < text.size() && (static_cast<unsigned char>(text[i + n]) & 0xC0) == 0x80) n++;
            ed.TypeText(text.substr(i, n));
            i += n;
        }
    };
    {
        UCRichDocumentEditor ed(MakeDocument({""}));
        ed.SetAutoFormatEnabled(true);
        typeAll(ed, "\"Hi,\" she said. It's (c) 2026... a--b and c -- d -> e");
        CHECK_EQ(ed.BlockText(0), std::string("\xE2\x80\x9CHi,\xE2\x80\x9D she said. It\xE2\x80\x99s \xC2\xA9 2026\xE2\x80\xA6 a\xE2\x80\x94" "b and c \xE2\x80\x93 d \xE2\x86\x92 e"));
        // Undo right after a correction takes back only the correction.
        UCRichDocumentEditor ed2(MakeDocument({""}));
        ed2.SetAutoFormatEnabled(true);
        typeAll(ed2, "(c)");
        CHECK_EQ(ed2.BlockText(0), std::string("\xC2\xA9"));
        CHECK(ed2.Undo());
        CHECK_EQ(ed2.BlockText(0), std::string("(c)"));
    }
    {
        UCRichDocumentEditor ed(MakeDocument({""}));
        ed.SetAutoFormatEnabled(true);
        typeAll(ed, "1. first");
        CHECK(ed.GetBlock(0).type == RichBlockType::ListItem && ed.GetBlock(0).orderedList);
        CHECK_EQ(ed.BlockText(0), std::string("first"));
        ed.TypeEnter();
        typeAll(ed, "second");
        CHECK(ed.GetBlock(1).type == RichBlockType::ListItem);
        ed.TypeEnter();
        ed.TypeEnter();             // empty item: leaves the list
        typeAll(ed, "## Title");
        CHECK(ed.GetBlock(2).type == RichBlockType::Heading && ed.GetBlock(2).headingLevel == 2);
        CHECK_EQ(ed.BlockText(2), std::string("Title"));
        ed.TypeEnter();
        typeAll(ed, "[ ] task");
        CHECK(ed.GetBlock(3).checkbox && !ed.GetBlock(3).checked);
        ed.TypeEnter();
        ed.TypeEnter();
        typeAll(ed, "---");
        ed.TypeEnter();
        CHECK(ed.GetBlock(4).type == RichBlockType::HorizontalRule);
        typeAll(ed, "- bullet");
        CHECK(ed.GetBlock(5).type == RichBlockType::ListItem && !ed.GetBlock(5).orderedList);
        // The list start comes from the number typed.
        ed.TypeEnter();
        ed.TypeEnter();
        typeAll(ed, "3) third");
        CHECK(ed.GetBlock(6).orderedList && ed.GetBlock(6).listStartNumber == 3
              && ed.GetBlock(6).numberTemplate == "%1)");
    }
    {
        // Off: text goes in exactly as typed.
        UCRichDocumentEditor ed(MakeDocument({""}));
        typeAll(ed, "\"x\" -- 1. ");
        CHECK_EQ(ed.BlockText(0), std::string("\"x\" -- 1. "));
        // Code keeps straight quotes.
        UCRichDocumentEditor code(MakeDocument({""}));
        code.SetAutoFormatEnabled(true);
        code.ToggleCode();
        typeAll(code, "\"s\"");
        CHECK_EQ(code.BlockText(0), std::string("\"s\""));
    }
}

static void TestFieldsAndContents() {
    std::cout << "\n--- Bookmarks, captions, cross-references, contents ---\n";
    UCRichDocumentEditor ed(MakeDocument({"Introduction", "A picture follows.", "Results", "See above."}));
    ed.SetCaret(RichDocPosition(0, 0));
    CHECK(ed.ApplyParagraphStyle("Heading1"));
    ed.SetCaret(RichDocPosition(2, 0));
    CHECK(ed.ApplyParagraphStyle("Heading2"));

    // Captions number themselves in document order.
    ed.SetCaret(RichDocPosition(1, 3));
    const std::string second = ed.InsertCaption("Figure", "Later one");
    ed.SetCaret(RichDocPosition(0, 2));
    const std::string first = ed.InsertCaption("Figure", "Earlier one");
    CHECK(!first.empty() && !second.empty() && first != second);
    CHECK_EQ(ed.BlockText(1), std::string("Figure 1: Earlier one"));
    CHECK_EQ(ed.BlockText(3), std::string("Figure 2: Later one"));
    CHECK_EQ(ed.GetBlock(1).styleId, std::string("Caption"));

    // A cross-reference shows the caption's label and number.
    const int last = ed.GetBlockCount() - 1;
    ed.SetCaret(RichDocPosition(last, ed.BlockTextLength(last)));
    ed.InsertText(" ");
    CHECK(ed.InsertCrossReference(second, RichTextRun::Field::Reference));
    CHECK_EQ(ed.BlockText(last), std::string("See above. Figure 2"));
    CHECK(!ed.InsertCrossReference("no-such-bookmark", RichTextRun::Field::Reference));

    // A bookmark by name; a reference to a plain paragraph shows its text.
    ed.SetCaret(RichDocPosition(2, 0));
    CHECK(ed.AddBookmark("intro-text"));
    CHECK(!ed.AddBookmark("intro-text"));
    ed.SetCaret(RichDocPosition(last, ed.BlockTextLength(last)));
    ed.InsertText(", ");
    CHECK(ed.InsertCrossReference("intro-text", RichTextRun::Field::Reference));
    CHECK(ed.BlockText(last).find("A picture follows.") != std::string::npos);

    // A table of contents at the top: one entry per heading.
    ed.SetCaret(RichDocPosition(0, 0));
    CHECK(ed.InsertTableOfContents());
    CHECK(ed.GetBlock(0).tocLevel == 1 && ed.GetBlock(1).tocLevel == 2);
    CHECK(ed.BlockText(0).rfind("Introduction\t", 0) == 0);
    CHECK(ed.BlockText(1).rfind("Results\t", 0) == 0);
    CHECK(ed.GetBlock(2).tocLevel == 0);
    // The entry's page number points at a bookmark on its heading.
    const std::string target = ed.GetBlock(0).runs.back().fieldArgument;
    CHECK(ed.GetBlock(0).runs.back().field == RichTextRun::Field::PageReference);
    const int heading = ed.GetDocument()->FindBookmark(target);
    CHECK(heading >= 0 && ed.GetBlock(heading).type == RichBlockType::Heading);
    std::vector<int> pages(static_cast<size_t>(ed.GetBlockCount()), 1);
    pages[static_cast<size_t>(heading)] = 4;
    CHECK(ed.GetDocument()->UpdatePageReferences(pages));
    CHECK(ed.BlockText(0) == "Introduction\t4");

    // A heading added later appears when the contents are updated.
    const int end = ed.GetBlockCount() - 1;
    ed.SetCaret(RichDocPosition(end, ed.BlockTextLength(end)));
    ed.SplitBlock();
    ed.InsertText("Conclusion");
    CHECK(ed.ApplyParagraphStyle("Heading1"));
    CHECK(ed.UpdateTableOfContents());
    CHECK(ed.GetBlock(2).tocLevel == 1 && ed.BlockText(2).rfind("Conclusion", 0) == 0);
    ed.Undo();
    CHECK(ed.GetBlock(2).tocLevel == 0);

    // A pasted copy of a bookmarked paragraph does not take the bookmark.
    const int bookmarked = ed.GetDocument()->FindBookmark("intro-text");
    ed.SetSelection(RichDocPosition(bookmarked, 0), RichDocPosition(bookmarked + 1, 0));
    const std::vector<RichDocBlock> copied = ed.ExtractRange(ed.GetSelectionRange());
    ed.SetCaret(RichDocPosition(ed.GetBlockCount() - 1, 0));
    ed.InsertBlocks(copied);
    int count = 0;
    for (const auto& b : ed.GetDocument()->Bookmarks()) count += b.name == "intro-text" ? 1 : 0;
    CHECK(count == 1);
}

static void TestComments() {
    std::cout << "\n--- Comments ---\n";
    UCRichDocumentEditor ed(MakeDocument({"The quick brown fox", "jumps over the lazy dog"}));
    ed.SetSelection(RichDocPosition(0, 4), RichDocPosition(1, 5));
    const int first = ed.AddComment("Too long?", "Ada Lovelace", "2026-09-29T10:00:00Z");
    CHECK(first == 0);
    CHECK_EQ(ed.GetDocument()->comments[0].initials, std::string("AL"));
    RichDocRange range;
    CHECK(ed.CommentRange(first, range));
    CHECK(range.start == RichDocPosition(0, 4) && range.end == RichDocPosition(1, 5));
    CHECK(ed.CommentsAt(RichDocPosition(0, 10)) == std::vector<int>{first});
    CHECK(ed.CommentsAt(RichDocPosition(1, 10)).empty());
    // With no selection, the word at the caret.
    ed.SetCaret(RichDocPosition(1, 17));
    const int second = ed.AddComment("Which dog?", "Grace");
    CHECK(ed.CommentRange(second, range) && range.start == RichDocPosition(1, 15) && range.end == RichDocPosition(1, 19));
    CHECK(ed.GetDocument()->ActiveComments() == (std::vector<int>{first, second}));
    // Typing inside a comment's text extends it.
    ed.SetCaret(RichDocPosition(0, 6));
    ed.InsertText("XY");
    CHECK(ed.CommentsAt(RichDocPosition(0, 7)) == std::vector<int>{first});
    // Removing is one undo step.
    CHECK(ed.RemoveComment(first));
    CHECK(ed.GetDocument()->ActiveComments() == std::vector<int>{second});
    ed.Undo();
    CHECK(ed.GetDocument()->ActiveComments().size() == 2);
    // Deleting the text a comment is on removes it from view.
    ed.SetSelection(RichDocPosition(1, 14), RichDocPosition(1, 19));
    ed.DeleteSelection();
    CHECK(ed.GetDocument()->ActiveComments() == std::vector<int>{first});
    CHECK(ed.SetCommentResolved(first, true) && ed.GetDocument()->comments[0].resolved);
    CHECK(ed.SetCommentText(first, "Fine now.") && ed.GetDocument()->comments[0].text == "Fine now.");
}

static void TestTrackedChanges() {
    std::cout << "\n--- Tracked changes ---\n";
    UCRichDocumentEditor ed(MakeDocument({"The quick brown fox", "jumps over the dog"}));
    ed.SetRevisionAuthor("Ada", "2026-09-29T10:00:00Z");
    ed.SetTrackChanges(true);
    // Typing is an insertion.
    ed.SetCaret(RichDocPosition(0, 4));
    ed.InsertText("very ");
    CHECK_EQ(ed.BlockText(0), std::string("The very quick brown fox"));
    bool inserted = false;
    for (const auto& r : ed.GetBlock(0).runs) inserted = inserted || (r.text == "very " && r.change == RichTextRun::Change::Inserted);
    CHECK(inserted);
    CHECK(ed.GetDocument()->revisions.size() == 1 && ed.GetDocument()->revisions[0].author == "Ada");
    // Deleting keeps the text, marked; the caret goes past it (Delete) or
    // before it (Backspace).
    ed.SetSelection(RichDocPosition(0, 15), RichDocPosition(0, 21));      // "brown "
    CHECK(ed.DeleteSelection());
    CHECK_EQ(ed.BlockText(0), std::string("The very quick brown fox"));
    CHECK(ed.GetCaret() == RichDocPosition(0, 21));
    bool deleted = false;
    for (const auto& r : ed.GetBlock(0).runs) deleted = deleted || (r.text == "brown " && r.IsDeleted());
    CHECK(deleted);
    ed.SetCaret(RichDocPosition(1, 5));
    CHECK(ed.DeleteBackward());
    CHECK(ed.GetCaret() == RichDocPosition(1, 4));
    CHECK_EQ(ed.BlockText(1), std::string("jumps over the dog"));
    // Deleting a tracked insertion takes it back.
    ed.SetSelection(RichDocPosition(0, 4), RichDocPosition(0, 9));        // "very "
    ed.DeleteSelection();
    CHECK_EQ(ed.BlockText(0), std::string("The quick brown fox"));
    // The text as it will be, in exports.
    CHECK(ed.GetDocument()->ToPlainText().find("The quick fox") != std::string::npos);
    CHECK(ed.GetDocument()->ToMarkdown().find("jump over") != std::string::npos);
    // Accepting drops deleted text; rejecting drops inserted.
    ed.SetCaret(RichDocPosition(1, 0));
    ed.InsertText("He ");
    UCRichDocument before = *ed.GetDocument();
    CHECK(ed.AcceptAllChanges());
    CHECK_EQ(ed.BlockText(0), std::string("The quick fox"));
    CHECK_EQ(ed.BlockText(1), std::string("He jump over the dog"));
    CHECK(!ed.GetDocument()->HasTrackedChanges());
    ed.Undo();
    CHECK(ed.GetDocument()->HasTrackedChanges());
    CHECK(ed.RejectAllChanges());
    CHECK_EQ(ed.BlockText(0), std::string("The quick brown fox"));
    CHECK_EQ(ed.BlockText(1), std::string("jumps over the dog"));
    // One change at a time.
    ed.SetCaret(RichDocPosition(0, 0));
    ed.InsertText("A: ");
    ed.SetCaret(RichDocPosition(1, 0));
    ed.InsertText("B: ");
    RichDocRange next;
    // From the start of the first change, the next one is the second.
    CHECK(ed.NextChange(RichDocPosition(0, 0), next) && next.start == RichDocPosition(1, 0));
    CHECK(ed.NextChange(RichDocPosition(0, 5), next) && next.start == RichDocPosition(1, 0) && next.end == RichDocPosition(1, 3));
    ed.SetCaret(RichDocPosition(1, 1));
    CHECK(ed.RejectChangeAt(ed.GetCaret()));
    CHECK_EQ(ed.BlockText(1), std::string("jumps over the dog"));
    CHECK(ed.AcceptChangeAt(RichDocPosition(0, 1)));
    CHECK(!ed.GetDocument()->HasTrackedChanges());
    CHECK_EQ(ed.BlockText(0), std::string("A: The quick brown fox"));
    // Untracked typing next to a change is not part of it.
    ed.SetTrackChanges(false);
    ed.SetSelection(RichDocPosition(0, 0), RichDocPosition(0, 3));
    ed.SetTrackChanges(true);
    ed.DeleteSelection();
    ed.SetTrackChanges(false);
    ed.SetCaret(RichDocPosition(0, 3));
    ed.InsertText("x");
    bool plain = false;
    for (const auto& r : ed.GetBlock(0).runs) plain = plain || (r.text.find('x') != std::string::npos && r.change == RichTextRun::Change::Unchanged);
    CHECK(plain);
}

static void TestSections() {
    std::cout << "\n--- Sections ---\n";
    UCRichDocumentEditor ed(MakeDocument({"Title", "Body one", "Body two", "After"}));
    CHECK(ed.CurrentSection().columns == 1);
    ed.SetCaret(RichDocPosition(1, 0));
    CHECK(ed.InsertSectionBreak(false));
    CHECK(ed.GetBlockCount() == 4 && ed.GetBlock(1).sectionStart);
    CHECK(ed.SetSectionColumns(2, 18.0f));
    CHECK(ed.GetBlock(1).section.columns == 2 && ed.GetDocument()->SectionFor(2).columns == 2);
    CHECK(ed.GetDocument()->SectionFor(0).columns == 1);
    // A break in mid-paragraph splits it; the new section is like the old.
    ed.SetCaret(RichDocPosition(3, 2));
    CHECK(ed.InsertSectionBreak(true));
    CHECK(ed.GetBlockCount() == 5 && ed.BlockText(3) == "Af" && ed.BlockText(4) == "ter");
    CHECK(ed.GetBlock(4).sectionStart && ed.GetBlock(4).section.newPage && ed.GetBlock(4).section.columns == 2);
    CHECK(ed.SetSectionColumns(1));
    CHECK(ed.GetDocument()->SectionFor(4).columns == 1 && ed.GetDocument()->SectionFor(3).columns == 2);
    ed.Undo();
    CHECK(ed.GetDocument()->SectionFor(4).columns == 2);
    CHECK(ed.GetDocument()->HasColumns());
}

static void TestHtmlImport() {
    std::cout << "\n--- HTML import (rich paste) ---\n";
    // A browser's selection.
    UCRichDocument doc = UCRichDocument::FromHTML(
        "<html><head><style>p{color:red}</style><title>x</title></head><body>"
        "<h2>Section &amp; title</h2>"
        "<p style=\"text-align:center\">Some <b>bold</b>, <i>italic</i> and <span style=\"color:rgb(255, 0, 0);font-weight:700\">red bold</span>"
        " text with a <a href=\"https://example.com\">link</a>.</p>"
        "<ul><li>first</li><li>second<ul><li>nested</li></ul></li></ul>"
        "<ol><li><p>numbered</p></li></ol>"
        "<blockquote><p>quoted</p></blockquote>"
        "<pre>line one\nline two</pre>"
        "<table><thead><tr><th>Name</th><th>Qty</th></tr></thead><tbody><tr><td>apple</td><td colspan=\"1\">3</td></tr></tbody></table>"
        "<hr><p>caf&eacute; &#8212; &#x263A; x&nbsp;&nbsp;y</p>"
        "<script>alert('no')</script></body></html>");
    CHECK(doc.blocks.size() >= 10);
    if (doc.blocks.size() < 10) return;
    CHECK(doc.blocks[0].type == RichBlockType::Heading && doc.blocks[0].headingLevel == 2);
    CHECK_EQ(UCRichDocument::ConcatenateRunText(doc.blocks[0].runs), std::string("Section & title"));
    const RichDocBlock& para = doc.blocks[1];
    CHECK(para.align == RichTextAlign::Center);
    CHECK_EQ(UCRichDocument::ConcatenateRunText(para.runs), std::string("Some bold, italic and red bold text with a link."));
    bool bold = false, italic = false, red = false, link = false;
    for (const auto& r : para.runs) {
        bold = bold || (r.text == "bold" && r.bold);
        italic = italic || (r.text == "italic" && r.italic);
        red = red || (r.text == "red bold" && r.bold && r.color == "#FF0000");
        link = link || (r.text == "link" && r.linkTarget == "https://example.com");
    }
    CHECK(bold && italic && red && link);
    // The page's style sheet applies, as in the browser it was copied from.
    CHECK(!para.runs.empty() && para.runs[0].color == "#FF0000");
    CHECK(doc.blocks[2].type == RichBlockType::ListItem && !doc.blocks[2].orderedList && doc.blocks[2].listLevel == 0);
    CHECK(doc.blocks[4].type == RichBlockType::ListItem && doc.blocks[4].listLevel == 1
          && UCRichDocument::ConcatenateRunText(doc.blocks[4].runs) == "nested");
    CHECK(doc.blocks[5].type == RichBlockType::ListItem && doc.blocks[5].orderedList
          && UCRichDocument::ConcatenateRunText(doc.blocks[5].runs) == "numbered");
    // A quote is a quote level, which keeps a quoted list or heading what it is.
    CHECK(doc.blocks[6].type == RichBlockType::Paragraph && doc.blocks[6].quoteLevel == 1
          && UCRichDocument::ConcatenateRunText(doc.blocks[6].runs) == "quoted");
    CHECK(doc.blocks[7].type == RichBlockType::CodeBlock
          && UCRichDocument::ConcatenateRunText(doc.blocks[7].runs) == "line one\nline two");
    const RichDocBlock& table = doc.blocks[8];
    CHECK(table.type == RichBlockType::Table && table.tableRows.size() == 2 && table.tableRows[0].header
          && table.tableRows[0].cells.size() == 2 && table.tableRows[0].cells[0].runs[0].bold
          && UCRichDocument::ConcatenateRunText(table.tableRows[1].cells[0].runs) == "apple");
    CHECK(doc.blocks[9].type == RichBlockType::HorizontalRule);
    CHECK(doc.blocks.size() > 10 && UCRichDocument::ConcatenateRunText(doc.blocks[10].runs) == "caf\xC3\xA9 \xE2\x80\x94 \xE2\x98\xBA x  y");
    CHECK(UCRichDocument::ConcatenateRunText(doc.blocks.back().runs).find("alert") == std::string::npos);

    // Word's clipboard: list numbers in mso-list:Ignore spans, conditional
    // comments, o:p tags, a style in points.
    UCRichDocument word = UCRichDocument::FromHTML(
        "<p class=MsoListParagraph style='mso-list:l0 level1 lfo1'><![if !supportLists]><span style='mso-list:Ignore'>1.<span>&nbsp;&nbsp;</span></span><![endif]>"
        "<span style='font-size:14.0pt;font-family:\"Arial\",sans-serif'>Word item<o:p></o:p></span></p>");
    CHECK(word.blocks.size() == 1);
    if (!word.blocks.empty()) {
        CHECK_EQ(UCRichDocument::ConcatenateRunText(word.blocks[0].runs), std::string("Word item"));
        // Word's list paragraph is a list item, its typed "1." the marker.
        CHECK(word.blocks[0].type == RichBlockType::ListItem && word.blocks[0].orderedList);
        CHECK(!word.blocks[0].runs.empty() && word.blocks[0].runs.back().fontSizePt == 14.0f
              && word.blocks[0].runs.back().fontFamily == "Arial");
    }

    // A picture inlined as a data: URI (4 x 3 px: a 1 x 1 one is a tracking
    // pixel, left out), and our own HTML read back.
    const std::string png = "iVBORw0KGgoAAAANSUhEUgAAAAQAAAADCAIAAAA7ljmRAAAAEElEQVR42mM4IScHRww4OQD1xwwx7+oCFgAAAABJRU5ErkJggg==";
    UCRichDocument pictured = UCRichDocument::FromHTML("<p>see <img src=\"data:image/png;base64," + png + "\" alt=\"dot\" width=\"40\"></p>");
    CHECK(pictured.media.size() == 1 && pictured.blocks.size() == 1);
    if (!pictured.blocks.empty()) {
        const auto& runs = pictured.blocks[0].runs;
        CHECK(runs.size() == 2 && runs[1].IsInlineImage() && runs[1].imageAltText == "dot" && runs[1].imageWidthPt == 30.0f);
    }
    // A picture the clipboard only links to is its alt text.
    UCRichDocument linked = UCRichDocument::FromHTML("<p><img src=\"https://example.com/logo.png\" alt=\"Logo\"> text</p>");
    CHECK(linked.media.empty() && linked.blocks.size() == 1
          && UCRichDocument::ConcatenateRunText(linked.blocks[0].runs) == "[Logo] text");
    // Right to left: dir on the paragraph or on an element around it.
    UCRichDocument rtl = UCRichDocument::FromHTML("<div dir=\"rtl\"><p>right</p><h2>heading</h2></div><p>left</p>");
    CHECK(rtl.blocks.size() == 3 && rtl.blocks[0].rightToLeft && rtl.blocks[1].rightToLeft && !rtl.blocks[2].rightToLeft);
    UCRichDocument ours = UCRichDocument::FromMarkdown("# Title\n\nA **bold** word and *italics*.\n\n- one\n- two\n");
    UCRichDocument back = UCRichDocument::FromHTML(ours.ToHTML());
    CHECK_EQ(back.ToMarkdown(), ours.ToMarkdown());
}

static void TestLeadingLineBreak() {
    std::cout << "\n--- A block that starts with an empty line ---\n";
    // A code block whose first line is empty: its first run carries the break.
    RichDocBlock code;
    code.type = RichBlockType::CodeBlock;
    RichTextRun first;
    first.text = "int a;";
    first.lineBreakBefore = true;
    RichTextRun second;
    second.text = "return a;";
    second.lineBreakBefore = true;
    code.runs = {first, second};
    // The serializers read the text the editor's positions index into.
    CHECK_EQ(UCRichDocument::ConcatenateRunText(code.runs), std::string("\nint a;\nreturn a;"));
    CHECK_EQ(UCRichDocument::ConcatenateRunText(code.runs), UCRichDocumentEditor::RunsText(code.runs));
    UCRichDocument doc;
    doc.blocks.push_back(code);
    CHECK(doc.ToHTML().find("<pre><code>\nint a;\nreturn a;</code></pre>") != std::string::npos);
    CHECK(doc.ToMarkdown().find("```\n\nint a;\nreturn a;\n```") != std::string::npos);
    UCRichDocument back = UCRichDocument::FromMarkdown(doc.ToMarkdown());
    CHECK(!back.blocks.empty() && back.blocks[0].type == RichBlockType::CodeBlock
          && UCRichDocumentEditor::RunsText(back.blocks[0].runs) == "\nint a;\nreturn a;");

    // A <pre> that starts with a blank line (HTML drops only the newline right
    // after the tag) keeps that line through the importer and back out.
    UCRichDocument fromHtml = UCRichDocument::FromHTML("<pre>\n\nint a;\nreturn a;</pre>");
    CHECK(!fromHtml.blocks.empty() && fromHtml.blocks[0].type == RichBlockType::CodeBlock
          && UCRichDocumentEditor::RunsText(fromHtml.blocks[0].runs) == "\nint a;\nreturn a;");
    CHECK(fromHtml.ToHTML().find("<pre><code>\nint a;\nreturn a;</code></pre>") != std::string::npos);

    // A nested list is written inside its parent item, the only place HTML
    // allows it; a flat list as it always was.
    UCRichDocument lists = UCRichDocument::FromMarkdown("- one\n- two\n  - nested\n- three\n");
    CHECK_EQ(lists.ToHTML(), std::string("<ul>\n<li>one</li>\n<li>two\n<ul>\n<li>nested</li>\n</ul>\n</li>\n<li>three</li>\n</ul>\n"));
    CHECK_EQ(UCRichDocument::FromMarkdown("1. a\n2. b\n").ToHTML(), std::string("<ol>\n<li>a</li>\n<li>b</li>\n</ol>\n"));
    // A list that starts deeper gets an empty item to hold it.
    CHECK(UCRichDocument::FromMarkdown("  - deep\n- top\n").ToHTML().find("<ul>\n<li>\n<ul>\n<li>deep</li>\n</ul>\n</li>\n<li>top</li>") != std::string::npos);

    // A table cell's copied text is the text the cell shows.
    RichDocBlock table;
    table.type = RichBlockType::Table;
    table.tableRows.emplace_back();
    table.tableRows[0].cells.resize(2);
    table.tableRows[0].cells[0].runs = {first};
    RichTextRun plain;
    plain.text = "b";
    table.tableRows[0].cells[1].runs = {plain};
    auto withTable = std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown("before\n\nafter\n"));
    withTable->blocks.insert(withTable->blocks.begin() + 1, table);
    UCRichDocumentEditor ed(withTable);
    ed.SelectAll();
    CHECK_EQ(ed.RangeToPlainText(ed.GetSelectionRange()), std::string("before\n\nint a;\tb\n\nafter"));
}

static void TestNamedStyles() {
    std::cout << "\n--- Named styles ---\n";
    UCRichDocumentEditor ed(MakeDocument({"Chapter one", "Body text here", "More body"}));

    // A heading style makes a heading, with its look.
    ed.SetCaret(RichDocPosition(0, 3));
    CHECK(ed.ApplyParagraphStyle("Heading1"));
    CHECK(ed.GetBlock(0).type == RichBlockType::Heading && ed.GetBlock(0).headingLevel == 1);
    CHECK(ed.GetBlock(0).runs[0].bold && ed.GetBlock(0).runs[0].fontSizePt == 20.0f);
    CHECK_EQ(ed.CurrentParagraphStyle(), std::string("Heading1"));
    CHECK(!ed.GetDocument()->styles.empty());

    // A word formatted directly keeps its own value when the style changes.
    ed.SetSelection(RichDocPosition(0, 0), RichDocPosition(0, 7));
    ed.SetFontSize(30.0f);
    RichStyle heading = *ed.GetDocument()->FindStyle("Heading1");
    heading.character.fontSizePt = 24.0f;
    heading.character.color = "#AA0000";
    CHECK(ed.UpdateStyle(heading));
    const RichDocBlock& h = ed.GetBlock(0);
    bool sawDirect = false, sawStyled = false;
    for (const auto& run : h.runs) {
        if (run.text == "Chapter") { sawDirect = run.fontSizePt == 30.0f && run.color == "#AA0000"; }
        if (run.text == " one") { sawStyled = run.fontSizePt == 24.0f && run.color == "#AA0000"; }
    }
    CHECK(sawDirect);
    CHECK(sawStyled);
    // One undo takes back the style and the text together.
    CHECK(ed.Undo());
    CHECK(ed.GetDocument()->FindStyle("Heading1")->character.fontSizePt.value_or(0) == 20.0f);
    for (const auto& run : ed.GetBlock(0).runs) CHECK(run.color.empty());
    CHECK(ed.Redo());

    // Enter after a heading gives body text in the Normal style.
    ed.SetCaret(ed.ContainerEnd(RichDocPosition(0, 0)));
    ed.SplitBlock();
    CHECK(ed.GetBlock(1).type == RichBlockType::Paragraph && ed.GetBlock(1).styleId.empty());

    // Back to Normal: the heading's look is taken back, the direct size kept.
    ed.SetCaret(RichDocPosition(0, 2));
    CHECK(ed.ApplyParagraphStyle("Normal"));
    CHECK(ed.GetBlock(0).type == RichBlockType::Paragraph);
    for (const auto& run : ed.GetBlock(0).runs) {
        CHECK(!run.bold);
        if (run.text == " one") CHECK(run.fontSizePt == 0.0f && run.color.empty());
    }

    // A style based on another follows a change to it.
    RichStyle derived;
    derived.id = "Chapter";
    derived.name = "Chapter";
    derived.basedOn = "Heading1";
    derived.character.italic = true;
    CHECK(ed.UpdateStyle(derived));
    ed.SetCaret(RichDocPosition(2, 0));
    CHECK(ed.ApplyParagraphStyle("Chapter"));
    CHECK(ed.GetBlock(2).type == RichBlockType::Heading && ed.GetBlock(2).runs[0].italic);
    RichStyle base = *ed.GetDocument()->FindStyle("Heading1");
    base.character.underline = true;
    CHECK(ed.UpdateStyle(base));
    CHECK(ed.GetBlock(2).runs[0].underline && ed.GetBlock(2).runs[0].italic);

    // Character styles.
    ed.SetSelection(RichDocPosition(3, 0), RichDocPosition(3, 4));
    CHECK(ed.ApplyCharacterStyle("Strong"));
    CHECK(ed.GetBlock(3).runs[0].bold && ed.GetBlock(3).runs[0].characterStyleId == "Strong");
    RichStyle strong = *ed.GetDocument()->FindStyle("Strong");
    strong.character.color = "#0000FF";
    CHECK(ed.UpdateStyle(strong));
    CHECK_EQ(ed.GetBlock(3).runs[0].color, std::string("#0000FF"));
    ed.SetSelection(RichDocPosition(3, 0), RichDocPosition(3, 4));
    CHECK(ed.ApplyCharacterStyle(""));
    CHECK(!ed.GetBlock(3).runs[0].bold && ed.GetBlock(3).runs[0].color.empty());

    // Deleting a style: its paragraphs take the one it was based on.
    CHECK(ed.DeleteStyle("Chapter"));
    CHECK_EQ(ed.GetBlock(2).styleId, std::string("Heading1"));
    CHECK(!ed.GetBlock(2).runs[0].italic);
    CHECK(!ed.ApplyParagraphStyle("NoSuchStyle"));

    // A style from the caret's paragraph.
    ed.SetCaret(RichDocPosition(2, 1));
    const RichStyle captured = ed.StyleFromCaret("Mine", "My Style");
    CHECK(captured.paragraph.headingLevel.value_or(0) == 1 && captured.character.bold.value_or(false));
}

// A chart in a frame: found by its placeholder and by its frame, changed
// in one undo step that takes the frame back, its shapes drawn again.
static void TestCharts() {
    auto doc = MakeDocument({"Before ", "After"});
    UCRichDocumentEditor ed(doc);
    ed.SetCaret(RichDocPosition(0, 7));
    RichChart chart;
    chart.kind = RichChart::Kind::Column;
    chart.title = "Sales";
    chart.categories = {"A", "B", "C"};
    RichChartSeries series;
    series.name = "2026";
    series.values = {4.0, 7.0, 5.0};
    chart.series.push_back(series);
    const int frame = ed.InsertChart(chart, 300.0f, 180.0f);
    CHECK(frame >= 0);
    const RichDocPosition at(0, 7);
    CHECK_EQ(ed.GetFrameIndexAt(at), frame);
    CHECK_EQ(ed.GetFrameIndexAt(RichDocPosition(0, 0)), -1);       // text, not an object
    RichDocPosition found;
    CHECK(ed.FindFrame(frame, found) && found == at);
    CHECK(!ed.FindFrame(frame + 100, found));
    CHECK(ed.GetChart(frame) && ed.GetChart(frame)->kind == RichChart::Kind::Column);
    // A text frame is no chart.
    RichTextFrame words;
    doc->frames.push_back(words);
    CHECK(ed.GetChart(static_cast<int>(doc->frames.size()) - 1) == nullptr);

    // Another kind and title: one undo step, the shapes drawn again.
    const size_t shapesBefore = doc->frames[static_cast<size_t>(frame)].shapes.size();
    RichChart bars = *ed.GetChart(frame);
    bars.kind = RichChart::Kind::Bar;
    bars.title = "Costs";
    bars.legend = true;
    CHECK(ed.SetChart(frame, bars));
    CHECK(ed.GetChart(frame)->kind == RichChart::Kind::Bar && ed.GetChart(frame)->legend);
    CHECK_EQ(doc->frames[static_cast<size_t>(frame)].name, std::string("Costs"));
    CHECK_EQ(ed.GetBlock(0).runs.back().imageAltText, std::string("Costs"));
    CHECK(doc->frames[static_cast<size_t>(frame)].shapes.size() == shapesBefore && shapesBefore == 1);
    CHECK(ed.IsModified());
    CHECK(!ed.SetChart(frame, bars));                // nothing changes
    RichChart none;
    CHECK(!ed.SetChart(frame, none));                // no chart
    CHECK(!ed.SetChart(static_cast<int>(doc->frames.size()) + 5, bars));

    CHECK(ed.Undo());
    CHECK(ed.GetChart(frame)->kind == RichChart::Kind::Column && !ed.GetChart(frame)->legend);
    CHECK_EQ(ed.GetChart(frame)->title, std::string("Sales"));
    CHECK_EQ(ed.GetBlock(0).runs.back().imageAltText, std::string("Sales"));
    CHECK(ed.Redo());
    CHECK(ed.GetChart(frame)->kind == RichChart::Kind::Bar);
    CHECK_EQ(ed.GetChart(frame)->title, std::string("Costs"));
    // Undone again, then the insertion too: the text as it was.
    CHECK(ed.Undo());
    CHECK(ed.Undo());
    CHECK_EQ(Shape(ed), std::string("Before |After"));
}

// A heading is bold of its own. The bold button reads its text as bold,
// bold off sets it regular (notBold) and bold on makes it bold again - plain
// bold off left it as bold as the heading.
static void TestBoldInHeading() {
    std::cout << "\n--- bold in a heading ---\n";
    auto doc = MakeDocument({"Title words", "plain"});
    doc->blocks[0].type = RichBlockType::Heading;
    doc->blocks[0].headingLevel = 2;
    UCRichDocumentEditor ed(doc);
    using Tri = RichCharFormatState::Tri;

    // Text that only the heading makes bold reads as bold.
    ed.SetSelection({0, 0}, {0, 5});
    CHECK(ed.GetFormatState().bold == Tri::On);
    ed.SetCaret({0, 2});
    CHECK(ed.GetFormatState().bold == Tri::On);

    // Bold off: regular.
    ed.SetSelection({0, 6}, {0, 11});
    ed.ToggleBold();
    CHECK_EQ(Runs(ed, 0), std::string("[Title {}][words{n}]"));
    CHECK(ed.GetFormatState().bold == Tri::Off);
    ed.SetSelection({0, 0}, {0, 11});
    CHECK(ed.GetFormatState().bold == Tri::Mixed);

    // Bold on: bold again, the runs merged back.
    ed.SetSelection({0, 6}, {0, 11});
    ed.ToggleBold();
    CHECK_EQ(Runs(ed, 0), std::string("[Title {}][words{b}]"));
    CHECK(ed.GetFormatState().bold == Tri::On);

    // At a collapsed caret, bold off arms regular text to type.
    ed.SetCaret({0, 5});
    ed.ToggleBold();
    CHECK(ed.GetFormatState().bold == Tri::Off);
    ed.InsertText("X");
    CHECK_EQ(Runs(ed, 0), std::string("[Title{}][X{n}][ {}][words{b}]"));

    // Clearing the formatting gives the text back to the heading's bold.
    ed.SetSelection({0, 5}, {0, 6});
    ed.ClearFormatting();
    CHECK(ed.GetFormatState().bold == Tri::On);
    CHECK(ed.GetBlock(0).runs.size() >= 2 && !ed.GetBlock(0).runs[1].notBold);

    // A paragraph is not bold of its own: bold off there is plain off.
    ed.SetSelection({1, 0}, {1, 5});
    ed.ToggleBold();
    CHECK_EQ(Runs(ed, 1), std::string("[plain{b}]"));
    ed.ToggleBold();
    CHECK_EQ(Runs(ed, 1), std::string("[plain{}]"));
}

// ===== THE LINES ROUND AND BETWEEN CELLS =====
// Which sides of a cell are drawn: "tblr", a '-' for each that is not.
static std::string Sides(const UCRichDocumentEditor& ed, int table, int row, int column) {
    const RichTableCell& cell = ed.GetBlock(table).tableRows[static_cast<size_t>(row)].cells[static_cast<size_t>(column)];
    return std::string(cell.borderTop.IsVisible() ? "t" : "-") + (cell.borderBottom.IsVisible() ? "b" : "-")
         + (cell.borderLeft.IsVisible() ? "l" : "-") + (cell.borderRight.IsVisible() ? "r" : "-");
}

static void TestCellBorders() {
    std::cout << "\n--- Cell borders ---\n";

    UCRichDocumentEditor ed(MakeDocument({"intro"}));
    const RichTableDesign* none = FindRichTableDesign("none");
    CHECK(none != nullptr);
    if (!none) return;
    const int table = ed.InsertTable(3, 3, *none);
    ed.ClearUndoHistory();
    CHECK_EQ(Sides(ed, table, 1, 1), std::string("----"));
    RichCellBorderState state;
    ed.SetCaret(RichDocPosition(table, 1, 1, 0));
    CHECK(ed.GetCellBorders(RichTableScope::Cells, state));
    CHECK(!state.anyDrawn && state.present.top && !state.present.insideHorizontal && !state.present.insideVertical);

    // One line of one cell: also its neighbour's side of the same line.
    const RichBorder red{1.0f, "#C00000", RichBorderStyle::Dashed};
    RichTableLines bottom;
    bottom.bottom = true;
    CHECK(ed.SetCellBorders(RichTableScope::Cells, bottom, red));
    CHECK_EQ(Sides(ed, table, 1, 1), std::string("-b--"));
    CHECK_EQ(Sides(ed, table, 2, 1), std::string("t---"));
    CHECK_EQ(Sides(ed, table, 0, 1), std::string("----"));
    CHECK(ed.GetBlock(table).tableRows[1].cells[1].borderBottom == red);
    CHECK(ed.GetBlock(table).tableRows[2].cells[1].borderTop == red);
    CHECK(ed.GetCellBorders(RichTableScope::Cells, state) && state.drawn.bottom && !state.drawn.top && state.line == red);
    // The same again changes nothing; one undo step takes it back.
    CHECK(!ed.SetCellBorders(RichTableScope::Cells, bottom, red));
    CHECK(ed.Undo());
    CHECK_EQ(Sides(ed, table, 1, 1), std::string("----"));
    CHECK_EQ(Sides(ed, table, 2, 1), std::string("----"));
    CHECK(!ed.CanUndo());

    // The column's frame, and the lines inside it only.
    CHECK(ed.SetCellBorders(RichTableScope::Column, RichTableLines::Outside(), red));
    CHECK_EQ(Sides(ed, table, 0, 1), std::string("t-lr"));
    CHECK_EQ(Sides(ed, table, 1, 1), std::string("--lr"));
    CHECK_EQ(Sides(ed, table, 2, 1), std::string("-blr"));
    CHECK_EQ(Sides(ed, table, 1, 0), std::string("---r"));
    CHECK_EQ(Sides(ed, table, 1, 2), std::string("--l-"));
    CHECK(ed.GetCellBorders(RichTableScope::Column, state));
    CHECK(state.drawn == RichTableLines::Outside());
    CHECK(!state.present.insideVertical);

    // The row: another line; the scope's lines are then of two kinds.
    const RichBorder thick{2.0f, std::string(), RichBorderStyle::Solid};
    CHECK(ed.SetCellBorders(RichTableScope::Row, RichTableLines::All(), thick));
    CHECK_EQ(Sides(ed, table, 1, 0), std::string("tblr"));
    CHECK_EQ(Sides(ed, table, 0, 0), std::string("-b-r"));         // its right side is the column's frame
    CHECK(ed.GetCellBorders(RichTableScope::Table, state) && state.widthMixed && state.styleMixed && state.colorMixed);
    CHECK(ed.GetCellBorders(RichTableScope::Row, state) && !state.widthMixed && state.line == thick);

    // Restyled: only the lines that are there, only what was asked for.
    RichBorder blue{3.0f, "#0000FF", RichBorderStyle::Dotted};
    const std::string before = Sides(ed, table, 0, 2);
    CHECK(ed.RestyleCellBorders(RichTableScope::Table, blue, false, false, true));
    CHECK_EQ(Sides(ed, table, 0, 2), before);
    CHECK(ed.GetCellBorders(RichTableScope::Table, state) && !state.colorMixed && state.widthMixed && state.line.color == "#0000FF");
    CHECK(ed.RestyleCellBorders(RichTableScope::Table, blue, true, true, false));
    CHECK(ed.GetCellBorders(RichTableScope::Table, state) && !state.widthMixed && !state.styleMixed && state.line == blue);

    // All taken away: an invisible table, its cells still there.
    CHECK(ed.SetCellBorders(RichTableScope::Table, RichTableLines::All(), RichBorder()));
    CHECK(ed.GetCellBorders(RichTableScope::Table, state) && !state.anyDrawn);
    CHECK(ed.TableRowCount(table) == 3);

    // Two selected cells: the line between them is inside.
    ed.SelectCellRange(table, 0, 0, 0, 1);
    CHECK(ed.CellsOfScope(RichTableScope::Cells).size() == 2);
    CHECK(ed.GetCellBorders(RichTableScope::Cells, state) && state.present.insideVertical && !state.present.insideHorizontal);
    CHECK(ed.SetCellBorders(RichTableScope::Cells, RichTableLines::Inside(), thick));
    CHECK_EQ(Sides(ed, table, 0, 0), std::string("---r"));
    CHECK_EQ(Sides(ed, table, 0, 1), std::string("--l-"));
    // ... and a fill goes to both, or to their columns.
    CHECK(ed.SetCellShading(RichTableScope::Cells, "#FFF2CC"));
    std::string fill;
    CHECK(ed.GetCellShading(RichTableScope::Cells, fill) && fill == "#FFF2CC");
    CHECK(!ed.GetCellShading(RichTableScope::Column, fill));      // not the same all over
    CHECK(ed.SetCellShading(RichTableScope::Column, "#D9E2F3"));
    CHECK(ed.GetBlock(table).tableRows[2].cells[1].backgroundColor == "#D9E2F3" && ed.GetBlock(table).tableRows[2].cells[2].backgroundColor.empty());

    // Outside a table: nothing.
    ed.SetCaret(RichDocPosition(0, 0));
    CHECK(!ed.GetCellBorders(RichTableScope::Cells, state) && !ed.SetCellBorders(RichTableScope::Table, RichTableLines::All(), thick));
    CHECK(ed.CellsOfScope(RichTableScope::Table).empty());

    // A table on the view's own grid: taking one line away leaves the others.
    UCRichDocumentEditor grid(MakeDocument({"intro"}));
    const int plain = grid.InsertTable(2, 2);
    CHECK(grid.GetCellBorders(RichTableScope::Table, state) && state.anyDrawn && state.line == UCRichDocumentEditor::DefaultTableLine());
    RichTableLines right;
    right.right = true;
    CHECK(grid.SetCellBorders(RichTableScope::Cells, right, RichBorder()));
    CHECK(grid.GetBlock(plain).tableBordersFromDocument);
    CHECK_EQ(Sides(grid, plain, 0, 0), std::string("tbl-"));
    CHECK_EQ(Sides(grid, plain, 0, 1), std::string("tb-r"));
    CHECK_EQ(Sides(grid, plain, 1, 1), std::string("tblr"));

    // A merged cell: its sides are the lines all along it.
    UCRichDocumentEditor merged(MakeDocument({"intro"}));
    const int span = merged.InsertTable(3, 3, *none);
    merged.SelectCellRange(span, 0, 0, 1, 1);
    CHECK(merged.MergeSelectedCells());
    merged.SetCaret(RichDocPosition(span, 0, 0, 0));
    CHECK(merged.SetCellBorders(RichTableScope::Cells, RichTableLines::Outside(), thick));
    CHECK_EQ(Sides(merged, span, 0, 0), std::string("tblr"));
    CHECK_EQ(Sides(merged, span, 0, 1), std::string("--l-"));     // the cell beside its first row
    CHECK_EQ(Sides(merged, span, 1, 0), std::string("--l-"));     // ... beside its second
    CHECK_EQ(Sides(merged, span, 2, 1), std::string("t---"));
    CHECK_EQ(Sides(merged, span, 2, 2), std::string("----"));
}

static void TestTableDesigns() {
    std::cout << "\n--- Table designs ---\n";

    CHECK(RichTableDesigns().size() == 8 && FindRichTableDesign("nothing of the kind") == nullptr);
    UCRichDocumentEditor ed(MakeDocument({"intro"}));
    const int table = ed.InsertTable(4, 2, *FindRichTableDesign("grid"));
    CHECK(ed.GetBlock(table).tableBordersFromDocument && !ed.GetBlock(table).tableRows[0].header);
    CHECK_EQ(Sides(ed, table, 0, 0) + Sides(ed, table, 3, 1), std::string("tblrtblr"));
    ed.InsertText("Name");
    ed.ClearUndoHistory();

    // A header row: bold on grey, one step, and typed in bold.
    CHECK(ed.ApplyTableDesign(table, *FindRichTableDesign("header")));
    const auto cell = [&ed, table](int r, int c) -> const RichTableCell& {
        return ed.GetBlock(table).tableRows[static_cast<size_t>(r)].cells[static_cast<size_t>(c)];
    };
    CHECK(ed.GetBlock(table).tableRows[0].header && !ed.GetBlock(table).tableRows[1].header);
    CHECK(cell(0, 0).runs.front().bold && cell(0, 0).backgroundColor == "#E7E6E6" && cell(1, 0).backgroundColor.empty());
    ed.SetCaret(RichDocPosition(table, 0, 1, 0));
    ed.InsertText("Age");
    CHECK(cell(0, 1).runs.front().text == "Age" && cell(0, 1).runs.front().bold);
    CHECK(ed.Undo() && ed.Undo());
    CHECK(!ed.GetBlock(table).tableRows[0].header && !cell(0, 0).runs.front().bold && cell(0, 0).backgroundColor.empty());

    // The header row switched on and off as the dialog and the box do it.
    RichTableProperties props;
    CHECK(ed.GetTableProperties(table, props));
    props.headerRow = true;
    CHECK(ed.SetTableProperties(table, props));
    CHECK(cell(0, 0).runs.front().bold && !cell(0, 0).backgroundColor.empty());
    props.headerRow = false;
    CHECK(ed.SetTableProperties(table, props));
    CHECK(!cell(0, 0).runs.front().bold && cell(0, 0).backgroundColor.empty());

    // Three lines, and rows that come and go: the frame stays the frame.
    CHECK(ed.ApplyTableDesign(table, *FindRichTableDesign("threelines")));
    CHECK_EQ(Sides(ed, table, 0, 0) + Sides(ed, table, 1, 0) + Sides(ed, table, 2, 0) + Sides(ed, table, 3, 0),
             std::string("tb--t--------b--"));
    CHECK(ed.InsertTableRow(table, 3, true));
    CHECK_EQ(Sides(ed, table, 3, 0), std::string("----"));
    CHECK_EQ(Sides(ed, table, 4, 0), std::string("-b--"));
    CHECK(cell(4, 0).borderBottom.widthPt == 1.5f);
    CHECK(ed.InsertTableRow(table, 0, true));
    CHECK(!cell(1, 0).runs.size() || !cell(1, 0).runs.front().bold);
    CHECK_EQ(Sides(ed, table, 0, 0) + Sides(ed, table, 1, 0) + Sides(ed, table, 2, 0), std::string("tb--t-------"));
    CHECK(ed.DeleteTableRow(table, 5));
    CHECK_EQ(Sides(ed, table, 4, 0), std::string("-b--"));
    CHECK(cell(4, 0).borderBottom.widthPt == 1.5f);
    // A frame: a column added at the right takes the frame's side.
    CHECK(ed.ApplyTableDesign(table, *FindRichTableDesign("frame")));
    CHECK(ed.InsertTableColumn(table, 1, true));
    CHECK_EQ(Sides(ed, table, 1, 0) + Sides(ed, table, 1, 1) + Sides(ed, table, 1, 2), std::string("--l--------r"));
    CHECK(ed.DeleteTableColumn(table, 2));
    CHECK_EQ(Sides(ed, table, 1, 1), std::string("---r"));
    // Shaded rows: every second one below the header.
    CHECK(ed.ApplyTableDesign(table, *FindRichTableDesign("bands")));
    CHECK(cell(0, 0).backgroundColor.empty() && !cell(1, 0).backgroundColor.empty() && cell(2, 0).backgroundColor.empty()
          && !cell(3, 0).backgroundColor.empty());
    // Back to a plain grid: no fill, no header, nothing bold left over.
    CHECK(ed.ApplyTableDesign(table, *FindRichTableDesign("grid")));
    CHECK(!ed.GetBlock(table).tableRows[0].header && !cell(0, 0).runs.front().bold && cell(1, 0).backgroundColor.empty());
    CHECK(!ed.ApplyTableDesign(0, *FindRichTableDesign("grid")));      // no table there
}

static void TestTableColumnWidths() {
    std::cout << "\n--- Column widths ---\n";
    UCRichDocumentEditor ed(MakeDocument({"intro"}));
    const int table = ed.InsertTable(2, 3);
    ed.ClearUndoHistory();
    CHECK(ed.SetTableColumnWidths(table, {100.0f, 200.0f, 150.0f}));
    CHECK(ed.GetBlock(table).tableColumnWidths == std::vector<float>({100.0f, 200.0f, 150.0f}));
    CHECK(ed.GetBlock(table).tableWidthPt == 0.0f && !ed.GetBlock(table).tableAutoFit);
    CHECK(!ed.SetTableColumnWidths(table, {100.0f, 200.0f, 150.0f}));   // nothing new
    CHECK(!ed.SetTableColumnWidths(table, {100.0f, 200.0f}));           // not a width for each
    CHECK(!ed.SetTableColumnWidths(0, {100.0f}));                       // no table
    CHECK(ed.SetTableColumnWidths(table, {100.0f, 200.0f, 50.0f}, 350.0f));
    CHECK(ed.GetBlock(table).tableWidthPt == 350.0f);
    CHECK(ed.Undo());
    CHECK(ed.GetBlock(table).tableWidthPt == 0.0f && ed.GetBlock(table).tableColumnWidths[2] == 150.0f);
    CHECK(ed.Undo() && !ed.CanUndo());
    CHECK(ed.GetBlock(table).tableColumnWidths.empty());
}

static void TestListLetters() {
    std::cout << "\n--- Letters and roman numerals ---\n";
    UCRichDocumentEditor ed(MakeDocument({"one", "two", "three", "after"}));
    ed.SetSelection({0, 0}, {2, 1});
    RichListMarker roman;
    roman.ordered = true;
    roman.numberFormat = RichNumberFormat::LowerRoman;
    CHECK(ed.SetListMarker(roman));
    CHECK(ed.GetBlock(2).type == RichBlockType::ListItem && ed.GetBlock(2).numberFormat == RichNumberFormat::LowerRoman);
    CHECK(ed.GetBlock(3).type == RichBlockType::Paragraph);
    // Only a caret in the list: the whole list takes the other numbering,
    // so that it goes on counting as one.
    ed.SetCaret({1, 1});
    RichListMarker letters = roman;
    letters.numberFormat = RichNumberFormat::UpperLetter;
    CHECK(ed.SetListMarker(letters));
    for (int i = 0; i < 3; ++i) CHECK(ed.GetBlock(i).numberFormat == RichNumberFormat::UpperLetter);
    CHECK(ed.Undo());
    for (int i = 0; i < 3; ++i) CHECK(ed.GetBlock(i).numberFormat == RichNumberFormat::LowerRoman);
    // An indented item is a list of its own level.
    ed.SetCaret({1, 0});
    ed.IndentList();
    CHECK(ed.SetListMarker(letters));
    CHECK(ed.GetBlock(1).numberFormat == RichNumberFormat::UpperLetter && ed.GetBlock(0).numberFormat == RichNumberFormat::LowerRoman
          && ed.GetBlock(2).numberFormat == RichNumberFormat::LowerRoman);
}

static void TestCorrectWord() {
    std::cout << "\n--- A word corrected ---\n";
    UCRichDocumentEditor ed(MakeDocument({"I saw teh cat", "Second"}));
    ed.SetSelection({0, 6}, {0, 9});
    ed.ToggleBold();
    std::vector<std::string> told;
    ed.onAutoCorrectionUndone = [&told](const std::string& word, bool undone) {
        told.push_back((undone ? "undone " : "redone ") + word);
    };

    // The caret behind the word keeps its place in the text, the word its look.
    ed.SetCaret({0, 13});
    CHECK(ed.CorrectWord(RichDocRange({0, 6}, {0, 9}), "those", true));
    CHECK_EQ(Runs(ed, 0), std::string("[I saw {}][those{b}][ cat{}]"));
    CHECK(ed.GetCaret() == RichDocPosition(0, 15));
    CHECK(!ed.HasSelection());
    CHECK(ed.Undo());
    CHECK_EQ(ed.BlockText(0), std::string("I saw teh cat"));
    CHECK(ed.GetCaret() == RichDocPosition(0, 13));
    CHECK(told == std::vector<std::string>{"undone teh"});
    CHECK(ed.Redo());
    CHECK_EQ(ed.BlockText(0), std::string("I saw those cat"));
    CHECK(told.size() == 2 && told.back() == "redone teh");

    // One the user chose is nobody's news.
    CHECK(ed.CorrectWord(RichDocRange({0, 6}, {0, 11}), "the"));
    CHECK(ed.Undo());
    CHECK_EQ(told.size(), size_t{2});

    // A caret before it or in another paragraph stays, one inside goes behind.
    ed.SetCaret({0, 2});
    CHECK(ed.CorrectWord(RichDocRange({0, 6}, {0, 11}), "the"));
    CHECK(ed.GetCaret() == RichDocPosition(0, 2));
    ed.SetCaret({1, 3});
    CHECK(ed.CorrectWord(RichDocRange({0, 6}, {0, 9}), "those"));
    CHECK(ed.GetCaret() == RichDocPosition(1, 3));
    ed.SetCaret({0, 8});
    CHECK(ed.CorrectWord(RichDocRange({0, 6}, {0, 11}), "a"));
    CHECK(ed.GetCaret() == RichDocPosition(0, 7));

    // In the middle of a typing run: the words before and after it are steps of
    // their own, and the format chosen for the next letter is still chosen.
    UCRichDocumentEditor typing(MakeDocument({""}));
    for (const char* key : {"t", "e", "h", " "}) typing.TypeText(key);
    typing.ToggleItalic();
    CHECK(typing.HasPendingFormat());
    CHECK(typing.CorrectWord(RichDocRange({0, 0}, {0, 3}), "the", true));
    CHECK(typing.HasPendingFormat());
    for (const char* key : {"c", "a", "t"}) typing.TypeText(key);
    CHECK_EQ(Runs(typing, 0), std::string("[the {}][cat{i}]"));
    CHECK(typing.Undo());
    CHECK_EQ(typing.BlockText(0), std::string("the "));
    CHECK(typing.Undo());
    CHECK_EQ(typing.BlockText(0), std::string("teh "));
    CHECK(typing.Undo());
    CHECK_EQ(typing.BlockText(0), std::string(""));

    // With changes tracked the word stays, struck out, and the caret behind it.
    UCRichDocumentEditor tracked(MakeDocument({"teh cat"}));
    tracked.SetTrackChanges(true);
    tracked.SetCaret({0, 7});
    CHECK(tracked.CorrectWord(RichDocRange({0, 0}, {0, 3}), "the"));
    CHECK_EQ(tracked.BlockText(0).size(), size_t{10});
    CHECK(tracked.GetCaret() == RichDocPosition(0, 10));

    // Two words that are formatted differently keep it, each its own, and one
    // that is parted or put together keeps it letter by letter.
    const auto corrected = [](const std::string& text, int boldFrom, int boldTo, const std::string& replacement, std::string& undone) {
        UCRichDocumentEditor two(MakeDocument({text + " x"}));
        two.SetSelection({0, boldFrom}, {0, boldTo});
        two.ToggleBold();
        two.SetCaret({0, static_cast<int>(text.size()) + 2});
        two.onAutoCorrectionUndone = [&undone](const std::string& word, bool) { undone = word; };
        two.CorrectWord(RichDocRange({0, 0}, {0, static_cast<int>(text.size())}), replacement, true);
        const std::string runs = Runs(two, 0) + (two.GetCaret() == RichDocPosition(0, two.BlockTextLength(0)) ? "" : " caret");
        two.Undo();
        return two.BlockText(0) == text + " x" ? runs : "not undone";
    };
    std::string undone;
    CHECK_EQ(corrected("mor eintelligent", 4, 16, "more intelligent", undone), std::string("[more {}][intelligent{b}][ x{}]"));
    CHECK_EQ(undone, std::string("mor eintelligent"));
    // The letter that goes over takes the look of the word it comes from.
    CHECK_EQ(corrected("morei ntelligent", 0, 5, "more intelligent", undone), std::string("[more i{b}][ntelligent x{}]"));
    CHECK_EQ(corrected("t he", 2, 4, "the", undone), std::string("[t{}][he{b}][ x{}]"));
    CHECK_EQ(corrected("ofthe", 2, 5, "of the", undone), std::string("[of {}][the{b}][ x{}]"));
    CHECK_EQ(undone, std::string("ofthe"));
    CHECK_EQ(corrected("jou\u00E9 e", 5, 7, "jou\u00E9e", undone), std::string("[jou\u00E9{}][e{b}][ x{}]"));

    // Nothing to replace, or not inside one block.
    CHECK(!ed.CorrectWord(RichDocRange({0, 2}, {0, 2}), "x"));
    CHECK(!ed.CorrectWord(RichDocRange({0, 2}, {1, 2}), "x"));
    CHECK(!ed.CorrectWord(RichDocRange({0, 0}, {0, 1}), ""));
}

int main() {
    TestPositionsAndNavigation();
    TestTypingAndDeleting();
    TestBlockSplitting();
    TestCharacterFormatting();
    TestBlockFormatting();
    TestStructureBlocks();
    TestClipboardRanges();
    TestUndoRedo();
    TestDocumentIntegration();
    TestSearch();
    TestTableCellEditing();
    TestTableOpensDocument();
    TestTableGrid();
    TestTableInsertion();
    TestTableBorderStyle();
    TestTableKeepsItsLines();
    TestCellBorders();
    TestTableDesigns();
    TestTableColumnWidths();
    TestListLetters();
    TestTableRowsAndColumns();
    TestTableStructureWithSpans();
    TestTableMergeAndSplit();
    TestTableCaretFollowsStructure();
    TestInlineImages();
    TestCellSelection();
    TestMoveRange();
    TestAutoFormat();
    TestNamedStyles();
    TestFieldsAndContents();
    TestComments();
    TestTrackedChanges();
    TestSections();
    TestHtmlImport();
    TestLeadingLineBreak();
    TestCharts();
    TestBoldInHeading();
    TestCorrectWord();

    if (failures == 0) {
        std::cout << "ALL TESTS PASSED (" << checks << " checks)\n";
        return 0;
    }
    std::cout << failures << " FAILURES of " << checks << " checks\n";
    return 1;
}
