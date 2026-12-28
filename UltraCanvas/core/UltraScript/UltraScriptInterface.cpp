// core/UltraScript/UltraScriptInterface.cpp
// The windows, elements and menus of an application as objects of UltraScript.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptInterface.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasWindow.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <set>
#include <system_error>
#include <utility>

namespace UltraCanvas {

namespace {

using Value = UltraScriptValue;
using Type = UltraScriptType;
using TypeRef = UltraScriptTypeRef;
using Call = UltraScriptCall;
using ElementPtr = std::shared_ptr<UltraCanvasUIElement>;
using WindowPtr = std::shared_ptr<UltraCanvasWindowBase>;
using Post = std::function<void(std::function<void()>)>;

constexpr int kDeepest = 200;                                // elements inside elements

const char* KindOf(AccessibleRole role) {
    switch (role) {
        case AccessibleRole::Window: return "window";
        case AccessibleRole::Button: return "button";
        case AccessibleRole::CheckBox: return "checkbox";
        case AccessibleRole::Label: return "label";
        case AccessibleRole::TextField: return "text field";
        case AccessibleRole::TextArea: return "text area";
        case AccessibleRole::Document: return "document";
        case AccessibleRole::List: return "list";
        case AccessibleRole::ListItem: return "list item";
        case AccessibleRole::Table: return "table";
        case AccessibleRole::Image: return "image";
        case AccessibleRole::Link: return "link";
        case AccessibleRole::Menu: return "menu";
        case AccessibleRole::MenuItem: return "menu item";
        case AccessibleRole::RadioButton: return "radio button";
        case AccessibleRole::Switch: return "switch";
        case AccessibleRole::ComboBox: return "dropdown";
        case AccessibleRole::Slider: return "slider";
        case AccessibleRole::SpinButton: return "number field";
        case AccessibleRole::ProgressBar: return "progress bar";
        case AccessibleRole::Toolbar: return "toolbar";
        case AccessibleRole::TabList: return "tabs";
        case AccessibleRole::Tree: return "tree";
        case AccessibleRole::Group: return "group";
        case AccessibleRole::TableRow: return "table row";
        case AccessibleRole::TableCell: return "table cell";
        case AccessibleRole::Canvas: return "canvas";
        case AccessibleRole::Unknown: break;
    }
    return "element";
}

// A label as a person repeats it: no "..." or ":" behind it.
std::string Spoken(const std::string& label) {
    std::string text = label;
    for (const std::string& dots : { std::string("..."), std::string("\xE2\x80\xA6"), std::string(":") })
        if (text.size() > dots.size() && text.compare(text.size() - dots.size(), dots.size(), dots) == 0) text.resize(text.size() - dots.size());
    while (!text.empty() && text.back() == ' ') text.pop_back();
    return text;
}

// 0: not this one, 2: as written, 1: near enough.
int Matches(const std::string& wanted, const std::string& name) {
    if (name.empty()) return 0;
    return name == wanted ? 2 : ToLowerCase(Spoken(name)) == ToLowerCase(Spoken(wanted)) ? 1 : 0;
}

bool IsShown(const UltraCanvasUIElement& element) {
    for (const UltraCanvasUIElement* e = &element; e; e = e->GetParentContainer()) if (!e->IsVisible()) return false;
    return true;
}

bool IsUsable(const UltraCanvasUIElement& element) {
    for (const UltraCanvasUIElement* e = &element; e; e = e->GetParentContainer()) if (e->IsDisabled()) return false;
    return true;
}

bool IsOpen(const UltraCanvasWindowBase& window) {
    return window.IsCreated() && window.GetState() != WindowState::Closing && window.GetState() != WindowState::Closed;
}

std::vector<WindowPtr> OpenWindows() {
    std::vector<WindowPtr> open;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return open;
    for (const auto& w : app->GetWindows())
        if (w && IsOpen(*w) && w->GetConfig().type != WindowType::Tooltip && w->GetConfig().type != WindowType::Popup) open.push_back(w);
    return open;
}

// Every element shown in `container`, in the order they are in it.
void Collect(const UltraCanvasContainer& container, std::vector<ElementPtr>& out, int depth = 0) {
    if (depth > kDeepest) return;
    for (const auto& child : container.GetChildren()) {
        if (!child || !child->IsVisible()) continue;
        out.push_back(child);
        if (const auto* inner = dynamic_cast<const UltraCanvasContainer*>(child.get())) Collect(*inner, out, depth + 1);
    }
}

// What a script can speak of: it has a role or a name.
bool IsSpokenOf(const UltraCanvasUIElement& e) {
    return e.GetAccessibleRole() != AccessibleRole::Unknown || !e.GetAccessibleName().empty();
}

// The label in front of a field, a list or a slider: what a person calls it
// where it has no name of its own ("Width:" [ 800 ]). For the first thing in
// a row of its own, the label in front of that row.
std::string CaptionOf(const UltraCanvasUIElement& e) {
    static const std::set<AccessibleRole> captioned = { AccessibleRole::TextField, AccessibleRole::TextArea, AccessibleRole::Document, AccessibleRole::SpinButton,
                                                        AccessibleRole::ComboBox, AccessibleRole::Slider, AccessibleRole::List, AccessibleRole::ProgressBar };
    if (!captioned.count(e.GetAccessibleRole()) || !e.GetAccessibleNameOverride().empty()) return std::string();
    const UltraCanvasUIElement* element = &e;
    for (int level = 0; level < 3; ++level) {
        const UltraCanvasContainer* container = element->GetParentContainer();
        if (!container) return std::string();
        const UltraCanvasUIElement* before = nullptr;
        for (const auto& child : container->GetChildren()) {
            if (child.get() == element) break;
            if (child && child->IsVisible()) before = child.get();
        }
        if (before) return before->GetAccessibleRole() == AccessibleRole::Label ? Spoken(before->GetAccessibleName()) : std::string();
        element = container;
    }
    return std::string();
}

std::string NameOf(const UltraCanvasUIElement& e) {
    std::string name = CaptionOf(e);
    if (name.empty()) name = e.GetAccessibleName();
    return name.empty() ? e.GetIdentifier() : name;
}

// ===========================================================================
// ELEMENTS
// ===========================================================================

struct ElementObject : IUltraScriptable {
    std::weak_ptr<UltraCanvasUIElement> element;
    std::string name;
    Post post;

