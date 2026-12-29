// UltraCanvas/core/UltraCanvasTextArea_Markdown.cpp
// Markdown hybrid rendering enhancement for TextArea
// Shows current line as plain text, all other lines as formatted markdown
// Version: 2.11.1 - tables are sized again with every other line when the width changes (lineLayoutsWidth)
// Version: 2.11.0 - task lists show checkboxes, ticked with a click (ToggleMarkdownCheckbox); bold,
//                  italic, strike-through, super- and subscript nest, and `_` inside a word or a
//                  lone `*` between spaces is text; ToggleMarkdownInlineFormat, HasMarkdownInlineFormat,
//                  ToggleMarkdownCodeBlock, InsertTextAroundSelection; links are found where they
//                  are drawn when the view is scrolled sideways
// Version: 2.10.0 - ToggleMarkdownLineFormat / HasMarkdownLineFormat: list, quote and heading
//                  markers of the selected lines switched on, off or for one another
// Version: 2.9.0 - StyleMarkdownCaretLine: the caret's line is formatted like the rendered
//                  lines over its source, its markup dimmed, a table row's cells under their
//                  columns
// Version: 2.8.5 - each table cell maps its text back to the source line (cpMap), so a
//                  selection or a search match can be painted inside it
// Version: 2.8.4 - a table is sized to the visible width once it is known: without word wrap the
//                  first layout ran before the visible area was measured, so tables kept their
//                  100 px floor and broke header words ("Quar-ter") with room to spare
// Version: 2.8.3 - a backslash escape inside bold, italic or strike-through is resolved, as outside
//                  ("*\\[Picture]*" shows "[Picture]"), and an escaped marker does not close the run
// Version: 2.8.2 - a table's separator row is only a small gap when there is no
//                 line-number gutter (the rule under the header is drawn at its top)
// Version: 2.8.1 - footnote, abbreviation and anchor tooltips are placed at the pointer
//                 in the window, not offset by the text area's position in it
// Version: 2.8.0 - GitHub-style heading anchors: [Section](#section) jumps without {#id}
// Version: 2.7.1 - MarkdownHybridStyle::linkUnderline is honoured (links were always underlined)
// Version: 2.7.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasTextArea.h"
#include "UltraCanvasSyntaxTokenizer.h"
#include "UltraCanvasLanguageDetect.h"   // the language of an indented code block
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasUtilsUtf8.h"
#include <cctype>
#include "UltraCanvasTooltipManager.h"
#include "Plugins/Text/UltraCanvasMarkdown.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageViewer.h"
#include "UltraCanvasWindow.h"
#include <algorithm>
#include <cstring>
#include <sstream>
#include <cmath>
#include <regex>
#include <functional>
#include <memory>
#include <unordered_map>

namespace UltraCanvas {
    // Maps :shortcode: names to their UTF-8 emoji. Mirrors the table in
    // UltraCanvasTextArea_Markdown.cpp — kept duplicated to keep the inline scanner
    // self-contained rather than introducing a shared header for a single lookup.
    static const std::string& LookupEmojiShortcode(const std::string& code) {
        static const std::unordered_map<std::string, std::string> emojiMap = {
                // Smileys & People
                {"smile",           "\xF0\x9F\x98\x84"},   // 😄
                {"laughing",        "\xF0\x9F\x98\x86"},   // 😆
                {"blush",           "\xF0\x9F\x98\x8A"},   // 😊
                {"smiley",          "\xF0\x9F\x98\x83"},   // 😃
                {"relaxed",         "\xE2\x98\xBA"},       // ☺
                {"smirk",           "\xF0\x9F\x98\x8F"},   // 😏
                {"heart_eyes",      "\xF0\x9F\x98\x8D"},   // 😍
                {"kissing_heart",   "\xF0\x9F\x98\x98"},   // 😘
                {"wink",            "\xF0\x9F\x98\x89"},   // 😉
                {"grinning",        "\xF0\x9F\x98\x80"},   // 😀
                {"grin",            "\xF0\x9F\x98\x81"},   // 😁
                {"thinking",        "\xF0\x9F\xA4\x94"},   // 🤔
                {"joy",             "\xF0\x9F\x98\x82"},   // 😂
                {"rofl",            "\xF0\x9F\xA4\xA3"},   // 🤣
                {"sweat_smile",     "\xF0\x9F\x98\x85"},   // 😅
                {"sob",             "\xF0\x9F\x98\xAD"},   // 😭
                {"cry",             "\xF0\x9F\x98\xA2"},   // 😢
                {"angry",           "\xF0\x9F\x98\xA0"},   // 😠
                {"rage",            "\xF0\x9F\x98\xA1"},   // 😡
                {"scream",          "\xF0\x9F\x98\xB1"},   // 😱
                {"sunglasses",      "\xF0\x9F\x98\x8E"},   // 😎
                {"confused",        "\xF0\x9F\x98\x95"},   // 😕
                {"disappointed",    "\xF0\x9F\x98\x9E"},   // 😞
                {"worried",         "\xF0\x9F\x98\x9F"},   // 😟
                {"hushed",          "\xF0\x9F\x98\xAF"},   // 😯
                {"astonished",      "\xF0\x9F\x98\xB2"},   // 😲
                {"sleeping",        "\xF0\x9F\x98\xB4"},   // 😴
                {"mask",            "\xF0\x9F\x98\xB7"},   // 😷
                {"nerd_face",       "\xF0\x9F\xA4\x93"},   // 🤓
                {"stuck_out_tongue","\xF0\x9F\x98\x9B"},   // 😛
                {"yum",             "\xF0\x9F\x98\x8B"},   // 😋
                {"clown_face",      "\xF0\x9F\xA4\xA1"},   // 🤡
                {"skull",           "\xF0\x9F\x92\x80"},   // 💀
                {"ghost",           "\xF0\x9F\x91\xBB"},   // 👻
                {"alien",           "\xF0\x9F\x91\xBD"},   // 👽
                {"robot",           "\xF0\x9F\xA4\x96"},   // 🤖
                // Gestures & Body
                {"thumbsup",        "\xF0\x9F\x91\x8D"},   // 👍
                {"+1",              "\xF0\x9F\x91\x8D"},   // 👍
                {"thumbsdown",      "\xF0\x9F\x91\x8E"},   // 👎
                {"-1",              "\xF0\x9F\x91\x8E"},   // 👎
                {"wave",            "\xF0\x9F\x91\x8B"},   // 👋
                {"clap",            "\xF0\x9F\x91\x8F"},   // 👏
                {"raised_hands",    "\xF0\x9F\x99\x8C"},   // 🙌
                {"pray",            "\xF0\x9F\x99\x8F"},   // 🙏
                {"handshake",       "\xF0\x9F\xA4\x9D"},   // 🤝
                {"muscle",          "\xF0\x9F\x92\xAA"},   // 💪
                {"point_up",        "\xE2\x98\x9D"},       // ☝
                {"point_down",      "\xF0\x9F\x91\x87"},   // 👇
                {"point_left",      "\xF0\x9F\x91\x88"},   // 👈
                {"point_right",     "\xF0\x9F\x91\x89"},   // 👉
                {"ok_hand",         "\xF0\x9F\x91\x8C"},   // 👌
                {"v",               "\xE2\x9C\x8C"},       // ✌
                {"eyes",            "\xF0\x9F\x91\x80"},   // 👀
                // Hearts & Symbols
                {"heart",           "\xE2\x9D\xA4"},       // ❤
                {"broken_heart",    "\xF0\x9F\x92\x94"},   // 💔
                {"star",            "\xE2\xAD\x90"},       // ⭐
                {"sparkles",        "\xE2\x9C\xA8"},       // ✨
                {"fire",            "\xF0\x9F\x94\xA5"},   // 🔥
                {"100",             "\xF0\x9F\x92\xAF"},   // 💯
                {"boom",            "\xF0\x9F\x92\xA5"},   // 💥
                {"zap",             "\xE2\x9A\xA1"},       // ⚡
                {"warning",         "\xE2\x9A\xA0"},       // ⚠
                {"x",               "\xE2\x9D\x8C"},       // ❌
                {"white_check_mark","\xE2\x9C\x85"},       // ✅
                {"heavy_check_mark","\xE2\x9C\x94"},       // ✔
                {"ballot_box_with_check", "\xE2\x98\x91"}, // ☑
                {"question",        "\xE2\x9D\x93"},       // ❓
                {"exclamation",     "\xE2\x9D\x97"},       // ❗
                {"bulb",            "\xF0\x9F\x92\xA1"},   // 💡
                {"mega",            "\xF0\x9F\x93\xA3"},   // 📣
                {"bell",            "\xF0\x9F\x94\x94"},   // 🔔
                {"bookmark",        "\xF0\x9F\x94\x96"},   // 🔖
                {"link",            "\xF0\x9F\x94\x97"},   // 🔗
                {"key",             "\xF0\x9F\x94\x91"},   // 🔑
                {"lock",            "\xF0\x9F\x94\x92"},   // 🔒
                // Nature & Weather
                {"sunny",           "\xE2\x98\x80"},       // ☀
                {"cloud",           "\xE2\x98\x81"},       // ☁
                {"umbrella",        "\xE2\x98\x82"},       // ☂
                {"snowflake",       "\xE2\x9D\x84"},       // ❄
                {"rainbow",         "\xF0\x9F\x8C\x88"},   // 🌈
                {"earth_americas",  "\xF0\x9F\x8C\x8E"},   // 🌎
                {"seedling",        "\xF0\x9F\x8C\xB1"},   // 🌱
                {"evergreen_tree",  "\xF0\x9F\x8C\xB2"},   // 🌲
                {"fallen_leaf",     "\xF0\x9F\x8D\x82"},   // 🍂
                {"rose",            "\xF0\x9F\x8C\xB9"},   // 🌹
                {"sunflower",       "\xF0\x9F\x8C\xBB"},   // 🌻
                // Food & Drink
                {"coffee",          "\xE2\x98\x95"},       // ☕
                {"beer",            "\xF0\x9F\x8D\xBA"},   // 🍺
                {"wine_glass",      "\xF0\x9F\x8D\xB7"},   // 🍷
                {"pizza",           "\xF0\x9F\x8D\x95"},   // 🍕
                {"hamburger",       "\xF0\x9F\x8D\x94"},   // 🍔
                {"cake",            "\xF0\x9F\x8E\x82"},   // 🎂
                {"apple",           "\xF0\x9F\x8D\x8E"},   // 🍎
                // Activities & Objects
                {"tent",            "\xE2\x9B\xBA"},       // ⛺
                {"camping",         "\xF0\x9F\x8F\x95"},   // 🏕
                {"rocket",          "\xF0\x9F\x9A\x80"},   // 🚀
                {"trophy",          "\xF0\x9F\x8F\x86"},   // 🏆
                {"medal",           "\xF0\x9F\x8F\x85"},   // 🏅
                {"tada",            "\xF0\x9F\x8E\x89"},   // 🎉
                {"confetti_ball",   "\xF0\x9F\x8E\x8A"},   // 🎊
                {"gift",            "\xF0\x9F\x8E\x81"},   // 🎁
                {"balloon",         "\xF0\x9F\x8E\x88"},   // 🎈
                {"art",             "\xF0\x9F\x8E\xA8"},   // 🎨
                {"musical_note",    "\xF0\x9F\x8E\xB5"},   // 🎵
                {"guitar",          "\xF0\x9F\x8E\xB8"},   // 🎸
                {"video_game",      "\xF0\x9F\x8E\xAE"},   // 🎮
                {"soccer",          "\xE2\x9A\xBD"},       // ⚽
                {"basketball",      "\xF0\x9F\x8F\x80"},   // 🏀
                // Objects & Tech
                {"computer",        "\xF0\x9F\x92\xBB"},   // 💻
                {"phone",           "\xF0\x9F\x93\xB1"},   // 📱
                {"email",           "\xF0\x9F\x93\xA7"},   // 📧
                {"memo",            "\xF0\x9F\x93\x9D"},   // 📝
                {"book",            "\xF0\x9F\x93\x96"},   // 📖
                {"pencil",          "\xE2\x9C\x8F"},       // ✏
                {"pencil2",         "\xE2\x9C\x8F"},       // ✏
                {"wrench",          "\xF0\x9F\x94\xA7"},   // 🔧
                {"hammer",          "\xF0\x9F\x94\xA8"},   // 🔨
                {"gear",            "\xE2\x9A\x99"},       // ⚙
                {"package",         "\xF0\x9F\x93\xA6"},   // 📦
                {"chart_with_upwards_trend", "\xF0\x9F\x93\x88"}, // 📈
                {"mag",             "\xF0\x9F\x94\x8D"},   // 🔍
                {"clipboard",       "\xF0\x9F\x93\x8B"},   // 📋
                {"pushpin",         "\xF0\x9F\x93\x8C"},   // 📌
                // Arrows & Misc
                {"arrow_right",     "\xE2\x9E\xA1"},       // ➡
                {"arrow_left",      "\xE2\xAC\x85"},       // ⬅
                {"arrow_up",        "\xE2\xAC\x86"},       // ⬆
                {"arrow_down",      "\xE2\xAC\x87"},       // ⬇
                {"recycle",         "\xE2\x99\xBB"},       // ♻
                {"copyright",       "\xC2\xA9"},           // ©
                {"registered",      "\xC2\xAE"},           // ®
                {"tm",              "\xE2\x84\xA2"},       // ™
                {"info",            "\xE2\x84\xB9"},       // ℹ
        };
        static const std::string kEmpty;
        auto it = emojiMap.find(code);
        return it != emojiMap.end() ? it->second : kEmpty;
    }

    // Typography substitutions — parenthesised markers that expand unconditionally, matching
    // Pandoc / markdown-it's "smart" behaviour. Longest literal first so `(tm)` wins over
    // `(t…`. Escape with `\(c\)` to keep the literal.
    struct Emoticon { const char* text; const char* emoji; };
    static const std::vector<Emoticon>& TypographyTable() {
        static const std::vector<Emoticon> table = {
                {"(tm)", "\xE2\x84\xA2"},   // ™
                {"(TM)", "\xE2\x84\xA2"},   // ™
                {"(c)",  "\xC2\xA9"},       // ©
                {"(C)",  "\xC2\xA9"},       // ©
                {"(r)",  "\xC2\xAE"},       // ®
                {"(R)",  "\xC2\xAE"},       // ®
                {"(p)",  "\xE2\x84\x97"},   // ℗
                {"(P)",  "\xE2\x84\x97"},   // ℗
        };
        return table;
    }

    // ASCII emoticon table — longest literal first so prefix matching picks the full form
    // (`:-)` before `:)`). Only matched on a word boundary in ParseInlineMarkdownRuns so
    // `http://` or `(8)` aren't disturbed.
    static const std::vector<Emoticon>& EmoticonTable() {
        static const std::vector<Emoticon> table = {
                {":'(",  "\xF0\x9F\x98\xA2"},   // 😢
                {":-)",  "\xF0\x9F\x99\x82"},   // 🙂
                {":-(",  "\xF0\x9F\x99\x81"},   // 🙁
                {":-D",  "\xF0\x9F\x98\x83"},   // 😃
                {":-P",  "\xF0\x9F\x98\x9B"},   // 😛
                {":-p",  "\xF0\x9F\x98\x9B"},   // 😛
                {":-O",  "\xF0\x9F\x98\xB2"},   // 😲
                {":-o",  "\xF0\x9F\x98\xB2"},   // 😲
                {":-|",  "\xF0\x9F\x98\x90"},   // 😐
                {":-/",  "\xF0\x9F\x98\x95"},   // 😕
                {";-)",  "\xF0\x9F\x98\x89"},   // 😉
                {"8-)",  "\xF0\x9F\x98\x8E"},   // 😎
                {":)",   "\xF0\x9F\x99\x82"},   // 🙂
                {":(",   "\xF0\x9F\x99\x81"},   // 🙁
                {":D",   "\xF0\x9F\x98\x83"},   // 😃
                {":P",   "\xF0\x9F\x98\x9B"},   // 😛
                {":p",   "\xF0\x9F\x98\x9B"},   // 😛
                {":O",   "\xF0\x9F\x98\xB2"},   // 😲
                {":o",   "\xF0\x9F\x98\xB2"},   // 😲
                {":|",   "\xF0\x9F\x98\x90"},   // 😐
                {":/",   "\xF0\x9F\x98\x95"},   // 😕
                {";)",   "\xF0\x9F\x98\x89"},   // 😉
                {"8)",   "\xF0\x9F\x98\x8E"},   // 😎
                {"<3",   "\xE2\x9D\xA4"},       // ❤
        };
        return table;
    }

