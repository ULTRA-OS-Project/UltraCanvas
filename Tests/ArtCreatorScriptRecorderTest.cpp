// Tests/ArtCreatorScriptRecorderTest.cpp
// Script > Record Script, on ArtCreator's real window: what is done with the
// mouse, the panels and the menus is recorded; the script, run on the same
// drawing in a new window, must draw the same. Part of ArtCreatorScriptTest.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "ArtCreatorWindow.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasColorPicker.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasScriptWindow.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasVectorCanvas.h"

#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace UltraCanvas;

void Check(bool ok, const std::string& what);       // ArtCreatorScriptTest.cpp

namespace {

// All that can be seen of the drawing, shape by shape; names left out, as a
// shape made again gets another one.
const char* const kDescribe = R"js(
function tell(s, depth) {
    let t = depth + " " + s.kind + " " + s.x + " " + s.y + " " + s.width + " " + s.height;
    t += " fill " + (s.fill == null ? "none" : s.fill) + " " + s.fillKind + " line " + (s.line == null ? "none" : s.line) + " " + s.lineWidth + " " + s.dash;
    t += " " + s.startArrow + " " + s.endArrow + " " + s.arrowSize + " " + s.lineProfile + " " + s.brush;
    t += " opacity " + s.opacity + " " + s.visible + " feather " + s.feather + " corner " + s.cornerRadius;
    if (s.kind == "text") t += " text " + s.text + " | " + s.fontFamily + " " + s.fontSize + " " + s.bold + " " + s.italic + " " + s.align;
    t += "\n";
    for (inner in s.shapes) t += tell(inner, depth + 1);
    return t;
}
let all = "";
const shown = document.pageNumber;
for (let p = 1; p <= document.pageCount; p++) {
    document.pageNumber = p;
    all += "page " + p + "\n";
    for (l in document.layers) {
        all += "layer " + l.name + " " + l.visible + " " + l.locked + "\n";
        for (s in l.shapes) all += tell(s, 1);
    }
}
document.pageNumber = shown;
all
)js";

bool SameDrawing(const std::string& a, const std::string& b) {
    std::istringstream x(a), y(b);
    std::string p, q;
    while (true) {
        const bool more = static_cast<bool>(x >> p), too = static_cast<bool>(y >> q);
        if (more != too) return false;
        if (!more) return true;
        if (p == q) continue;
        char* endP = nullptr; char* endQ = nullptr;
        const double v = std::strtod(p.c_str(), &endP), w = std::strtod(q.c_str(), &endQ);
        if (*endP || *endQ || std::fabs(v - w) > 0.011) return false;
    }
}

struct Studio {
    UltraCanvasApplication& app;
    std::shared_ptr<ArtCreatorWindow> editor;
    std::shared_ptr<UltraCanvasWindowBase> window;

    explicit Studio(UltraCanvasApplication& a) : app(a) {
        editor = ArtCreatorWindow::OpenWindow({});
        for (const auto& w : app.GetWindows()) if (w->FindChildById("ac-menubar")) window = w;    // the one opened last
        for (int i = 0; i < 6; ++i) app.RunOnce();
    }
    ~Studio() {
        editor->RunScript("document.pageNumber");       // nothing being typed
        if (editor->IsRecording()) editor->StopRecording();
        editor.reset();
    }

    std::string Describe() {
        const auto r = editor->RunScript(kDescribe);
        if (!r.success) Check(false, "the drawing can be described: " + r.ErrorText());
        return r.valueText;
    }
    void Setup(const std::string& script) {
        if (script.empty()) return;
        const auto r = editor->RunScript(script);
        if (!r.success) Check(false, "the drawing to begin with: " + r.ErrorText());
    }