    static Value Of(const ElementPtr& e, const Post& post) {
        auto o = std::make_shared<ElementObject>();
        o->element = e;
        o->name = NameOf(*e);
        o->post = post;
        return Value(std::static_pointer_cast<IUltraScriptable>(o));
    }

    static Value AllOf(const UltraCanvasContainer& container, const Post& post) {
        std::vector<ElementPtr> all;
        Collect(container, all);
        std::vector<Value> items;
        for (const auto& e : all) if (IsSpokenOf(*e)) items.push_back(Of(e, post));
        return Value::List(std::move(items));
    }

    // The element called `name` in `container`, of one of `roles` (any when
    // empty).
    static Value Find(Call& call, const UltraCanvasContainer& container, const std::string& name, const std::vector<AccessibleRole>& roles,
                      const std::string& kind, const std::string& where, const Post& post) {
        std::vector<ElementPtr> all;
        Collect(container, all);
        ElementPtr best;
        int bestMatch = 0;
        std::vector<std::string> known;
        for (const auto& e : all) {
            const AccessibleRole role = e->GetAccessibleRole();
            if (roles.empty() ? !IsSpokenOf(*e) : std::find(roles.begin(), roles.end(), role) == roles.end()) continue;
            // Its identifier, its name, the label in front of it - in this order.
            const std::string own = e->GetAccessibleName(), caption = CaptionOf(*e);
            const int match = std::max({ e->GetIdentifier() == name ? 5 : 0, 2 * Matches(name, own), 2 * Matches(name, caption) - 1 });
            if (match > bestMatch) { best = e; bestMatch = match; }
            for (const auto& text : { own, caption }) if (!text.empty()) known.push_back(Spoken(text));
        }
        if (best) return Of(best, post);
        const std::string nearest = UltraScriptNearestName(name, known);
        return call.Fail("There is no " + kind + " called " + name + " in " + where + (nearest.empty() ? std::string() : ". Did you mean " + nearest + "?"));
    }

