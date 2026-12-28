// Tests/EPSLimitsTest.cpp
// What a PostScript program may make the EPS reader do: an .eps is a program
// from somebody else, and each of these small ones used to take all the
// memory there is, overflow the stack, or read memory that was not its own.
// Every program has to end, with the warning named here or with none.
//
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "../UltraCanvas/Plugins/Vector/EPS/UltraCanvasEPSPlugin.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

using namespace UltraCanvas;

namespace {

int failures = 0;

struct Case {
    const char* what;
    std::string program;
    const char* warning;     // part of the one warning, or "" for none
    size_t visited = 0;      // how often the program ran `visited`, an
                             // operator nobody knows, which is counted
    bool draw = false;       // drawn as well, not only loaded
};

void Run(const Case& c, IRenderContext* ctx) {
    const std::string source = "%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 0 0 100 100\n" + c.program + "\n";
    const auto start = std::chrono::steady_clock::now();
    EPSDocument doc;
    std::string problem;
    if (!doc.LoadFromMemory(reinterpret_cast<const uint8_t*>(source.data()), source.size())) {
        problem = "does not load";
    } else {
        const auto& diag = doc.GetDiagnostics();
        const std::string first = diag.warnings.empty() ? "" : diag.warnings.front();
        const std::string wanted = c.warning;
        if (wanted.empty() ? !first.empty() : first.find(wanted) == std::string::npos) {
            problem = "warning \"" + first + "\", expected \"" + wanted + "\"";
        }
        auto it = diag.unknownOperators.find("visited");
        const size_t visited = it == diag.unknownOperators.end() ? 0 : it->second;
        if (visited != c.visited) {
            problem += " ran `visited` " + std::to_string(visited) + " times, expected " +
                       std::to_string(c.visited);
        }
        if (c.draw && ctx) doc.Render(ctx, 1.0f);
    }
    if (!problem.empty()) ++failures;
    const auto took = std::chrono::steady_clock::now() - start;
    std::printf("%s %5lld ms  %s%s%s\n", problem.empty() ? "  ok:" : "FAIL:",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(took).count()), c.what,
                problem.empty() ? "" : " - ", problem.c_str());
}

} // namespace

int main() {
    const Case cases[] = {
        // ----- memory -----
        {"gsave in a loop, the path growing",
         "0 0 moveto { 1 1 lineto gsave } loop", "VMerror"},
        {"gsave in a loop, no path", "{ gsave } loop", "limitcheck: gsave"},
        {"a path without end", "0 0 moveto { 0 0 1 0 360 arc } loop", "VMerror"},
        {"dictionaries begun and never ended", "1 dict { dup begin } loop", "dictstackoverflow"},
        {"long strings kept",
         "/a 60000 array def 0 1 59999 { a exch 16000000 string put } for", "VMerror"},
        {"long arrays kept",
         "/a 1000 array def 0 1 999 { a exch 1000000 array put } for", "VMerror"},
        {"a long name copied", "16000000 string cvn 1000 { dup } repeat", "VMerror"},
        {"strings lengthened by cvs",
         "/s 16000000 string def /a 60000 array def 0 1 59999 { a exch s 0 string cvs put } for",
         "VMerror"},
        {"arrays that hold themselves, dropped",
         "{ 1000 array dup 0 2 index put pop } loop", "VMerror"},
        {"the same again: the last one left nothing behind",
         "{ 1000 array dup 0 2 index put pop } loop", "VMerror"},
        {"saved states drawn into", "0 0 moveto 9 9 lineto { gsave 0 0 9 9 rectclip } loop",
         "limitcheck: gsave", 0, true},

        // ----- the stack -----
        {"procedures in procedures, 60000 deep", std::string(60000, '{'), "nested too deep"},
        {"arrays in arrays, a million deep", "[] 1000000 { [ exch ] } repeat pop visited", "", 1},
        {"a procedure that holds itself, bound",
         "/p { 1 2 } def /p load dup 0 1 index put bind pop visited", "", 1},
        {"two names for each other", "/a /b cvx def /b /a cvx def a", "execstackoverflow"},
        {"stray closing parentheses", std::string(60000, ')') + " visited", "", 1},

        // ----- what changes while it is being read -----
        {"a procedure made longer while it runs",
         "/q 50 array def q 10 /visited cvx put /p { q /p load copy pop } def p", "", 1},
        {"an array made longer by its own forall",
         "/a 3 array def /b 50 array def a { pop visited b a copy pop } forall", "", 50},
        {"a string made longer by its own forall",
         "/s 3 string def /t 50 string def s { pop visited t s copy pop } forall", "", 50},
        {"entries undefined by their own forall",
         "/d 3 dict def d /x 1 put d /y 2 put d /z 3 put d { pop visited d exch undef } forall", "", 3},

        // ----- images -----
        {"a color image of no components", "1 1 8 [1 0 0 1 0 0] true 0 colorimage",
         "rangecheck: colorimage"},
        {"an image of no bits, drawn", "2000 20 0 [2000 0 0 20 0 0] {(a)} image",
         "unusable dimensions", 0, true},

        // ----- work -----
        {"a hundred thousand operands rolled in a loop",
         "99999 { 1 } repeat { 99999 1 roll } loop", "execution budget"},
        {"a failing procedure stopped in a loop",
         "{ { 4000000 array } stopped pop } loop", "execution budget"},

        // ----- and an ordinary one -----
        {"a dictionary under its own name, as prologs have it",
         "/d 5 dict def d begin /self d def /box { gsave translate 0 0 9 9 rectfill grestore } bind def "
         "10 10 box end d /self get /box known { visited } if", "", 1, true},
    };

    auto ctx = CreateRenderContext(Size2Di(100, 100), nullptr);
    if (!ctx) std::printf("  no offscreen context: loaded only\n");
    for (const Case& c : cases) Run(c, ctx.get());
    std::printf("%d failure(s)\n", failures);
    return failures;
}
