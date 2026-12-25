// Tests/UltraScriptApplicationsTest.cpp
// Scripts that control another application, end to end: "Lamps" is a program
// with a real window, "Scripter" one that runs scripts, both in this process
// and connected by a private UltraMessage bus.
//
//   - permission: asked in the window of the application that is to be
//     controlled, refused, given, kept, taken back;
//   - its windows, elements and menus (UltraScriptInterface.h), and the
//     dialogs a click opens;
//   - what it adds itself (UltraScriptApplications::SetVisitor): one begin and
//     one end for a script, nothing else in between;
//   - an application that is not there, that goes, that is busy.
//
// Runs under Xvfb, skips without a display or without UltraMessage.
//
// Usage: UltraScriptApplicationsTest
// Exit code is the number of failed checks (at most 100).
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasScriptBridge.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"
#include "UltraScript/UltraScriptExecutor.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(__unix__) && !defined(__ANDROID__)
#include <unistd.h>
#endif

#ifdef ULTRACANVAS_SINGLE_INSTANCE_HAVE_ULTRAMESSAGE
#include "UltraMessage/UltraMessage.h"
#endif

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::cerr << (ok ? "  ok: " : "FAIL: ") << what << std::endl;
}

int Skip(const std::string& why) {
    if (DisplayTest::DisplayRequired()) {
        std::cerr << "FAIL: a display was required, and " << why << std::endl;
        return 1;
    }
    std::cerr << "SKIP: whole suite (" << why << ")" << std::endl;
    return 0;
}

#if defined(ULTRACANVAS_SINGLE_INSTANCE_HAVE_ULTRAMESSAGE) && defined(__unix__) && !defined(__ANDROID__)

using Value = UltraScriptValue;
using Type = UltraScriptType;
using Call = UltraScriptCall;

// ===== THE WINDOW OF THE CONTROLLED APPLICATION =====
struct Lamps {
    std::shared_ptr<UltraCanvasWindow> window, dialog;
    std::shared_ptr<UltraCanvasButton> go, off, hidden;
    std::shared_ptr<UltraCanvasTextInput> name, secret, maker;
    std::shared_ptr<UltraCanvasSpinner> height;
    std::shared_ptr<UltraCanvasCheckbox> lit;
    std::shared_ptr<UltraCanvasDropdown> colour;
    std::shared_ptr<UltraCanvasSlider> watts;
    std::shared_ptr<UltraCanvasTabbedContainer> tabs;
    std::shared_ptr<UltraCanvasTextArea> notes;
    std::shared_ptr<UltraCanvasMenu> menu;
    std::vector<std::string> happened;
    std::vector<std::string> opened;

    void Note(const std::string& what) { happened.push_back(what); }
    std::string Happened() {
        std::string all;
        for (const auto& h : happened) all += h + ";";
        happened.clear();
        return all;
    }