    ElementPtr Get(Call& call) const {
        const auto e = element.lock();
        if (!e || !e->GetWindow()) { call.Fail(name + " is not there any more"); return nullptr; }
        return e;
    }

    // The element, where a person could use it now.
    ElementPtr Reach(Call& call) const {
        const auto e = Get(call);
        if (!e) return nullptr;
        if (!IsShown(*e)) { call.Fail(name + " is not shown now"); return nullptr; }
        if (!IsUsable(*e)) { call.Fail(name + " is switched off now"); return nullptr; }
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            if (auto* dialog = app->GetCurrentModalWindow(); dialog && dialog != e->GetWindow()) {
                call.Fail(name + " cannot be used while the dialog " + dialog->GetWindowTitle() + " is open");
                return nullptr;
            }
        return e;
    }

    Value ReadValue(Call& call) const {
        const auto e = Get(call);
        if (!e) return Value();
        if (e->IsAccessiblePassword()) return call.Fail(name + " holds a password: a script can fill it in, not read it");
        AccessibleRange range;
        if (e->GetAccessibleRange(range)) return Value(range.value);
        const AccessibleToggleState state = e->GetAccessibleToggleState();
        if (state != AccessibleToggleState::NotToggleable) return Value(state == AccessibleToggleState::On);
        if (auto* text = e->GetAccessibleTextInterface()) return Value(text->GetAccessibleText());
        if (const auto* tabs = dynamic_cast<const UltraCanvasTabbedContainer*>(e.get()))
            return Value(tabs->GetActiveTab() >= 0 ? tabs->GetTabTitle(tabs->GetActiveTab()) : std::string());
        return Value(e->GetAccessibleValueText());
    }

    void WriteValue(Call& call, const Value& value) const {
        const auto e = Reach(call);
        if (!e) return;
        AccessibleRange range;
        if (e->GetAccessibleRange(range)) {
            Value number;
            if (!UltraScriptConvert(value, Type::Number, number)) { call.Fail(name + " takes a number, not " + UltraScriptDescribe(value)); return; }
            if (number.Number() < range.minimum || number.Number() > range.maximum) {
                call.Fail(name + " takes a number from " + UltraScriptNumberText(range.minimum) + " to " + UltraScriptNumberText(range.maximum) + ", not " + number.ToText());
                return;
            }
            if (range.readOnly || !e->SetAccessibleValue(number.Number())) call.Fail(name + " can only be read");
            return;
        }
        if (e->GetAccessibleToggleState() != AccessibleToggleState::NotToggleable) { Switch(call, value); return; }
        Value text;
        if (!UltraScriptConvert(value, Type::String, text)) { call.Fail(name + " takes a text, not " + UltraScriptDescribe(value)); return; }
        if (e->SetAccessibleValueText(text.Text())) return;
        const std::vector<std::string> choices = Choices(*e);
        if (choices.empty()) { call.Fail(name + " can only be read"); return; }
        const std::string nearest = UltraScriptNearestName(text.Text(), choices);
        call.Fail(text.Text() + " is not one of the choices of " + name + (nearest.empty() ? std::string() : ". Did you mean " + nearest + "?"));
    }

    void Switch(Call& call, const Value& to) const {
        const auto e = Reach(call);
        if (!e) return;
        const AccessibleToggleState state = e->GetAccessibleToggleState();
        if (state == AccessibleToggleState::NotToggleable) { call.Fail(name + " cannot be switched on or off"); return; }
        if ((state == AccessibleToggleState::On) == to.IsTrue() && state != AccessibleToggleState::Mixed) return;
        if (!to.IsTrue() && e->GetAccessibleRole() == AccessibleRole::RadioButton) { call.Fail(name + " goes off when another of its group is switched on"); return; }
        e->DoAccessibleAction();
        // A tri-state box may take two steps to where it is wanted.
        if ((e->GetAccessibleToggleState() == AccessibleToggleState::On) != to.IsTrue()) e->DoAccessibleAction();
    }

