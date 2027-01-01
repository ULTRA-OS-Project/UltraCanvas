// Tests/ArtCreatorScriptTest.cpp
// UltraScript in ArtCreator, on its real window: what a script draws and
// changes, one undo step for all of it, nothing left of one that fails,
// which commands of the menus it may run, and the Script menu's editor.
//
// Built from the application's own sources. The settings folder is the
// test's own (XDG_CONFIG_HOME in a temporary folder).
// Runs headless under Xvfb; skips when there is no display.
// Version: 1.3.0 - and as tall as its font's line, so centerY puts it in the middle
// Version: 1.2.0 - a text is as wide as it is drawn, and centred so
// Version: 1.1.0 - Record Script (ArtCreatorScriptRecorderTest.cpp)
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "ArtCreatorScript.h"
#include "ArtCreatorSettings.h"
#include "ArtCreatorWindow.h"
#include "DisplayRequired.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasScriptWindow.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <system_error>
#if !defined(_WIN32)
#include <unistd.h>
#endif

using namespace UltraCanvas;

static int failures = 0;

// Also ArtCreatorScriptRecorderTest.cpp's, which is part of this test.
void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::cerr << (ok ? "  ok: " : "FAIL: ") << what << std::endl;
}
void TestRecorder(UltraCanvasApplication& app);

namespace {

int Skip(const char* reason) {
    if (DisplayTest::DisplayRequired()) {
        std::cerr << "FAIL: a display was required, and " << reason << std::endl;
        return 1;
    }
    std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;
    return 0;
}

struct Bench {
    UltraCanvasApplication& app;
    std::shared_ptr<ArtCreatorWindow> editor;
    std::shared_ptr<UltraCanvasWindowBase> window;
    std::string lines;
    UltraScriptSyntax syntax = UltraScriptSyntax::Modern;
    int untranslated = 0;

    UltraScriptResult Run(const std::string& script) {
        lines.clear();
        // Every script of this test in another syntax, one after the other
        // in ctest: what it does and says has to stay.
        if (syntax != UltraScriptSyntax::Modern && UltraScriptParser::SyntaxOf(script) == UltraScriptSyntax::Modern) {
            const auto w = ArtCreatorScriptHost::Translate(script, UltraScriptSyntax::Modern, syntax);
            if (w.success && std::getenv("ULTRASCRIPT_SHOW")) std::cerr << "=====\n" << w.text;
            if (w.success) return editor->RunScript(w.text, [this](const std::string& line) { lines += line + "\n"; });
            ++untranslated;
            std::cerr << "  not in " << UltraScriptSyntaxName(syntax) << ": " << script << "   " << w.errorMessage << std::endl;
        }
        return editor->RunScript(script, [this](const std::string& line) { lines += line + "\n"; });
    }
    // The script's value is this text.
    void Is(const std::string& script, const std::string& expected) {
        const auto r = Run(script);
        Check(r.success && r.valueText == expected, script + "  ->  " + expected + (r.success ? (r.valueText == expected ? "" : "   but " + r.valueText) : "   but " + r.ErrorText()));
    }
    // It fails, and says this.
    void Fails(const std::string& script, const std::string& says) {
        const auto r = Run(script);
        Check(!r.success && r.errorMessage.find(says) != std::string::npos, script + "  fails: " + says + (r.success ? "   but it ran" : "   (" + r.ErrorText() + ")"));
    }