    // Convert LaTeX-style commands inside `$…$` math spans to UTF-8 characters.
    // Copied from UltraCanvasTextArea_Markdown.cpp's SubstituteGreekLetters — kept
    // duplicated rather than shared via a new header, matching the pattern used for the
    // emoji / emoticon / typography tables above.
    static std::string SubstituteGreekLetters(const std::string& input) {
        static const std::vector<std::pair<std::string, std::string>> greekMap = []() {
            std::vector<std::pair<std::string, std::string>> map = {
                    // Lowercase Greek
                    {"\\alpha",    "\xCE\xB1"},   // α
                    {"\\beta",     "\xCE\xB2"},   // β
                    {"\\gamma",    "\xCE\xB3"},   // γ
                    {"\\delta",    "\xCE\xB4"},   // δ
                    {"\\epsilon",  "\xCE\xB5"},   // ε
                    {"\\varepsilon","\xCE\xB5"},  // ε (variant)
                    {"\\zeta",     "\xCE\xB6"},   // ζ
                    {"\\eta",      "\xCE\xB7"},   // η
                    {"\\theta",    "\xCE\xB8"},   // θ
                    {"\\vartheta", "\xCF\x91"},   // ϑ (variant)
                    {"\\iota",     "\xCE\xB9"},   // ι
                    {"\\kappa",    "\xCE\xBA"},   // κ
                    {"\\lambda",   "\xCE\xBB"},   // λ
                    {"\\mu",       "\xCE\xBC"},   // μ
                    {"\\nu",       "\xCE\xBD"},   // ν
                    {"\\xi",       "\xCE\xBE"},   // ξ
                    {"\\pi",       "\xCF\x80"},   // π
                    {"\\rho",      "\xCF\x81"},   // ρ
                    {"\\sigma",    "\xCF\x83"},   // σ
                    {"\\tau",      "\xCF\x84"},   // τ
                    {"\\upsilon",  "\xCF\x85"},   // υ
                    {"\\phi",      "\xCF\x86"},   // φ
                    {"\\varphi",   "\xCF\x86"},   // φ (variant)
                    {"\\chi",      "\xCF\x87"},   // χ
                    {"\\psi",      "\xCF\x88"},   // ψ
                    {"\\omega",    "\xCF\x89"},   // ω
                    // Uppercase Greek
                    {"\\Alpha",    "\xCE\x91"},   // Α
                    {"\\Beta",     "\xCE\x92"},   // Β
                    {"\\Gamma",    "\xCE\x93"},   // Γ
                    {"\\Delta",    "\xCE\x94"},   // Δ
                    {"\\Epsilon",  "\xCE\x95"},   // Ε
                    {"\\Zeta",     "\xCE\x96"},   // Ζ
                    {"\\Eta",      "\xCE\x97"},   // Η
                    {"\\Theta",    "\xCE\x98"},   // Θ
                    {"\\Iota",     "\xCE\x99"},   // Ι
                    {"\\Kappa",    "\xCE\x9A"},   // Κ
                    {"\\Lambda",   "\xCE\x9B"},   // Λ
                    {"\\Mu",       "\xCE\x9C"},   // Μ
                    {"\\Nu",       "\xCE\x9D"},   // Ν
                    {"\\Xi",       "\xCE\x9E"},   // Ξ
                    {"\\Pi",       "\xCE\xA0"},   // Π
                    {"\\Rho",      "\xCE\xA1"},   // Ρ
                    {"\\Sigma",    "\xCE\xA3"},   // Σ
                    {"\\Tau",      "\xCE\xA4"},   // Τ
                    {"\\Upsilon",  "\xCE\xA5"},   // Υ
                    {"\\Phi",      "\xCE\xA6"},   // Φ
                    {"\\Chi",      "\xCE\xA7"},   // Χ
                    {"\\Psi",      "\xCE\xA8"},   // Ψ
                    {"\\Omega",    "\xCE\xA9"},   // Ω
                    // Math symbols
                    {"\\infty",    "\xE2\x88\x9E"},   // ∞
                    {"\\pm",       "\xC2\xB1"},       // ±
                    {"\\mp",       "\xE2\x88\x93"},   // ∓
                    {"\\times",    "\xC3\x97"},       // ×
                    {"\\div",      "\xC3\xB7"},       // ÷
                    {"\\cdot",     "\xC2\xB7"},       // ·
                    {"\\cdots",    "\xE2\x8B\xAF"},   // ⋯
                    {"\\ldots",    "\xE2\x80\xA6"},   // …
                    {"\\leq",      "\xE2\x89\xA4"},   // ≤
                    {"\\geq",      "\xE2\x89\xA5"},   // ≥
                    {"\\neq",      "\xE2\x89\xA0"},   // ≠
                    {"\\le",       "\xE2\x89\xA4"},   // ≤
                    {"\\ge",       "\xE2\x89\xA5"},   // ≥
                    {"\\ne",       "\xE2\x89\xA0"},   // ≠
                    {"\\approx",   "\xE2\x89\x88"},   // ≈
                    {"\\equiv",    "\xE2\x89\xA1"},   // ≡
                    {"\\sum",      "\xE2\x88\x91"},   // ∑
                    {"\\prod",     "\xE2\x88\x8F"},   // ∏
                    {"\\int",      "\xE2\x88\xAB"},   // ∫
                    {"\\partial",  "\xE2\x88\x82"},   // ∂
                    {"\\nabla",    "\xE2\x88\x87"},   // ∇
                    {"\\forall",   "\xE2\x88\x80"},   // ∀
                    {"\\exists",   "\xE2\x88\x83"},   // ∃
                    {"\\in",       "\xE2\x88\x88"},   // ∈
                    {"\\notin",    "\xE2\x88\x89"},   // ∉
                    {"\\subset",   "\xE2\x8A\x82"},   // ⊂
                    {"\\supset",   "\xE2\x8A\x83"},   // ⊃
                    {"\\cup",      "\xE2\x88\xAA"},   // ∪
                    {"\\cap",      "\xE2\x88\xA9"},   // ∩
                    {"\\emptyset", "\xE2\x88\x85"},   // ∅
                    {"\\sqrt",     "\xE2\x88\x9A"},   // √
                    {"\\langle",   "\xE2\x9F\xA8"},   // ⟨
                    {"\\rangle",   "\xE2\x9F\xA9"},   // ⟩
                    {"\\to",       "\xE2\x86\x92"},   // →
                    {"\\gets",     "\xE2\x86\x90"},   // ←
                    {"\\leftarrow","\xE2\x86\x90"},   // ←
                    {"\\Rightarrow","\xE2\x87\x92"},  // ⇒
                    {"\\Leftarrow", "\xE2\x87\x90"},  // ⇐
                    {"\\iff",      "\xE2\x9F\xBA"},   // ⟺
                    {"\\implies",  "\xE2\x9F\xB9"},   // ⟹
                    // Named functions (upright text)
                    {"\\sin",  "sin"}, {"\\cos",  "cos"}, {"\\tan",  "tan"},
                    {"\\log",  "log"}, {"\\ln",   "ln"},  {"\\lim",  "lim"},
                    {"\\min",  "min"}, {"\\max",  "max"}, {"\\exp",  "exp"},
                    {"\\det",  "det"}, {"\\dim",  "dim"}, {"\\ker",  "ker"},
                    {"\\deg",  "deg"},
                    // Numeric super/subscripts with braces
                    {"^{0}",  "\xE2\x81\xB0"}, {"^{1}",  "\xC2\xB9"},
                    {"^{2}",  "\xC2\xB2"},     {"^{3}",  "\xC2\xB3"},
                    {"^{4}",  "\xE2\x81\xB4"}, {"^{5}",  "\xE2\x81\xB5"},
                    {"^{6}",  "\xE2\x81\xB6"}, {"^{7}",  "\xE2\x81\xB7"},
                    {"^{8}",  "\xE2\x81\xB8"}, {"^{9}",  "\xE2\x81\xB9"},
                    {"^{n}",  "\xE2\x81\xBF"}, {"^{i}",  "\xE2\x81\xB1"},
                    {"_{0}",  "\xE2\x82\x80"}, {"_{1}",  "\xE2\x82\x81"},
                    {"_{2}",  "\xE2\x82\x82"}, {"_{3}",  "\xE2\x82\x83"},
                    {"_{4}",  "\xE2\x82\x84"}, {"_{5}",  "\xE2\x82\x85"},
                    {"_{6}",  "\xE2\x82\x86"}, {"_{7}",  "\xE2\x82\x87"},
                    {"_{8}",  "\xE2\x82\x88"}, {"_{9}",  "\xE2\x82\x89"},
                    // Common Unicode fractions
                    {"\\frac{1}{2}", "\xC2\xBD"},
                    {"\\frac{1}{3}", "\xE2\x85\x93"},
                    {"\\frac{2}{3}", "\xE2\x85\x94"},
                    {"\\frac{1}{4}", "\xC2\xBC"},
                    {"\\frac{3}{4}", "\xC2\xBE"},
            };
            std::stable_sort(map.begin(), map.end(), [](const auto& a, const auto& b) {
                return a.first.length() > b.first.length();
            });
            return map;
        }();

        std::string result = input;
        for (const auto& [pattern, replacement] : greekMap) {
            const bool isBackslashCmd = (!pattern.empty() && pattern[0] == '\\');
            size_t searchPos = 0;
            while ((searchPos = result.find(pattern, searchPos)) != std::string::npos) {
                size_t afterMatch = searchPos + pattern.length();
                // Word boundary on backslash commands: don't let `\in` bite inside `\int…`.
                if (isBackslashCmd && afterMatch < result.length() &&
                    std::isalpha(static_cast<unsigned char>(result[afterMatch]))) {
                    searchPos++;
                    continue;
                }
                result.replace(searchPos, pattern.length(), replacement);
                searchPos += replacement.length();
            }
        }

        // Generic \frac{X}{Y} → X/Y (not in the known-fraction table)
        {
            size_t searchPos = 0;
            while ((searchPos = result.find("\\frac{", searchPos)) != std::string::npos) {
                size_t numEnd = result.find('}', searchPos + 6);
                if (numEnd != std::string::npos && numEnd + 1 < result.length() &&
                    result[numEnd + 1] == '{') {
                    size_t denEnd = result.find('}', numEnd + 2);
                    if (denEnd != std::string::npos) {
                        std::string num = result.substr(searchPos + 6, numEnd - searchPos - 6);
                        std::string den = result.substr(numEnd + 2, denEnd - numEnd - 2);
                        std::string frac = num + "/" + den;
                        result.replace(searchPos, denEnd - searchPos + 1, frac);
                        searchPos += frac.length();
                        continue;
                    }
                }
                break;
            }
        }

        // \text{...} / \mathbf{...} / \mathrm{...} → inner text.
        for (const char* cmd : { "\\text{", "\\mathbf{", "\\mathrm{" }) {
            const size_t cmdLen = std::strlen(cmd);
            size_t searchPos = 0;
            while ((searchPos = result.find(cmd, searchPos)) != std::string::npos) {
                size_t braceEnd = result.find('}', searchPos + cmdLen);
                if (braceEnd == std::string::npos) break;
                std::string content = result.substr(searchPos + cmdLen,
                                                    braceEnd - searchPos - cmdLen);
                result.replace(searchPos, braceEnd - searchPos + 1, content);
                searchPos += content.length();
            }
        }

        // \sqrt was already replaced with √ above — wrap its {…} argument as √(…)
        {
            size_t searchPos = 0;
            while ((searchPos = result.find("\xE2\x88\x9A{", searchPos)) != std::string::npos) {
                size_t braceEnd = result.find('}', searchPos + 4);
                if (braceEnd == std::string::npos) break;
                std::string content = result.substr(searchPos + 4, braceEnd - searchPos - 4);
                std::string replacement = "\xE2\x88\x9A(" + content + ")";
                result.replace(searchPos, braceEnd - searchPos + 1, replacement);
                searchPos += replacement.length();
            }
        }

        // Drop bare \left / \right delimiters.
        for (const char* cmd : { "\\left", "\\right" }) {
            const size_t cmdLen = std::strlen(cmd);
            size_t searchPos = 0;
            while ((searchPos = result.find(cmd, searchPos)) != std::string::npos) {
                result.erase(searchPos, cmdLen);
            }
        }

        return result;
    }

    // Doc-wide scan: pick up abbreviation definitions, footnote definitions, heading anchors,
    // and tally anchor link references. Runs once when markdownIndexDirty is set (after text
    // edits); read by MakeMarkdownLineLayout to decide anchor-return icons and abbreviation /
    // footnote tooltips.
    // Classify and resolve a markdown image url. Remote schemes (http/https/data/ftp) are left
    // unresolved with outIsRemote=true. Otherwise returns a local path: an absolute path verbatim,
    // or a relative path joined against the configured base directory. Existence/validity is left
    // to UCImage::Get (NormalizePath/realpath is unreliable for not-yet-validated paths).
    std::string UltraCanvasTextArea::ResolveMarkdownImagePath(const std::string& url,
                                                              bool& outIsRemote) const {
        outIsRemote = false;
        auto hasPrefix = [&](const char* p) {
            size_t n = std::strlen(p);
            return url.size() >= n && url.compare(0, n, p) == 0;
        };
        if (hasPrefix("http://") || hasPrefix("https://") ||
            hasPrefix("data:")   || hasPrefix("ftp://")) {
            outIsRemote = true;
            return url;
        }
        std::string path = hasPrefix("file://") ? url.substr(7) : url;

        // Absolute path: POSIX "/...", or Windows "X:\..." / "\...".
        bool isAbsolute = (!path.empty() && (path[0] == '/' || path[0] == '\\')) ||
                          (path.size() > 1 && path[1] == ':');
        if (isAbsolute) return path;

        // Relative: join against the base dir — explicit override, else the document's folder,
        // else the resources dir.
        std::string base = markdownBaseDirectory;
        if (base.empty() && !documentFilePath.empty()) {
            auto slash = documentFilePath.find_last_of("/\\");
            if (slash != std::string::npos) base = documentFilePath.substr(0, slash);
        }
        if (base.empty()) base = GetResourcesDir();
        if (!base.empty() && base.back() != '/' && base.back() != '\\') base.push_back('/');
        return base + path;
    }

    // GitHub's heading anchor: the heading's text (link targets dropped,
    // closing #s trimmed), lower-cased, spaces to '-', ASCII punctuation other
    // than '-' and '_' removed, non-ASCII bytes kept. "## `SetText()` & more"
    // becomes "settext--more", exactly as github.com renders the id.
    std::string UltraCanvasTextArea::MarkdownHeadingSlug(const std::string& headingText) {
        std::string text = headingText;
        while (!text.empty() && (text.back() == '#' || text.back() == ' ')) text.pop_back();
        std::string slug;
        for (size_t p = 0; p < text.size(); p++) {
            unsigned char c = (unsigned char)text[p];
            if (c == ']' && p + 1 < text.size() && text[p + 1] == '(') {
                auto close = text.find(')', p + 2);
                if (close != std::string::npos) { p = close; continue; }
            }
            if (c >= 0x80) slug.push_back((char)c);
            else if (std::isalnum(c)) slug.push_back((char)std::tolower(c));
            else if (c == ' ') slug.push_back('-');
            else if (c == '-' || c == '_') slug.push_back((char)c);
        }
        return slug;
    }

    void UltraCanvasTextArea::RebuildMarkdownIndex() {
        markdownAbbreviations.clear();
        markdownFootnotes.clear();
        markdownAnchors.clear();
        markdownAnchorBacklinks.clear();
        std::unordered_map<std::string, std::vector<int>> anchorRefs;
        // GitHub-style heading anchors, so a table of contents written for
        // GitHub ([Section](#section)) also jumps here. Registered after the
        // scan; an explicit {#id} wins over a generated one.
        std::vector<std::pair<std::string, int>> headingSlugs;
        std::unordered_map<std::string, int> slugCounts;
        bool inFence = false;
        std::string fenceMarker;

        for (int i = 0; i < (int)lines.size(); i++) {
            std::string line = GetLineContent(i);
            std::string trimmed = TrimWhitespace(line);
            if (trimmed.empty()) continue;

            // Fenced code blocks: a `# comment` in a shell sample is not a heading.
            if (trimmed.compare(0, 3, "```") == 0 || trimmed.compare(0, 3, "~~~") == 0) {
                if (!inFence) { inFence = true; fenceMarker = trimmed.substr(0, 3); }
                else if (trimmed.compare(0, 3, fenceMarker) == 0) inFence = false;
                continue;
            }
            if (inFence) continue;

            if (trimmed[0] == '#') {
                int level = 0;
                while (level < 6 && level < (int)trimmed.size() && trimmed[level] == '#') level++;
                bool explicitId = trimmed.back() == '}' && trimmed.rfind("{#") != std::string::npos;
                if (level < (int)trimmed.size() && trimmed[level] == ' ' && !explicitId) {
                    std::string slug = MarkdownHeadingSlug(trimmed.substr(level + 1));
                    int& seen = slugCounts[slug];
                    if (seen > 0) slug += "-" + std::to_string(seen);
                    seen++;
                    if (!slug.empty()) headingSlugs.emplace_back(slug, i);
                }
            }

            // Abbreviation: *[TERM]: expansion
            if (trimmed.size() >= 5 && trimmed[0] == '*' && trimmed[1] == '[') {
                auto close = trimmed.find("]:", 2);
                if (close != std::string::npos) {
                    std::string abbr = trimmed.substr(2, close - 2);
                    std::string exp  = trimmed.substr(close + 2);
                    auto firstNonWs = exp.find_first_not_of(" \t");
                    if (firstNonWs != std::string::npos) exp = exp.substr(firstNonWs);
                    if (!abbr.empty()) markdownAbbreviations[abbr] = exp;
                    continue;
                }
            }

            // Footnote definition: [^label]: content
            if (trimmed.size() >= 5 && trimmed[0] == '[' && trimmed[1] == '^') {
                auto close = trimmed.find("]:", 2);
                if (close != std::string::npos) {
                    std::string label = trimmed.substr(2, close - 2);
                    std::string content = trimmed.substr(close + 2);
                    auto firstNonWs = content.find_first_not_of(" \t");
                    if (firstNonWs != std::string::npos) content = content.substr(firstNonWs);
                    if (!label.empty()) markdownFootnotes[label] = content;
                    continue;
                }
            }

            // Heading with `{#id}` anchor.
            if (trimmed[0] == '#') {
                int level = 0;
                while (level < 6 && level < (int)trimmed.size() && trimmed[level] == '#') level++;
                if (level > 0 && level < (int)trimmed.size() && trimmed[level] == ' ' &&
                    trimmed.back() == '}') {
                    auto open = trimmed.rfind("{#");
                    if (open != std::string::npos && open + 2 < trimmed.size() - 1) {
                        std::string id = trimmed.substr(open + 2, trimmed.size() - 1 - (open + 2));
                        if (!id.empty()) markdownAnchors[id] = i;
                    }
                }
            }

            // Anchor references [text](#id). Skip [^label] footnote refs. Reference-style
            // [text][ref] links are not supported here.
            for (size_t p = 0; p < line.size(); ) {
                auto open = line.find('[', p);
                if (open == std::string::npos) break;
                if (open + 1 < line.size() && line[open + 1] == '^') { p = open + 1; continue; }
                auto close = line.find(']', open + 1);
                if (close == std::string::npos || close + 2 >= line.size()) break;
                if (line[close + 1] != '(' || line[close + 2] != '#') { p = close + 1; continue; }
                auto urlEnd = line.find(')', close + 3);
                if (urlEnd == std::string::npos) break;
                std::string id = line.substr(close + 3, urlEnd - (close + 3));
                if (!id.empty()) anchorRefs[id].push_back(i);
                p = urlEnd + 1;
            }
        }

        for (const auto& [slug, line] : headingSlugs) markdownAnchors.emplace(slug, line);

        // Record backlinks only for anchors with exactly one referring line (unambiguous).
        for (const auto& [id, srcs] : anchorRefs) {
            if (srcs.size() == 1) markdownAnchorBacklinks[id] = srcs[0];
        }
    }