    // What a drop-down list or a row of tabs lets one choose.
    static std::vector<std::string> Choices(const UltraCanvasUIElement& e) {
        std::vector<std::string> out;
        if (const auto* dropdown = dynamic_cast<const UltraCanvasDropdown*>(&e))
            for (const auto& item : dropdown->GetItems()) if (!item.text.empty()) out.push_back(item.text);
        if (const auto* tabs = dynamic_cast<const UltraCanvasTabbedContainer*>(&e))
            for (int i = 0; i < tabs->GetTabCount(); ++i) out.push_back(tabs->GetTabTitle(i));
        return out;
    }

    Value Click(Call& call) const {
        const auto e = Reach(call);
        if (!e) return Value();
        if (e->GetAccessibleActionName().empty()) return call.Fail(name + " cannot be clicked: it is " + Article(KindOf(e->GetAccessibleRole())));
        post([target = element]() { if (const auto now = target.lock()) now->DoAccessibleAction(); });
        return Value();
    }

    static std::string Article(const std::string& kind) {
        return (std::string("aeiou").find(kind[0]) != std::string::npos ? "an " : "a ") + kind;
    }

    std::string GetScriptName() const override { return name; }
    const UltraScriptClass& GetScriptClass() const override { return Class(); }
    bool IsSameScriptObject(const IUltraScriptable& other) const override {
        const auto* o = dynamic_cast<const ElementObject*>(&other);
        return o && element.lock() && o->element.lock() == element.lock();
    }