    // An entry of the menu bar by its command.
    MenuItemData* Entry(const std::string& commandId) const {
        auto* menu = dynamic_cast<UltraCanvasMenu*>(window->FindChildById("ac-menubar"));
        if (!menu) return nullptr;
        const std::function<MenuItemData*(std::vector<MenuItemData>&)> find = [&](std::vector<MenuItemData>& items) -> MenuItemData* {
            for (auto& item : items) {
                if (item.commandId == commandId) return &item;
                if (auto* inside = find(item.subItems)) return inside;
            }
            return nullptr;
        };
        return find(menu->GetItems());
    }
    bool Click(const std::string& commandId) const {
        MenuItemData* e = Entry(commandId);
        if (!e || !e->enabled || !e->onClick) return false;
        const auto act = e->onClick;
        act();
        return true;
    }
    std::string LabelOf(const std::string& commandId) const { auto* e = Entry(commandId); return e ? e->label : std::string("(none)"); }
    bool Unsaved() const { return window->GetWindowTitle().rfind("*", 0) == 0; }
};

std::shared_ptr<UltraCanvasScriptWindow> ScriptWindow(UltraCanvasApplication& app) {
    for (const auto& w : app.GetWindows()) if (auto s = std::dynamic_pointer_cast<UltraCanvasScriptWindow>(w)) return s;
    return nullptr;
}

// What a script of another application does here: the names it finds are those
// of UltraScriptApplications::Visitor, asked for as the message bus would.
struct FromOutside : IUltraScriptTransport {
    struct Connection : IUltraScriptConnection {
        UltraScriptVisit visit;
        std::shared_ptr<UltraScriptProgramObject> program = std::make_shared<UltraScriptProgramObject>("ArtCreator");
        std::unique_ptr<UltraScriptExporter> exporter;
        JSONValue root;
        bool begun = false;
        Connection() {
            visit.from = "Tester";
            visit.names = std::make_shared<UltraScriptEnvironment>();
            UltraScriptApplications::Visitor()(visit);
            program->AddNames(*visit.names);
            exporter = std::make_unique<UltraScriptExporter>(program);
            exporter->onUse = [this](const IUltraScriptable& object, const std::string& member) {
                if (begun || (&object == program.get() && !program->IsOfTheApplication(member))) return std::string();
                const std::string refusal = visit.begin();
                begun = refusal.empty();
                return refusal;
            };
            root = exporter->Root();
        }
        const JSONValue& Root() const override { return root; }
        bool Ask(const std::string& verb, const JSONValue& arguments, JSONValue& reply, std::string& error) override {
            return exporter->Answer(verb, arguments, reply, error);
        }
        bool End(bool keep, std::string&) override { if (begun) visit.end(keep); return true; }
    };
    bool IsThisApplication(const std::string&) const override { return false; }
    std::string Find(const std::string& name) const override { return name == "ArtCreator" ? name : std::string(); }
    std::shared_ptr<IUltraScriptConnection> Connect(const std::string&, std::string&) override { return std::make_shared<Connection>(); }
    void Prepare(const std::vector<std::string>&, Progress, Done done) override { done(std::string()); }
    std::vector<UltraScriptPermission> Permissions() const override { return allowed; }
    bool Revoke(const UltraScriptPermission& p) override {
        return std::erase_if(allowed, [&](const auto& a) { return a.caller == p.caller && a.target == p.target; }) > 0;
    }
    std::vector<UltraScriptPermission> allowed;
};

UltraScriptResult RunOutside(const std::string& script, UltraScriptSyntax syntax = UltraScriptSyntax::Modern) {
    UltraScriptEnvironment names;
    UltraScriptApplications others("Tester");
    others.AddTo(names);
    UltraScriptResult result = UltraScriptExecutor(names).Execute(script, syntax);
    others.End(result);
    return result;
}

void TestFromOutside(Bench& b) {
    std::cerr << "\n-- from another application --" << std::endl;
    const auto outside = std::make_shared<FromOutside>();
    UltraScriptApplications::SetTransport(outside);
    ArtCreatorScriptHost::ServeOthers();
    b.Is("app.run(\"page.new\"); document.shapes.length", "0");
    const auto is = [](const std::string& script, const std::string& wanted, UltraScriptSyntax syntax = UltraScriptSyntax::Modern) {
        const UltraScriptResult r = RunOutside(script, syntax);
        Check(r.success && r.valueText == wanted, script + " -> " + wanted + (r.success ? r.valueText == wanted ? "" : " (it gave " + r.valueText + ")" : " (" + r.ErrorText() + ")"));
    };
    is("const art = application(\"ArtCreator\"); const d = art.document; const c = d.circle(100, 100, 20); c.fill = \"red\"; c.name = \"sun\"; for (let i = 0; i < 3; i++) d.rectangle(art.mm(i), 0, 5, 5); d.shapes.length + \" \" + d.shape(\"sun\").fill", "4 #FF0000");
    b.Is("document.shape(\"sun\").width", "40");
    Check(b.LabelOf("edit.undo") == "Undo Run Script" && b.Click("edit.undo"), "one undo step");
    b.Is("document.shapes.length", "0");
    Check(b.Click("edit.redo"), "and Redo");
    {
        const UltraScriptResult r = RunOutside("const d = application(\"ArtCreator\").document; d.shape(\"sun\").x = 300; d.circle(1, 1, 1); d.shape(\"moon\")");
        Check(!r.success && r.errorMessage.find("There is no shape called moon") != std::string::npos, "it can fail: " + r.ErrorText());
    }
    b.Is("round(document.shape(\"sun\").x) + \" \" + document.shapes.length", "80 4");
    is("application(\"ArtCreator\").run(\"edit.select-all\"); application(\"ArtCreator\").document.selection.length", "4");
    is("tell application \"ArtCreator\"\n  set fill of shape \"sun\" of document to \"blue\"\n  fill of shape \"sun\" of document\nend tell", "#0000FF", UltraScriptSyntax::Natural);
    is("tell application \"ArtCreator\"\n  tell document\n    make circle at 50, 50, 5\n    number of shapes\n  end tell\nend tell", "5", UltraScriptSyntax::Classic);
    {
        const UltraScriptResult r = RunOutside("application(\"ArtCreator\").run(\"file.open\")");
        Check(!r.success && r.errorMessage.find("no access to files") != std::string::npos, "with the limits of a script of its own: " + r.ErrorText());
    }
    // A script here that names itself.
    b.Is("application(\"ArtCreator\").document.shapes.length", "5");
    b.Fails("application(\"Attic\")", "Attic is not running");

    // Script > Script Permissions.
    outside->allowed = { { "ArtCreator", "/opt/ArtCreator", "UltraPaint", "a", "p" }, { "UltraPaint", "", "ArtCreator", "p", "a" } };
    Check(b.Click("script.permissions"), "Script > Script Permissions");
    std::shared_ptr<UltraCanvasScriptPermissionsWindow> list;
    for (const auto& w : b.app.GetWindows()) if (auto p = std::dynamic_pointer_cast<UltraCanvasScriptPermissionsWindow>(w)) list = p;
    Check(list && list->FindChildById("script-permission-text-2") && !list->FindChildById("script-permission-text-3"), "lists them");
    if (list) {
        if (auto* remove = dynamic_cast<UltraCanvasButton*>(list->FindChildById("script-permission-remove-1"))) remove->DoAccessibleAction();
        for (int i = 0; i < 5; ++i) b.app.RunOnce();
        Check(outside->allowed.size() == 1 && outside->allowed[0].from == "UltraPaint" && !list->FindChildById("script-permission-text-2"), "and takes one back");
        list->Close();
    }
    UltraScriptApplications::SetTransport(nullptr);
    UltraScriptApplications::SetVisitor(nullptr);
    for (int i = 0; i < 5; ++i) b.app.RunOnce();
}

} // namespace