    // Inline markdown scanner. Single-pass, not recursive — doesn't handle nested inline markers
    // (e.g. **bold _italic_**). Marker bytes (`*`, `_`, `` ` ``, `~`, `^`, `[`, `]`, `(`, `)`,
    // `!`) are stripped from the visible output. A `\` escapes the next literal
    // character - inside bold, italic and strike-through too (not in inline code).
    // Known `:shortcode:` names and word-boundary ASCII emoticons (`:-)`, `;)`,
    // `8-)`, `<3`, …) are expanded to their UTF-8 emoji inline, and typography markers
    // `(c)` / `(r)` / `(tm)` / `(p)` (case-insensitive) expand to © ® ™ ℗. Inline math
    // `$…$` runs LaTeX commands through SubstituteGreekLetters (`\alpha` → α, etc.).
    void UltraCanvasTextArea::ParseInlineMarkdownRuns(const std::string& rawLine,
                                                      std::string& visibleText,
                                                      std::vector<InlineRun>& runs,
                                                      std::vector<CpRun>* outCpMap,
                                                      int depth) {
        visibleText.clear();
        runs.clear();
        if (outCpMap) outCpMap->clear();
        const int n = (int)rawLine.size();
        int i = 0;

        // Incremental codepoint counters used to emit cpMap entries without re-scanning
        // the whole string per branch. After every loop iteration we sync these against
        // the byte cursors and, if the (srcCp - visCp) delta changed since the last
        // entry, push a new boundary marking the start of the next visible segment.
        int srcCp = 0, visCp = 0, prevSrcByte = 0, prevVisByte = 0;
        auto cpCount = [](const char* data, int byteCount) -> int {
            if (byteCount <= 0) return 0;
            return static_cast<int>(g_utf8_strlen(data, byteCount));
        };
        auto syncCp = [&] {
            if (i > prevSrcByte) {
                srcCp += cpCount(rawLine.data() + prevSrcByte, i - prevSrcByte);
                prevSrcByte = i;
            }
            int curVisByte = (int)visibleText.size();
            if (curVisByte > prevVisByte) {
                visCp += cpCount(visibleText.data() + prevVisByte, curVisByte - prevVisByte);
                prevVisByte = curVisByte;
            }
        };
        auto pushBoundary = [&](int visibleCp, int sourceCp) {
            if (!outCpMap) return;
            int delta = sourceCp - visibleCp;
            if (outCpMap->empty()) {
                outCpMap->push_back({visibleCp, sourceCp});
                return;
            }
            auto& back = outCpMap->back();
            if (back.sourceCp - back.visibleCp == delta) return;  // same delta, no change
            // If the previous segment is zero-width on the visible axis (we stripped markup
            // without emitting any visible chars yet), replace it — the new entry has the
            // correct sourceCp for the segment that's about to start.
            if (back.visibleCp == visibleCp) {
                back.sourceCp = sourceCp;
            } else {
                outCpMap->push_back({visibleCp, sourceCp});
            }
        };
        auto pushBoundaryIfChanged = [&] { pushBoundary(visCp, srcCp); };
        // Called inside a stripping branch right BEFORE visibleText is extended, after `i`
        // has been advanced past the opening markup. Without this, the boundary marking
        // the start of the visible segment is missed, and the previous boundary's delta
        // (which doesn't include the just-stripped opening markup) is used to translate
        // clicks inside the segment — yielding source columns that fall inside the markup.
        auto noteVisStart = [&] {
            syncCp();
            pushBoundaryIfChanged();
        };

        auto scanChar = [&](int from, char c) -> int {
            for (int j = from; j < n; j++) if (rawLine[j] == c) return j;
            return -1;
        };
        // Appends rawLine[from, to), the text inside a format or a link, with
        // its own markup resolved as the line's is: "**a *b***" is bold with
        // italic in it. Its boundaries go into the map at their places in this
        // line, so a click inside still lands on its source column.
        auto appendNested = [&](int from, int to) {
            i = from;
            noteVisStart();
            std::string inner;
            std::vector<InlineRun> innerRuns;
            std::vector<CpRun> innerMap;
            if (depth < 8) {
                ParseInlineMarkdownRuns(rawLine.substr(from, to - from), inner, innerRuns,
                                        outCpMap ? &innerMap : nullptr, depth + 1);
            } else {
                inner.assign(rawLine, from, to - from);
            }
            // All but its closing entry, which the next boundary stands for.
            for (size_t k = 0; k + 1 < innerMap.size(); k++) {
                pushBoundary(visCp + innerMap[k].visibleCp, srcCp + innerMap[k].sourceCp);
            }
            const int offset = static_cast<int>(visibleText.size());
            visibleText += inner;
            for (InlineRun& run : innerRuns) {
                run.startByte += offset;
                run.endByte += offset;
                runs.push_back(std::move(run));
            }
            i = to;
            syncCp();
        };

        while (i < n) {
            // Sync running cp counters and emit a boundary if the delta changed
            // (i.e. the previous iteration stripped some markup bytes).
            syncCp();
            pushBoundaryIfChanged();

            char c = rawLine[i];

            // Backslash escape.
            if (c == '\\' && i + 1 < n) {
                i += 1;            // skip backslash; next byte is the escaped literal
                noteVisStart();
                visibleText.push_back(rawLine[i]);
                i += 1;
                continue;
            }

            // Bold, italic, strike-through, sub- and superscript, whatever is
            // formatted inside them included (UltraCanvasMarkdownInlineFormat.h).
            if (MarkdownInlineSpan span; ReadMarkdownInlineSpan(rawLine, static_cast<size_t>(i), span)) {
                InlineRun run;
                run.startByte = static_cast<int>(visibleText.size());
                switch (span.format) {
                    case MarkdownInlineFormat::Bold:          run.kind = InlineRun::Bold; break;
                    case MarkdownInlineFormat::Italic:        run.kind = InlineRun::Italic; break;
                    case MarkdownInlineFormat::Strikethrough: run.kind = InlineRun::Strike; break;
                    case MarkdownInlineFormat::Superscript:   run.kind = InlineRun::Superscript; break;
                    case MarkdownInlineFormat::Subscript:     run.kind = InlineRun::Subscript; break;
                }
                const size_t outer = runs.size();
                runs.push_back(run);
                appendNested(static_cast<int>(span.textStart), static_cast<int>(span.textEnd));
                runs[outer].endByte = static_cast<int>(visibleText.size());
                i = static_cast<int>(span.close);
                continue;
            }
            // Markers that are none stay as typed, the whole run of them.
            if (c == '*' || c == '_') {
                while (i < n && rawLine[i] == c) {
                    visibleText.push_back(c);
                    i++;
                }
                continue;
            }
            // Inline code: `...`
            if (c == '`') {
                int close = scanChar(i + 1, '`');
                if (close > i + 1) {
                    int s = (int)visibleText.size();
                    i += 1;        // skip opening `
                    noteVisStart();
                    visibleText.append(rawLine, i, close - i);
                    runs.push_back({s, (int)visibleText.size(), InlineRun::Code, {}, {}});
                    i = close + 1;
                    continue;
                }
            }
            // Inline math: $...$ and $$...$$ (display style). With the LaTeX module the
            // formula becomes one U+FFFC placeholder whose run carries the source in `url`
            // ("display" in `alt` for $$); the layout builder reserves its box and draws it.
            // Without the module the commands are substituted with Unicode as before.
            if (c == '$') {
                const bool dbl = i + 1 < n && rawLine[i + 1] == '$';
                const int open = dbl ? i + 2 : i + 1;
                int close = open;
                bool found = false;
                if (dbl) {
                    while (close + 1 < n && !(rawLine[close] == '$' && rawLine[close + 1] == '$')) close++;
                    found = close + 1 < n;
                } else {
                    while (close < n && rawLine[close] != '$') close++;
                    found = close < n && !(close + 1 < n && rawLine[close + 1] == '$');
                }
                // A pair of dollar signs is math only when it looks like one: no
                // space right after the opener or before the closer, and no digit
                // after the closer ("costs $5 and $10" stays text).
                if (found && close > open &&
                    !std::isspace(static_cast<unsigned char>(rawLine[open])) &&
                    !std::isspace(static_cast<unsigned char>(rawLine[close - 1])) &&
                    !(close + (dbl ? 2 : 1) < n && std::isdigit(static_cast<unsigned char>(rawLine[close + (dbl ? 2 : 1)])))) {
                    const std::string source = rawLine.substr(open, close - open);
                    int s = (int)visibleText.size();
                    i = open;
                    noteVisStart();
                    if (UltraCanvasInlineMath::IsAvailable()) {
                        visibleText.append(kInlineMathPlaceholder);
                        runs.push_back({s, (int)visibleText.size(), InlineRun::Math, source,
                                        dbl ? std::string("display") : std::string()});
                    } else {
                        visibleText.append(SubstituteGreekLetters(source));
                        runs.push_back({s, (int)visibleText.size(), InlineRun::Math, {}, {}});
                    }
                    i = close + (dbl ? 2 : 1);
                    continue;
                }
            }
            // Footnote reference: [^label]
            if (c == '[' && i + 1 < n && rawLine[i + 1] == '^') {
                int close = scanChar(i + 2, ']');
                if (close > i + 2) {
                    int s = (int)visibleText.size();
                    i += 2;        // skip opening [^
                    noteVisStart();
                    // Render the label itself inline (e.g. "[^1]" → visible "1"). Subscript-style
                    // tooltip / color is applied by the caller via InlineRun::Footnote.
                    std::string label = rawLine.substr(i, close - i);
                    visibleText.append(label);
                    InlineRun run;
                    run.startByte = s;
                    run.endByte   = (int)visibleText.size();
                    run.kind      = InlineRun::Footnote;
                    run.url       = label;
                    runs.push_back(run);
                    i = close + 1;
                    continue;
                }
            }

            // Typography: (c), (C), (r), (R), (tm), (TM), (p), (P) — unconditional expansion.
            if (c == '(') {
                bool matched = false;
                for (const auto& e : TypographyTable()) {
                    int len = (int)std::strlen(e.text);
                    if (i + len > n) continue;
                    if (std::memcmp(rawLine.data() + i, e.text, len) != 0) continue;
                    visibleText.append(e.emoji);
                    i += len;
                    matched = true;
                    break;
                }
                if (matched) continue;
            }

            // Emoji shortcode: :name: — expand to UTF-8 if found in the lookup table.
            // Shortcode chars are alphanumeric, `_`, `+`, `-`; must be non-empty and end with `:`.
            if (c == ':' && i + 2 < n) {
                int j = i + 1;
                while (j < n) {
                    unsigned char cc = (unsigned char)rawLine[j];
                    if (cc == ':') break;
                    if (std::isalnum(cc) || cc == '_' || cc == '+' || cc == '-') { j++; continue; }
                    break;
                }
                if (j > i + 1 && j < n && rawLine[j] == ':') {
                    const std::string& emoji = LookupEmojiShortcode(rawLine.substr(i + 1, j - (i + 1)));
                    if (!emoji.empty()) {
                        visibleText.append(emoji);
                        i = j + 1;
                        continue;
                    }
                }
            }

            // ASCII emoticon: `:-)`, `:)`, `;)`, `8-)`, `<3`, etc. Only at a word boundary —
            // the preceding visible char must not be alphanumeric and the char after the
            // matched token must also not be alphanumeric, so `:Dick` / `http://` don't match.
            {
                bool leftOk = visibleText.empty() ||
                              !std::isalnum(static_cast<unsigned char>(visibleText.back()));
                if (leftOk) {
                    bool matched = false;
                    for (const auto& e : EmoticonTable()) {
                        int len = (int)std::strlen(e.text);
                        if (i + len > n) continue;
                        if (std::memcmp(rawLine.data() + i, e.text, len) != 0) continue;
                        if (i + len < n &&
                            std::isalnum(static_cast<unsigned char>(rawLine[i + len]))) continue;
                        visibleText.append(e.emoji);
                        i += len;
                        matched = true;
                        break;
                    }
                    if (matched) continue;
                }
            }

            // Image ![alt](url) or link [text](url)
            bool isImage = (c == '!' && i + 1 < n && rawLine[i + 1] == '[');
            if (c == '[' || isImage) {
                int textStart = isImage ? i + 2 : i + 1;
                int textEnd = textStart;
                int depth = 1;
                while (textEnd < n && depth > 0) {
                    if (rawLine[textEnd] == '[') depth++;
                    else if (rawLine[textEnd] == ']') { depth--; if (depth == 0) break; }
                    textEnd++;
                }
                if (textEnd < n && textEnd + 1 < n && rawLine[textEnd + 1] == '(') {
                    int urlStart = textEnd + 2;
                    int urlEnd = scanChar(urlStart, ')');
                    if (urlEnd >= urlStart) {
                        std::string visible = rawLine.substr(textStart, textEnd - textStart);
                        InlineRun run;
                        run.startByte = (int)visibleText.size();
                        run.kind      = isImage ? InlineRun::Image : InlineRun::Link;
                        run.url       = rawLine.substr(urlStart, urlEnd - urlStart);
                        if (isImage) run.alt = visible;
                        const size_t outer = runs.size();
                        runs.push_back(run);
                        // A link's text may be formatted; a picture in it (a
                        // badge) stays the text of the link.
                        if (isImage || visible.find("![") != std::string::npos) {
                            i = textStart;        // skip opening [ or ![
                            noteVisStart();
                            visibleText.append(visible);
                        } else {
                            appendNested(textStart, textEnd);
                        }
                        runs[outer].endByte = (int)visibleText.size();
                        i = urlEnd + 1;
                        continue;
                    }
                }
            }

            visibleText.push_back(c);
            i++;
        }

        // Final sync so any trailing plain chars are reflected in the counters,
        // then emit the closing sentinel `{visibleCpCount, sourceCpCount}`.
        syncCp();
        if (outCpMap) {
            if (outCpMap->empty()) outCpMap->push_back({0, 0});
            if (outCpMap->back().visibleCp != visCp || outCpMap->back().sourceCp != srcCp) {
                outCpMap->push_back({visCp, srcCp});
            }
        }
    }

    // Apply inline-run attributes (bold/italic/code/strike/link/image/footnote) + a scan for
    // known abbreviations to `layout`. Byte offsets in `runs` must refer to `visibleText`.
    // Hit rects are appended to `outHitRects` in layout-local coords.
    // The text pipeline's font sizes are points (Pango, 96 dpi); the math
    // engine takes pixels per em.
    float UltraCanvasTextArea::MathPixelSize() const {
        return static_cast<float>(style.fontStyle.fontSize) * (96.0f / 72.0f);
    }