    static const UltraScriptClassOf<ElementObject>& Class() {
        static const auto described = [] {
            UltraScriptClassOf<ElementObject> c("Element", "Something in a window: a button, a text field, a list ...");
            c.Property("name", Type::String, "What it is called: its text, or the label in front of it.", [](ElementObject& o, Call& call) {
                const auto e = o.Get(call);
                return e ? Value(NameOf(*e)) : Value();
            });
            c.Property("id", Type::String, "The name it has in the program, the same in every language; may be empty.", [](ElementObject& o, Call& call) {
                const auto e = o.Get(call);
                return e ? Value(e->GetIdentifier()) : Value();
            });
            c.Property("kind", Type::String, "\"button\", \"checkbox\", \"text field\", \"dropdown\", \"slider\", \"tabs\", \"label\" ...", [](ElementObject& o, Call& call) {
                const auto e = o.Get(call);
                return e ? Value(KindOf(e->GetAccessibleRole())) : Value();
            });
            c.Property("value", Type::Any, "What is in it: the text of a field, the number of a slider, the choice of a dropdown, the tab of tabs, whether a checkbox is on.",
                       [](ElementObject& o, Call& call) { return o.ReadValue(call); },
                       [](ElementObject& o, const Value& v, Call& call) { o.WriteValue(call, v); });
            c.Property("on", Type::Boolean, "Whether a checkbox, a switch or a button that stays down is on.",
                       [](ElementObject& o, Call& call) {
                           const auto e = o.Get(call);
                           return e ? Value(e->GetAccessibleToggleState() == AccessibleToggleState::On) : Value();
                       },
                       [](ElementObject& o, const Value& v, Call& call) { o.Switch(call, v); });
            c.Property("choices", Type::List, "What a dropdown or tabs let one choose.", [](ElementObject& o, Call& call) {
                const auto e = o.Get(call);
                std::vector<Value> items;
                if (e) for (const auto& text : Choices(*e)) items.emplace_back(text);
                return Value::List(std::move(items));
            });
            c.Property("enabled", Type::Boolean, "Whether it can be used now.", [](ElementObject& o, Call& call) {
                const auto e = o.Get(call);
                return e ? Value(IsUsable(*e)) : Value();
            });
            c.Property("visible", Type::Boolean, "Whether it is shown now.", [](ElementObject& o, Call& call) {
                const auto e = o.Get(call);
                return e ? Value(IsShown(*e)) : Value();
            });
            c.Property("bounds", Type::Rect, "Where it is in its window, in pixels.", [](ElementObject& o, Call& call) {
                const auto e = o.Get(call);
                if (!e) return Value();
                const Rect2Df r = e->GetBoundsInWindow();
                return Value(Rect2Dd(r.x, r.y, r.width, r.height));
            });
            c.Property("elements", TypeRef::ListOf("Element"), "What is in it, where it holds others.", [](ElementObject& o, Call& call) {
                const auto e = o.Get(call);
                if (!e) return Value();
                const auto* container = dynamic_cast<const UltraCanvasContainer*>(e.get());
                return container ? AllOf(*container, o.post) : Value::List({});
            });
            c.Command("click", "Clicks it. What the click does begins once the script goes on: a dialog it opens is there for the next line.", {}, Type::Void,
                      [](ElementObject& o, Call& call) { return o.Click(call); });
            return c;
        }();
        return described;
    }
};

// ===========================================================================
// MENUS
// ===========================================================================

UltraCanvasMenu* MenuBarOf(const UltraCanvasContainer& window) {
    std::vector<ElementPtr> all;
    Collect(window, all);
    for (const auto& e : all)
        if (auto* menu = dynamic_cast<UltraCanvasMenu*>(e.get()); menu && menu->GetMenuType() == MenuType::Menubar) return menu;
    return nullptr;
}

// The entry `path` leads to, and the entries it stands among. A submenu that
// is made when it opens is made here, into `made`, which keeps it.
MenuItemData* EntryAt(Call& call, std::vector<MenuItemData>& top, const std::vector<std::string>& path,
                      std::vector<std::unique_ptr<std::vector<MenuItemData>>>& made, std::vector<MenuItemData>*& among) {
    among = &top;
    MenuItemData* entry = nullptr;
    std::string where = "the menus";
    for (const auto& wanted : path) {
        if (entry) {
            if (entry->subItemsProvider) {
                made.push_back(std::make_unique<std::vector<MenuItemData>>(entry->subItemsProvider()));
                among = made.back().get();
            } else {
                among = &entry->subItems;
            }
        }
        MenuItemData* best = nullptr;
        int bestMatch = 0;
        std::vector<std::string> known;
        for (auto& item : *among) {
            if (!item.visible || item.type == MenuItemType::Separator || item.type == MenuItemType::Header) continue;
            const int match = std::max(Matches(wanted, item.label), !item.commandId.empty() && item.commandId == wanted ? 3 : 0);
            if (match > bestMatch) { best = &item; bestMatch = match; }
            known.push_back(Spoken(item.label));
        }
        if (!best) {
            const std::string nearest = UltraScriptNearestName(wanted, known);
            call.Fail("There is no " + wanted + " in " + where + (nearest.empty() ? std::string() : ". Did you mean " + nearest + "?"));
            return nullptr;
        }
        entry = best;
        where = "the menu " + entry->label;
    }
    return entry;
}

std::vector<std::string> PathOf(const Call& call) {
    std::vector<std::string> path;
    for (size_t i = 0; i < call.Count(); ++i) if (call.Has(i)) path.push_back(call[i].Text());
    return path;
}

// ===========================================================================
// WINDOWS
// ===========================================================================

struct WindowObject : IUltraScriptable {
    std::weak_ptr<UltraCanvasWindowBase> window;
    std::string title;
    Post post;

    static Value Of(const WindowPtr& w, const Post& post) {
        auto o = std::make_shared<WindowObject>();
        o->window = w;
        o->title = w->GetWindowTitle();
        o->post = post;
        return Value(std::static_pointer_cast<IUltraScriptable>(o));
    }

    WindowPtr Get(Call& call) const {
        const auto w = window.lock();
        if (!w || !IsOpen(*w)) { call.Fail("The window " + title + " is not open any more"); return nullptr; }
        return w;
    }

    Value Find(Call& call, const std::vector<AccessibleRole>& roles, const std::string& kind) const {
        const auto w = Get(call);
        return w ? ElementObject::Find(call, *w, call[0].Text(), roles, kind, "the window " + title, post) : Value();
    }