    // ----- the menus -----
    MenuItemData* Entry(const std::string& id) const {
        auto* menu = dynamic_cast<UltraCanvasMenu*>(window->FindChildById("ac-menubar"));
        const std::function<MenuItemData*(std::vector<MenuItemData>&)> find = [&](std::vector<MenuItemData>& items) -> MenuItemData* {
            for (auto& item : items) {
                if (item.commandId == id) return &item;
                if (auto* inside = find(item.subItems)) return inside;
            }
            return nullptr;
        };
        return menu ? find(menu->GetItems()) : nullptr;
    }
    void Do(const std::string& id) {
        MenuItemData* e = Entry(id);
        if (!e || !e->enabled || !e->onClick) { Check(false, "the menu's " + id + " can be used"); return; }
        const auto act = e->onClick;
        act();
    }

    // ----- mouse and keys -----
    UltraCanvasVectorCanvas* Canvas() const {
        UltraCanvasVectorCanvas* shown = nullptr;
        for (int i = 1; i < 200; ++i)
            if (auto* c = dynamic_cast<UltraCanvasVectorCanvas*>(window->FindChildById("ac-canvas-" + std::to_string(i)))) shown = c;
        return shown;
    }
    void Mouse(UCEventType type, double x, double y, bool shift = false) {
        auto* canvas = Canvas();
        const Point2Dd at = canvas->DocToView(Point2Dd(x, y));
        UCEvent e;
        e.type = type;
        e.button = UCMouseButton::Left;
        e.pointer = Point2Di(static_cast<int>(std::lround(at.x)), static_cast<int>(std::lround(at.y)));
        e.shift = shift;
        canvas->OnEvent(e);
    }
    void Click(double x, double y, bool shift = false) { Mouse(UCEventType::MouseDown, x, y, shift); Mouse(UCEventType::MouseUp, x, y, shift); }
    void Drag(double x1, double y1, double x2, double y2, bool shift = false) {
        Mouse(UCEventType::MouseDown, x1, y1, shift);
        Mouse(UCEventType::MouseMove, (x1 + x2) / 2, (y1 + y2) / 2, shift);
        Mouse(UCEventType::MouseMove, x2, y2, shift);
        Mouse(UCEventType::MouseUp, x2, y2, shift);
    }
    void Key(UCKeys key, bool ctrl = false) {
        UCEvent e;
        e.type = UCEventType::KeyDown;
        e.virtualKey = key;
        e.ctrl = ctrl;
        e.targetWindow = window;
        Canvas()->SetFocus(true);
        app.DispatchEvent(e);
    }
    template <class T> T* Panel(const std::string& id) const {
        auto* found = dynamic_cast<T*>(window->FindChildById(id));
        if (!found) Check(false, "there is " + id);
        return found;
    }
    void Fill(const Color& c) {
        if (auto* p = Panel<UltraCanvasColorPicker>("ac-color")) { p->onColorChanging(Color(1, 2, 3)); p->onColorChanged(c); }
    }
    void Line(const Color& c) { if (auto* p = Panel<UltraCanvasColorPicker>("ac-color")) p->onBackgroundChanged(c); }
    void Field(const std::string& id, double value) { if (auto* s = Panel<UltraCanvasSpinner>(id)) s->onValueChanged(value); }
    void Choose(const std::string& id, int index) { if (auto* d = Panel<UltraCanvasDropdown>(id)) d->SetSelectedIndex(index, true); }
};

using Script = std::string;

// Does `what` while recording, on the drawing `setup` makes, and runs the
// script it became on the same drawing in another window.
Script Recorded(UltraCanvasApplication& app, const std::string& name, const std::string& setup, const std::function<void(Studio&)>& what,
                const std::vector<std::string>& says = {}, const std::vector<std::string>& saysNot = {}) {
    std::cerr << "\n-- recorded: " << name << " --" << std::endl;
    std::string done, script;
    {
        Studio s(app);
        s.Setup(setup);
        s.editor->StartRecording();
        what(s);
        script = s.editor->StopRecording();
        done = s.Describe();
    }
    std::string again;
    {
        Studio s(app);
        s.Setup(setup);
        const auto r = s.editor->RunScript(script);
        Check(r.success, name + ": the script runs" + (r.success ? "" : "   " + r.ErrorText()));
        again = s.Describe();
    }
    bool good = SameDrawing(done, again);
    Check(good, name + ": and draws the same");
    for (const auto& w : says) { const bool ok = script.find(w) != std::string::npos; good = good && ok; Check(ok, name + ": it says " + w); }
    for (const auto& w : saysNot) { const bool ok = script.find(w) == std::string::npos; good = good && ok; Check(ok, name + ": it does not say " + w); }
    std::cerr << script << std::endl;
    if (!good) std::cerr << "---- drawn\n" << done << "---- by the script\n" << again << std::endl;
    return script;
}