    void UltraCanvasTextArea::ApplyInlineRunsAndAbbreviations(
            ITextLayout* layout,
            const std::string& visibleText,
            const std::vector<InlineRun>& runs,
            std::vector<MarkdownHitRect>& outHitRects,
            std::vector<MarkdownInlineMath>* outInlineMath,
            IRenderContext* ctx)
    {
        if (!layout) return;

        for (const auto& run : runs) {
            if (run.startByte >= run.endByte) continue;
            switch (run.kind) {
                case InlineRun::Bold: {
                    auto a = TextAttributeFactory::CreateFontWeight(FontWeight::Bold);
                    a->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(a));
                    break;
                }
                case InlineRun::Italic: {
                    auto a = TextAttributeFactory::CreateFontStyle(FontSlant::Italic);
                    a->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(a));
                    break;
                }
                case InlineRun::Code: {
                    auto fs = TextAttributeFactory::CreateFontStyle(style.fixedFontStyle);
                    fs->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(fs));
                    auto fg = TextAttributeFactory::CreateForeground(markdownStyle.codeTextColor);
                    fg->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(fg));
                    auto bg = TextAttributeFactory::CreateBackground(markdownStyle.codeBackgroundColor);
                    bg->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(bg));
                    break;
                }
                case InlineRun::Strike: {
                    auto a = TextAttributeFactory::CreateStrikethrough(true);
                    a->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(a));
                    break;
                }
                case InlineRun::Subscript: {
                    int lh = computedLineHeight > 0
                             ? computedLineHeight
                             : static_cast<int>(style.fontStyle.fontSize * 1.3f);
                    auto scaleAttr = TextAttributeFactory::CreateScale(0.7);
                    scaleAttr->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(scaleAttr));
                    auto riseAttr = TextAttributeFactory::CreateRise(static_cast<int>(-lh * 0.15));
                    riseAttr->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(riseAttr));
                    break;
                }
                case InlineRun::Superscript: {
                    int lh = computedLineHeight > 0
                             ? computedLineHeight
                             : static_cast<int>(style.fontStyle.fontSize * 1.3f);
                    auto scaleAttr = TextAttributeFactory::CreateScale(0.7);
                    scaleAttr->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(scaleAttr));
                    auto riseAttr = TextAttributeFactory::CreateRise(static_cast<int>(lh * 0.25));
                    riseAttr->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(riseAttr));
                    break;
                }
                case InlineRun::Math: {
                    if (!run.url.empty()) {
                        // Placeholder mode: typeset through the LaTeX module, reserve the
                        // formula's box in the layout, remember it for the draw pass.
                        auto math = UltraCanvasInlineMath::Typeset(
                                run.url, MathPixelSize(),
                                markdownStyle.mathTextColor, run.alt == "display", ctx);
                        if (math) {
                            auto shape = TextAttributeFactory::CreateShape(
                                    math->GetWidth(), math->GetAscent(), math->GetDescent());
                            shape->SetRange(run.startByte, run.endByte);
                            layout->InsertAttribute(std::move(shape));
                            if (outInlineMath) outInlineMath->push_back({run.startByte, math->GetAscent(), math});
                            break;
                        }
                    }
                    auto italic = TextAttributeFactory::CreateFontStyle(FontSlant::Italic);
                    italic->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(italic));
                    auto fg = TextAttributeFactory::CreateForeground(markdownStyle.mathTextColor);
                    fg->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(fg));
                    break;
                }
                case InlineRun::Link:
                case InlineRun::Image:
                case InlineRun::Footnote: {
                    const Color& runColor = (run.kind == InlineRun::Footnote)
                                            ? markdownStyle.footnoteRefColor
                                            : markdownStyle.linkColor;
                    auto fg = TextAttributeFactory::CreateForeground(runColor);
                    fg->SetRange(run.startByte, run.endByte);
                    layout->InsertAttribute(std::move(fg));
                    if (run.kind != InlineRun::Footnote) {
                        // markdownStyle.linkUnderline: a view whose links are
                        // file names full of hyphens and underscores reads
                        // better with the colour alone.
                        if (markdownStyle.linkUnderline) {
                            auto u = TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle);
                            u->SetRange(run.startByte, run.endByte);
                            layout->InsertAttribute(std::move(u));
                        }
                    } else {
                        int lh = computedLineHeight > 0
                                 ? computedLineHeight
                                 : static_cast<int>(style.fontStyle.fontSize * 1.3f);
                        auto scaleAttr = TextAttributeFactory::CreateScale(0.7);
                        scaleAttr->SetRange(run.startByte, run.endByte);
                        layout->InsertAttribute(std::move(scaleAttr));
                        auto riseAttr = TextAttributeFactory::CreateRise(static_cast<int>(lh * 0.25));
                        riseAttr->SetRange(run.startByte, run.endByte);
                        layout->InsertAttribute(std::move(riseAttr));
                    }
                    Rect2Di startPos = layout->IndexToPos(run.startByte);
                    Rect2Di endPos   = layout->IndexToPos(run.endByte);
                    MarkdownHitRect hit;
                    hit.bounds.x = startPos.x;
                    hit.bounds.y = startPos.y;
                    hit.bounds.width  = std::max(1, endPos.x - startPos.x);
                    hit.bounds.height = std::max(startPos.height, endPos.height);
                    hit.url     = run.url;
                    hit.altText = run.alt;
                    hit.isImage    = (run.kind == InlineRun::Image);
                    hit.isFootnote = (run.kind == InlineRun::Footnote);
                    if (run.kind == InlineRun::Footnote) {
                        auto it = markdownFootnotes.find(run.url);
                        if (it != markdownFootnotes.end()) hit.altText = it->second;
                    }
                    outHitRects.push_back(hit);
                    break;
                }
            }
        }

        // Abbreviation overlay: whole-word, case-sensitive match against markdownAbbreviations.
        for (const auto& [abbr, expansion] : markdownAbbreviations) {
            if (abbr.empty()) continue;
            size_t pos = 0;
            while ((pos = visibleText.find(abbr, pos)) != std::string::npos) {
                bool leftOk  = (pos == 0) ||
                               !std::isalnum(static_cast<unsigned char>(visibleText[pos - 1]));
                bool rightOk = (pos + abbr.size() >= visibleText.size()) ||
                               !std::isalnum(static_cast<unsigned char>(visibleText[pos + abbr.size()]));
                if (leftOk && rightOk) {
                    int startByte = (int)pos;
                    int endByte   = (int)(pos + abbr.size());
                    auto u = TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle);
                    u->SetRange(startByte, endByte);
                    layout->InsertAttribute(std::move(u));
                    Rect2Di startPos = layout->IndexToPos(startByte);
                    Rect2Di endPos   = layout->IndexToPos(endByte);
                    MarkdownHitRect hit;
                    hit.bounds.x = startPos.x;
                    hit.bounds.y = startPos.y;
                    hit.bounds.width  = std::max(1, endPos.x - startPos.x);
                    hit.bounds.height = std::max(startPos.height, endPos.height);
                    hit.altText = expansion;
                    hit.isAbbreviation = true;
                    outHitRects.push_back(hit);
                }
                pos += abbr.size();
            }
        }
    }

    // The caret's line keeps its source text - every character stays where the
    // caret and the editing code expect it - and is formatted over it: what the
    // rendered line shows formatted is formatted the same way here, and the
    // markup it comes from is dimmed. Attributes only, so the cpMap stays the
    // identity. Runs after NormalizeTableGroupWidths, which places the columns a
    // table row's cells are moved under.
    void UltraCanvasTextArea::StyleMarkdownCaretLine(LineLayoutBase* ll, int lineIndex) {
        if (!ll || !ll->layout || lineIndex < 0 || lineIndex >= (int)lineLayouts.size()) return;
        const LineLayoutBase* rendered = lineLayouts[lineIndex].get();
        if (!rendered) return;
        switch (rendered->layoutType) {
            // Code keeps its syntax colours; a display formula's lines are LaTeX.
            case LineLayoutType::CodeblockStart:
            case LineLayoutType::CodeblockEnd:
            case LineLayoutType::CodeblockContent:
            case LineLayoutType::MathBlock:
            case LineLayoutType::MathBlockCollapsed:
                return;
            default:
                break;
        }
        const std::string txt = GetLineContent(lineIndex);
        const int n = static_cast<int>(txt.size());
        if (n == 0) return;
        ITextLayout* layout = ll->layout.get();

        // An input method's composition is spliced into the layout at the caret:
        // a source byte past it sits that much further on in the layout.
        int compositionByte = -1, compositionBytes = 0;
        if (!preeditText.empty() && lineIndex == cursorPosition.lineIndex) {
            const int cp = std::clamp(cursorPosition.columnIndex, 0, utf8_length(txt));
            compositionByte = static_cast<int>(utf8_cp_to_byte(txt, cp));
            compositionBytes = static_cast<int>(preeditText.size());
        }
        auto toLayout = [&](int b) {
            return (compositionByte >= 0 && b > compositionByte) ? b + compositionBytes : b;
        };
        // ChangeAttribute, not InsertAttribute: where two attributes of a kind
        // overlap, Pango draws the one that starts later, so a syntax colour
        // starting mid-line would beat a colour laid over the whole line. A
        // changed attribute replaces whatever of its kind the range had.
        auto add = [&](std::unique_ptr<ITextAttribute> a, int from, int to) {
            if (from >= to) return;
            a->SetRange(toLayout(from), toLayout(to));
            layout->ChangeAttribute(std::move(a));
        };
        auto dim = [&](int from, int to) {
            add(TextAttributeFactory::CreateForeground(markdownStyle.markupColor), from, to);
        };
        const int lh = computedLineHeight > 0 ? computedLineHeight
                                              : static_cast<int>(style.fontStyle.fontSize * 1.3f);
        auto smallRaised = [&](int from, int to, double rise) {
            add(TextAttributeFactory::CreateScale(0.7), from, to);
            add(TextAttributeFactory::CreateRise(static_cast<int>(lh * rise)), from, to);
        };

        // The text in the text colour and the regular face, as the rendered lines
        // draw it: the syntax colours and emphasis give way to the formatting.
        add(TextAttributeFactory::CreateForeground(style.fontColor), 0, n);
        add(TextAttributeFactory::CreateFontWeight(FontWeight::Normal), 0, n);
        add(TextAttributeFactory::CreateFontStyle(FontSlant::Normal), 0, n);
        add(TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineNone), 0, n);

        // Inline formatting of txt[from, to): the renderer's own parse, its runs
        // mapped back onto the source through its cpMap. A stretch of source no
        // visible character comes from is markup and is dimmed when it opens or
        // closes a run ("**", "`", "](url)") or is marker punctuation only (an
        // escape's backslash); the rest of such stretches is substituted text
        // (":smile:", "--") and keeps the text colour.
        auto styleInline = [&](int from, int to) {
            if (from >= to) return;
            const std::string payload = txt.substr(from, to - from);
            std::string visible;
            std::vector<InlineRun> runs;
            std::vector<CpRun> map;
            ParseInlineMarkdownRuns(payload, visible, runs, &map);
            const int payloadCps = utf8_length(payload);
            const int visibleCps = utf8_length(visible);
            auto srcByte = [&](int cp) {
                return from + static_cast<int>(utf8_cp_to_byte(payload, std::clamp(cp, 0, payloadCps)));
            };
            auto charAt = [&](int cp) {
                const size_t b = utf8_cp_to_byte(payload, cp);
                return b < payload.size() ? payload[b] : '\0';
            };
            std::vector<char> covered(payloadCps + 1, 0), runStart(payloadCps + 1, 0), runEnd(payloadCps + 1, 0);
            for (int v = 0; v < visibleCps; v++) {
                const int sc = VisibleCpToSourceCp(map, v);
                if (sc >= 0 && sc < payloadCps) covered[sc] = 1;
            }
            for (const auto& run : runs) {
                if (run.startByte >= run.endByte) continue;
                const int vs = utf8_byte_to_cp(visible, run.startByte);
                const int ve = utf8_byte_to_cp(visible, run.endByte);
                int ss = std::clamp(VisibleCpToSourceCp(map, vs), 0, payloadCps);
                int se = std::clamp(VisibleCpToSourceCp(map, ve - 1) + 1, ss, payloadCps);
                if (run.kind == InlineRun::Math) {
                    // A typeset formula is one placeholder character: its LaTeX
                    // is all the source up to its closing dollars.
                    int next = std::clamp(VisibleCpToSourceCp(map, ve), se, payloadCps);
                    while (next > se && charAt(next - 1) == '$') next--;
                    for (int k = se; k < next; k++) covered[k] = 1;
                    se = next;
                }
                runStart[ss] = 1;
                runEnd[se] = 1;
                const int a = srcByte(ss), b = srcByte(se);
                switch (run.kind) {
                    case InlineRun::Bold:
                        add(TextAttributeFactory::CreateFontWeight(FontWeight::Bold), a, b);
                        break;
                    case InlineRun::Italic:
                        add(TextAttributeFactory::CreateFontStyle(FontSlant::Italic), a, b);
                        break;
                    case InlineRun::Code:
                        add(TextAttributeFactory::CreateFontStyle(style.fixedFontStyle), a, b);
                        add(TextAttributeFactory::CreateForeground(markdownStyle.codeTextColor), a, b);
                        add(TextAttributeFactory::CreateBackground(markdownStyle.codeBackgroundColor), a, b);
                        break;
                    case InlineRun::Strike:
                        add(TextAttributeFactory::CreateStrikethrough(true), a, b);
                        break;
                    case InlineRun::Subscript:
                        smallRaised(a, b, -0.15);
                        break;
                    case InlineRun::Superscript:
                        smallRaised(a, b, 0.25);
                        break;
                    case InlineRun::Math:
                        add(TextAttributeFactory::CreateFontStyle(FontSlant::Italic), a, b);
                        add(TextAttributeFactory::CreateForeground(markdownStyle.mathTextColor), a, b);
                        break;
                    case InlineRun::Link:
                    case InlineRun::Image:
                        add(TextAttributeFactory::CreateForeground(markdownStyle.linkColor), a, b);
                        if (markdownStyle.linkUnderline)
                            add(TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle), a, b);
                        break;
                    case InlineRun::Footnote:
                        add(TextAttributeFactory::CreateForeground(markdownStyle.footnoteRefColor), a, b);
                        smallRaised(a, b, 0.25);
                        break;
                }
            }
            auto isMarker = [](char c) {
                return std::strchr("*_~`^[]()!\\$<>=", c) != nullptr && c != '\0';
            };
            for (int k = 0; k < payloadCps;) {
                if (covered[k]) { k++; continue; }
                const int g = k;
                bool markersOnly = true;
                while (k < payloadCps && !covered[k]) {
                    if (!isMarker(charAt(k))) markersOnly = false;
                    k++;
                }
                if (markersOnly || runEnd[g] || runStart[k]) dim(srcByte(g), srcByte(k));
            }
        };

        int pos = 0;
        while (pos < n && (txt[pos] == ' ' || txt[pos] == '\t')) pos++;

        switch (rendered->layoutType) {
            case LineLayoutType::HorizontalLine:
                dim(0, n);
                break;

            case LineLayoutType::TableHederRow:
            case LineLayoutType::TableSeparatorRow:
            case LineLayoutType::TableRow: {
                // Cell borders: every `|` but an escaped one.
                std::vector<int> pipes;
                for (int i = pos; i < n; i++) {
                    if (txt[i] == '\\') { i++; continue; }
                    if (txt[i] == '|') pipes.push_back(i);
                }
                const bool separator = rendered->layoutType == LineLayoutType::TableSeparatorRow;
                if (separator) {
                    dim(0, n);
                } else {
                    for (size_t k = 0; k < pipes.size(); k++) {
                        dim(pipes[k], pipes[k] + 1);
                        const int cellEnd = k + 1 < pipes.size() ? pipes[k + 1] : n;
                        int a = pipes[k] + 1, b = cellEnd;
                        while (a < b && (txt[a] == ' ' || txt[a] == '\t')) a++;
                        while (b > a && (txt[b - 1] == ' ' || txt[b - 1] == '\t')) b--;
                        styleInline(a, b);
                    }
                }

                // Each cell under its column: the space before a `|` widens to put
                // the bar on the column's divider, the space after it to start the
                // cell's text where the rendered cell's starts. Measured left to
                // right, each spacer after the ones before it. A cell too wide for
                // its column keeps its natural spacing; in a row that wraps, the
                // bars on its first line are placed and the rest follow as they fall.
                const auto* tbl = dynamic_cast<const TableLineLayout*>(rendered);
                if (!tbl) break;
                const int cols = static_cast<int>(tbl->cellsLayouts.size());
                const double pad = markdownStyle.tableCellPadding;
                auto xAt = [&](int b) { return static_cast<double>(layout->IndexToPos(toLayout(b)).x); };
                auto isBlank = [&](int b) { return b >= 0 && b < n && (txt[b] == ' ' || txt[b] == '\t'); };
                const int firstLineY = layout->IndexToPos(0).y;
                auto spacer = [&](int b, double target) {
                    if (layout->IndexToPos(toLayout(b)).y != firstLineY) return;
                    const double w = target - xAt(b);
                    if (w >= 1.0) add(TextAttributeFactory::CreateShapeSpacer(w), b, b + 1);
                };
                for (int k = 0; k < (int)pipes.size() && k <= cols; k++) {
                    const int p = pipes[k];
                    if (k > 0 && k < cols && tbl->cellsLayouts[k] && isBlank(p - 1) && p - 1 > pipes[k - 1]) {
                        const double bar = xAt(p + 1) - xAt(p);
                        spacer(p - 1, tbl->cellsLayouts[k]->bounds.x - pad - bar / 2.0);
                    }
                    if (k < cols && tbl->cellsLayouts[k] && isBlank(p + 1)) {
                        const int cellEnd = k + 1 < (int)pipes.size() ? pipes[k + 1] : n;
                        int text = p + 1;
                        while (text < cellEnd && isBlank(text)) text++;
                        if (text < cellEnd) spacer(p + 1, tbl->cellsLayouts[k]->bounds.x);
                    }
                }
                break;
            }

            default: {
                // Heading: the whole line at the heading's size, its text bold.
                if (pos < n && txt[pos] == '#') {
                    int level = 0;
                    while (level < 6 && pos + level < n && txt[pos + level] == '#') level++;
                    if (pos + level < n && txt[pos + level] == ' ') {
                        const auto& mult = markdownStyle.headerSizeMultipliers;
                        add(TextAttributeFactory::CreateFontSize(style.fontStyle.fontSize * mult[level - 1]), 0, n);
                        dim(pos, pos + level);
                        int bodyEnd = n;
                        // An explicit {#id} anchor after the text is markup too.
                        if (txt[n - 1] == '}') {
                            const size_t open = txt.rfind("{#");
                            if (open != std::string::npos && static_cast<int>(open) > pos + level) {
                                dim(static_cast<int>(open), n);
                                bodyEnd = static_cast<int>(open);
                            }
                        }
                        add(TextAttributeFactory::CreateFontWeight(FontWeight::Bold), pos + level + 1, bodyEnd);
                        styleInline(pos + level + 1, bodyEnd);
                        break;
                    }
                }
                // Quote markers, then a list marker (and a task's box), then the text.
                while (pos < n && txt[pos] == '>') {
                    dim(pos, pos + 1);
                    pos++;
                    while (pos < n && (txt[pos] == ' ' || txt[pos] == '\t')) pos++;
                }
                auto marker = [&](int from, int to) {
                    add(TextAttributeFactory::CreateForeground(markdownStyle.bulletColor), from, to);
                    add(TextAttributeFactory::CreateFontWeight(FontWeight::Bold), from, to);
                };
                int digits = pos;
                while (digits < n && std::isdigit(static_cast<unsigned char>(txt[digits]))) digits++;
                if (pos + 1 < n && (txt[pos] == '-' || txt[pos] == '*' || txt[pos] == '+') && txt[pos + 1] == ' ') {
                    marker(pos, pos + 1);
                    pos += 2;
                } else if (digits > pos && digits + 1 < n && (txt[digits] == '.' || txt[digits] == ')') &&
                           txt[digits + 1] == ' ') {
                    marker(pos, digits + 1);
                    pos = digits + 2;
                } else if (rendered->layoutType == LineLayoutType::DefinitionContinuation &&
                           pos + 1 < n && txt[pos] == ':' && txt[pos + 1] == ' ') {
                    dim(pos, pos + 1);
                    pos += 2;
                }
                if (pos + 3 < n && txt[pos] == '[' && txt[pos + 2] == ']' && txt[pos + 3] == ' ' &&
                    (txt[pos + 1] == ' ' || txt[pos + 1] == 'x' || txt[pos + 1] == 'X')) {
                    marker(pos, pos + 3);
                    // The box in its source form ticks with a click as well.
                    if (rendered->checkbox) {
                        const Rect2Di open = layout->IndexToPos(toLayout(pos));
                        const Rect2Di behind = layout->IndexToPos(toLayout(pos + 3));
                        MarkdownCheckboxMark mark;
                        mark.bounds = Rect2Df(open.x, open.y, std::max(1, behind.x - open.x), open.height);
                        mark.checked = rendered->checkbox->checked;
                        mark.drawn = false;
                        ll->checkbox = mark;
                    }
                    pos += 4;
                }
                styleInline(pos, n);
                break;
            }
        }

        // The current search matches and the selection over the formatting.
        ApplyLineSearchHighlights(ll, lineIndex);
        ApplyLineSelectionBackground(ll, lineIndex);
        ll->bounds.width  = layout->GetLayoutWidth();
        ll->bounds.height = layout->GetLayoutHeight();
    }

    // Normalize column widths across every row of a single table. Measures each non-separator
    // cell's natural (unwrapped) width, picks per-column max, then either distributes extra
    // space evenly if the natural total fits, or proportionally shrinks if it doesn't — both
    // paths absorb any rounding delta into the last column so the row width matches the viewport
    // exactly. Per-column alignment from the separator row is copied + applied to every row.
    void UltraCanvasTextArea::NormalizeTableGroupWidths(int startLine, int endLine) {
        constexpr int cellPadding = 4;
        constexpr int rowVerticalPad = 4;
        const float availWidth = std::max(100.0f, visibleTextArea.width);

        int colCount = 0;
        for (int i = startLine; i <= endLine; i++) {
            auto* tbl = dynamic_cast<TableLineLayout*>(lineLayouts[i].get());
            if (tbl) colCount = std::max(colCount, tbl->tableColumnCount);
        }
        if (colCount == 0) return;

        // Locate the separator row (if any) and pull its per-column alignment markers. Extend to
        // colCount with Left as the fallback if the separator had fewer cells than the widest row.
        std::vector<TextAlignment> alignments(colCount, TextAlignment::Left);
        for (int i = startLine; i <= endLine; i++) {
            auto* tbl = dynamic_cast<TableLineLayout*>(lineLayouts[i].get());
            if (tbl && tbl->layoutType == LineLayoutType::TableSeparatorRow) {
                for (int c = 0; c < (int)tbl->columnAlignments.size() && c < colCount; c++) {
                    alignments[c] = tbl->columnAlignments[c];
                }
                break;
            }
        }

        // Measure: per-column max of natural width (unwrapped) across all non-separator rows.
        std::vector<double> colNatural(colCount, 0);
        for (int i = startLine; i <= endLine; i++) {
            auto* tbl = dynamic_cast<TableLineLayout*>(lineLayouts[i].get());
            if (!tbl || tbl->layoutType == LineLayoutType::TableSeparatorRow) continue;
            for (int c = 0; c < (int)tbl->cellsLayouts.size() && c < colCount; c++) {
                auto& cell = tbl->cellsLayouts[c];
                if (!cell || !cell->layout) continue;
                cell->layout->SetExplicitWidth(-1);   // clear wrap to get natural width
                colNatural[c] = std::max(colNatural[c], cell->layout->GetLayoutWidth());
            }
        }

        // Compute final per-column widths (including padding). Fit case: natural widths + leftover
        // distributed evenly. Overflow case: columns that fit their fair share keep their natural
        // width and the rest shrink proportionally, with a 20px floor. Both cases
        // assign the rounding remainder to the last column so `sum(colWidth) == availWidth`.
        int naturalTotal = 0;
        for (int c = 0; c < colCount; c++) naturalTotal += colNatural[c] + 2 * cellPadding;

        std::vector<int> colWidth(colCount, 0);
        if (naturalTotal > 0 && naturalTotal <= availWidth) {
            int extra = (availWidth - naturalTotal) / colCount;
            for (int c = 0; c < colCount; c++) colWidth[c] = colNatural[c] + 2 * cellPadding + extra;
        } else if (naturalTotal > 0) {
            // A column that fits in its fair share of the width keeps its natural
            // width; only the wider ones shrink, in proportion to what they need.
            // Otherwise one long cell (a path, a URL) squeezes a column of short
            // labels until they wrap mid-word.
            std::vector<bool> fixed(colCount, false);
            int remainingWidth = static_cast<int>(availWidth);
            int remainingCols = colCount;
            bool changed = true;
            while (changed && remainingCols > 0) {
                changed = false;
                const int fair = remainingWidth / remainingCols;
                for (int c = 0; c < colCount; c++) {
                    if (fixed[c]) continue;
                    const int need = static_cast<int>(colNatural[c]) + 2 * cellPadding;
                    if (need <= fair) {
                        colWidth[c] = need;
                        fixed[c] = true;
                        remainingWidth -= need;
                        --remainingCols;
                        changed = true;
                    }
                }
            }
            int64_t wideTotal = 0;
            for (int c = 0; c < colCount; c++)
                if (!fixed[c]) wideTotal += static_cast<int64_t>(colNatural[c]) + 2 * cellPadding;
            for (int c = 0; c < colCount; c++) {
                if (fixed[c]) continue;
                const int64_t need = static_cast<int64_t>(colNatural[c]) + 2 * cellPadding;
                int w = wideTotal > 0 ? static_cast<int>(need * remainingWidth / wideTotal) : 0;
                colWidth[c] = std::max(20, w);
            }
        } else {
            int w = availWidth / colCount;
            for (int c = 0; c < colCount; c++) colWidth[c] = w;
        }
        // Exact-fit: last column absorbs the rounding delta so total == availWidth.
        {
            int sum = 0;
            for (int c = 0; c < colCount - 1; c++) sum += colWidth[c];
            colWidth[colCount - 1] = std::max(20, static_cast<int>(availWidth) - sum);
        }

        // Apply: set ExplicitWidth + alignment per cell, re-measure heights, update row bounds.
        // Every row (incl. header and data rows) gets the alignment vector copied so renderers
        // and future callers can query it uniformly.
        for (int i = startLine; i <= endLine; i++) {
            auto* tbl = dynamic_cast<TableLineLayout*>(lineLayouts[i].get());
            if (!tbl) continue;
            bool isSep = (tbl->layoutType == LineLayoutType::TableSeparatorRow);
            tbl->columnAlignments = alignments;
            int x = 0;
            float maxCellHeight = 0;
            for (int c = 0; c < colCount; c++) {
                if (c >= (int)tbl->cellsLayouts.size()) { x += colWidth[c]; continue; }
                auto& cell = tbl->cellsLayouts[c];
                if (!cell) { x += colWidth[c]; continue; }
                int cw = colWidth[c];
                cell->bounds.x = x + cellPadding;
                cell->bounds.y = rowVerticalPad;
                cell->bounds.width = cw - 2 * cellPadding;
                if (cell->layout && !isSep) {
                    cell->layout->SetExplicitWidth(cell->bounds.width);
                    cell->layout->SetWrap(TextWrap::WrapWordChar);
                    cell->layout->SetAlignment(alignments[c]);
                    cell->bounds.height = cell->layout->GetLayoutHeight();
                    maxCellHeight = std::max(maxCellHeight, cell->bounds.height);
                }
                x += cw;
            }
            tbl->tableColumnCount = colCount;
            tbl->bounds.width  = x;
            // Separator row needs enough vertical room that the line-number gutter doesn't
            // squish two numbers together. Without the gutter it is only the rule under
            // the header (drawn at its top edge) and a small gap before the first row.
            int lh = computedLineHeight > 0
                     ? computedLineHeight
                     : static_cast<int>(style.fontStyle.fontSize * 1.3f);
            const int sepHeight = style.showLineNumbers ? lh : rowVerticalPad;
            tbl->bounds.height = isSep ? sepHeight : (maxCellHeight + 2 * rowVerticalPad);
        }
    }

    // Build a LineLayoutBase (or derived) for one line in MarkdownHybrid mode.
    // Detects block-level type (heading / fenced code / blockquote / list / HR / paragraph),
    // strips the markup prefix from the layout text, fills cpMap & layoutShift so
    // cursor/selection math can round-trip to the real line text. Fenced-code state is inferred
    // from lineLayouts[lineIndex-1]'s type — callers must invalidate subsequent lines when a
    // structural edit changes fence/list/quote state (Step 8 will tighten this).
    std::unique_ptr<LineLayoutBase> UltraCanvasTextArea::MakeMarkdownLineLayout(IRenderContext* ctx, int lineIndex) {
        // Strip trailing \n so neither Pango layouts nor markdown parsing see the line terminator.
        std::string rawLine = GetLineContent(lineIndex);
        std::string trimmed = TrimWhitespace(rawLine);

        // Pixel constants sourced from markdownStyle (instead of duplicated literals)
        // so SetMarkdownStyle() can adjust indents/header sizes consistently between
        // layout-build and render paths.
        const int quoteIndent      = markdownStyle.quoteIndent;
        const int quoteNestingStep = markdownStyle.quoteNestingStep;
        const int listIndent       = markdownStyle.listIndent;
        // Horizontal rule height — minimum so the line-number gutter has room for the
        // row's number without bleeding into the neighbors.
        int hrHeight = computedLineHeight > 0
                       ? computedLineHeight
                       : static_cast<int>(style.fontStyle.fontSize * 1.2f);
        const auto& headerMultipliers = markdownStyle.headerSizeMultipliers;

        // Shared layout configuration applied to every non-null ITextLayout we return.
        auto configureLayout = [&](ITextLayout* layout, int shiftX) {
            layout->SetFontStyle(style.fontStyle);
            layout->SetLineSpacing(style.lineHeight);
            if (wordWrap && visibleTextArea.width > 0) {
                float w = std::max(1.0f, visibleTextArea.width - shiftX);
                layout->SetExplicitWidth(w);
                layout->SetWrap(TextWrap::WrapWordChar);
            }
        };

        // Helper: parse `payload` for inline markdown, build an ITextLayout with the visible
        // (markup-stripped) text, apply configureLayout(shiftX), run the inline attribute pass,
        // and append hit rects to `outHitRects`. Returns the visible text + the built layout.
        // If `outCpMap` is non-null, the visible-cp ↔ source-line-cp map is written there with
        // each entry's sourceCp shifted by `sourceCpOffset` so callers that pass a payload
        // sliced from a larger raw line (heading body, list item body, …) get a map in raw-line
        // coordinates.
        auto buildInlineStyledLayout = [&](const std::string& payload, int shiftX,
                                           std::vector<MarkdownHitRect>& outHitRects,
                                           std::vector<MarkdownInlineMath>* outMath,
                                           std::string* outVisibleText = nullptr,
                                           std::vector<CpRun>* outCpMap = nullptr,
                                           int sourceCpOffset = 0)
                -> std::unique_ptr<ITextLayout>
        {
            std::string visibleText;
            std::vector<InlineRun> runs;
            ParseInlineMarkdownRuns(payload, visibleText, runs, outCpMap);
            if (outCpMap && sourceCpOffset != 0) {
                for (auto& e : *outCpMap) e.sourceCp += sourceCpOffset;
            }
            auto layout = ctx->CreateTextLayout(visibleText, false);
            configureLayout(layout.get(), shiftX);
            ApplyInlineRunsAndAbbreviations(layout.get(), visibleText, runs, outHitRects, outMath, ctx);
            if (outVisibleText) *outVisibleText = std::move(visibleText);
            return layout;
        };

        // Image-only line builder. Returns an ImageLineLayout when `payload` is exactly one
        // ![alt](url) (any surrounding text being whitespace only), else nullptr. `shiftX` is the
        // container indent (0 at top level; the list/blockquote indent inside those blocks). The
        // natural dimensions are resolved once here via a cached header-only image load.
        auto tryBuildImageLine = [&](const std::string& payload, int shiftX)
                -> std::unique_ptr<LineLayoutBase> {
            std::string visibleText;
            std::vector<InlineRun> runs;
            ParseInlineMarkdownRuns(payload, visibleText, runs);

            int imageRuns = 0;
            const InlineRun* img = nullptr;
            for (const auto& r : runs) {
                if (r.kind == InlineRun::Image) { imageRuns++; img = &r; }
            }
            if (imageRuns != 1 || !img) return nullptr;
            // Every visible byte outside the image run's alt text must be whitespace.
            for (int b = 0; b < (int)visibleText.size(); b++) {
                if (b >= img->startByte && b < img->endByte) continue;
                if (!std::isspace(static_cast<unsigned char>(visibleText[b]))) return nullptr;
            }

            auto il = std::make_unique<ImageLineLayout>();
            il->layoutType = LineLayoutType::MarkdownImage;
            il->layout     = nullptr;
            il->sourceUrl  = img->url;
            il->altText    = img->alt;

            bool remote = false;
            il->resolvedPath = ResolveMarkdownImagePath(img->url, remote);
            il->isRemote = remote;
            if (!remote) {
                auto image = UCImage::Get(il->resolvedPath);
                if (image && image->IsValid() &&
                    image->GetWidth() > 0 && image->GetHeight() > 0) {
                    il->isValid       = true;
                    il->naturalWidth  = image->GetWidth();
                    il->naturalHeight = image->GetHeight();
                }
            }

            const int   pad       = static_cast<int>(style.textPadding);
            const int   gap       = 8;            // vertical breathing room above + below
            const float maxHeight = 400.0f;       // cap so a tall image stays scrollable
            const float availW    = std::max(1.0f, visibleTextArea.width - shiftX - 2 * pad);

            float dispW, dispH;
            if (il->isValid) {
                dispW = static_cast<float>(il->naturalWidth);
                dispH = static_cast<float>(il->naturalHeight);
                if (dispW > availW)    { float s = availW    / dispW; dispW = availW;    dispH *= s; }
                if (dispH > maxHeight) { float s = maxHeight / dispH; dispH = maxHeight; dispW *= s; }
            } else {
                dispW = std::min(availW, 240.0f);   // placeholder box
                dispH = 60.0f;
            }

            il->layoutShift   = { static_cast<float>(shiftX + pad), static_cast<float>(gap) };
            il->bounds.width  = dispW + 2 * pad;
            il->bounds.height = dispH + 2 * gap;
            // Sentinel-only cpMap: image lines aren't cursor-addressable in rendered form (clicks
            // resolve to column 0 via the null-layout branch); editing shows raw text via currentLine.
            il->cpMap = {{0, 0}, {0, utf8_length(payload)}};

            // Layout-local hit rect (FindHitRectAtScreenPos adds bounds + layoutShift) so the
            // image is clickable for the fullscreen viewer / onMarkdownImageClick.
            MarkdownHitRect hit;
            hit.bounds.x = 0;
            hit.bounds.y = 0;
            hit.bounds.width  = static_cast<int>(dispW);
            hit.bounds.height = static_cast<int>(dispH);
            hit.url     = il->sourceUrl;
            hit.altText = il->altText;
            hit.isImage = true;
            il->hitRects.push_back(hit);

            return il;
        };

        // ----- display-math blocks: `$$` alone on a line opens one, the next closes it -----
        {
            LineLayoutBase* prevL = (lineIndex > 0 && (lineIndex - 1) < (int)lineLayouts.size())
                                    ? lineLayouts[lineIndex - 1].get() : nullptr;
            auto* prevMath = dynamic_cast<MathBlockLayout*>(prevL);
            const bool prevOpen = prevMath && prevMath->layoutType == LineLayoutType::MathBlockCollapsed;
            const bool isMathFence = trimmed == "$$";
            // Not inside an open ``` fence: there a `$$` line is code.
            auto* prevCodeL = dynamic_cast<CodeLayout*>(prevL);
            const bool inCode = prevCodeL && !prevCodeL->isIndentedCode &&
                                (prevCodeL->layoutType == LineLayoutType::CodeblockStart ||
                                 prevCodeL->layoutType == LineLayoutType::CodeblockContent);
            if (!inCode && (prevOpen || (isMathFence && UltraCanvasInlineMath::IsAvailable()))) {
                auto ml = std::make_unique<MathBlockLayout>();
                ml->layout = nullptr;
                ml->cpMap = {{0, 0}, {0, utf8_length(rawLine)}};
                if (prevOpen && isMathFence) {
                    // The closing fence renders the block: gather the source lines above it.
                    std::string source;
                    for (int k = lineIndex - 1; k >= 0; --k) {
                        auto* m = dynamic_cast<MathBlockLayout*>(lineLayouts[k].get());
                        if (!m || m->layoutType != LineLayoutType::MathBlockCollapsed) break;
                        source = m->source + "\n" + source;
                    }
                    ml->layoutType = LineLayoutType::MathBlock;
                    ml->math = UltraCanvasInlineMath::Typeset(source, MathPixelSize(),
                                                              markdownStyle.mathTextColor, true, ctx);
                    const float pad = static_cast<float>(style.textPadding);
                    const float gap = 6.0f;
                    const float h = ml->math ? ml->math->GetHeight()
                                             : static_cast<float>(computedLineHeight > 0 ? computedLineHeight : style.fontStyle.fontSize * 1.3f);
                    ml->mathWidth = ml->math ? ml->math->GetWidth() : 0.f;
                    ml->layoutShift = {pad, gap};
                    ml->bounds.width = std::max(1.0f, visibleTextArea.width);
                    ml->bounds.height = h + 2 * gap;
                } else {
                    // The opening fence and the source lines collapse; the closing fence
                    // downstream is rebuilt so an edited source line reaches it.
                    ml->layoutType = LineLayoutType::MathBlockCollapsed;
                    ml->source = (isMathFence && !prevOpen) ? std::string() : rawLine;
                    ml->bounds.width = 0;
                    ml->bounds.height = 0;
                    for (int k = lineIndex + 1; k < (int)lineLayouts.size(); ++k) {
                        auto* m = dynamic_cast<MathBlockLayout*>(lineLayouts[k].get());
                        if (!m) break;
                        const bool closing = m->layoutType == LineLayoutType::MathBlock;
                        lineLayouts[k].reset();
                        if (closing) break;
                    }
                }
                return ml;
            }
        }

        // State from previous layout: open fenced code block?
        LineLayoutBase* prevLayout = (lineIndex > 0 && (lineIndex - 1) < (int)lineLayouts.size())
                                     ? lineLayouts[lineIndex - 1].get() : nullptr;
        CodeLayout* prevCode = dynamic_cast<CodeLayout*>(prevLayout);
        bool prevIsOpenCode = prevCode && !prevCode->isIndentedCode &&
                              (prevCode->layoutType == LineLayoutType::CodeblockStart ||
                               prevCode->layoutType == LineLayoutType::CodeblockContent);

        bool isFence = trimmed.size() >= 3 &&
                       (trimmed.compare(0, 3, "```") == 0 || trimmed.compare(0, 3, "~~~") == 0);

        // Inside an open fence: every line until a closing fence is code content.
        if (prevIsOpenCode) {
            auto cl = std::make_unique<CodeLayout>();
            cl->codeblockLanguage = prevCode->codeblockLanguage;
            if (isFence) {
                cl->layoutType = LineLayoutType::CodeblockEnd;
                cl->layout = ctx->CreateTextLayout("", false);
            } else {
                cl->layoutType = LineLayoutType::CodeblockContent;
                cl->layout = ctx->CreateTextLayout(rawLine, false);
            }
            cl->layout->SetFontStyle(style.fixedFontStyle);
            cl->layout->SetLineSpacing(style.lineHeight);
            if (wordWrap && visibleTextArea.width > 0) {
                cl->layout->SetExplicitWidth(visibleTextArea.width - style.textPadding * 2);
                cl->layout->SetWrap(TextWrap::WrapWordChar);
            }

            // Each line continues from what the line above left open (a /* comment */
            // over several lines); the opening fence leaves nothing open, so a block
            // never inherits state from the one before it.
            if (cl->layoutType == LineLayoutType::CodeblockContent) {
                HighlightCodeBlockLine(cl.get(), rawLine, cl->codeblockLanguage, lineIndex);
            }

            cl->bounds.width = cl->layout->GetLayoutWidth() + style.textPadding * 2;
            cl->bounds.height = std::max(1.0, cl->layout->GetLayoutHeight());
            cl->layoutShift.x = style.textPadding;
            // Identity for content (layout text == rawLine); for the closing fence the
            // layout is empty and the source maps to a single zero-width segment.
            int visCp = utf8_length(cl->layout->GetText());
            int srcCp = utf8_length(rawLine);
            cl->cpMap = {{0, 0}, {visCp, srcCp}};
            return cl;
        }

        // Opening fence (not already in code).
        if (isFence) {
            auto cl = std::make_unique<CodeLayout>();
            cl->layoutType = LineLayoutType::CodeblockStart;
            std::string lang = trimmed.substr(3);
            while (!lang.empty() && std::isspace(static_cast<unsigned char>(lang.back()))) lang.pop_back();
            cl->codeblockLanguage = lang;
            if (!lang.empty()) {
                auto fontStyle = style.fixedFontStyle;
                fontStyle.fontSize = fontStyle.fontSize * 0.7;
                //fontStyle.fontSlant = FontSlant::Italic;
                cl->layout = ctx->CreateTextLayout(" "+lang+" ", false);
                cl->layout->SetFontStyle(fontStyle);
                cl->layout->InsertAttribute(TextAttributeFactory::CreateBackground(markdownStyle.codeBackgroundColor));
                cl->layoutShift = {5,0};
                cl->bounds.height = std::max(1.0, cl->layout->GetLayoutHeight() + 2);
            } else {
                cl->bounds.height = computedLineHeight;
            }
            cl->bounds.width = visibleTextArea.width > 0 ? visibleTextArea.width : 0;
            // Layout is the synthetic " lang " tag (or null for unlabeled fence). The
            // source line is the fence itself; clicks on a fence line snap to column 0
            // via the front entry.
            int visCp = cl->layout ? utf8_length(cl->layout->GetText()) : 0;
            int srcCp = utf8_length(rawLine);
            cl->cpMap = {{0, 0}, {visCp, srcCp}};
            return cl;
        }

        // Horizontal rule: 3+ repeated `-`/`*`/`_` (with whitespace allowed).
        if (!trimmed.empty()) {
            char c0 = trimmed[0];
            if (c0 == '-' || c0 == '*' || c0 == '_') {
                bool allSame = true;
                int count = 0;
                for (char c : trimmed) {
                    if (c == c0) count++;
                    else if (c == ' ' || c == '\t') continue;
                    else { allSame = false; break; }
                }
                if (allSame && count >= 3) {
                    auto hr = std::make_unique<LineLayoutBase>();
                    hr->layoutType = LineLayoutType::HorizontalLine;
                    hr->layout = nullptr;  // Renderer draws the rule directly when layout is null.
                    hr->bounds.width = visibleTextArea.width > 0 ? visibleTextArea.width : 0;
                    hr->bounds.height = hrHeight;
                    // Sentinel-only map: HR has no editable layout, clicks resolve to column 0.
                    hr->cpMap = {{0, 0}, {0, utf8_length(rawLine)}};
                    return hr;
                }
            }
        }

        // Heading (H1-H6).
        if (!trimmed.empty() && trimmed[0] == '#') {
            int level = 0;
            while (level < 6 && level < (int)trimmed.size() && trimmed[level] == '#') level++;
            if (level > 0 && level < (int)trimmed.size() && trimmed[level] == ' ') {
                std::string payload = trimmed.substr(level + 1);

                // Strip explicit `{#id}` anchor suffix from the payload text. Record the id so
                // we can optionally append a ↩ return icon if the anchor is referenced elsewhere.
                std::string anchorId;
                if (!payload.empty() && payload.back() == '}') {
                    auto open = payload.rfind("{#");
                    if (open != std::string::npos && open + 2 < payload.size() - 1) {
                        anchorId = payload.substr(open + 2, payload.size() - 1 - (open + 2));
                        size_t end = open;
                        while (end > 0 &&
                               (payload[end - 1] == ' ' || payload[end - 1] == '\t')) end--;
                        payload.erase(end);
                    }
                }

                int leadingWs = 0;
                while (leadingWs < (int)rawLine.size() &&
                       (rawLine[leadingWs] == ' ' || rawLine[leadingWs] == '\t')) leadingWs++;
                int startCp = utf8_byte_to_cp(rawLine, leadingWs + level + 1);

                auto ll = std::make_unique<LineLayoutBase>();
                ll->layoutType = LineLayoutType::MarkDownLine;
                std::string visibleText;
                ll->layout = buildInlineStyledLayout(payload, 0, ll->hitRects, &ll->inlineMath, &visibleText,
                                                     &ll->cpMap, startCp);

                // Heading font-size + weight apply to the entire visible text (pre-↩ suffix).
                int headingEndByte = (int)visibleText.size();
                auto sizeAttr = TextAttributeFactory::CreateFontSize(
                        style.fontStyle.fontSize * headerMultipliers[level - 1]);
                sizeAttr->SetRange(0, headingEndByte);
                ll->layout->InsertAttribute(std::move(sizeAttr));
                auto weightAttr = TextAttributeFactory::CreateFontWeight(FontWeight::Bold);
                weightAttr->SetRange(0, headingEndByte);
                ll->layout->InsertAttribute(std::move(weightAttr));

                // Append the ↩ return icon if the anchor has at least one referring link.
                // Appending post-parse means the icon isn't styled as heading-sized — keep it
                // at base size so it reads as a subtle adornment.
                if (!anchorId.empty()) {
                    auto it = markdownAnchorBacklinks.find(anchorId);
                    if (it != markdownAnchorBacklinks.end()) {
                        int backlinkSourceLine = it->second;
                        std::string existing = ll->layout->GetText();
                        int iconStart = (int)existing.size();
                        existing.append(" \xe2\x86\xa9");  // U+21A9 LEFTWARDS ARROW WITH HOOK
                        int iconEnd = (int)existing.size();
                        ll->layout->SetText(existing);
                        Rect2Di s = ll->layout->IndexToPos(iconStart);
                        Rect2Di e = ll->layout->IndexToPos(iconEnd);
                        MarkdownHitRect hit;
                        hit.bounds.x = s.x;
                        hit.bounds.y = s.y;
                        hit.bounds.width  = std::max(1, e.x - s.x);
                        hit.bounds.height = std::max(s.height, e.height);
                        hit.isAnchorReturn = true;
                        hit.url = std::to_string(backlinkSourceLine);
                        hit.altText = "Return to reference";
                        ll->hitRects.push_back(hit);
                    }
                }

                ll->bounds.width = ll->layout->GetLayoutWidth();
                ll->bounds.height = ll->layout->GetLayoutHeight();
                return ll;
            }
        }

        // Blockquote: allow up to 3 leading spaces then one or more '>'.
        {
            int pos = 0;
            int leadSp = 0;
            while (pos < (int)rawLine.size() && rawLine[pos] == ' ' && leadSp < 3) { pos++; leadSp++; }
            if (pos < (int)rawLine.size() && rawLine[pos] == '>') {
                int depth = 0;
                while (pos < (int)rawLine.size() && rawLine[pos] == '>') {
                    depth++;
                    pos++;
                    if (pos < (int)rawLine.size() && rawLine[pos] == ' ') pos++;
                }
                std::string payload = rawLine.substr(pos);
                int startCp = utf8_byte_to_cp(rawLine, pos);

                auto bq = std::make_unique<BlockquoteLayout>();
                bq->layoutType = LineLayoutType::Blockquote;
                bq->quoteLevel = depth;
                bq->layoutShift.x = (depth - 1) * quoteNestingStep + quoteIndent;
                if (auto imgLine = tryBuildImageLine(payload, (int)bq->layoutShift.x)) return imgLine;
                bq->layout = buildInlineStyledLayout(payload, bq->layoutShift.x, bq->hitRects, &bq->inlineMath,
                                                     nullptr, &bq->cpMap, startCp);
                bq->bounds.width  = bq->layoutShift.x + bq->layout->GetLayoutWidth();
                bq->bounds.height = bq->layout->GetLayoutHeight();
                return bq;
            }
        }

        // Table row: trimmed line begins with `|` AND (this line is a separator, the next line
        // is a separator, or a neighboring line is also a table row). The pattern keeps single
        // pipe-leading lines (e.g. a paragraph starting with `|`) out of table mode.
        {
            auto isTableRowLine = [](const std::string& t) {
                return !t.empty() && t[0] == '|';
            };
            auto isSeparatorRow = [](const std::string& t) -> bool {
                if (t.size() < 3 || t[0] != '|') return false;
                int dashCount = 0;
                for (char c : t) {
                    if (c == '-') dashCount++;
                    else if (c == '|' || c == ':' || c == ' ' || c == '\t') continue;
                    else return false;
                }
                return dashCount >= 1;
            };
            if (isTableRowLine(trimmed)) {
                bool thisIsSep = isSeparatorRow(trimmed);
                std::string nextTrim = (lineIndex + 1 < (int)lines.size())
                                       ? TrimWhitespace(GetLineContent(lineIndex + 1)) : std::string();
                std::string prevTrim = (lineIndex > 0)
                                       ? TrimWhitespace(GetLineContent(lineIndex - 1)) : std::string();
                bool nextIsSep = isSeparatorRow(nextTrim);
                bool prevIsTable = isTableRowLine(prevTrim);
                bool nextIsTable = isTableRowLine(nextTrim);

                if (thisIsSep || nextIsSep || prevIsTable) {
                    // Split by `|`, honoring `\|` escapes and dropping leading/trailing empty cells.
                    // Each cell also keeps, per byte of its text, the byte of `trimmed` it came
                    // from (plus one past its last byte), so its layout can be mapped back to
                    // the source line: a selection or a search hit then paints inside the cell.
                    struct TableCellText {
                        std::string text;
                        std::vector<int> sourceByte;
                    };
                    auto splitCells = [](const std::string& line) {
                        std::vector<TableCellText> cells;
                        TableCellText cur;
                        auto finishCell = [&](bool keepEmpty) {
                            auto from = cur.text.find_first_not_of(" \t");
                            auto to   = cur.text.find_last_not_of(" \t");
                            if (from == std::string::npos) {
                                if (keepEmpty) cells.push_back({});
                            } else {
                                TableCellText cell;
                                cell.text = cur.text.substr(from, to - from + 1);
                                cell.sourceByte.assign(cur.sourceByte.begin() + from,
                                                       cur.sourceByte.begin() + to + 1);
                                cell.sourceByte.push_back(cur.sourceByte[to] + 1);
                                cells.push_back(std::move(cell));
                            }
                            cur = {};
                        };
                        size_t i = 0;
                        if (!line.empty() && line[0] == '|') i = 1;
                        for (; i < line.size(); i++) {
                            // Only `\|` is consumed here (it must not split the cell); every
                            // other backslash stays for the inline parser, which owns the
                            // escapes and the LaTeX inside $...$.
                            if (line[i] == '\\' && i + 1 < line.size()) {
                                if (line[i + 1] != '|') {
                                    cur.text.push_back(line[i]);
                                    cur.sourceByte.push_back(static_cast<int>(i));
                                }
                                cur.text.push_back(line[i + 1]);
                                cur.sourceByte.push_back(static_cast<int>(i + 1));
                                i++;
                                continue;
                            }
                            if (line[i] == '|') {
                                finishCell(/*keepEmpty=*/true);
                            } else {
                                cur.text.push_back(line[i]);
                                cur.sourceByte.push_back(static_cast<int>(i));
                            }
                        }
                        if (!cur.text.empty()) finishCell(/*keepEmpty=*/false);
                        return cells;
                    };

                    // A cell's visible-cp -> source-line-cp map: the inline parser's map
                    // (visible -> cell text) composed with where each byte of the cell text
                    // sits in the raw line. Built cp by cp, so a `\|` the splitter consumed
                    // starts a new run instead of shifting the rest of the cell by one.
                    const size_t tableLead = rawLine.find_first_not_of(" \t\r\n");
                    auto cellCpMap = [&](const TableCellText& cell, const std::string& visibleText,
                                         const std::vector<CpRun>& inlineMap) {
                        std::vector<int> textCpToSourceCp;
                        for (size_t b = 0; b < cell.text.size(); b++) {
                            if ((static_cast<unsigned char>(cell.text[b]) & 0xC0) == 0x80) continue;
                            textCpToSourceCp.push_back(
                                utf8_byte_to_cp(rawLine, tableLead + cell.sourceByte[b]));
                        }
                        textCpToSourceCp.push_back(cell.sourceByte.empty() ? 0
                            : utf8_byte_to_cp(rawLine, tableLead + cell.sourceByte.back()));
                        const int textCps = static_cast<int>(textCpToSourceCp.size()) - 1;
                        const int visibleCps = utf8_length(visibleText);
                        std::vector<CpRun> map;
                        for (int v = 0; v <= visibleCps; v++) {
                            const int t = std::clamp(VisibleCpToSourceCp(inlineMap, v), 0, textCps);
                            const int src = textCpToSourceCp[t];
                            if (map.empty() || v == visibleCps ||
                                src != map.back().sourceCp + (v - map.back().visibleCp)) {
                                if (!map.empty() && map.back().visibleCp == v) map.back().sourceCp = src;
                                else map.push_back({v, src});
                            }
                        }
                        return map;
                    };

                    auto tl = std::make_unique<TableLineLayout>();
                    tl->layoutType = thisIsSep ? LineLayoutType::TableSeparatorRow
                                               : nextIsSep ? LineLayoutType::TableHederRow
                                                           : LineLayoutType::TableRow;
                    auto cells = splitCells(trimmed);
                    tl->tableColumnCount = (int)cells.size();
                    tl->lastTableRow = !nextIsTable;
                    tl->layout = nullptr;  // rendered via cellsLayouts
                    // Sentinel-only cpMap: rows are not cursor-addressable today (clicks
                    // resolve to {row, 0} via PosToLineColumn's null-layout branch). Each
                    // cell carries its own map into the source line, which is what paints
                    // a selection or a search hit inside it (ApplyLineBackgroundRange).
                    tl->cpMap = {{0, 0}, {0, 0}};

                    // On a separator row, parse per-cell alignment markers.
                    // `:---` → Left, `:---:` → Center, `---:` → Right, `---` → Left (default).
                    if (thisIsSep) {
                        tl->columnAlignments.reserve(cells.size());
                        for (const auto& raw : cells) {
                            std::string t;
                            for (char c : raw.text) if (c != ' ' && c != '\t') t.push_back(c);
                            bool lColon = !t.empty() && t.front() == ':';
                            bool rColon = !t.empty() && t.back() == ':';
                            if (lColon && rColon)      tl->columnAlignments.push_back(TextAlignment::Center);
                            else if (rColon)           tl->columnAlignments.push_back(TextAlignment::Right);
                            else                       tl->columnAlignments.push_back(TextAlignment::Left);
                        }
                    }

                    // Build each cell's layout at its natural (unwrapped) width; NormalizeTable-
                    // GroupWidths will set per-column widths after measuring across all rows.
                    for (int ci = 0; ci < (int)cells.size(); ci++) {
                        auto cell = std::make_unique<LineLayoutBase>();
                        cell->layoutType = LineLayoutType::MarkDownLine;
                        if (thisIsSep) {
                            cell->layout = ctx->CreateTextLayout("", false);
                            cell->layout->SetFontStyle(style.fontStyle);
                        } else {
                            std::string visibleText;
                            std::vector<CpRun> inlineMap;
                            cell->layout = buildInlineStyledLayout(cells[ci].text, 0, cell->hitRects,
                                                                   &cell->inlineMath, &visibleText, &inlineMap);
                            if (tableLead != std::string::npos)
                                cell->cpMap = cellCpMap(cells[ci], visibleText, inlineMap);
                        }
                        tl->cellsLayouts.push_back(std::move(cell));
                    }

                    // Provisional bounds — Normalize overwrites width / height / per-cell geometry.
                    tl->bounds.width  = std::max(100.0f, visibleTextArea.width);
                    tl->bounds.height = 1;
                    return tl;
                }
            }
        }

        // The checkbox of a task list item, its left edge `left` pixels into the
        // line: as large beside the text as at 12 points, on the capitals' middle.
        const float checkboxSide = std::max(
                6.0f, static_cast<float>(std::round(markdownStyle.checkboxSize * style.fontStyle.fontSize / 12.0)));
        auto checkboxTextStart = [&](float left) {
            return left + checkboxSide + std::max(6.0f, std::round(checkboxSide / 2.0f));
        };
        auto placeCheckbox = [&](LineLayoutBase& item, float left, bool checked) {
            const float middle = static_cast<float>(ctx->GetCapCentreOffset(style.fontStyle));
            MarkdownCheckboxMark mark;
            mark.bounds = Rect2Df(left - item.layoutShift.x,
                                  std::max(0.0f, std::round(middle - checkboxSide / 2.0f)) - item.layoutShift.y,
                                  checkboxSide, checkboxSide);
            mark.checked = checked;
            item.checkbox = mark;
        };

        // Ordered list: "N. " or "N) " with optional leading whitespace.
        {
            int pos = 0;
            int leadSp = 0;
            while (pos < (int)rawLine.size() &&
                   (rawLine[pos] == ' ' || rawLine[pos] == '\t')) { pos++; leadSp++; }
            int numStart = pos;
            while (pos < (int)rawLine.size() &&
                   std::isdigit(static_cast<unsigned char>(rawLine[pos]))) pos++;
            if (pos > numStart && pos < (int)rawLine.size() &&
                (rawLine[pos] == '.' || rawLine[pos] == ')') &&
                pos + 1 < (int)rawLine.size() && rawLine[pos + 1] == ' ') {
                int literalNumber = std::atoi(rawLine.substr(numStart, pos - numStart).c_str());
                MarkdownCheckbox task;
                const bool isTask = FindMarkdownCheckbox(rawLine, task);
                int markerEnd = isTask ? static_cast<int>(task.textStart) : pos + 2;
                std::string payload = rawLine.substr(markerEnd);
                int startCp = utf8_byte_to_cp(rawLine, markerEnd);
                int depth = std::max(1, leadSp / 2 + 1);

                // Auto-renumber inside a contiguous ordered-list block at the same depth —
                // only the first item's marker sets the starting number; following items
                // increment regardless of what they typed (so `1. … 1. … 1.` becomes 1,2,3).
                int number = literalNumber;
                if (auto* prevOl = dynamic_cast<OrderedListItemLayout*>(prevLayout);
                        prevOl && prevOl->listDepth == depth) {
                    number = prevOl->orderedItemNumber + 1;
                }

                auto ol = std::make_unique<OrderedListItemLayout>();
                ol->layoutType = LineLayoutType::OrderedListItem;
                ol->orderedItemNumber = number;
                ol->listDepth = depth;
                // Marker is drawn at (depth-1)*listIndent. Multi-digit markers
                // ("10.", "16.") need the text to shift further right than the
                // default depth*listIndent budget; otherwise the marker overlaps
                // the following text.
                std::string markerStr = std::to_string(number) + ".";
                int markerWidth = ctx ? ctx->GetTextLineWidth(markerStr) : 0;
                const int markerGap = listIndent / 2;
                ol->layoutShift.x = std::max(depth * listIndent,
                                             (depth - 1) * listIndent + markerWidth + markerGap);
                const float boxLeft = ol->layoutShift.x;   // a task's box goes behind its number
                if (isTask) ol->layoutShift.x = checkboxTextStart(boxLeft);
                if (auto imgLine = tryBuildImageLine(payload, (int)ol->layoutShift.x)) {
                    if (isTask) placeCheckbox(*imgLine, boxLeft, task.checked);
                    return imgLine;
                }
                if (isTask) placeCheckbox(*ol, boxLeft, task.checked);
                ol->layout = buildInlineStyledLayout(payload, ol->layoutShift.x, ol->hitRects, &ol->inlineMath,
                                                     nullptr, &ol->cpMap, startCp);
                ol->bounds.width  = ol->layoutShift.x + ol->layout->GetLayoutWidth();
                ol->bounds.height = ol->layout->GetLayoutHeight();
                return ol;
            }
        }

        // Unordered list: `-` / `*` / `+` followed by space (with optional leading whitespace).
        {
            int pos = 0;
            int leadSp = 0;
            while (pos < (int)rawLine.size() &&
                   (rawLine[pos] == ' ' || rawLine[pos] == '\t')) { pos++; leadSp++; }
            if (pos + 1 < (int)rawLine.size() &&
                (rawLine[pos] == '-' || rawLine[pos] == '*' || rawLine[pos] == '+') &&
                rawLine[pos + 1] == ' ') {
                MarkdownCheckbox task;
                const bool isTask = FindMarkdownCheckbox(rawLine, task);
                int markerEnd = isTask ? static_cast<int>(task.textStart) : pos + 2;
                std::string payload = rawLine.substr(markerEnd);
                int startCp = utf8_byte_to_cp(rawLine, markerEnd);
                int depth = std::max(1, leadSp / 2 + 1);

                auto ul = std::make_unique<UnorderedListItemLayout>();
                ul->layoutType = LineLayoutType::UnorderedListItem;
                ul->listDepth = depth;
                ul->layoutShift.x = depth * listIndent;
                const float boxLeft = (depth - 1) * listIndent;   // a task's box replaces the bullet
                if (isTask) ul->layoutShift.x = std::max(ul->layoutShift.x, checkboxTextStart(boxLeft));
                if (auto imgLine = tryBuildImageLine(payload, (int)ul->layoutShift.x)) {
                    if (isTask) placeCheckbox(*imgLine, boxLeft, task.checked);
                    return imgLine;
                }
                if (isTask) placeCheckbox(*ul, boxLeft, task.checked);
                ul->layout = buildInlineStyledLayout(payload, ul->layoutShift.x, ul->hitRects, &ul->inlineMath,
                                                     nullptr, &ul->cpMap, startCp);
                ul->bounds.width  = ul->layoutShift.x + ul->layout->GetLayoutWidth();
                ul->bounds.height = ul->layout->GetLayoutHeight();
                return ul;
            }
        }

        // Definition list continuation: line starts with `: ` (optional leading spaces). The
        // preceding non-blank line is the definition term. This is recognized as a block with
        // a left indent; the term is rendered bold by the previous iteration detecting its
        // following `: ` continuation.
        {
            int pos = 0;
            while (pos < (int)rawLine.size() &&
                   (rawLine[pos] == ' ' || rawLine[pos] == '\t')) pos++;
            if (pos + 1 < (int)rawLine.size() && rawLine[pos] == ':' && rawLine[pos + 1] == ' ') {
                int markerEnd = pos + 2;
                std::string payload = rawLine.substr(markerEnd);
                int startCp = utf8_byte_to_cp(rawLine, markerEnd);
                constexpr int defIndent = 30;

                auto dl = std::make_unique<LineLayoutBase>();
                dl->layoutType = LineLayoutType::DefinitionContinuation;
                dl->layoutShift.x = defIndent;
                dl->layout = buildInlineStyledLayout(payload, dl->layoutShift.x, dl->hitRects, &dl->inlineMath,
                                                     nullptr, &dl->cpMap, startCp);
                dl->bounds.width  = dl->layoutShift.x + dl->layout->GetLayoutWidth();
                dl->bounds.height = dl->layout->GetLayoutHeight();
                return dl;
            }
        }

        // Indented code block: line prefixed by ≥4 spaces (or a tab = 4 cols) with content
        // after the indent. Per CommonMark, it cannot interrupt a paragraph — so the
        // previous non-blank line must be a block break (HR, heading, blank, another
        // indented code line, etc.), not an open `MarkDownLine` / list item / definition.
        {
            int indentBytes = 0;
            int indentCols = 0;
            while (indentBytes < (int)rawLine.size() && indentCols < 4) {
                char c = rawLine[indentBytes];
                if (c == '\t') { indentBytes++; indentCols += 4; }
                else if (c == ' ') { indentBytes++; indentCols += 1; }
                else break;
            }
            bool hasContent = indentBytes < (int)rawLine.size();
            bool atLeast4Cols = indentCols >= 4;
            bool prevBlocks = false;
            if (prevLayout) {
                std::string prevTrim = TrimWhitespace(GetLineContent(lineIndex - 1));
                if (!prevTrim.empty()) {
                    switch (prevLayout->layoutType) {
                        case LineLayoutType::MarkDownLine:
                        case LineLayoutType::UnorderedListItem:
                        case LineLayoutType::OrderedListItem:
                        case LineLayoutType::DefinitionTerm:
                        case LineLayoutType::DefinitionContinuation:
                        case LineLayoutType::Blockquote:
                            prevBlocks = true;
                            break;
                        default:
                            break;
                    }
                }
            }
            // An indented code line, as the line above's layout says: the same block.
            auto* prevIndented = dynamic_cast<CodeLayout*>(prevLayout);
            const bool continuesBlock = prevIndented && prevIndented->isIndentedCode &&
                                        prevIndented->layoutType == LineLayoutType::CodeblockContent;
            // Is line k an indented code line by its text (four columns, content)?
            auto indentedByText = [&](int k) {
                const std::string t = GetLineContent(k);
                int cols = 0;
                size_t i = 0;
                while (i < t.size() && cols < 4 && (t[i] == ' ' || t[i] == '\t')) {
                    cols += (t[i] == '\t') ? 4 : 1;
                    i++;
                }
                return cols >= 4 && i < t.size();
            };
            // A blank line between two indented code lines belongs to the block
            // (CommonMark): laid out as code, it keeps the block - and a comment
            // open across it - in one piece.
            bool blankInBlock = false;
            if (!hasContent && continuesBlock) {
                for (int k = lineIndex + 1; k < (int)lines.size(); ++k) {
                    if (TrimWhitespace(GetLineContent(k)).empty()) continue;
                    blankInBlock = indentedByText(k);
                    break;
                }
            }
            if ((atLeast4Cols && hasContent && !prevBlocks) || blankInBlock) {
                auto cl = std::make_unique<CodeLayout>();
                cl->layoutType = LineLayoutType::CodeblockContent;
                cl->isIndentedCode = true;
                if (!hasContent) indentBytes = static_cast<int>(rawLine.size());
                std::string content = rawLine.substr(indentBytes);
                cl->layout = ctx->CreateTextLayout(content, false);
                cl->layout->SetFontStyle(style.fixedFontStyle);
                cl->layout->SetLineSpacing(style.lineHeight);
                if (wordWrap && visibleTextArea.width > 0) {
                    cl->layout->SetExplicitWidth(
                            std::max(1.0f, visibleTextArea.width - style.textPadding * 2));
                    cl->layout->SetWrap(TextWrap::WrapWordChar);
                }
                // The block's language: set by SetIndentedCodeLanguage, or guessed
                // once, on the block's first line, from the whole block's text - the
                // lines after it inherit it.
                if (continuesBlock) {
                    cl->codeblockLanguage = prevIndented->codeblockLanguage;
                } else if (!indentedCodeLanguage.empty()) {
                    cl->codeblockLanguage = indentedCodeLanguage;
                } else {
                    std::string blockText;
                    int taken = 0;
                    for (int k = lineIndex; k < (int)lines.size() && taken < 300; ++k, ++taken) {
                        const std::string t = GetLineContent(k);
                        if (TrimWhitespace(t).empty()) {
                            blockText += "\n";
                            continue;
                        }
                        if (!indentedByText(k)) break;
                        int cols = 0;
                        size_t i = 0;
                        while (i < t.size() && cols < 4 && (t[i] == ' ' || t[i] == '\t')) {
                            cols += (t[i] == '\t') ? 4 : 1;
                            i++;
                        }
                        blockText += t.substr(i) + "\n";
                    }
                    cl->codeblockLanguage = GuessIndentedCodeLanguage(blockText, lineIndex);
                }
                HighlightCodeBlockLine(cl.get(), content, cl->codeblockLanguage, lineIndex);
                int indentCp = utf8_byte_to_cp(rawLine, indentBytes);
                int contentCp = utf8_length(content);
                cl->cpMap = {{0, indentCp}, {contentCp, indentCp + contentCp}};
                cl->layoutShift.x = style.textPadding;
                cl->bounds.width  = cl->layout->GetLayoutWidth() + style.textPadding * 2;
                cl->bounds.height = std::max(1.0, cl->layout->GetLayoutHeight());
                return cl;
            }
        }

        // Definition term: a non-empty line followed (after any blank lines) by a `: continuation`
        // line. The term is rendered bold. We look ahead at most a few lines.
        if (!trimmed.empty()) {
            for (int ahead = lineIndex + 1; ahead < (int)lines.size(); ahead++) {
                std::string nextTrim = TrimWhitespace(GetLineContent(ahead));
                if (nextTrim.empty()) continue;
                if (nextTrim.size() >= 2 && nextTrim[0] == ':' && nextTrim[1] == ' ') {
                    auto dt = std::make_unique<LineLayoutBase>();
                    dt->layoutType = LineLayoutType::DefinitionTerm;
                    std::string visibleText;
                    dt->layout = buildInlineStyledLayout(rawLine, 0, dt->hitRects, &dt->inlineMath, &visibleText,
                                                         &dt->cpMap, 0);
                    int endByte = (int)visibleText.size();
                    auto w = TextAttributeFactory::CreateFontWeight(FontWeight::Bold);
                    w->SetRange(0, endByte);
                    dt->layout->InsertAttribute(std::move(w));
                    dt->bounds.width  = dt->layout->GetLayoutWidth();
                    dt->bounds.height = dt->layout->GetLayoutHeight();
                    return dt;
                }
                break;  // first non-blank line after this isn't a def continuation.
            }
        }

        // Image-only line at top level: render the decoded bitmap as a block. Placed last (after
        // indented-code/def-term) so a ≥4-space-indented image stays CommonMark "indented code".
        if (auto imgLine = tryBuildImageLine(rawLine, 0)) return imgLine;

        {
            // Fallback: plain paragraph (includes tables and anything else not matched above).
            auto ll = std::make_unique<LineLayoutBase>();
            ll->layoutType = LineLayoutType::MarkDownLine;
            ll->layout = buildInlineStyledLayout(rawLine, 0, ll->hitRects, &ll->inlineMath,
                                                 nullptr, &ll->cpMap, 0);
            ll->bounds.width = ll->layout->GetLayoutWidth();
            ll->bounds.height = ll->layout->GetLayoutHeight();
            return ll;
        }
    }

    // ---------------------------------------------------------------
    // HELPER: Trim whitespace from string
    // ---------------------------------------------------------------
    std::string UltraCanvasTextArea::TrimWhitespace(const std::string& str) const {
        size_t start = str.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) return "";
        size_t end = str.find_last_not_of(" \t\r\n");
        return str.substr(start, end - start + 1);
    }

    // ---------------------------------------------------------------
    // MARKDOWN LINK/IMAGE CLICK HANDLING
    // ---------------------------------------------------------------

    // Walk every cached LineLayoutBase's hitRects (recorded in layout-local coords by the MD parser)
    // and translate them to screen coords using the same convention as RenderLineLayout. Returns
    // a pointer to the matching MarkdownHitRect or nullptr.
    const MarkdownHitRect* UltraCanvasTextArea::FindHitRectAtScreenPos(int mouseX, int mouseY) const {
        for (const auto& ll : lineLayouts) {
            if (!ll) continue;
            int originX = visibleTextArea.x + ll->bounds.x + ll->layoutShift.x - horizontalScrollOffset;
            int originY = visibleTextArea.y + ll->bounds.y + ll->layoutShift.y - verticalScrollOffset;
            for (const auto& r : ll->hitRects) {
                int sx = originX + r.bounds.x;
                int sy = originY + r.bounds.y;
                if (mouseX >= sx && mouseX <= sx + r.bounds.width &&
                    mouseY >= sy && mouseY <= sy + r.bounds.height) {
                    return &r;
                }
            }
        }
        return nullptr;
    }

    int UltraCanvasTextArea::FindCheckboxAt(const Point2Di& point, bool finger) {
        if (isReadOnly || editingMode != TextAreaEditingMode::MarkdownHybrid) return -1;
        // The box is small: a near miss still means it.
        const float slackY = 3.0f;
        const float slackX = finger ? 10.0f : 3.0f;
        const float x = static_cast<float>(point.x), y = static_cast<float>(point.y);
        if (x < visibleTextArea.x - slackX || x > visibleTextArea.x + visibleTextArea.width ||
            y < visibleTextArea.y || y > visibleTextArea.y + visibleTextArea.height) return -1;
        for (int i = 0; i < static_cast<int>(lineLayouts.size()); ++i) {
            const LineLayoutBase* line = GetActualLineLayout(i);
            if (!line || !line->checkbox) continue;
            const Rect2Df& box = line->checkbox->bounds;
            const float left = visibleTextArea.x + line->bounds.x + line->layoutShift.x + box.x - horizontalScrollOffset;
            const float top = visibleTextArea.y + line->bounds.y + line->layoutShift.y + box.y - verticalScrollOffset;
            if (x >= left - slackX && x <= left + box.width + slackX &&
                y >= top - slackY && y <= top + box.height + slackY) return i;
        }
        return -1;
    }

    bool UltraCanvasTextArea::PressCheckbox(const UCEvent& event) {
        if (event.button != UCMouseButton::Left) return false;
        pressedCheckboxLine = FindCheckboxAt(event.pointer, event.fromTouch);
        if (pressedCheckboxLine < 0) return false;
        checkboxPressAt = event.pointer;
        // For Ctrl+Z; not from a finger, which would raise the keyboard.
        if (!event.fromTouch && !IsFocused()) SetFocus(true);
        UltraCanvasApplication::GetInstance()->CaptureMouse(this);
        return true;
    }

    bool UltraCanvasTextArea::ToggleMarkdownCheckbox(int lineIndex) {
        if (isReadOnly || lineIndex < 0 || lineIndex >= static_cast<int>(lines.size())) return false;
        while (lineIndex > 0 && !LineHasNewline(lineIndex - 1)) --lineIndex;   // a long line's first piece
        MarkdownCheckbox box;
        if (!FindMarkdownCheckbox(GetLineContent(lineIndex), box)) return false;
        SaveState(TextEditKind::Edit);
        lines[lineIndex][box.open + 1] = box.checked ? ' ' : 'x';
        InvalidateLineLayout(lineIndex);
        RebuildText();
        return true;
    }

    bool UltraCanvasTextArea::HandleMarkdownClick(int mouseX, int mouseY) {
        if (editingMode != TextAreaEditingMode::MarkdownHybrid) return false;

        const MarkdownHitRect* hit = FindHitRectAtScreenPos(mouseX, mouseY);
        if (!hit) return false;

        if (hit->isAnchorReturn) {
            int targetLogLine = std::stoi(hit->url);
            ScrollTo(targetLogLine);
            return true;
        }
        if (hit->isImage) {
            // A custom handler takes precedence; otherwise open the built-in fullscreen viewer
            // for a valid local image. Resolved at click time so inline image hits work too.
            if (onMarkdownImageClick) {
                onMarkdownImageClick(hit->url, hit->altText);
                return true;
            }
            if (markdownImageFullscreenEnabled) {
                bool remote = false;
                std::string path = ResolveMarkdownImagePath(hit->url, remote);
                if (!remote) {
                    auto img = UCImage::Get(path);
                    if (img && img->IsValid()) {
                        OpenMarkdownImageViewer(path, hit->altText, hit->url);
                        return true;
                    }
                }
            }
            return false;
        }
        if (!hit->url.empty() && hit->url[0] == '#') {
            std::string anchorId = hit->url.substr(1);
            auto it = markdownAnchors.find(anchorId);
            if (it != markdownAnchors.end()) {
                ScrollTo(it->second);
                return true;
            }
            return false;
        }
        if (onMarkdownLinkClick) {
            onMarkdownLinkClick(hit->url);
            return true;
        }
        return false;
    }

    // Open a local image in the shared lightbox viewer (UltraCanvasImageViewer):
    // the image fills the top (wheel to zoom, drag to pan, double-click to reset)
    // above a dark info panel showing the title and source path. The window opens
    // over the host app window and closes on Esc. displayPath (the original
    // markdown URL) is shown as the path; empty falls back to imagePath.
    void UltraCanvasTextArea::OpenMarkdownImageViewer(const std::string& imagePath,
                                                      const std::string& title,
                                                      const std::string& displayPath) {
        ImageViewerInfo info;
        info.title    = title;
        info.subtitle = displayPath.empty() ? imagePath : displayPath;
        // Title falls back to the file name when there is no alt text.
        if (info.title.empty()) {
            const size_t slash = imagePath.find_last_of("/\\");
            info.title = (slash == std::string::npos) ? imagePath
                                                       : imagePath.substr(slash + 1);
        }

        if (!markdownImageViewer) {
            markdownImageViewer = std::make_shared<UltraCanvasImageViewer>();
        }
        markdownImageViewer->Show(imagePath, info, GetWindow());
    }

    // ---------------------------------------------------------------
    // MARKDOWN HOVER HANDLING — update cursor for links/images
    // ---------------------------------------------------------------

    bool UltraCanvasTextArea::HandleMarkdownHover(const UCEvent& event) {
        if (editingMode != TextAreaEditingMode::MarkdownHybrid) return false;

        if (FindCheckboxAt(event.pointer, event.fromTouch) >= 0) {
            UltraCanvasTooltipManager::HideTooltip();
            SetMouseCursor(UCMouseCursor::Hand);
            return true;
        }

        // The hit rects are in the element's coordinates, the tooltip in the
        // window's: the pointer in the element would place it up and left of
        // the pointer by however far the element is from the window's corner.
        const MarkdownHitRect* hit = FindHitRectAtScreenPos(event.pointer.x, event.pointer.y);
        if (!hit) {
            UltraCanvasTooltipManager::HideTooltip();
            return false;
        }

        if (hit->isAnchorReturn) {
            if (auto* win = GetWindow(); win && !hit->altText.empty()) {
                UltraCanvasTooltipManager::UpdateAndShowTooltip(win, hit->altText, event.pointerWindow);
            }
            SetMouseCursor(UCMouseCursor::Hand);
            return true;
        }
        if (hit->isAbbreviation || hit->isFootnote) {
            if (auto* win = GetWindow(); win && !hit->altText.empty()) {
                UltraCanvasTooltipManager::UpdateAndShowTooltip(win, hit->altText, event.pointerWindow);
            }
            return true;
        }
        SetMouseCursor(UCMouseCursor::Hand);
        return true;
    }

    bool UltraCanvasTextArea::TryContinueMarkdownList() {
        if (isReadOnly) return false;
        const int lineIdx = cursorPosition.lineIndex;
        if (lineIdx < 0 || lineIdx >= static_cast<int>(lines.size())) return false;

        const std::string content = GetLineContent(lineIdx);

        // Skip leading ASCII whitespace — this is the list's indent.
        size_t pos = 0;
        while (pos < content.size() && (content[pos] == ' ' || content[pos] == '\t')) ++pos;
        const std::string indent = content.substr(0, pos);

        std::string newMarker;
        size_t markerEnd = std::string::npos;
        const size_t remaining = content.size() - pos;

        // Unordered list: "- ", "* ", "+ "
        if (remaining >= 2 &&
            (content[pos] == '-' || content[pos] == '*' || content[pos] == '+') &&
            content[pos + 1] == ' ') {
            newMarker.assign(1, content[pos]);
            newMarker.append(" ");
            markerEnd = pos + 2;
        }
        // Ordered list: "N. " or "N) " — auto-increment on continuation.
        else {
            size_t scan = pos;
            while (scan < content.size() && content[scan] >= '0' && content[scan] <= '9') ++scan;
            if (scan > pos && scan + 1 < content.size() &&
                (content[scan] == '.' || content[scan] == ')') && content[scan + 1] == ' ') {
                int n = 0;
                try { n = std::stoi(content.substr(pos, scan - pos)); } catch (...) { return false; }
                newMarker = std::to_string(n + 1);
                newMarker.append(1, content[scan]);
                newMarker.append(" ");
                markerEnd = scan + 2;
            } else {
                return false;
            }
        }
        // Task list: the marker with a box behind it — the new one always unchecked.
        if (MarkdownCheckbox task; FindMarkdownCheckbox(content, task)) {
            newMarker.append("[ ] ");
            markerEnd = task.textStart;
        }

        // Indent + marker is ASCII-only, so byte offset == codepoint offset and
        // we can compare directly against the codepoint-based cursor column.
        if (cursorPosition.columnIndex < static_cast<int>(markerEnd)) return false;

        // Empty list item = nothing but whitespace after the marker. Pressing
        // Enter on one exits the list rather than continuing it.
        bool emptyItem = true;
        for (size_t i = markerEnd; i < content.size(); ++i) {
            if (content[i] != ' ' && content[i] != '\t') { emptyItem = false; break; }
        }

        if (emptyItem) {
            SaveState();
            const bool wasTerminal = LineHasNewline(lineIdx);
            lines[lineIdx] = wasTerminal ? std::string("\n") : std::string();
            InvalidateLineLayout(lineIdx);
            ReshardSegment(lineIdx);
            SetCursorPosition({lineIdx, 0});
            RebuildText();
            return true;
        }

        // Continuation: split current line and seed the new line with indent + marker.
        // InsertText handles the embedded \n, pushes a single undo entry, and lands
        // the cursor at the end of the inserted prefix.
        InsertText("\n" + indent + newMarker);
        return true;
    }

    void UltraCanvasTextArea::ApplyMarkdownLinePrefix(const std::string& prefix) {
        if (isReadOnly || prefix.empty() || lines.empty()) return;

        int startLine, endLine;
        if (HasSelection()) {
            LineColumnIndex a = selectionStart, b = selectionEnd;
            if (a.lineIndex > b.lineIndex ||
                (a.lineIndex == b.lineIndex && a.columnIndex > b.columnIndex)) std::swap(a, b);
            startLine = a.lineIndex;
            endLine   = b.lineIndex;
            // Selection ending exactly at column 0 of a later line means the user
            // didn't include any content on that line — don't prefix it.
            if (b.columnIndex == 0 && endLine > startLine) {
                endLine--;
            }
        } else {
            startLine = endLine = std::max(0, cursorPosition.lineIndex);
        }

        startLine = std::max(0, startLine);
        endLine   = std::min(endLine, static_cast<int>(lines.size()) - 1);
        if (startLine > endLine) return;

        SaveState(TextEditKind::Edit, prefix);

        // Prefixes used by the markdown toolbar are ASCII ("- ", "1. ", "> ", "# "
        // and friends), so byte length equals codepoint length.
        const int prefixCp = static_cast<int>(prefix.size());

        // Iterate by raw shard index. For typical user prose every shard is a
        // logical line, so each gets its own prefix. Tracks resharding so that a
        // long line that splits during the loop doesn't make us skip the new tail.
        for (int i = startLine; i <= endLine && i < static_cast<int>(lines.size()); ) {
            bool wasTerminal = LineHasNewline(i);
            std::string content = GetLineContent(i);
            lines[i] = prefix + content;
            if (wasTerminal) lines[i].append("\n");
            InvalidateLineLayout(i);
            int added = ReshardSegment(i);
            endLine += added;
            i += 1 + added;
        }

        auto adjust = [&](LineColumnIndex& lc) {
            if (lc.lineIndex >= startLine && lc.lineIndex <= endLine) {
                lc.columnIndex += prefixCp;
            }
        };
        adjust(selectionStart);
        adjust(selectionEnd);
        adjust(cursorPosition);

        RebuildText();
        RequestRedraw();
    }

    std::vector<int> UltraCanvasTextArea::SelectedLogicalLines() const {
        std::vector<int> starts;
        if (lines.empty()) return starts;
        const int count = static_cast<int>(lines.size());

        int first = std::clamp(cursorPosition.lineIndex, 0, count - 1);
        int last = first;
        int lastColumn = -1;   // where a selection ends on `last`
        if (HasSelection()) {
            LineColumnIndex a = selectionStart, b = selectionEnd;
            if (b.lineIndex < a.lineIndex ||
                (b.lineIndex == a.lineIndex && b.columnIndex < a.columnIndex)) std::swap(a, b);
            first = std::clamp(a.lineIndex, 0, count - 1);
            last = std::clamp(b.lineIndex, 0, count - 1);
            lastColumn = b.columnIndex;
        }
        // A long line is stored in pieces; its markers are on the first one.
        while (first > 0 && !LineHasNewline(first - 1)) --first;
        for (int i = first; i <= last; ++i) {
            if (i == first || LineHasNewline(i - 1)) starts.push_back(i);
        }
        // A selection that ends before the last line's text has none of it: a
        // drag down to the start of the next line means the lines above. The
        // start of a rendered line is behind its marker.
        if (starts.size() > 1 && starts.back() == last) {
            const std::string text = GetLineContent(last);
            const int textStart = static_cast<int>(ParseMarkdownLine(text).textStart);
            const bool hasText = textStart < static_cast<int>(text.size());
            if (lastColumn <= (hasText ? textStart : 0)) starts.pop_back();
        }
        return starts;
    }

    bool UltraCanvasTextArea::HasMarkdownLineFormat(MarkdownLineFormat format) const {
        // Asked at every step of a selection, so it ends at the first line
        // that is something else.
        bool any = false;
        for (int i : SelectedLogicalLines()) {
            const std::string text = GetLineContent(i);
            if (MarkdownLineHasFormat(text, format)) any = true;
            else if (!IsBlankMarkdownLine(text)) return false;
        }
        return any;
    }

    void UltraCanvasTextArea::ToggleMarkdownLineFormat(MarkdownLineFormat format, const std::string& sampleText) {
        if (isReadOnly) return;
        const std::vector<int> touched = SelectedLogicalLines();
        if (touched.empty()) return;

        std::vector<std::string> before;
        for (int i : touched) before.push_back(GetLineContent(i));

        // The list the lines go on with: the list items right above, in the
        // same quote.
        std::vector<std::string> above;
        const size_t quoteEnd = ParseMarkdownLine(before.front()).quoteEnd;
        for (int i = touched.front() - 1; i >= 0; --i) {
            if (i > 0 && !LineHasNewline(i - 1)) continue;   // a long line's later piece
            const std::string text = GetLineContent(i);
            const MarkdownLineParts parts = ParseMarkdownLine(text);
            if (parts.quoteEnd != quoteEnd || parts.marker == MarkdownMarker::NoMarker ||
                parts.marker == MarkdownMarker::Heading) break;
            above.push_back(text);
        }
        std::reverse(above.begin(), above.end());

        std::vector<MarkdownToggledLine> after = ToggleMarkdownLines(before, format, above);

        // Only a line with nothing on it gets the sample, and a sample nobody
        // typed over goes with its marker.
        bool selectSample = false;
        if (touched.size() == 1 && !sampleText.empty()) {
            const bool wasOn = MarkdownLinesHaveFormat(before, format);
            if (wasOn) {
                if (HasSelection() && GetSelectedText() == sampleText &&
                    before.front().substr(ParseMarkdownLine(before.front()).textStart) == sampleText) {
                    after.front().line.resize(after.front().newTextStart);
                }
            } else if (!HasSelection() && IsBlankMarkdownLine(before.front())) {
                after.front().line += sampleText;
                selectSample = true;
            }
        }

        bool changes = false;
        for (size_t k = 0; k < before.size(); ++k) changes = changes || after[k].line != before[k];
        if (!changes) return;

        SaveState(TextEditKind::Edit);

        // The caret and the selection stay on the text they were on; in or
        // before a marker they go to where the text starts.
        auto moved = [&](LineColumnIndex position) {
            if (!position.IsValid()) return position;
            const auto found = std::find(touched.begin(), touched.end(), position.lineIndex);
            if (found == touched.end()) return position;
            const MarkdownToggledLine& line = after[found - touched.begin()];
            const int behindMarker = std::max(0, position.columnIndex - static_cast<int>(line.oldTextStart));
            position.columnIndex = static_cast<int>(line.newTextStart) + behindMarker;
            return position;
        };
        LineColumnIndex caret = moved(cursorPosition);
        LineColumnIndex start = moved(selectionStart), end = moved(selectionEnd);

        for (size_t k = 0; k < touched.size(); ++k) {
            const int i = touched[k];
            const bool newline = LineHasNewline(i);
            lines[i] = std::move(after[k].line);
            if (newline) lines[i].append("\n");
            InvalidateLineLayout(i);
        }

        if (selectSample) {
            const int line = touched.front();
            const int textStart = static_cast<int>(after.front().newTextStart);
            start = {line, textStart};
            end = caret = {line, textStart + utf8_length(sampleText)};
        }

        FinishLineEdits(touched, caret, start, end);
    }

    void UltraCanvasTextArea::FinishLineEdits(const std::vector<int>& changed, LineColumnIndex caret,
                                              LineColumnIndex start, LineColumnIndex end) {
        // A line that became too long for one piece is split, which moves
        // every line below it down.
        auto place = [&](LineColumnIndex position) {
            if (!position.IsValid()) return position;
            position.columnIndex = std::min(position.columnIndex, GetLineVisibleLength(position.lineIndex));
            return position;
        };
        caret = place(caret);
        start = place(start);
        end = place(end);
        for (size_t k = changed.size(); k-- > 0;) {
            const int i = changed[k];
            const int added = ReshardSegment(i);
            if (added == 0) continue;
            for (LineColumnIndex* position : {&caret, &start, &end}) {
                if (!position->IsValid()) continue;
                if (position->lineIndex > i) {
                    position->lineIndex += added;
                } else if (position->lineIndex == i) {
                    while (position->lineIndex < i + added &&
                           position->columnIndex > GetLineVisibleLength(position->lineIndex)) {
                        position->columnIndex -= GetLineVisibleLength(position->lineIndex);
                        ++position->lineIndex;
                    }
                }
            }
        }

        cursorPosition = caret;
        selectionStart = start;
        selectionEnd = end;
        if (!HasSelection()) selectionStart = selectionEnd = LineColumnIndex::INVALID;
        isCursorMoved = true;
        RebuildText();
        if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
    }

    std::vector<UltraCanvasTextArea::LineRange> UltraCanvasTextArea::SelectedLineRanges() const {
        std::vector<LineRange> ranges;
        if (lines.empty()) return ranges;
        const int last = static_cast<int>(lines.size()) - 1;
        auto byteAt = [&](const LineColumnIndex& position) {
            const std::string text = GetLineContent(position.lineIndex);
            return utf8_cp_to_byte(text, std::clamp(position.columnIndex, 0, utf8_length(text)));
        };
        LineColumnIndex a = cursorPosition, b = cursorPosition;
        if (HasSelection()) {
            a = selectionStart;
            b = selectionEnd;
            if (b.lineIndex < a.lineIndex ||
                (b.lineIndex == a.lineIndex && b.columnIndex < a.columnIndex)) std::swap(a, b);
        }
        a.lineIndex = std::clamp(a.lineIndex, 0, last);
        b.lineIndex = std::clamp(b.lineIndex, 0, last);
        for (int i = a.lineIndex; i <= b.lineIndex; ++i) {
            ranges.push_back({i, i == a.lineIndex ? byteAt(a) : 0,
                              i == b.lineIndex ? byteAt(b) : GetLineContentView(i).size()});
        }
        return ranges;
    }

    bool UltraCanvasTextArea::HasMarkdownInlineFormat(MarkdownInlineFormat format) const {
        // Asked at every step of a selection, so it ends at the first line
        // that is not in the format.
        bool any = false;
        for (const LineRange& range : SelectedLineRanges()) {
            const std::string text = GetLineContent(range.line);
            if (range.start == range.end && HasSelection()) continue;
            if (MarkdownInlineHasFormat(text, range.start, range.end, format)) any = true;
            else if (MarkdownInlineHasText(text, range.start, range.end)) return false;
        }
        return any;
    }

    void UltraCanvasTextArea::ToggleMarkdownInlineFormat(MarkdownInlineFormat format, const std::string& sampleText) {
        if (isReadOnly) return;
        const bool selected = HasSelection();
        const bool on = !HasMarkdownInlineFormat(format);
        const bool wasSample = selected && !on && !sampleText.empty() && GetSelectedText() == sampleText;

        std::vector<int> changed;
        std::vector<MarkdownInlineEdit> edits;
        bool changes = false;
        for (const LineRange& range : SelectedLineRanges()) {
            const std::string text = GetLineContent(range.line);
            MarkdownInlineEdit edit;
            if (!selected) {
                edit = ToggleMarkdownInlineFormatAt(text, range.start, format, sampleText);
            } else if (!MarkdownInlineHasText(text, range.start, range.end)) {
                continue;
            } else if (on && MarkdownInlineHasFormat(text, range.start, range.end, format)) {
                edit = {text, range.start, range.end};
            } else {
                edit = SetMarkdownInlineFormat(text, range.start, range.end, format, on);
            }
            // A sample nobody typed over goes with its format.
            if (wasSample && edit.line.compare(edit.start, std::string::npos, sampleText) == 0 &&
                edit.start == ParseMarkdownLine(edit.line).textStart) {
                edit.line.resize(edit.start);
                edit.end = edit.start;
            }
            changes = changes || edit.line != text;
            changed.push_back(range.line);
            edits.push_back(std::move(edit));
        }
        if (!changes) return;

        SaveState(TextEditKind::Edit);
        LineColumnIndex start = {changed.front(), utf8_byte_to_cp(edits.front().line, edits.front().start)};
        LineColumnIndex end = {changed.back(), utf8_byte_to_cp(edits.back().line, edits.back().end)};
        // Selected upwards, it stays so.
        if (selected && (selectionEnd.lineIndex < selectionStart.lineIndex ||
                         (selectionEnd.lineIndex == selectionStart.lineIndex &&
                          selectionEnd.columnIndex < selectionStart.columnIndex))) std::swap(start, end);
        for (size_t k = 0; k < changed.size(); ++k) {
            const bool newline = LineHasNewline(changed[k]);
            lines[changed[k]] = std::move(edits[k].line);
            if (newline) lines[changed[k]].append("\n");
            InvalidateLineLayout(changed[k]);
        }
        FinishLineEdits(changed, end, start, end);
    }

    void UltraCanvasTextArea::ToggleMarkdownCodeBlock(const std::string& sampleText) {
        if (isReadOnly) return;
        const std::vector<int> touched = SelectedLogicalLines();
        if (touched.empty()) return;
        const int count = static_cast<int>(lines.size());
        const int first = touched.front();
        auto lastPiece = [&](int i) {
            while (i + 1 < count && !LineHasNewline(i)) ++i;
            return i;
        };
        const int last = lastPiece(touched.back());

        // The blocks the lines are in: the lines of their fences, as the view
        // pairs them.
        std::vector<int> fences;
        bool onlySample = false;
        int open = -1;
        for (int i = 0; i < count; i = lastPiece(i) + 1) {
            const std::string text = TrimWhitespace(GetLineContent(i));
            if (text.compare(0, 3, "```") != 0 && text.compare(0, 3, "~~~") != 0) {
                if (i > last && open < 0) break;
                continue;
            }
            if (open < 0) {
                if (i > last) break;
                open = i;
                continue;
            }
            if (i >= first) {
                fences.push_back(open);
                fences.push_back(i);
                onlySample = i == open + 2 && GetLineContent(open + 1) == sampleText;
            }
            open = -1;
        }
        if (open >= 0 && open <= last) fences.push_back(open);   // never closed

        EditStep step(*this, TextEditKind::Edit);
        SaveState(TextEditKind::Edit);
        const bool selected = HasSelection();
        const bool wasSample = onlySample && fences.size() == 2 && selected && !sampleText.empty() &&
                               GetSelectedText() == sampleText;
        const bool blank = !selected && IsBlankMarkdownLine(GetLineContent(first)) && fences.empty();
        int caret = GetPositionFromLineColumn(cursorPosition.lineIndex, cursorPosition.columnIndex);
        int start = selected ? GetPositionFromLineColumn(selectionStart.lineIndex, selectionStart.columnIndex) : caret;
        int end = selected ? GetPositionFromLineColumn(selectionEnd.lineIndex, selectionEnd.columnIndex) : caret;
        // `length` characters more, or fewer, from `at` on.
        auto shift = [&](int at, int length) {
            for (int* position : {&caret, &start, &end}) {
                if (*position >= at) *position = std::max(at, *position + length);
            }
        };
        ClearSelection();

        if (!fences.empty()) {
            for (size_t k = fences.size(); k-- > 0;) {
                const int i = fences[k];
                LineColumnIndex from = {i, 0}, to = {i + 1, 0};
                if (!LineHasNewline(i)) {   // the last line goes with the break before it
                    from = {i - 1, GetLineVisibleLength(i - 1)};
                    to = {i, GetLineVisibleLength(i)};
                }
                const int at = GetPositionFromLineColumn(from.lineIndex, from.columnIndex);
                const int length = GetPositionFromLineColumn(to.lineIndex, to.columnIndex) - at;
                SetSelection(from, to);
                DeleteSelection();
                shift(at, -length);
            }
            if (wasSample) {
                SetSelection(start, end);
                DeleteSelection();
                caret = start = end = std::min(start, end);
            }
        } else if (blank) {
            SetCursorPosition({first, GetLineVisibleLength(first)});
            const int at = GetPositionFromLineColumn(first, GetLineVisibleLength(first));
            InsertText("```\n" + sampleText + "\n```");
            start = at + 4;
            caret = end = start + utf8_length(sampleText);
        } else {
            SetCursorPosition({last, GetLineVisibleLength(last)});
            InsertText("\n```");
            SetCursorPosition({first, 0});
            const int at = GetPositionFromLineColumn(first, 0);
            InsertText("```\n");
            shift(at, 4);
        }

        auto placeAt = [&](int position) {
            const auto [line, column] = GetLineColumnFromPosition(position);
            return LineColumnIndex{line, column};
        };
        if (start != end) SetSelection(placeAt(start), placeAt(end));
        else ClearSelection();
        SetCursorPosition(placeAt(caret));
        if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
    }

    void UltraCanvasTextArea::InsertTextAroundSelection(const std::string& before, const std::string& after,
                                                        const std::string& sampleText, bool wordAtCaret) {
        if (isReadOnly) return;
        EditStep step(*this, TextEditKind::Edit);
        SaveState(TextEditKind::Edit);
        if (!HasSelection() && cursorPosition.IsValid()) {
            const int line = cursorPosition.lineIndex;
            const std::string text = GetLineContent(line);
            const size_t caret = utf8_cp_to_byte(text, std::clamp(cursorPosition.columnIndex, 0, utf8_length(text)));
            size_t from = 0, to = 0;
            if (FindMarkdownWord(text, caret, from, to)) {
                if (wordAtCaret) {
                    SetSelection(LineColumnIndex{line, utf8_byte_to_cp(text, from)},
                                 LineColumnIndex{line, utf8_byte_to_cp(text, to)});
                } else if (from < caret && caret < to) {
                    cursorPosition.columnIndex = utf8_byte_to_cp(text, to);   // no word is cut in two
                }
            }
        }
        const std::string inside = HasSelection() ? GetSelectedText() : sampleText;
        LineColumnIndex at = cursorPosition;
        if (HasSelection()) {
            at = selectionStart;
            if (selectionEnd.lineIndex < at.lineIndex ||
                (selectionEnd.lineIndex == at.lineIndex && selectionEnd.columnIndex < at.columnIndex)) at = selectionEnd;
        }
        // Counted from the start of the text: `before` may have several lines.
        const int start = GetPositionFromLineColumn(at.lineIndex, at.columnIndex) + utf8_length(before);
        const int end = start + utf8_length(inside);
        InsertText(before + inside + after);
        const auto [startLine, startColumn] = GetLineColumnFromPosition(start);
        const auto [endLine, endColumn] = GetLineColumnFromPosition(end);
        if (start != end) SetSelection(LineColumnIndex{startLine, startColumn}, LineColumnIndex{endLine, endColumn});
        SetCursorPosition({endLine, endColumn});
        if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
    }

    void UltraCanvasTextArea::SetIndentedCodeLanguage(const std::string& language) {
        if (indentedCodeLanguage == language) return;
        indentedCodeLanguage = language;
        InvalidateAllLineLayouts();
    }

    // An indented block's language, most reliable first: a clear guess from
    // its text; the language the nearest code fence above names, where the
    // author said what the document's code is; a guess on a lower bar (the
    // text is code, so a short snippet need not pile up the points prose
    // would); else none - plain.
    std::string UltraCanvasTextArea::GuessIndentedCodeLanguage(const std::string& blockText, int lineIndex) {
        auto usable = [](const std::string& language) {
            return !language.empty() && language != "Markdown";
        };
        const std::string clear = DetectLanguageFromContent(blockText);
        if (usable(clear)) return clear;

        // The fences above are laid out already (layouts are built top down).
        static SyntaxTokenizer probe;   // only to ask whether a tag names a language
        for (int k = std::min(lineIndex, (int)lineLayouts.size()) - 1; k >= 0; --k) {
            auto* fence = dynamic_cast<CodeLayout*>(lineLayouts[k].get());
            if (!fence || fence->layoutType != LineLayoutType::CodeblockStart ||
                fence->codeblockLanguage.empty()) {
                continue;
            }
            if (probe.SetLanguageByTag(fence->codeblockLanguage)) return fence->codeblockLanguage;
            break;   // the nearest fence names no language we know: no context
        }

        const std::string likely = DetectLanguageFromContent(blockText, LanguageDetectOptions{1, 1});
        return usable(likely) ? likely : std::string();
    }

    void UltraCanvasTextArea::HighlightCodeBlockLine(CodeLayout* cl, const std::string& text,
                                                     const std::string& language, int lineIndex) {
        // Nothing to colour, and no state handed on: the next line of the
        // block starts as it would after a line with nothing open.
        if (language.empty() || !cl->layout) return;
        if (!codeBlockTokenizer) {
            codeBlockTokenizer = std::make_unique<SyntaxTokenizer>();
        }
        if (codeBlockTokenizerLang != language) {
            // A tokenizer name as DetectLanguageFromContent gives it ("Common
            // Lisp"), else a fence tag ("cpp", "{.rust}"). Unknown clears the
            // language, so the block shows plain - not in the previous one's.
            if (!codeBlockTokenizer->SetLanguage(language)) {
                codeBlockTokenizer->SetLanguageByTag(language);
            }
            codeBlockTokenizerLang = language;
        }
        SyntaxLineState state = SyntaxStateBefore(lineIndex);
        cl->syntaxEntry = state;
        cl->syntaxTracked = true;
        auto tokens = codeBlockTokenizer->TokenizeLine(text, state);
        cl->syntaxExit = state;
        int currentByte = 0;
        for (const auto& token : tokens) {
            int startByte = currentByte;
            int endByte = currentByte + static_cast<int>(token.text.size());
            const TokenStyle& ts = GetStyleForTokenType(token.type);
            auto fg = TextAttributeFactory::CreateForeground(ts.color);
            fg->SetRange(startByte, endByte);
            cl->layout->InsertAttribute(std::move(fg));
            if (ts.bold) {
                auto a = TextAttributeFactory::CreateFontWeight(FontWeight::Bold);
                a->SetRange(startByte, endByte);
                cl->layout->InsertAttribute(std::move(a));
            }
            if (ts.italic) {
                auto a = TextAttributeFactory::CreateFontStyle(FontSlant::Italic);
                a->SetRange(startByte, endByte);
                cl->layout->InsertAttribute(std::move(a));
            }
            currentByte = endByte;
        }
    }

} // namespace UltraCanvas