    // The menu bar, where a person could use it now.
    UltraCanvasMenu* MenuBar(Call& call, const WindowPtr& w, bool toUse) const {
        UltraCanvasMenu* bar = MenuBarOf(*w);
        if (!bar) { call.Fail("The window " + title + " has no menu bar"); return nullptr; }
        if (!toUse) return bar;
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            if (auto* dialog = app->GetCurrentModalWindow(); dialog && dialog != w.get()) {
                call.Fail("The menus cannot be used while the dialog " + dialog->GetWindowTitle() + " is open");
                return nullptr;
            }
        return bar;
    }

    Value Choose(Call& call) const {
        const auto w = Get(call);
        UltraCanvasMenu* bar = w ? MenuBar(call, w, true) : nullptr;
        if (!bar) return Value();
        std::vector<std::unique_ptr<std::vector<MenuItemData>>> made;
        std::vector<MenuItemData>* among = nullptr;
        MenuItemData* entry = EntryAt(call, bar->GetItems(), PathOf(call), made, among);
        if (!entry) return Value();
        if (!entry->enabled) return call.Fail(entry->label + " cannot be chosen now");
        // As the menu itself does it (UltraCanvasMenu::ExecuteItem).
        std::function<void()> run;
        if (entry->type == MenuItemType::Checkbox) {
            entry->checked = !entry->checked;
            if (entry->onToggle) run = [toggle = entry->onToggle, on = entry->checked]() { toggle(on); };
        } else if (entry->type == MenuItemType::Radio) {
            for (auto& other : *among) if (other.type == MenuItemType::Radio && other.radioGroup == entry->radioGroup) other.checked = false;
            entry->checked = true;
            run = entry->onClick;
        } else {
            run = entry->onClick;
            if (!run) return call.Fail(entry->label + " is a menu: name the entry of it too");
        }
        if (run) post([run, target = window]() { if (target.lock()) run(); });
        return Value();
    }

    Value Entries(Call& call) const {
        const auto w = Get(call);
        UltraCanvasMenu* bar = w ? MenuBar(call, w, false) : nullptr;
        if (!bar) return Value();
        std::vector<std::unique_ptr<std::vector<MenuItemData>>> made;
        std::vector<MenuItemData>* among = &bar->GetItems();
        const std::vector<std::string> path = PathOf(call);
        if (!path.empty()) {
            MenuItemData* entry = EntryAt(call, bar->GetItems(), path, made, among);
            if (!entry) return Value();
            if (entry->subItemsProvider) {
                made.push_back(std::make_unique<std::vector<MenuItemData>>(entry->subItemsProvider()));
                among = made.back().get();
            } else {
                among = &entry->subItems;
            }
        }
        std::vector<Value> labels;
        for (const auto& item : *among)
            if (item.visible && item.type != MenuItemType::Separator && item.type != MenuItemType::Header) labels.emplace_back(item.label);
        return Value::List(std::move(labels));
    }

    // The tabs of a window are called what the open one is: they are found by
    // any of them.
    Value ShowTab(Call& call) const {
        const auto w = Get(call);
        if (!w) return Value();
        std::vector<ElementPtr> all;
        Collect(*w, all);
        std::vector<std::string> known;
        for (const auto& e : all)
            if (dynamic_cast<UltraCanvasTabbedContainer*>(e.get()))
                for (const auto& tab : ElementObject::Choices(*e)) {
                    known.push_back(tab);
                    if (!Matches(call[0].Text(), tab)) continue;
                    static_cast<const ElementObject&>(*ElementObject::Of(e, post).ObjectValue()).WriteValue(call, Value(tab));
                    return Value();
                }
        const std::string nearest = UltraScriptNearestName(call[0].Text(), known);
        return call.Fail("There is no tab " + call[0].Text() + " in the window " + title + (nearest.empty() ? std::string() : ". Did you mean " + nearest + "?"));
    }

    std::string GetScriptName() const override { return title; }
    const UltraScriptClass& GetScriptClass() const override { return Class(); }
    bool IsSameScriptObject(const IUltraScriptable& other) const override {
        const auto* o = dynamic_cast<const WindowObject*>(&other);
        return o && window.lock() && o->window.lock() == window.lock();
    }