const char* const kThree =
    "const a = document.rectangle(100, 100, 60, 40); a.name = \"a\"; a.fill = \"#FF0000\";"
    "const b = document.ellipse(260, 200, 40, 25); b.name = \"b\"; b.fill = \"#00FF00\";"
    "const c = document.rectangle(380, 330, 50, 70); c.name = \"c\"; c.fill = \"#0000FF\"; c.rotate(30);"
    "document.clearSelection();";

} // namespace

void TestRecorder(UltraCanvasApplication& app) {
    const Color red(220, 30, 40), blue(20, 60, 200);

    Recorded(app, "shapes drawn with the mouse", "", [&](Studio& s) {
        s.Key(UCKeys::R);
        s.Drag(100, 100, 220, 180);
        s.Fill(red);
        s.Line(blue);
        s.Key(UCKeys::E);
        s.Drag(300, 300, 420, 360);
        s.Drag(100, 400, 160, 460, true);
        s.Key(UCKeys::L);
        s.Drag(50, 600, 300, 650);
        s.Key(UCKeys::Q);
        s.Drag(450, 600, 500, 640);
        s.Key(UCKeys::N);
        s.Drag(100, 700, 300, 720);
    }, { "document.plainStyle = true", "= document.rectangle(", "document.ellipse(", "document.circle(", "document.line(", ".fill = \"#DC1E28\"", ".line = \"#143CC8\"" }, { "Not recorded", "#010203" });

    const Script moved = Recorded(app, "a shape moved twice, and one move undone", kThree, [&](Studio& s) {
        s.Key(UCKeys::V);
        s.Drag(130, 120, 160, 150);
        s.Drag(160, 150, 200, 160);
        s.Drag(260, 200, 300, 260);
        s.Do("edit.undo");
        s.Drag(260, 200, 280, 260);
    }, { "document.shape(\"a\").move(", "document.shape(\"b\").move(" }, { "Not recorded" });
    Check(moved.find("document.shape(\"a\")") == moved.rfind("document.shape(\"a\")"), "the two moves of one shape are said as one");

    Recorded(app, "undone and redone", kThree, [&](Studio& s) {
        s.Do("edit.select-all");
        s.Fill(red);
        s.Do("edit.delete");
        s.Do("edit.undo");
        s.Do("edit.undo");
        s.Do("edit.redo");
        s.Do("edit.redo");
        s.Do("edit.undo");
    }, { "document.selectAll()", "for (shape in shapes1) shape.fill = \"#DC1E28\"" }, { "delete" });

    Recorded(app, "a colour dragged in the picker and undone", std::string(kThree) + "document.selection = [a];", [&](Studio& s) {
        s.Fill(red);
        s.Line(blue);
        s.Do("edit.undo");
        s.Do("edit.undo");
        s.Do("arrange.to-front");
    }, { "app.run(\"arrange.to-front\")" }, { "fill" });

    Recorded(app, "the menus on what is selected", std::string(kThree) + "document.selection = [a, b, c];", [&](Studio& s) {
        s.Do("align.left");
        s.Do("distribute.vcentres");
        s.Do("align.page");
        s.Do("arrange.mirror-h");
        s.Fill(red);
    }, { "const selected = document.selection;", "app.run(\"align.left\")", "app.run(\"distribute.vcentres\")", "app.run(\"align.page\")", "for (shape in selected) shape.fill", "Select the shapes" },
       { "document.shape(", "document.selection = ", "Not recorded" });

    Recorded(app, "group, copy, order, ungroup", kThree, [&](Studio& s) {
        s.Do("edit.select-all");
        s.Do("arrange.group");
        s.Do("edit.duplicate");
        s.Fill(blue);
        s.Do("arrange.to-back");
        s.Do("arrange.ungroup");
        s.Fill(red);
        s.Do("edit.copy");
        s.Do("edit.paste");
        s.Line(blue);
    }, { "document.group(", "app.run(\"edit.duplicate\")", "app.run(\"arrange.to-back\")", "app.run(\"arrange.ungroup\")" }, { "Not recorded" });

    Recorded(app, "combined and converted", "const a = document.rectangle(100, 100, 100, 60); a.name = \"a\"; const b = document.circle(200, 130, 40); b.name = \"b\"; document.selection = [a, b];", [&](Studio& s) {
        s.Do("combine.add");
        s.Fill(red);
        s.Do("arrange.mirror-v");
        s.Do("edit.duplicate");
        s.Line(blue);
    }, { "Select the shapes", "app.run(\"combine.add\")", "document.selection[0]" }, { "Not recorded" });

    Recorded(app, "the option bar: place, size, angle", kThree, [&](Studio& s) {
        s.Key(UCKeys::V);
        s.Click(130, 120);
        s.Field("ac-tf-x", 50);
        s.Field("ac-tf-y", 60);
        s.Field("ac-tf-w", 33);
        s.Click(260, 200);
        s.Field("ac-tf-rot", 25);
        s.Click(405, 365);
        s.Field("ac-tf-shear", 12);
        s.Field("ac-tf-h", 44);
    }, { ".rotate(25" }, { "Not recorded" });

    Recorded(app, "lines", "", [&](Studio& s) {
        s.Key(UCKeys::L);
        s.Drag(100, 100, 300, 150);
        s.Key(UCKeys::V);
        s.Click(200, 125);
        s.Choose("ac-ln-end-dropdown", 1);
        s.Choose("ac-ln-dash-dropdown", 2);
        s.Do("line.pt-4");
    }, { ".endArrow = \"triangle\"", ".dash = \"dashed\"", ".lineWidth = 4" }, { "Not recorded" });

    Recorded(app, "text typed on the page", "", [&](Studio& s) {
        s.Key(UCKeys::T);
        s.Click(100, 200);
        if (auto* e = s.Panel<UltraCanvasRichTextEdit>("ac-text-editor")) e->InsertText("Hello \"you\"\nand me");
        s.Key(UCKeys::Escape);
        s.Fill(red);
        s.Key(UCKeys::V);
        s.Drag(110, 197, 150, 260);
    }, { "document.text(\"Hello \\\"you\\\"\\nand me\"" }, { "Not recorded" });

    Recorded(app, "a gradient, a shadow, soft edges, transparency", kThree, [&](Studio& s) {
        s.Key(UCKeys::V);
        s.Click(130, 120);
        s.Key(UCKeys::G);
        s.Drag(105, 105, 155, 135);
        s.Key(UCKeys::W);
        s.Drag(130, 120, 145, 140);
        s.Key(UCKeys::K);
        s.Drag(260, 200, 280, 200);
        s.Key(UCKeys::Y);
        s.Drag(405, 365, 455, 365);
    }, { ".linearGradient(point(", ".shadow(" });

    Recorded(app, "layers", kThree, [&](Studio& s) {
        s.Do("layer.new");
        s.Key(UCKeys::R);
        s.Drag(100, 500, 200, 600);
        s.Do("layer.down");
        s.Do("layer.hide");
        s.Do("layer.show");
        s.Do("layer.new");
        s.Do("layer.delete");
        s.Drag(300, 500, 400, 600);
    }, { "document.newLayer(", "app.run(\"layer.down\")", "app.run(\"layer.delete\")" }, { "Not recorded" });

    Recorded(app, "pages", kThree, [&](Studio& s) {
        s.Do("page.new");
        s.Key(UCKeys::R);
        s.Drag(100, 500, 200, 600);
        s.Do("page.duplicate");
        s.Do("page.move-up");
        s.Drag(300, 500, 400, 600);
        s.Do("page.previous");
        s.Do("edit.select-all");
        s.Fill(blue);
        s.Do("page.next");
        s.Drag(300, 100, 400, 200);
    }, { "app.run(\"page.new\")", "app.run(\"page.duplicate\")", "app.run(\"page.move-up\")", "document.pageNumber = 1" }, { "Not recorded" });

    Recorded(app, "a page undone", kThree, [&](Studio& s) {
        s.Do("page.new");
        s.Key(UCKeys::R);
        s.Drag(100, 500, 200, 600);
        s.Do("edit.undo");
        s.Do("edit.undo");
        s.Drag(300, 500, 400, 600);
    }, { "= document.rectangle(" }, { "page.new", "pageNumber", "Not recorded" });

    Recorded(app, "pages undone and redone", kThree, [&](Studio& s) {
        s.Do("page.new");
        s.Key(UCKeys::R);
        s.Drag(100, 500, 200, 600);
        s.Do("page.duplicate");
        s.Do("page.move-up");
        s.Do("page.delete");
        for (int i = 0; i < 5; ++i) s.Do("edit.undo");
        for (int i = 0; i < 4; ++i) s.Do("edit.redo");
        s.Drag(300, 500, 400, 600);
    }, { "app.run(\"page.new\")", "app.run(\"page.duplicate\")", "app.run(\"page.move-up\")" }, { "Not recorded" });

    Recorded(app, "two pages undone in turn", kThree, [&](Studio& s) {
        s.Key(UCKeys::R);
        s.Drag(100, 500, 200, 600);
        s.Do("page.new");
        s.Drag(100, 300, 200, 400);
        s.Do("page.previous");
        s.Drag(300, 500, 400, 600);
        s.Do("page.next");
        s.Drag(300, 300, 400, 400);
        for (int i = 0; i < 3; ++i) s.Do("edit.undo");
        for (int i = 0; i < 2; ++i) s.Do("edit.redo");
        s.Drag(420, 420, 480, 480);
    }, { "app.run(\"page.new\")" }, { "Not recorded" });

    const Script beyond = Recorded(app, "undone to before the recording began, and redone", kThree, [&](Studio& s) {
        s.Key(UCKeys::R);
        s.Drag(100, 500, 200, 600);
        s.Drag(300, 500, 400, 600);
        for (int i = 0; i < 3; ++i) s.Do("edit.undo");
        for (int i = 0; i < 2; ++i) s.Do("edit.redo");
    }, { "= document.rectangle(" }, { "Not recorded" });
    Check(beyond.find("document.rectangle(") == beyond.rfind("document.rectangle("), "what was made once is said once");

    {
        std::cerr << "\n-- a page from before the recording --" << std::endl;
        Studio s(app);
        s.Setup(kThree);
        s.Do("page.new");
        s.editor->StartRecording();
        s.Do("edit.undo");
        s.Key(UCKeys::R);
        s.Drag(100, 500, 200, 600);
        s.Do("edit.undo");
        const std::string script = s.editor->StopRecording();
        Check(script.find("// Not recorded: Undo New Page") != std::string::npos && script.find("rectangle") == std::string::npos, "undone, it is noted: " + script);
        s.Do("page.new");
        s.editor->StartRecording();
        s.Do("edit.undo");
        s.Do("edit.redo");
        Check(s.editor->StopRecording().empty(), "and not when it is brought back");
        s.Do("page.delete");
        s.editor->StartRecording();
        s.Do("edit.undo");
        s.Do("edit.redo");
        s.Do("edit.undo");
        s.Do("edit.undo");
        s.Do("edit.redo");
        const std::string deleted = s.editor->StopRecording();
        Check(deleted.find("Undo Delete Page") != std::string::npos && deleted.find("New Page") == std::string::npos, "each by itself: " + deleted);
    }
    {
        std::cerr << "\n-- pages no script can change --" << std::endl;
        Studio s(app);
        s.Setup(kThree);
        s.Do("page.new");
        s.Do("page.new");
        s.Do("page.previous");
        s.editor->StartRecording();
        s.Do("page.delete");
        s.Do("page.move-up");
        const std::string script = s.editor->StopRecording();
        Check(script.find("// Not recorded: Delete Page") != std::string::npos, "are noted: " + script);
        Check(script.find("// Not recorded: Move Page") != std::string::npos, "and so is a move past the page the script still has: " + script);
        s.editor->StartRecording();
        s.Do("page.delete");
        s.Do("edit.undo");
        Check(s.editor->StopRecording().empty(), "undone, there is nothing to note");
    }

    {
        std::cerr << "\n-- what no script can do --" << std::endl;
        Studio s(app);
        s.Setup(std::string(kThree) + "document.selection = [a, b];");
        s.editor->StartRecording();
        Check(!s.editor->RunScript("1 + 1").success, "no script runs while one is recorded");
        s.Key(UCKeys::C);
        s.Drag(130, 120, 170, 120);
        const std::string script = s.editor->StopRecording();
        Check(script.find("// Not recorded: Contour") != std::string::npos, "is noted: " + script);
        s.editor->StartRecording();
        Check(s.editor->StopRecording().empty(), "nothing done, nothing recorded");
    }
    {
        std::cerr << "\n-- the menu and the status bar --" << std::endl;
        Studio s(app);
        auto* label = s.window->FindChildById("ac-st-recording");
        auto* stop = dynamic_cast<UltraCanvasButton*>(s.window->FindChildById("ac-st-stop"));
        Check(label && stop && !label->IsVisible() && !stop->IsVisible(), "nothing shows before");
        Check(s.Entry("script.stop-recording") && !s.Entry("script.stop-recording")->enabled, "and there is nothing to stop");
        s.Do("script.record");
        Check(s.editor->IsRecording() && label && label->IsVisible() && stop->IsVisible(), "a recording shows in the status bar");
        s.Key(UCKeys::R);
        s.Drag(100, 100, 200, 200);
        if (stop && stop->onClick) stop->onClick();
        Check(!s.editor->IsRecording() && !label->IsVisible(), "and its button ends it");
        const auto shown = [&app]() {
            std::shared_ptr<UltraCanvasScriptWindow> found;
            for (const auto& w : app.GetWindows()) if (auto e = std::dynamic_pointer_cast<UltraCanvasScriptWindow>(w)) found = e;
            return found;
        };
        const auto answer = [&app](DialogResult result) {
            for (const auto& w : app.GetWindows()) if (auto d = std::dynamic_pointer_cast<UltraCanvasModalDialog>(w)) { d->CloseDialog(result); break; }
            for (int i = 0; i < 5; ++i) app.RunOnce();
        };
        auto editor = shown();
        Check(editor && editor->GetScript().rfind("// kept", 0) == 0, "the editor opens; the script in it is not simply gone");
        answer(DialogResult::No);
        Check(editor && editor->GetScript().rfind("// kept", 0) == 0 && editor->GetScript().find("document.rectangle(") != std::string::npos, "No: the recorded one is below it");
        s.Do("script.record");
        s.Drag(300, 100, 400, 200);
        s.Do("script.stop-recording");
        answer(DialogResult::Yes);
        Check(editor && editor->GetScript().rfind("// Recorded", 0) == 0, "Yes: it takes its place");
        if (editor) { editor->Run(); Check(editor->GetOutput().empty(), "and runs from there: " + editor->GetOutput()); }
        if (editor) editor->Close();
        editor.reset();
        for (int i = 0; i < 5; ++i) app.RunOnce();
    }
}