    bool Open() {
        WindowConfig config;
        config.title = "desk.lamp - Lamps";
        config.width = 640;
        config.height = 480;
        window = CreateWindow(config);
        if (!window) return false;
        menu = CreateMenuBar("menu", 0, 0, 640);
        MenuItemData zoom = MenuItemData::Radio("Large", 1, false, [this] { Note("large"); });
        MenuItemData smallSize = MenuItemData::Radio("Small", 1, true, [this] { Note("small"); });
        MenuItemData about = MenuItemData::Action("About Lamps...", [this] { OpenDialog(); });
        about.commandId = "help.about";
        MenuItemData never = MenuItemData::Action("Never", [this] { Note("never"); });
        never.enabled = false;
        for (const auto& item : { MenuItemData::Submenu("File", { MenuItemData::Action("New Lamp...", [this] { Note("new"); }), never,
                                                         MenuItemData::Submenu("Recent", [this] { return std::vector<MenuItemData>{ MenuItemData::Action("a.lamp", [this] { Note("recent"); }) }; }) }),
                         MenuItemData::Submenu("View", { MenuItemData::Checkbox("Grid", false, [this](bool on) { Note(on ? "grid" : "no grid"); }), MenuItemData::Separator(), smallSize, zoom }),
                         MenuItemData::Submenu("Help", { about }) }) menu->AddItem(item);
        window->AddChild(menu);
        go = CreateButton("go", 10, 50, 100, 30, "Switch On");
        go->SetOnClick([this] { Note("go"); });
        off = CreateButton("off", 120, 50, 100, 30, "Switch Off");
        off->SetDisabled(true);
        hidden = CreateButton("hidden", 230, 50, 100, 30, "Hidden");
        hidden->SetVisible(false);
        name = CreateTextInput("name", 10, 90, 200, 28);
        name->SetAccessibleName("Name:");
        name->onTextChanged = [this](const std::string& t) { Note("name " + t); };
        secret = CreatePasswordInput("secret", 220, 90, 200, 28);
        secret->SetAccessibleName("Password");
        lit = UltraCanvasCheckbox::CreateCheckbox("lit", 10, 130, 120, 24, "Lit");
        colour = CreateDropdown("colour", 150, 130, 120, 26);
        colour->SetAccessibleName("Colour");
        for (const char* c : { "Red", "Green", "Blue" }) colour->AddItem(c);
        colour->onSelectionChanged = [this](int, const DropdownItem& item) { Note("colour " + item.text); };
        watts = CreateHorizontalSlider("watts", 300, 130, 200, 26, 0, 100);
        watts->SetAccessibleName("Watts");
        notes = std::make_shared<UltraCanvasTextArea>("notes", 10, 170, 300, 100);
        notes->SetAccessibleName("Notes");
        // A form as the dialogs have it: only the captions say what is what.
        auto form = CreateFormGrid("form");
        form->SetBounds(Rect2Di(420, 170, 210, 100));
        height = CreateIntSpinner("height", 0, 0, 90, 24, 1, 500, 40, 1);
        AddFormRow(form, "height", "Height:", height);
        maker = CreateTextInput("maker", 0, 0, 90, 24);
        maker->SetPlaceholder("who made it");
        auto row = std::make_shared<UltraCanvasContainer>("maker-row", 0, 0, 90, 26);
        row->AddChild(maker);
        row->AddChild(CreateButton("maker-find", 0, 0, 30, 24, "Find"));
        AddFormRow(form, "maker", "Made by:", row);
        window->AddChild(form);
        tabs = CreateTabbedContainer("tabs", 10, 280, 400, 150);
        tabs->AddTab("Bulb", CreateButton("bulb", 5, 5, 100, 30, "Change Bulb"));
        tabs->AddTab("Shade", CreateButton("shade", 5, 5, 100, 30, "Change Shade"));
        for (const std::shared_ptr<UltraCanvasUIElement>& e : std::initializer_list<std::shared_ptr<UltraCanvasUIElement>>{ go, off, hidden, name, secret, lit, colour, watts, notes, tabs }) window->AddChild(e);
        window->Show();
        return true;
    }

    void OpenDialog() {
        WindowConfig config;
        config.title = "About Lamps";
        config.width = 300;
        config.height = 150;
        config.modal = true;
        config.type = WindowType::Dialog;
        config.parentWindow = window.get();
        dialog = CreateWindow(config);
        auto ok = CreateButton("ok", 100, 100, 100, 30, "OK");
        ok->SetOnClick([this] { Note("ok"); dialog->Close(); });
        dialog->AddChild(ok);
        dialog->Show();
        Note("about");
    }
};

// ===== WHAT IS OPEN IN IT =====
struct Document : IUltraScriptable {
    double watts = 40;
    std::string GetScriptName() const override { return "document"; }
    const UltraScriptClass& GetScriptClass() const override {
        static const auto described = [] {
            UltraScriptClassOf<Document> c("Document", "What is open");
            c.Property("watts", Type::Real, "The power", [](Document& d, Call&) { return Value(d.watts); }, [](Document& d, const Value& v, Call&) { d.watts = v.Number(); });
            return c;
        }();
        return described;
    }
};