int main() {
#if defined(_WIN32)
    std::cerr << "SKIP: whole suite (the settings folder is redirected through XDG_CONFIG_HOME)" << std::endl;
    return 0;
#else
    const char* display = std::getenv("DISPLAY");
    if (!display || !*display) return Skip("there is no DISPLAY");

    std::error_code ec;
    const std::filesystem::path root = std::filesystem::temp_directory_path(ec) / ("ultracanvas-artcreatorscript-test-" + std::to_string(getpid()));
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    setenv("XDG_CONFIG_HOME", root.c_str(), 1);

    UltraCanvasApplication app;
    if (!app.Initialize("ArtCreator")) return Skip("the application did not start");
    auto editor = ArtCreatorWindow::OpenWindow({});
    if (!editor || app.GetWindows().empty()) return Skip("the window did not open");
    app.StartTimer(10, true, [](TimerId) {});   // RunOnce waits for the next event: one is always near
    Bench b{app, editor, app.GetWindows().front(), {}};
    if (const char* wanted = std::getenv("ULTRASCRIPT_TEST_SYNTAX"))
        for (const auto x : { UltraScriptSyntax::Natural, UltraScriptSyntax::Classic }) if (std::string(wanted) == UltraScriptSyntaxName(x)) b.syntax = x;

    std::cerr << "\n-- the drawing --" << std::endl;
    b.Is("document.pageCount + \" \" + document.pageNumber + \" \" + document.shapes.length + \" \" + document.layers.length", "1 1 0 1");
    b.Is("round(document.width) + \" x \" + round(document.height)", "595 x 842");
    b.Is("round(mm(25.4)) + \" \" + round(cm(2.54)) + \" \" + inch(1) + \" \" + px(96)", "72 72 72 72");
    b.Is("app.name + \" \" + (app.version.length > 0)", "ArtCreator true");
    Check(!b.Unsaved(), "a script that only asks leaves the drawing unchanged");
    Check(!b.Click("edit.undo"), "and there is nothing to undo");

    std::cerr << "\n-- one undo step --" << std::endl;
    b.Is("for (let i = 0; i < 5; i++) { const r = document.rectangle(i * 20, 10, 15, 15); r.fill = \"red\"; r.name = \"box\" + i; }\n"
         "document.shape(\"box4\").selected = true;\ndocument.shapes.length", "5");
    Check(b.Unsaved(), "the drawing has unsaved changes");
    Check(b.LabelOf("edit.undo") == "Undo Run Script", "Edit > Undo names the script: " + b.LabelOf("edit.undo"));
    b.Is("document.selection.length + \" \" + document.selection[0].name", "1 box4");
    Check(b.Click("edit.undo"), "Edit > Undo");
    b.Is("document.shapes.length", "0");
    Check(!b.Click("edit.undo"), "one step took all of it back");
    Check(b.Click("edit.redo"), "Edit > Redo");
    b.Is("document.shapes.length + \" \" + document.shape(\"box2\").fill", "5 #FF0000");

    std::cerr << "\n-- a script that fails --" << std::endl;
    b.Is("document.selection = [document.shape(\"box1\"), document.shape(\"box3\")]; document.selection.length", "2");
    b.Fails("document.shape(\"box0\").x = 300;\ndocument.newLayer(\"New\");\ndocument.circle(50, 50, 10);\ndocument.shape(\"box1\").delete();\ndocument.shape(\"nobody\");",
            "There is no shape called nobody");
    b.Is("document.shapes.length + \" \" + document.layers.length + \" \" + document.shape(\"box0\").x + \" \" + document.selection.length", "5 1 0 2");
    Check(b.LabelOf("edit.undo") == "Undo Run Script" && b.Click("edit.undo"), "the script before it is still what Undo takes back");
    b.Is("document.shapes.length", "0");
    Check(b.Click("edit.redo"), "and Redo brings back");
    b.Fails("app.run(\"page.new\"); app.run(\"page.move-up\"); document.circle(10, 10, 5); document.pageNumber = 2; document.shapes[0].delete(); 1 + ;", "");
    b.Fails("app.run(\"page.new\"); app.run(\"page.move-up\"); document.circle(10, 10, 5); document.pageNumber = 2; document.shapes[0].delete(); document.pageNumber = 9;", "There is no page 9");
    b.Is("document.pageCount + \" \" + document.pageNumber + \" \" + document.shapes.length", "1 1 5");
    b.Fails("while (true) document.circle(1, 1, 1);", "at most");
    b.Is("document.shapes.length", "5");

    std::cerr << "\n-- the drawing's undo list --" << std::endl;
    b.Fails("app.run(\"page.delete\")", "cannot delete a page");
    Check(b.Click("page.new"), "a page added with the menu");
    b.Is("document.circle(10, 10, 5); document.pageNumber = 1; document.pageCount + \" \" + document.shapes.length", "2 5");
    b.Fails("app.run(\"page.new\"); document.circle(20, 20, 5); app.run(\"page.move-up\"); document.pageNumber = 9;", "There is no page 9");
    Check(b.LabelOf("edit.undo") == "Undo Run Script" && b.Click("edit.undo"), "a script that failed left nothing to undo: " + b.LabelOf("edit.undo"));
    b.Is("document.pageCount + \" \" + document.pageNumber + \" \" + document.shapes.length", "2 2 0");
    b.Fails("app.run(\"page.new\"); document.circle(20, 20, 5); document.pageNumber = 9;", "There is no page 9");
    Check(b.LabelOf("edit.undo") == "Undo New Page", "what was undone before it still is: " + b.LabelOf("edit.undo"));
    Check(b.Click("edit.redo"), "and can be redone");
    b.Is("document.pageCount + \" \" + document.shapes.length", "2 1");
    b.Is("document.pageNumber = 1; document.circle(30, 30, 5); app.run(\"page.duplicate\"); document.circle(40, 40, 5); app.run(\"page.move-down\"); document.circle(50, 50, 5); "
         "document.pageCount + \" \" + document.pageNumber + \" \" + document.shapes.length", "3 3 8");
    Check(b.LabelOf("edit.undo") == "Undo Run Script" && b.Click("edit.undo"), "a script that changed pages and shapes is one step: " + b.LabelOf("edit.undo"));
    b.Is("document.pageNumber = 1; const first = document.shapes.length; document.pageNumber = 2; document.pageCount + \" \" + first + \" \" + document.shapes.length", "2 5 1");
    Check(b.LabelOf("edit.redo") == "Redo Run Script" && b.Click("edit.redo"), "Redo as well: " + b.LabelOf("edit.redo"));
    b.Is("document.pageNumber = 1; const first = document.shapes.length; document.pageNumber = 3; document.pageCount + \" \" + first + \" \" + document.shapes.length", "3 6 8");
    Check(b.Click("edit.undo") && b.Click("edit.undo") && b.LabelOf("edit.undo") == "Undo New Page" && b.Click("edit.undo"), "and what was done before it can still be undone: " + b.LabelOf("edit.undo"));
    b.Is("document.pageCount + \" \" + document.shapes.length", "1 5");
    // What was done on a page goes with it and comes back with it.
    Check(b.Click("page.new"), "another page");
    b.Is("document.circle(10, 10, 5); document.shapes.length", "1");
    Check(b.Click("edit.undo") && b.Click("edit.undo") && b.Click("edit.redo") && b.LabelOf("edit.redo") == "Redo Run Script" && b.Click("edit.redo"), "a new page and what is on it, undone and redone: " + b.LabelOf("edit.redo"));
    b.Is("document.pageCount + \" \" + document.shapes.length", "2 1");
    Check(b.Click("page.delete") && b.LabelOf("edit.undo") == "Undo Delete Page" && b.Click("edit.undo") && b.LabelOf("edit.undo") == "Undo Run Script" && b.Click("edit.undo"), "a page deleted and brought back: what was done on it can still be undone: " + b.LabelOf("edit.undo"));
    b.Is("document.pageCount + \" \" + document.shapes.length", "2 0");
    Check(b.Click("edit.redo") && b.Click("edit.redo") && b.LabelOf("edit.undo") == "Undo Delete Page" && b.Click("edit.undo") && b.Click("edit.undo"), "and with Redo as well: " + b.LabelOf("edit.undo"));
    Check(b.LabelOf("edit.undo") == "Undo New Page" && b.Click("edit.undo"), "down to the page itself: " + b.LabelOf("edit.undo"));
    b.Is("document.pageCount + \" \" + document.shapes.length", "1 5");

    std::cerr << "\n-- shapes --" << std::endl;
    b.Is("app.run(\"edit.select-all\"); app.run(\"edit.delete\"); document.shapes.length", "0");
    b.Is("const r = document.rectangle(10, 20, 100, 50, 8); [r.kind, r.x, r.y, r.width, r.height, r.centerX, r.centerY, r.cornerRadius].join(\" \")", "rectangle 10 20 100 50 60 45 8");
    b.Is("const r = document.shapes[0]; r.x = 30; r.width = 200; r.height = 10; r.centerY = 100; r.bounds.toString()", "rect(30, 95, 200, 10)");
    b.Is("const r = document.shapes[0]; r.moveTo(0, 0).resize(40, 40).scale(2); [r.x, r.y, r.width, r.height].join(\" \")", "-20 -20 80 80");
    b.Is("const r = document.shapes[0]; r.rotate(30); r.rotate(15); const a = round(r.rotation); r.rotation = 0; [a, round(r.rotation), round(r.width), round(r.x)].join(\" \")", "45 0 80 -20");
    b.Is("const r = document.rectangle(0, 0, 10, 10); r.rotate(90, point(0, 0)); [round(r.x), round(r.y)].join(\" \")", "0 -10");
    b.Is("const r = document.shapes[1]; const c = r.duplicate(5, 5); [c.name == r.name, round(c.x - r.x), document.shapes.length].join(\" \")", "false 5 3");
    b.Is("const r = document.shapes[0]; r.fill = null; r.line = \"#102030\"; r.lineWidth = 3; r.opacity = 0.5; [r.fill, r.fillKind, r.line, r.lineWidth, r.opacity].join(\" \")", "null none #102030 3 0.5");
    b.Is("const r = document.shapes[0]; r.lineWidth = 0; r.line == null", "true");
    b.Is("const r = document.shapes[0]; r.toFront(); const last = document.shapes[document.shapes.length - 1]; const f = last == r; r.toBack(); [f, document.shapes[0] == r].join(\" \")", "true true");
    b.Is("const s = document.shapes[0]; s.name = \"first\"; document.shape(\"first\") == s", "true");
    b.Is("const s = document.shape(\"first\"); s.delete(); const n = document.circle(10, 10, 5); n.name = \"first\"; [document.findShape(\"first\") == n, n.kind].join(\" \")", "true ellipse");
    b.Is("document.findShape(\"nobody\") == null", "true");
    b.Is("const p = document.path(\"M 10 10 L 50 10 L 30 40 Z\"); [p.kind, p.width, p.height].join(\" \")", "path 40 30");
    b.Is("[document.polygon([[0, 0], [10, 0], point(5, 8)]).kind, document.polyline([[0, 0], [10, 10]]).fill, document.line(0, 0, 20, 0).width].join(\" \")", "polygon null 20");
    b.Is("const e = document.rectangle(5, 5, 10, 10).convertToPath(); e.kind", "path");
    b.Is("const t = document.text(\"Hello\", 20, 60, 18); t.bold = true; t.text += \" there\"; t.fontFamily = \"Sans\"; [t.kind, t.text, t.fontSize, t.bold, t.italic, t.fontFamily].join(\"|\")", "text|Hello there|18|true|false|Sans");
    // A text is as wide as it is drawn, not so many letters: its middle can be
    // put somewhere. Which font "Sans" is, and so the width, is the machine's:
    // 259 in Inter, 268.3 in DejaVu Sans, where every letter counted as 0.6 of
    // the size made it 268.8 in all of them.
    b.Is("const narrow = document.text(\"iiiiiiii\", 20, 60, 40); const wide = document.text(\"WWWWWWWW\", 20, 120, 40); const r = narrow.width * 2 < wide.width; narrow.delete(); wide.delete(); r", "true");
    b.Is("const t = document.text(\"Emma and Jonas\", 100, 150, 32); t.fontFamily = \"Sans\"; const w = t.width; t.centerX = 300; const c = document.text(\"Emma and Jonas\", 300, 200, 32); c.fontFamily = \"Sans\"; c.align = \"center\";\n"
         "const r = [round(t.centerX), abs(t.x - c.x) < 0.01, w > 130 && w < 400].join(\" \"); t.delete(); c.delete(); r", "300 true true");
    // And as tall as a line of its font, the same for every word: its middle can
    // be put somewhere, and names side by side keep one baseline.
    b.Is("const t = document.text(\"Emma\", 100, 150, 100); t.fontFamily = \"Sans\"; const u = document.text(\"anna\", 400, 150, 100); u.fontFamily = \"Sans\"; t.centerY = 300; u.centerY = 300;\n"
         "const r = [round(t.centerY), abs(t.y - u.y) < 0.01, abs(t.height - u.height) < 0.01, t.height > 80 && t.height < 200].join(\" \"); t.delete(); u.delete(); r", "300 true true true");
    b.Is("const a = document.rectangle(0, 0, 10, 10); const c = document.rectangle(20, 0, 10, 10); const g = document.group([a, c]); g.fill = \"blue\";\n"
         "const same = g.fill == kids(g)[1].fill; const parts = g.ungroup(); [same, parts.length, parts[0].fill, parts[1].fill].join(\" \");\nfunction kids(group) { return group.shapes; }\n"
         "[same, parts.length, parts[0].fill, parts[1].fill].join(\" \")", "true 2 #0000FF #0000FF");
    std::cerr << "\n-- what is refused --" << std::endl;
    b.Fails("const r = document.shapes[0]; r.delete(); r.x", "is no longer in the drawing");
    b.Fails("document.shapes[0].name = document.shapes[1].name", "already something called");
    b.Fails("document.shapes[0].name = \"two words\"", "no spaces");
    b.Fails("document.rectangle(0, 0, 0, 10)", "wider and higher than 0");
    b.Fails("document.rectangle(0, 0, 1000000000, 10)", "too far off the page");
    b.Fails("document.rectangle(0, 0, 10, 10).scale(100000000)", "too far off the page");
    b.Fails("document.line(0, 0, 20, 0).height = 5", "has no height");
    b.Fails("document.path(\"no path\")", "no path data");
    b.Fails("document.polygon([[0, 0], [1, 1]])", "At least 3 points");
    b.Fails("document.polygon([1, 2, 3])", "The points are a list");
    b.Fails("document.shapes[0].opacity = 2", "0 to 1");
    b.Fails("document.rectangle(0, 0, 5, 5).text = \"x\"", "not a text");
    b.Fails("document.rectangle(0, 0, 5, 5).colour = \"red\"", "colour");
    b.Fails("document.group([])", "nothing to group");
    b.Fails("const a = document.rectangle(0, 0, 5, 5); const g = document.group([a]); document.group([g, a])", "is in a group of the same list");
    b.Fails("document.width = 5", "width");

    std::cerr << "\n-- layers --" << std::endl;
    b.Is("const l = document.newLayer(\"Ink\"); const s = document.rectangle(0, 0, 5, 5); [document.activeLayer.name, s.layer == l, l.shapeCount, l.visible].join(\" \")", "Ink true 1 true");
    b.Is("const l = document.layer(\"Ink\"); l.visible = false; l.locked = true; l.name = \"Pen\"; const s = l.shapes[0]; s.moveToLayer(document.layers[0]); [l.shapeCount, document.layers[1].name, l.locked].join(\" \")", "0 Pen true");
    b.Fails("document.layer(\"Ink\")", "There is no layer called Ink");

    std::cerr << "\n-- the menus' commands --" << std::endl;
    b.Is("app.run(\"edit.select-all\"); app.run(\"edit.delete\"); document.activeLayer = document.layers[0]; document.shapes.length", "0");
    b.Is("const a = document.rectangle(0, 0, 10, 10); const c = document.rectangle(50, 30, 10, 10); document.selection = [a, c]; app.run(\"align.left\"); a.x == c.x", "true");
    b.Is("document.selectAll(); app.run(\"arrange.group\"); [document.shapes.length, document.selection[0].kind, document.selection[0].shapes.length].join(\" \")", "1 group 2");
    b.Is("app.run(\"tool.pen\"); const pen = app.isChecked(\"tool.pen\"); app.run(\"tool.selector\"); [pen, app.isChecked(\"tool.pen\")].join(\" \")", "true false");
    b.Is("document.clearSelection(); [app.isEnabled(\"arrange.group\"), app.isEnabled(\"file.save\")].join(\" \")", "false false");
    b.Fails("document.clearSelection(); app.run(\"arrange.group\")", "nothing is selected");
    b.Fails("app.run(\"arrange.gruop\")", "Did you mean arrange.group?");
    b.Fails("app.run(\"file.save\")", "no access to files");
    b.Fails("app.run(\"file.quit\")", "no access to files");
    b.Fails("app.run(\"edit.undo\")", "one undo step itself");
    b.Fails("app.run(\"script.editor\")", "opens a window");
    b.Fails("app.run(\"page.rename\")", "opens a window");
    {
        // Every command run() takes, one after the other, on a drawing with
        // something selected: none opens a window or leaves the script.
        const size_t windows = app.GetWindows().size();
        const auto r = b.Run("let ran = 0;\nfor (id in app.commands()) {\n  app.run(\"tool.selector\"); document.pageNumber = 1;\n"
                             "  document.rectangle(10, 10, 60, 40); document.rectangle(40, 30, 60, 40); document.selectAll();\n"
                             "  if (app.isEnabled(id)) { app.run(id); ran++; }\n}\nran");
        Check(r.success && r.value.Integer() > 60, "every command run() takes runs: " + (r.success ? r.valueText : r.ErrorText()));
        Check(app.GetWindows().size() == windows, "and none of them opened a window");
    }

    std::cerr << "\n-- pages --" << std::endl;
    b.Is("document.pageNumber = 1; const before = document.pageCount; app.run(\"page.new\"); document.circle(100, 100, 50); [document.pageCount - before, document.pageNumber, document.shapes.length].join(\" \")", "1 2 1");
    b.Fails("const s = document.shapes[0]; document.pageNumber = 1; document.selection = [s]", "on another page");
    b.Is("document.pageNumber", "2");

    TestFromOutside(b);

    std::cerr << "\n-- the script window --" << std::endl;
    Check(b.Click("script.editor"), "Script > Script Editor");
    auto script = ScriptWindow(app);
    Check(script != nullptr, "opens the window");
    if (script) {
        Check(script->GetScript().find("document.circle") != std::string::npos, "with a script to try");
        script->Run();
        Check(script->GetOutput().find("Drew 12 circles") != std::string::npos, "which runs: " + script->GetOutput());
        b.Is("[document.selection[0].kind, document.selection[0].shapes.length].join(\" \")", "group 12");
        script->SetScript("log(\"one\");\nlgo(\"two\");\n");
        script->Run();
        Check(script->GetOutput().find("one\n") == 0 && script->GetOutput().find("Did you mean log?") != std::string::npos, "an error stands under what was written: " + script->GetOutput());
        auto* codeArea = dynamic_cast<UltraCanvasTextArea*>(script->FindChildById("script-code"));
        script->UpdateAndRender();
        for (const char* id : { "script-code", "script-output" }) {
            const auto* area = script->FindChildById(id);
            const Rect2Df at = area ? area->GetBoundsInWindow() : Rect2Df();
            Check(area && at.x == 0 && at.width == static_cast<float>(script->GetWidth()), std::string(id) + " goes from edge to edge of the editor: " + std::to_string(at.x) + ", " + std::to_string(at.width) + " of " + std::to_string(script->GetWidth()));
        }
        // The message of any line in view, wherever its marker is drawn.
        const auto marked = [&]() {
            script->UpdateAndRender();
            for (int y = 0; codeArea && y < codeArea->GetHeight(); y += 4)
                if (const std::string message = codeArea->GetMarkerMessageAt(2, y); !message.empty()) return message;
            return std::string();
        };
        Check(marked().find("lgo") != std::string::npos, "and its line is marked: " + marked());
        if (codeArea) codeArea->InsertText(" ");
        Check(marked().empty(), "until the script is changed");
        script->SetScript("6 * 7");
        script->Run();
        Check(script->GetOutput() == "= 42\n" || script->GetOutput() == "= 42", "a value is shown: " + script->GetOutput());
        b.Click("script.editor");
        Check(ScriptWindow(app) == script, "the menu brings the open one forward");

        // The list of syntaxes.
        const std::string modern = "// The sun\nlet sun = document.circle(100, 100, 30);\nsun.fill = \"gold\";\nsun.toFront();\nlog(sun.width);\n";
        auto* list = dynamic_cast<UltraCanvasDropdown*>(script->FindChildById("script-syntax"));
        const auto saved = [&]() { ArtCreatorSettings s; s.Load(); return s.scriptSyntax; };
        script->SetScript(modern);
        Check(list && list->GetSelectedIndex() == 0 && script->GetSyntax() == UltraScriptSyntax::Modern, "the list says Modern");
        if (list) list->SetSelectedIndex(1);
        Check(script->GetScript() == "-- The sun\nset sun to make circle at 100, 100, 30 in document\nset fill of sun to \"gold\"\nbring sun to front\nlog width of sun\n",
              "Natural chosen, the script is written in it: " + script->GetScript());
        script->Run();
        Check(script->GetOutput().rfind("60", 0) == 0, "and runs: " + script->GetOutput());
        Check(saved() == UltraScriptSyntax::Natural, "the choice is kept");
        script->ChooseSyntax(UltraScriptSyntax::Classic);
        Check(script->GetScript().find("tell sun\n    set fill to \"gold\"\n    bring to front\n") != std::string::npos && list && list->GetSelectedIndex() == 2, "Classic: " + script->GetScript());
        script->ChooseSyntax(UltraScriptSyntax::Modern);
        Check(script->GetScript() == modern, "and back as it was: " + script->GetScript());
        script->SetScript("let a = 1;\nlet b = ;\n");
        script->ChooseSyntax(UltraScriptSyntax::Natural);
        Check(script->GetScript() == "let a = 1;\nlet b = ;\n" && script->GetSyntax() == UltraScriptSyntax::Modern && script->GetOutput().find("Line 2") != std::string::npos && !marked().empty(),
              "one with an error stays, and says why: " + script->GetOutput());
        script->SetScript("set x to 5\nlog x");
        Check(script->GetSyntax() == UltraScriptSyntax::Natural, "one opened is known by its lines");
        script->SetScript("");
        script->ChooseSyntax(UltraScriptSyntax::Classic);
        Check(script->GetScript().empty() && saved() == UltraScriptSyntax::Classic, "an empty editor takes any");
        script->TakeRecorded("const sun = document.shape(\"Sun\");\nsun.x = 5;\nsun.y = 6;\n");
        Check(script->GetScript().find("tell sun\n    set x to 5\n") != std::string::npos, "a recorded script comes in the syntax chosen: " + script->GetScript());
        script->ChooseSyntax(UltraScriptSyntax::Modern);

        script->SetScript("// kept\n");
        script->Close();
        script.reset();
        for (int i = 0; i < 5; ++i) app.RunOnce();      // which lets go of closed windows
        Check(ScriptWindow(app) == nullptr, "closed");
        std::string kept;
        for (const auto& f : std::filesystem::recursive_directory_iterator(root, ec)) {
            if (f.path().filename() != "draft.ultrascript") continue;
            std::ifstream in(f.path(), std::ios::binary);
            kept.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        Check(kept.rfind("// kept", 0) == 0, "what was in it is kept: " + kept);
        Check(b.Click("script.editor"), "opened again");
        script = ScriptWindow(app);
        Check(script && script->GetScript().rfind("// kept", 0) == 0, "it is there");
    }

    std::cerr << "\n-- the examples of Docs/ArtCreator/Scripting.md --" << std::endl;
    {
        std::ifstream in(ARTCREATOR_SCRIPTING_DOC, std::ios::binary);
        const std::string doc((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        int examples = 0;
        for (const std::string fence : { "```js\n", "```applescript\n" })
        for (size_t at = doc.find(fence); at != std::string::npos; at = doc.find(fence, at)) {
            const size_t end = doc.find("```", at += fence.size());
            const std::string example = doc.substr(at, end - at);
            const auto r = b.Run(example);
            ++examples;
            Check(r.success, "runs: " + example.substr(0, example.find('\n')) + (r.success ? "" : "   " + r.ErrorText()));
            at = end;
        }
        Check(examples >= 6, "all of them");
    }

    std::cerr << "\n-- the reference --" << std::endl;
    const std::string reference = ArtCreatorScriptHost::ReferenceText();
    for (const char* word : {"document", "rectangle", "cornerRadius", "newLayer", "app", "isEnabled", "mm", "hsl"})
        Check(reference.find(word) != std::string::npos, std::string("names ") + word);
    Check(ArtCreatorScriptHost::DictionaryXml().find("<") == 0, "and there is the dictionary's XML");

    const std::string sentences = ArtCreatorScriptHost::ReferenceText(UltraScriptSyntax::Natural);
    for (const char* words : {"line width: real", "move ... by dx, dy", "move ... to x, y", "bring ... to front", "make circle at centerX, centerY, radius", "make text text at x, y, [size]",
                              "make new layer name", "clear selection of ...", "rotate ... by degrees, [about]", "move ... to layer", "run id of ..."})
        Check(sentences.find(words) != std::string::npos, std::string("in Natural it says ") + words);

    Check(b.untranslated <= 1, "every script but the one with a slip was written in the other syntax");
    script.reset();
    if (b.syntax == UltraScriptSyntax::Modern) TestRecorder(app);

    std::cerr << failures << " failure(s)" << std::endl;
    b.window.reset();
    b.editor.reset();
    editor.reset();
    std::filesystem::remove_all(root, ec);
    std::cerr.flush();
    return std::min(failures, 100);
#endif
}