    static const UltraScriptClassOf<WindowObject>& Class() {
        static const auto described = [] {
            UltraScriptClassOf<WindowObject> c("Window", "A window of the application, or a dialog.");
            c.Property("title", Type::String, "What stands in its title bar.", [](WindowObject& o, Call& call) {
                const auto w = o.Get(call);
                return w ? Value(w->GetWindowTitle()) : Value();
            });
            c.Property("open", Type::Boolean, "Whether it is still there.", [](WindowObject& o, Call&) {
                const auto w = o.window.lock();
                return Value(w && IsOpen(*w));
            });
            c.Property("elements", TypeRef::ListOf("Element"), "Everything shown in it that has a name or a kind.", [](WindowObject& o, Call& call) {
                const auto w = o.Get(call);
                return w ? ElementObject::AllOf(*w, o.post) : Value();
            });
            const auto finder = [&c](const char* command, const char* text, const char* kind, std::vector<AccessibleRole> roles) {
                c.Command(command, text, {{"name", Type::String, "Its text or label, or its id"}}, TypeRef::Object("Element"),
                          [kind = std::string(kind), roles = std::move(roles)](WindowObject& o, Call& call) { return o.Find(call, roles, kind); });
            };
            finder("element", "The element of this name, whatever it is.", "element", {});
            finder("button", "The button of this name.", "button", { AccessibleRole::Button, AccessibleRole::Link });
            finder("checkbox", "The checkbox, radio button or switch of this name.", "checkbox", { AccessibleRole::CheckBox, AccessibleRole::RadioButton, AccessibleRole::Switch });
            finder("field", "The field of this name: for text, or for a number.", "field",
                   { AccessibleRole::TextField, AccessibleRole::TextArea, AccessibleRole::SpinButton, AccessibleRole::Document });
            finder("dropdown", "The drop-down list of this name.", "dropdown", { AccessibleRole::ComboBox });
            finder("slider", "The slider of this name.", "slider", { AccessibleRole::Slider });
            c.Command("showTab", "Shows the tab of this title.", {{"title", Type::String, "The title"}}, Type::Void,
                      [](WindowObject& o, Call& call) { return o.ShowTab(call); });
            const std::vector<UltraScriptParameter> path = {{"menu", Type::String, "The menu: \"File\""}, {"entry", Type::String, "Its entry: \"Save\", or the entry's id", true},
                                                            {"subentry", Type::String, "The entry of that, where it is a menu too", true},
                                                            {"last", Type::String, "And once more", true}};
            std::vector<UltraScriptParameter> toChoose = path;
            toChoose[1].optional = false;
            c.Command("choose", "Chooses an entry of the menu bar.", toChoose, Type::Void, [](WindowObject& o, Call& call) { return o.Choose(call); });
            std::vector<UltraScriptParameter> toList = path;
            toList[0].optional = true;
            c.Command("entries", "The entries of a menu; without one, the menus.", toList, Type::List, [](WindowObject& o, Call& call) { return o.Entries(call); });
            c.Command("activate", "Brings it to the front.", {}, Type::Void, [](WindowObject& o, Call& call) {
                if (const auto w = o.Get(call)) {
                    if (w->IsMinimized()) w->Restore();
                    w->RaiseAndFocus();
                }
                return Value();
            });
            c.Command("close", "Closes it, as its close button does: it may ask whether to save.", {}, Type::Void, [](WindowObject& o, Call& call) {
                if (o.Get(call)) o.post([target = o.window]() { if (const auto w = target.lock(); w && IsOpen(*w)) w->Close(); });
                return Value();
            });
            return c;
        }();
        return described;
    }
};

// ===========================================================================
// THE PROGRAM
// ===========================================================================

Value WindowCalled(Call& call, const Post& post) {
    const std::vector<WindowPtr> open = OpenWindows();
    if (open.empty()) return call.Fail("There is no window open");
    if (!call.Has(0)) {
        // The dialog that is waited for, else the window with the focus,
        // else the first.
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        const auto* front = app->GetCurrentModalWindow() ? app->GetCurrentModalWindow() : app->GetFocusedWindow();
        for (const auto& w : open) if (w.get() == front) return WindowObject::Of(w, post);
        return WindowObject::Of(open.front(), post);
    }
    const std::string wanted = call[0].Text();
    std::vector<std::string> known;
    WindowPtr part;
    for (int exact = 2; exact >= 1; --exact)
        for (const auto& w : open) if (Matches(wanted, w->GetWindowTitle()) == exact) return WindowObject::Of(w, post);
    // "drawing.svg - ArtCreator" by "drawing.svg".
    for (const auto& w : open) {
        known.push_back(w->GetWindowTitle());
        if (!part && !wanted.empty() && ToLowerCase(w->GetWindowTitle()).find(ToLowerCase(wanted)) != std::string::npos) part = w;
    }
    if (part) return WindowObject::Of(part, post);
    const std::string nearest = UltraScriptNearestName(wanted, known);
    return call.Fail("There is no window called " + wanted + (nearest.empty() ? std::string() : ". Did you mean " + nearest + "?"));
}

} // namespace

void AddUltraScriptInterface(UltraScriptProgramObject& program, const UltraScriptInterfaceOptions& options) {
    const auto property = [&program](const char* name, TypeRef type, const char* text, std::function<Value(Call&)> get) {
        UltraScriptProperty p;
        p.name = name;
        p.type = std::move(type);
        p.description = text;
        p.get = [get = std::move(get)](IUltraScriptable&, Call& call) { return get(call); };
        program.Add(std::move(p));
    };
    const auto command = [&program](const char* name, const char* text, std::vector<UltraScriptParameter> parameters, TypeRef result, std::function<Value(Call&)> run) {
        UltraScriptCommand c;
        c.name = name;
        c.description = text;
        c.parameters = std::move(parameters);
        c.result = std::move(result);
        c.run = [run = std::move(run)](IUltraScriptable&, Call& call) { return run(call); };
        program.Add(std::move(c));
    };
    const Post post = options.post ? options.post : [](std::function<void()> task) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(std::move(task));
    };
    property("name", Type::String, "What it is called.", [name = program.GetScriptName()](Call&) { return Value(name); });
    property("windows", TypeRef::ListOf("Window"), "Its open windows and dialogs.", [post](Call&) {
        std::vector<Value> items;
        for (const auto& w : OpenWindows()) items.push_back(WindowObject::Of(w, post));
        return Value::List(std::move(items));
    });
    command("window", "The window of this title, or with it in its title; without one, the dialog or window in front.",
            {{"title", Type::String, "The title", true}}, TypeRef::Object("Window"), [post](Call& call) { return WindowCalled(call, post); });
    command("activate", "Brings it to the front.", {}, Type::Void, [activate = options.activate](Call&) {
        if (activate) activate();
        return Value();
    });
    command("open", "Opens a file in it, as if it had been started with it.", {{"path", Type::String, "The file, with the folders to it: \"/home/me/logo.png\""}},
            Type::Void, [open = options.open, post, name = program.GetScriptName()](Call& call) {
                if (!open) return call.Fail(name + " opens no files");
                const std::string path = call[0].Text();
                const std::filesystem::path file = PathFromUtf8(path);
                std::error_code ec;
                if (!file.is_absolute()) return call.Fail("Say where " + path + " is, with the folders to it");
                if (!std::filesystem::exists(file, ec)) return call.Fail("There is no file " + path);
                post([open, path]() { open({ path }); });
                return Value();
            });
}

bool IsUltraScriptInterface(const IUltraScriptable& object) {
    return dynamic_cast<const UltraScriptProgramObject*>(&object) || dynamic_cast<const WindowObject*>(&object) || dynamic_cast<const ElementObject*>(&object);
}

void DescribeUltraScriptInterface(UltraScriptEnvironment& names) {
    static const UltraScriptProgramObject program = [] {
        UltraScriptProgramObject p("an application");
        AddUltraScriptInterface(p, {});
        return p;
    }();
    names.AddClass(program.GetScriptClass());
    names.AddClass(WindowObject::Class());
    names.AddClass(ElementObject::Class());
}

} // namespace UltraCanvas