// ===== THE PROGRAM THAT RUNS THE SCRIPTS =====
struct Scripter {
    UltraCanvasApplication& app;
    std::shared_ptr<UltraCanvasScriptBridge> bridge;
    std::mutex mutex;
    std::vector<std::function<void()>> tasks;                // its UI thread's

    // Runs `work` as its UI thread, while this thread is Lamps'.
    template <typename Work> void Beside(Work work, const std::function<void()>& meanwhile = nullptr) {
        std::atomic<bool> done{false};
        std::thread other([&] { work(); done = true; });
        const auto start = std::chrono::steady_clock::now();
        while (!done) {
            if (meanwhile) meanwhile();
            app.RunOnce();
            if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) { std::cerr << "FAIL: it hangs" << std::endl; std::_Exit(99); }
        }
        other.join();
    }

    UltraScriptResult Run(const std::string& script, UltraScriptSyntax syntax = UltraScriptSyntax::Modern) {
        UltraScriptResult result;
        Beside([&] {
            UltraScriptEnvironment names;
            UltraScriptApplications others("Scripter");
            others.AddTo(names);
            result = UltraScriptExecutor(names).Execute(script, syntax);
            others.End(result);
        });
        for (int i = 0; i < 5; ++i) app.RunOnce();
        return result;
    }

    std::string Prepare(const std::vector<std::string>& names, const std::function<void()>& meanwhile = nullptr) {
        std::string refusal = "-";
        Beside([&] {
            bool done = false;
            UltraScriptApplications::Prepare(names, [&](const std::string& what) { std::cerr << "      " << what << std::endl; }, [&](const std::string& r) { refusal = r; done = true; });
            while (!done) {
                std::vector<std::function<void()>> now;
                { std::lock_guard<std::mutex> lock(mutex); now.swap(tasks); }
                for (auto& task : now) task();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }, meanwhile);
        return refusal;
    }

    void Is(const std::string& script, const std::string& wanted, UltraScriptSyntax syntax = UltraScriptSyntax::Modern) {
        const UltraScriptResult r = Run(script, syntax);
        Check(r.success && r.valueText == wanted, script + " -> " + wanted + (r.success ? r.valueText == wanted ? "" : " (it gave " + r.valueText + ")" : " (" + r.ErrorText() + ")"));
    }
    void Fails(const std::string& script, const std::string& wanted) {
        const UltraScriptResult r = Run(script);
        const bool said = r.errorMessage.find(wanted) != std::string::npos;
        Check(!r.success && said, script + " fails: " + wanted + (r.success ? " (it gave " + r.valueText + ")" : said ? "" : " (" + r.ErrorText() + ")"));
    }
};

UltraCanvasButton* ButtonOf(const UltraCanvasContainer& container, const std::string& name) {
    for (const auto& child : container.GetChildren()) {
        if (auto* button = dynamic_cast<UltraCanvasButton*>(child.get()); button && button->GetAccessibleName() == name) return button;
        if (const auto* inner = dynamic_cast<const UltraCanvasContainer*>(child.get())) if (auto* found = ButtonOf(*inner, name)) return found;
    }
    return nullptr;
}

UltraMsgHandle Connect(const std::filesystem::path& root, const std::string& appId, const std::string& name) {
    UltraMsgConnectOptions options;
    options.appId = appId;
    options.displayName = name;
    options.deliverOnUIThread = false;
    options.busPath = (root / "bus").string();
    options.journalPath = (root / "journal.db").string();
    UltraMsgResult error;
    const UltraMsgHandle handle = UltraMsg_Connect(options, &error);
    if (handle == UltraMsgInvalidHandle) std::cerr << "      no bus: " << error.message << std::endl;
    return handle;
}

int Run(UltraCanvasApplication& app, const std::filesystem::path& root) {
    UltraCanvasDialogManager::SetUseNativeDialogs(false);
    Lamps lamps;
    if (!lamps.Open()) return Skip("the window did not open");
    app.StartTimer(10, true, [](TimerId) {});                // RunOnce waits for the next event: one is always near

    const UltraMsgHandle hub = Connect(root, "org.ultraos.lamps.instance", "Lamps");
    const UltraMsgHandle desk = Connect(root, "org.ultraos.scripter.instance", "Scripter");
    if (hub == UltraMsgInvalidHandle || desk == UltraMsgInvalidHandle) { Check(false, "both are on the bus"); return failures; }

    UltraCanvasScriptBridgeOptions options;
    options.endpoint = hub;
    options.appId = "org.ultraos.lamps";
    options.name = "Lamps";
    options.open = [&](const std::vector<std::string>& paths) { for (const auto& p : paths) lamps.opened.push_back(p); };
    int brought = 0;
    options.activate = [&] { ++brought; };
    auto controlled = UltraCanvasScriptBridge::Start(options);

    Scripter s{app, nullptr, {}, {}};
    UltraCanvasScriptBridgeOptions own;
    own.endpoint = desk;
    own.appId = "org.ultraos.scripter";
    own.name = "Scripter";
    own.post = [&](std::function<void()> task) { std::lock_guard<std::mutex> lock(s.mutex); s.tasks.push_back(std::move(task)); };
    std::string wantedToStart;
    own.startApplication = [&](const std::string& name, std::function<void(bool)> answer) { wantedToStart += name + ";"; answer(false); };
    s.bridge = UltraCanvasScriptBridge::Start(own);
    if (!controlled || !s.bridge) { Check(false, "both answer scripts"); return failures; }
    UltraScriptApplications::SetTransport(s.bridge);

    const std::string w = "const w = application(\"Lamps\").window(); ";

    std::cerr << "\n-- permission --" << std::endl;
    s.Fails("application(\"Lamps\").name", "Lamps has not been allowed to be controlled by Scripter");
    const auto press = [&](const std::string& button) {
        return [&app, &s, button, pressed = std::make_shared<bool>(false), seen = std::make_shared<int>(0)]() {
            auto* question = app.GetCurrentModalWindow();
            if (*pressed || !question || ++*seen < 5) return;
            auto* b = ButtonOf(*question, button);
            Check(b != nullptr, "the question has the button " + button);
            *pressed = true;
            if (b) b->DoAccessibleAction();
        };
    };
    Check(s.Prepare({ "Lamps" }, press("No")) == "Lamps may not be controlled from here: this was not allowed", "a no is a no");
    s.Fails("application(\"Lamps\").name", "has not been allowed");
    Check(s.Prepare({ "Lamps" }, press("Yes")).empty() && brought == 2, "asked again, and allowed; Lamps came to the front for it");
    s.Is("application(\"Lamps\").name", "Lamps");
    Check(s.Prepare({ "Lamps" }).empty(), "it is asked once");
    s.Is("application(\"lamps\").name + application(\"org.ultraos.lamps\").name", "LampsLamps");
    Check(s.Prepare({ "Attic" }) == "Attic is not running" && wantedToStart == "Attic;", "one that does not run is started, or not");
    s.Fails("application(\"Attic\")", "Attic is not running");
    s.Is("application(\"Scripter\") == application(\"scripter\")", "true");

    std::cerr << "\n-- windows --" << std::endl;
    s.Is(w + "w.title", "desk.lamp - Lamps");
    s.Is("application(\"Lamps\").windows.length", "1");
    s.Is("application(\"Lamps\").window(\"desk.lamp\") == application(\"Lamps\").windows[0]", "true");
    s.Fails("application(\"Lamps\").window(\"floor.lamp\")", "There is no window called floor.lamp");
    s.Is(w + "let all = \"\"; for (const e of w.elements) if (e.kind == \"button\") all += e.name + \",\"; all", "Find,Switch On,Switch Off,Change Bulb,");

    std::cerr << "\n-- elements --" << std::endl;
    s.Is(w + "w.button(\"Switch On\").click(); w.button(\"go\").kind", "button");
    Check(lamps.Happened() == "go;", "a click is a click");
    s.Is(w + "for (let i = 0; i < 150; i++) { w.button(\"Switch On\").click(); w.field(\"Name\").value = \"n\" + i; } 1", "1");
    {
        std::string inOrder;
        for (int i = 0; i < 150; ++i) inOrder += "go;name n" + std::to_string(i) + ";";
        Check(lamps.Happened() == inOrder, "a click has done its work before the next line does its own, each time");
    }
    {
        // An entry that waits in an event loop of its own until something
        // else is clicked, as a dialog of the system does.
        bool released = false, inTime = false;
        lamps.go->SetOnClick([&] { released = true; });
        lamps.menu->GetItems()[0].subItems[0].onClick = [&] {
            const auto start = std::chrono::steady_clock::now();
            while (!released && std::chrono::steady_clock::now() - start < std::chrono::seconds(10)) app.RunOnce();
            inTime = released;
        };
        s.Is(w + "w.choose(\"File\", \"New Lamp\"); w.button(\"Switch On\").click(); w.button(\"Switch On\").kind", "button");
        Check(inTime, "an action that waits does not hold up the script it waits for");
        lamps.go->SetOnClick([&lamps] { lamps.Note("go"); });
        lamps.menu->GetItems()[0].subItems[0].onClick = [&lamps] { lamps.Note("new"); };
    }
    s.Is(w + "w.button(\"switch on\") == w.element(\"go\")", "true");
    s.Fails(w + "w.button(\"Switch Off\").click()", "Switch Off is switched off now");
    s.Is(w + "w.button(\"Switch Off\").enabled", "false");
    s.Fails(w + "w.button(\"Hidden\")", "There is no button called Hidden");
    s.Fails(w + "w.button(\"Swich On\")", "Did you mean Switch On?");
    s.Fails(w + "w.field(\"Name\").click()", "cannot be clicked: it is a text field");
    s.Is(w + "w.field(\"Name\").value = \"Reading Lamp\"; w.field(\"Name\").value", "Reading Lamp");
    Check(lamps.name->GetText() == "Reading Lamp" && lamps.Happened() == "name Reading Lamp;", "a field is filled in as by hand");
    s.Is(w + "w.field(\"Password\").value = \"open sesame\"; 1", "1");
    Check(lamps.secret->GetText() == "open sesame", "a password can be filled in");
    s.Fails(w + "w.field(\"Password\").value", "holds a password");
    s.Is(w + "const b = w.checkbox(\"Lit\"); b.on = true; const was = b.on; b.on = true; b.value = false; was + \" \" + b.on", "true false");
    s.Is(w + "const d = w.dropdown(\"Colour\"); d.value = \"Green\"; d.value + \" \" + d.choices.length", "Green 3");
    Check(lamps.Happened() == "colour Green;", "the choice is known to the application");
    s.Fails(w + "w.dropdown(\"Colour\").value = \"Gren\"", "Did you mean Green?");
    s.Is(w + "w.slider(\"Watts\").value = 60; w.slider(\"Watts\").value", "60");
    s.Fails(w + "w.slider(\"Watts\").value = 160", "takes a number from 0 to 100, not 160");
    s.Is(w + "w.field(\"Notes\").value = \"one\\ntwo\"; w.field(\"Notes\").value", "one\ntwo");
    s.Is(w + "w.field(\"Notes\").value = \"\"; w.field(\"Notes\").value.length", "0");
    s.Is(w + "const h = w.field(\"Height\"); h.value = 55; h.name + \" \" + h.id + \" \" + h.value", "Height height 55");
    Check(lamps.height->GetValue() == 55, "a field without a name of its own has that of the label in front of it");
    s.Is(w + "const m = w.field(\"made by\"); m.value = \"Ann\"; m.name + \" \" + (m == w.field(\"who made it\"))", "Made by true");
    Check(lamps.maker->GetText() == "Ann", "also when it is the first in a row of its own");
    s.Fails(w + "w.field(\"Hight\")", "Did you mean Height?");
    s.Is(w + "w.button(\"Find\").name", "Find");
    s.Is(w + "w.showTab(\"Shade\"); w.element(\"tabs\").value + \" \" + w.element(\"tabs\").choices.length + \" \" + w.button(\"Change Shade\").visible", "Shade 2 true");
    s.Fails(w + "w.button(\"Change Bulb\").click()", "Change Bulb");
    s.Fails(w + "w.showTab(\"Shadw\")", "Did you mean Shade?");

    std::cerr << "\n-- menus --" << std::endl;
    lamps.Happened();
    s.Is(w + "w.entries().join(\",\") + \" \" + w.entries(\"File\").length", "File,View,Help 3");
    s.Is(w + "w.choose(\"File\", \"New Lamp\"); w.choose(\"View\", \"Grid\"); w.choose(\"View\", \"Large\"); w.choose(\"File\", \"Recent\", \"a.lamp\"); 1", "1");
    Check(lamps.Happened() == "new;grid;large;recent;", "the entries of the menus are chosen, one after another");
    Check(lamps.menu->GetItems()[1].subItems[0].checked && lamps.menu->GetItems()[1].subItems[3].checked && !lamps.menu->GetItems()[1].subItems[2].checked, "and show it");
    s.Fails(w + "w.choose(\"File\", \"Never\")", "Never cannot be chosen now");
    s.Fails(w + "w.choose(\"File\", \"New Lmp\")", "Did you mean New Lamp?");
    s.Fails(w + "w.choose(\"File\", \"Recent\")", "Recent is a menu");

    std::cerr << "\n-- a dialog --" << std::endl;
    s.Is(w + "w.choose(\"Help\", \"help.about\"); const d = application(\"Lamps\").window(\"About Lamps\"); d.button(\"OK\").kind", "button");
    s.Fails("application(\"Lamps\").window(\"desk.lamp\").button(\"Switch On\").click()", "cannot be used while the dialog About Lamps is open");
    s.Fails("application(\"Lamps\").window(\"desk.lamp\").choose(\"View\", \"Grid\")", "cannot be used while the dialog About Lamps is open");
    s.Is("application(\"Lamps\").window().title", "About Lamps");
    s.Is("const d = application(\"Lamps\").window(\"About Lamps\"); d.button(\"OK\").click(); let n = 0; while (d.open && n < 1000) n++; d.open", "false");
    Check(lamps.Happened() == "about;ok;", "a click that opens a dialog does not hold up the script");
    s.Fails("application(\"Lamps\").open(\"here.lamp\")", "Say where here.lamp is");
    s.Fails("application(\"Lamps\").open(\"" + (root / "no.lamp").string() + "\")", "There is no file");
    s.Is("application(\"Lamps\").open(\"" + (root / "journal.db").string() + "\"); 1", "1");
    Check(lamps.opened == std::vector<std::string>{ (root / "journal.db").string() }, "files are opened by the application");

    std::cerr << "\n-- what is open in it --" << std::endl;
    auto document = std::make_shared<Document>();
    std::string story, refusal;
    UltraScriptApplications::SetVisitor([&](UltraScriptVisit& visit) {
        visit.names->SetGlobal("document", Value(std::static_pointer_cast<IUltraScriptable>(document)), "What is open");
        const double before = document->watts;
        visit.begin = [&story, &refusal, from = visit.from] { story += "begin " + from + ";"; return refusal; };
        visit.end = [&story, document, before](bool keep) { story += keep ? "keep;" : "back;"; if (!keep) document->watts = before; };
    });
    int ticks = 0;
    app.StartTimer(1, true, [&ticks](TimerId) { ++ticks; });
    s.Is("application(\"Lamps\").document.watts = 75; application(\"Lamps\").document.watts", "75");
    Check(story == "begin Scripter;keep;" && document->watts == 75, "it begins once, and stays: " + story);
    story.clear();
    s.Fails("application(\"Lamps\").document.watts = 90; application(\"Lamps\").document.wats", "Did you mean watts?");
    Check(story == "begin Scripter;back;" && document->watts == 75, "or goes with the script that failed: " + story);
    story.clear();
    s.Is(w + "w.title", "desk.lamp - Lamps");
    Check(story.empty(), "a script that only uses the windows does not begin it");
    s.Fails(w + "application(\"Lamps\").document.watts = 5; w.button(\"Switch On\").click()", "cannot be used once the script works with what is open");
    s.Is(w + "w.button(\"Switch On\").click(); application(\"Lamps\").document.watts = 5; w.title", "desk.lamp - Lamps");
    Check(lamps.Happened() == "go;" && document->watts == 5, "first the windows, then what is open");
    refusal = "Lamps is busy with a drag";
    s.Fails("application(\"Lamps\").document.watts = 1", refusal);
    refusal.clear();
    {
        // Nothing of the application runs between two lines of the script.
        int before = 0, after = 0;
        const UltraScriptResult r = [&] {
            UltraScriptResult result;
            s.Beside([&] {
                UltraScriptEnvironment names;
                UltraScriptFunction pause;
                pause.name = "pause";
                pause.description = "Waits";
                pause.run = [&](Call&) { std::this_thread::sleep_for(std::chrono::milliseconds(100)); (before ? after : before) = ticks; return Value(); };
                names.AddFunction(std::move(pause));
                UltraScriptApplications others("Scripter");
                others.AddTo(names);
                result = UltraScriptExecutor(names).Execute("const d = application(\"Lamps\").document; d.watts = 1; pause(); d.watts = 2; pause(); d.watts");
                others.End(result);
            });
            return result;
        }();
        Check(r.success && before > 0 && before == after, "nothing else of the application runs until the script has ended: " + std::to_string(before) + ", " + std::to_string(after));
    }
    {
        // Another application asks whether it may, while a script holds this
        // one: a question put up now could not be answered.
        const UltraMsgHandle third = Connect(root, "org.ultraos.painter.instance", "Painter");
        std::atomic<bool> answered{false}, early{false};
        std::string said;
        std::thread asks;
        UltraScriptResult r;
        s.Beside([&] {
            UltraScriptEnvironment names;
            UltraScriptFunction ask;
            ask.name = "ask";
            ask.description = "Painter asks";
            ask.run = [&](Call&) {
                asks = std::thread([&] {
                    JSONValue body = JSONValue::MakeObject();
                    body.Set("verb", "script.ask");
                    UltraMsgMessage reply;
                    UltraMsg_Request(third, "org.ultraos.lamps.instance", UltraMsgTopics::AppCommandInvoke, body, 20000, reply);
                    said = JSON::Serialize(reply.body);
                    answered = true;
                });
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
                early = app.GetCurrentModalWindow() != nullptr || answered;
                return Value();
            };
            names.AddFunction(std::move(ask));
            UltraScriptApplications others("Scripter");
            others.AddTo(names);
            r = UltraScriptExecutor(names).Execute("const d = application(\"Lamps\").document; d.watts = 7; ask(); d.watts");
            others.End(r);
        });
        Check(r.success && r.valueText == "7" && !early, "a question of a third application does not come between " + r.ErrorText());
        const auto no = press("No");
        const auto start = std::chrono::steady_clock::now();
        while (!answered && std::chrono::steady_clock::now() - start < std::chrono::seconds(15)) { no(); app.RunOnce(); }
        if (asks.joinable()) asks.join();
        Check(said.find("\"allowed\"") != std::string::npos && said.find("false") != std::string::npos, "it comes when the script has ended: " + said);
        UltraMsg_Disconnect(third);
        for (int i = 0; i < 5; ++i) app.RunOnce();
        lamps.Happened();
    }
    s.Is("tell application \"Lamps\"\n  set watts of document to 33\n  watts of document\nend tell", "33", UltraScriptSyntax::Natural);
    s.Is("tell application \"Lamps\"\n  tell window \"desk.lamp\"\n    click button \"Switch On\"\n    choose \"View\" with \"Small\"\n    set value of field \"Name\" to \"Ann\"\n    value of field \"Name\"\n  end tell\nend tell", "Ann", UltraScriptSyntax::Natural);
    const std::string told = lamps.Happened();
    Check(told == "go;small;name Ann;", "a window, told in Natural: " + told);

    std::cerr << "\n-- at the end --" << std::endl;
    std::vector<UltraMsgPermission> kept;
    Check(UltraMsg_ListPermissions(hub, kept) && kept.size() == 1 && kept[0].callerName == "Scripter", "the permission is on the list");
    const std::vector<UltraScriptPermission> shown = s.bridge->Permissions();
    Check(shown.size() == 1 && shown[0].from == "Scripter" && shown[0].to == "Lamps", "by the names the applications have");
    if (!shown.empty()) Check(s.bridge->Revoke(shown[0]) && s.bridge->Permissions().empty(), "and can be taken back");
    s.Fails("application(\"Lamps\").name", "has not been allowed");
    Check(s.Prepare({ "Lamps" }, press("Yes")).empty(), "then it is asked again");
    {
        // The application goes in the middle of a script.
        story.clear();
        UltraScriptResult r;
        s.Beside([&] {
            UltraScriptEnvironment names;
            UltraScriptFunction leave;
            leave.name = "leave";
            leave.description = "Lamps ends";
            leave.run = [&](Call&) { UltraMsg_Disconnect(hub); return Value(); };
            names.AddFunction(std::move(leave));
            UltraScriptApplications others("Scripter");
            others.AddTo(names);
            r = UltraScriptExecutor(names).Execute("const d = application(\"Lamps\").document; d.watts = 99; leave(); 1");
            others.End(r);
            controlled->Stop();                              // what Close() does, here for the UI thread that waits
        });
        Check(!r.success && r.errorMessage == "Lamps is not running any more", "an application that went makes the script fail: " + r.ErrorText());
        Check(document->watts == 33 && story == "begin Scripter;back;", "and what was done in it goes back: " + story);
    }
    UltraScriptApplications::SetVisitor(nullptr);
    UltraScriptApplications::SetTransport(nullptr);
    s.bridge->Stop();
    UltraMsg_Disconnect(desk);
    s.bridge.reset();
    controlled.reset();
    return failures;
}
#endif

} // namespace

int main() {
#if defined(ULTRACANVAS_SINGLE_INSTANCE_HAVE_ULTRAMESSAGE) && defined(__unix__) && !defined(__ANDROID__)
    const char* display = std::getenv("DISPLAY");
    if (!display || !*display) return Skip("there is no DISPLAY");
    std::error_code ec;
    const std::filesystem::path root = std::filesystem::temp_directory_path(ec) / ("ultrascript-applications-test-" + std::to_string(getpid()));
    std::filesystem::create_directories(root, ec);
    setenv("XDG_CONFIG_HOME", root.c_str(), 1);
    setenv("XDG_DATA_HOME", root.c_str(), 1);
    setenv("XDG_RUNTIME_DIR", root.c_str(), 1);
    int failed = 0;
    {
        UltraCanvasApplication app;
        if (!app.Initialize("Lamps")) return Skip("the application did not start");
        failed = Run(app, root);
    }
    std::filesystem::remove_all(root, ec);
    std::cerr << "\n" << failed << " failed" << std::endl;
    return std::min(failed, 100);
#else
    return Skip("it needs UltraMessage and a POSIX system");
#endif
}
