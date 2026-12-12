// Tests/UltraPress/UltraPressRenderTests.cpp
// The block renderer without a window: every block type becomes elements,
// the texts are on labels, links call back with the right address, the FAQ
// accordion opens and closes, a form hands its fields to the callback, the
// theme's colours reach the palette, and the example site renders with no
// warning but its missing pictures.
// Version: 0.6.0 - the website editor without a window: an existing website walked by its links, its text
//                  edited where it is shown, saved into its files; the start window opens such a folder
// Version: 0.5.0 - the start window: the title column, the sites opened last as tiles
// Version: 0.4.0 - the look setting is system, light or dark
// Version: 0.3.0 - the start window's page, built without a window
// Version: 0.2.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraPressBlocks.h"
#include "UltraPressHtmlSite.h"
#include "UltraPressHtmlSiteWindow.h"
#include "UltraPressModel.h"
#include "UltraPressPublish.h"
#include "UltraPressRender.h"
#include "UltraPressSettings.h"
#include "UltraPressStart.h"
#include "UltraPressTheme.h"
#include "UltraPressWindow.h"

#include "UltraCanvasCard.h"
#include "UltraCanvasAppSettings.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

using namespace UltraPress;
using UltraCanvas::JSONValue;

static int g_failures = 0;
static int g_checks = 0;

static void Check(bool condition, const std::string& what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }
}

// Every element of a tree, depth first.
static void Walk(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& root,
                 const std::function<void(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>&)>& visit) {
    if (!root) return;
    visit(root);
    if (auto container = std::dynamic_pointer_cast<UltraCanvas::UltraCanvasContainer>(root)) {
        for (const auto& child : container->GetChildren()) Walk(child, visit);
    }
}

static std::shared_ptr<UltraCanvas::UltraCanvasLabel> FindLabel(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& root,
                                                                const std::string& text) {
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> found;
    Walk(root, [&](const auto& element) {
        if (found) return;
        if (auto label = std::dynamic_pointer_cast<UltraCanvas::UltraCanvasLabel>(element)) {
            if (label->GetText() == text) found = label;
        }
    });
    return found;
}

static std::shared_ptr<UltraCanvas::UltraCanvasButton> FindButton(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& root,
                                                                  const std::string& text) {
    std::shared_ptr<UltraCanvas::UltraCanvasButton> found;
    Walk(root, [&](const auto& element) {
        if (found) return;
        if (auto button = std::dynamic_pointer_cast<UltraCanvas::UltraCanvasButton>(element)) {
            if (button->GetText() == text) found = button;
        }
    });
    return found;
}

template <typename T>
static std::shared_ptr<T> FindById(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& root, const std::string& id) {
    std::shared_ptr<T> found;
    Walk(root, [&](const auto& element) {
        if (found) return;
        if (element->GetIdentifier() == id) found = std::dynamic_pointer_cast<T>(element);
    });
    return found;
}

static void TestStarterSite() {
    std::printf("The starter site on elements\n");
    Site site = CreateStarterSite("Render & Co", "https://render.example");
    std::vector<std::string> links;
    std::string formId;
    std::vector<std::pair<std::string, std::string>> formFields;
    RenderOptions options;
    options.onLink = [&](const std::string& href) { links.push_back(href); };
    options.onFormSubmit = [&](const std::string& id, const std::vector<std::pair<std::string, std::string>>& fields) {
        formId = id;
        formFields = fields;
    };
    PageRenderer renderer(site, options);
    RenderedPage home = renderer.Render(site.pages[0]);
    Check(home.root != nullptr, "the front page renders");
    Check(home.warnings.empty(), "no warnings: " + (home.warnings.empty() ? std::string() : home.warnings[0]));
    Check(home.elementCount > 40, "the front page is a real tree: " + std::to_string(home.elementCount));
    Check(FindLabel(home.root, "Render & Co") != nullptr, "the hero title is a label with the site's name");
    Check(FindLabel(home.root, "WELCOME") != nullptr, "the kicker is upper-case");
    Check(FindLabel(home.root, "Replace this paragraph with your own.") != nullptr &&
              FindLabel(home.root, "A blank line starts a new paragraph.") != nullptr,
          "paragraphs are separate labels");
    Check(FindLabel(home.root, "The second reason") != nullptr, "a feature item is on a label");

    auto learnMore = FindButton(home.root, "Learn more");
    Check(learnMore != nullptr, "the hero button exists");
    if (learnMore && learnMore->onClick) learnMore->onClick();
    Check(links.size() == 1 && links[0] == "/about/", "the hero's page link resolves to the page's path");
    auto about = FindButton(home.root, "About");
    Check(about != nullptr, "the main menu has its item");
    if (about && about->onClick) about->onClick();
    Check(links.size() == 2 && links[1] == "/about/", "a menu item calls back with the page's path");
    auto brand = FindButton(home.root, "Render & Co");
    if (brand && brand->onClick) brand->onClick();
    Check(links.size() == 3 && links[2] == "/", "the brand leads to the front page");

    // The FAQ accordion: the first answer is open, the second closed; a click swaps.
    auto first = FindButton(home.root, "-  What is this?");
    auto second = FindButton(home.root, "+  How do I change it?");
    Check(first != nullptr && second != nullptr, "the questions are buttons with their state in front");
    auto secondAnswer = FindById<UltraCanvas::UltraCanvasContainer>(home.root, "B3Entry1Answer");
    Check(secondAnswer != nullptr && !secondAnswer->IsVisible(), "the second answer starts closed");
    if (second && second->onClick) second->onClick();
    Check(secondAnswer != nullptr && secondAnswer->IsVisible() && second->GetText() == "-  How do I change it?",
          "a click opens the answer and turns the sign");

    // The form: fields reach the callback with what was typed.
    auto name = FindById<UltraCanvas::UltraCanvasTextInput>(home.root, "B4Field0");
    Check(name != nullptr, "the form's first field is a text input");
    if (name) name->SetText("Ada");
    auto send = FindButton(home.root, "Send");
    Check(send != nullptr, "the form has its button");
    if (send && send->onClick) send->onClick();
    Check(formId == "contact" && formFields.size() == 3 && formFields[0].first == "name" && formFields[0].second == "Ada" &&
              formFields[2].first == "message",
          "the submit hands over the form id and the fields");

    RenderedPage aboutPage = renderer.Render(site.pages[1]);
    Check(FindLabel(aboutPage.root, "A sentence someone said about you.") != nullptr &&
              FindLabel(aboutPage.root, "\xE2\x80\x94 Someone") != nullptr,
          "the quote and its source render");
}

static void TestEveryBlock() {
    std::printf("Every block type\n");
    Site site = CreateStarterSite("All", "https://all.example");
    Page page;
    page.slug = "all";
    page.title = "All";
    auto add = [&](const char* type, std::function<void(Block&)> fill) {
        Block block{type};
        fill(block);
        page.blocks.push_back(block);
    };
    add("heading", [](Block& b) { b.Set("text", "A heading").Set("level", 3); });
    add("richtext", [](Block& b) { b.Set("html", "<p>Rich <b>text</b></p>"); });
    add("html", [](Block& b) { b.Set("html", "<ul><li>one</li><li>two</li></ul>"); });
    add("picture", [](Block& b) { b.Set("src", "media/missing.png").Set("alt", "A missing picture").Set("caption", "Caption"); });
    add("columns", [](Block& b) {
        b.Set("heading", "Three");
        for (int i = 0; i < 3; ++i) {
            Block card{"card"};
            card.Set("title", "Card " + std::to_string(i)).Set("text", "Text").Set("link", JSONValue::MakeObject().Set("page", "about"));
            b.children.push_back(card);
        }
    });
    add("cta", [](Block& b) {
        b.Set("title", "Act").Set("buttons", JSONValue::MakeArray().Append(JSONValue::MakeObject().Set("title", "Go").Set("url", "https://x.example")));
    });
    add("buttons", [](Block& b) { b.Set("items", JSONValue::MakeArray().Append(JSONValue::MakeObject().Set("title", "One").Set("page", "home"))); });
    add("newsletter", [](Block& b) { b.Set("heading", "News").Set("list", "weekly"); });
    add("downloads", [](Block& b) {
        b.Set("items", JSONValue::MakeArray().Append(JSONValue::MakeObject().Set("title", "The file").Set("file", "media/file.zip").Set("version", "1.0").Set("size", "2 MB")));
    });
    add("spacer", [](Block& b) { b.Set("height", 48); });
    add("unknown", [](Block&) {});
    site.pages.push_back(page);

    std::string list, email;
    RenderOptions options;
    options.onNewsletterSubscribe = [&](const std::string& l, const std::string& e) { list = l; email = e; };
    options.onLink = [](const std::string&) {};
    PageRenderer renderer(site, options);
    RenderedPage rendered = renderer.Render(page);
    Check(rendered.warnings.size() == 2, "two warnings, the missing picture and the unknown block: " + std::to_string(rendered.warnings.size()));
    bool missing = false, unknown = false;
    for (const std::string& warning : rendered.warnings) {
        if (warning.find("picture not found") != std::string::npos) missing = true;
        if (warning.find("unknown block type: unknown") != std::string::npos) unknown = true;
    }
    Check(missing && unknown, "the warnings name the picture and the block");
    Check(FindLabel(rendered.root, "A heading") != nullptr, "heading");
    Check(FindLabel(rendered.root, "A missing picture") != nullptr, "a missing picture is a tile with its alt text");
    Check(FindLabel(rendered.root, "Caption") != nullptr, "the picture's caption");
    Check(FindLabel(rendered.root, "Card 2") != nullptr && FindButton(rendered.root, "Read more") != nullptr, "cards in columns with their links");
    Check(FindLabel(rendered.root, "Act") != nullptr && FindButton(rendered.root, "Go") != nullptr, "the call to action");
    Check(FindButton(rendered.root, "One") != nullptr, "a buttons block");
    Check(FindButton(rendered.root, "The file") != nullptr && FindLabel(rendered.root, "version 1.0, 2 MB") != nullptr, "downloads with details");
    Check(rendered.elementCount > 60, "rich text and html blocks built elements too: " + std::to_string(rendered.elementCount));
    auto emailField = FindById<UltraCanvas::UltraCanvasTextInput>(rendered.root, "B7Email");
    Check(emailField != nullptr, "the newsletter's address field");
    if (emailField) emailField->SetText("ada@example.org");
    auto subscribe = FindButton(rendered.root, "Subscribe");
    if (subscribe && subscribe->onClick) subscribe->onClick();
    Check(list == "weekly" && email == "ada@example.org", "the newsletter callback gets the list and the address");
}

static void TestPaletteAndExample() {
    std::printf("Theme colours and the example site\n");
    UltraCanvas::Color color;
    Check(ParseHexColor("#a90707", color) && color.r == 169 && color.g == 7 && color.b == 7 && color.a == 255, "#rrggbb parses");
    Check(ParseHexColor("#10203040", color) && color.a == 0x40, "#rrggbbaa parses");
    Check(!ParseHexColor("a90707", color) && !ParseHexColor("#zz0000", color), "bad colours are refused");
    Theme theme;
    theme.colors = {{"accent", "#0000ff"}, {"paper", "#fafafa"}};
    theme.fontFamily = "Ubuntu Mono";
    const Palette palette = PaletteFromTheme(theme);
    Check(palette.accent.b == 255 && palette.accent.r == 0 && palette.paper.r == 250 && palette.font == "Ubuntu Mono",
          "the theme's colours and font reach the palette");
    Check(palette.ink.r == 32, "a colour the theme does not name keeps its default");

    Site site;
    std::vector<std::string> errors;
    Check(LoadSite(ULTRAPRESS_EXAMPLE_DIR, site, errors), "the example site loads");
    RenderOptions options;
    options.mediaRoot = ULTRAPRESS_EXAMPLE_DIR;
    options.onLink = [](const std::string&) {};
    PageRenderer renderer(site, options);
    for (const Page& page : site.pages) {
        RenderedPage rendered = renderer.Render(page);
        Check(rendered.elementCount > 20, page.slug + " renders: " + std::to_string(rendered.elementCount) + " elements");
        Check(rendered.warnings.empty(), page.slug + " renders without a warning");
    }
    RenderedPage home = renderer.Render(*site.FindPage("home"));
    Check(FindLabel(home.root, "INTRODUCING ULTRA OS") != nullptr, "the front page's kicker");
    Check(home.menus.size() == 1, "the one drop-down of the main menu is kept alive with the page");
    Check(FindButton(home.root, "Details") != nullptr && FindButton(home.root, "Donate") != nullptr, "the header and footer menus");
}

static void TestLook() {
    using UltraCanvas::Color;
    using UltraCanvas::UltraCanvasTheme;
    std::printf("The look\n");
    const UltraCanvasTheme light = ThemeFor(false);
    const UltraCanvasTheme dark = ThemeFor(true);
    Check(!light.dark && dark.dark && light.name == "UltraPress light" && dark.name == "UltraPress dark", "a light and a dark theme");
    Check(light.roles.accent == Color(169, 7, 7, 255) && light.roles.ink == Color(32, 32, 32, 255) &&
              light.roles.panel == Color(255, 255, 255, 255) && light.roles.onAccent == Color(255, 255, 255, 255),
          "the light look is the brand's red on paper");
    Check(dark.roles.accent != light.roles.accent && dark.roles.ground == UltraCanvasTheme::Dark().roles.ground &&
              dark.roles.ink == UltraCanvasTheme::Dark().roles.ink,
          "the dark look is the framework's dark preset with the red lifted");
    Check(SideColorsOf(light).panel == Color(13, 12, 34, 255) && SideColorsOf(dark).panel == SideColorsOf(light).panel &&
              light.HasRole("press.side") && dark.HasRole("press.on-side"),
          "the side column is night blue in both looks, through the theme's own roles");
    Check(light.Role("label.heading", Color()) == Color() && light.roles.inkMuted == Color(90, 90, 98, 255),
          "headings are ink, notes the softer ink");

    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() /
        ("ultrapress-look-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;

    std::printf("The settings\n");
    const std::string settingsDir = UltraCanvas::PathToUtf8(dir / "UltraPress");
    UltraPressSettings s = UltraPressSettings::Load(settingsDir);
    Check(s.look == "system" && !s.DarkFor(false) && s.DarkFor(true) && s.recentSites.empty() && s.windowWidth == 0 && s.windowHeight == 0,
          "nothing chosen yet: the desktop's look, no sites, no window size");
    s.look = "dark";
    s.windowWidth = 1200;
    s.windowHeight = 800;
    s.RememberSite("/sites/one");
    s.RememberSite("/sites/two/");
    Check(s.Save(settingsDir) && fs::is_regular_file(dir / "UltraPress" / "settings.json", ec), "the settings are written as settings.json");
    UltraPressSettings back = UltraPressSettings::Load(settingsDir);
    // The list keeps the platform's spelling ("\\sites\\two" on Windows), so
    // the expectations are spelled through the same rule.
    const auto N = [](const std::string& dir) { return UltraPressSettings::NormalPath(dir); };
    Check(N("/sites/two/") == N("/sites/two") && N("/sites/./two") == N("/sites/two") && N("/sites/two").back() != '/',
          "a folder has one spelling: no trailing separator, no dot parts");
    Check(back.look == "dark" && back.DarkFor(false) && back.windowWidth == 1200 && back.windowHeight == 800 &&
              back.recentSites == std::vector<std::string>{N("/sites/two"), N("/sites/one")},
          "and read back: the look, the window's size, the sites last opened first with their spelling normalised");
    back.RememberSite("/sites/one");
    Check(back.recentSites == std::vector<std::string>{N("/sites/one"), N("/sites/two")}, "a site opened again moves to the front, once");
    for (int i = 0; i < 10; ++i) back.RememberSite("/sites/more" + std::to_string(i));
    Check(back.recentSites.size() == 8 && back.recentSites.front() == N("/sites/more9"), "eight are kept, the newest first");
    back.ForgetSite("/sites/more9");
    Check(back.recentSites.size() == 7 && back.recentSites.front() == N("/sites/more8"), "a site is forgotten");
    // The look file of 0.8.0 to 0.8.2, read once and gone when the settings are written.
    const std::string oldDir = UltraCanvas::PathToUtf8(dir / "old");
    fs::create_directories(dir / "old", ec);
    WriteTextFile(UltraCanvas::PathToUtf8(dir / "old" / "look"), "dark\n");
    const UltraPressSettings adopted = UltraPressSettings::Load(oldDir);
    Check(adopted.look == "dark" && adopted.recentSites.empty(), "the 0.8 look file is adopted");
    Check(adopted.Save(oldDir) && !fs::exists(dir / "old" / "look", ec) && UltraPressSettings::Load(oldDir).look == "dark",
          "and goes when the settings are first written");
    std::string written;
    Check(UltraCanvas::UltraCanvasAppSettings::AtFile(UltraCanvas::PathToUtf8(dir / "old" / "settings.json")).Load() &&
              ReadTextFile(UltraCanvas::PathToUtf8(dir / "old" / "settings.json"), written) &&
              written.find("\"look\": \"dark\"") != std::string::npos,
          "the file is the framework's settings file, the look under \"look\"");
    Check(!UltraPressSettings().Save("") && UltraPressSettings::Load("").recentSites.empty(),
          "without a settings folder nothing is read or written");
    Check(!UltraPressSettings::Directory().empty() || UltraCanvas::GetEnvUtf8("HOME").empty(),
          "the program's settings folder is named: " + UltraPressSettings::Directory());
    fs::remove_all(dir, ec);

    // The theme is the application's policy's (ui/main.cpp: ThemeFor over
    // the settings' look and the desktop); the editor takes the look it is
    // given without a window, sets no theme itself, and writes no file.
    const std::string before = UltraCanvasTheme::Current().name;
    Site site = CreateStarterSite("Look", "https://look.example");
    EditorWindow editor(site, "");
    Check(!editor.IsDark(), "the editor starts light");
    UltraCanvasTheme::SetCurrent(ThemeFor(true));
    editor.SetDark(true);
    Check(editor.IsDark() && UltraCanvasTheme::Current().name == "UltraPress dark", "SetDark takes the dark look the theme has");
    editor.SetDark(false);
    Check(!editor.IsDark() && UltraCanvasTheme::Current().name == "UltraPress dark",
          "and the light one: the editor's state, the theme left to the policy");
    UltraCanvasTheme::SetCurrent(ThemeFor(false));
    Check(UltraCanvasTheme::Current().name == "UltraPress light", "the light theme again: " + before);

    std::printf("The site's settings\n");
    Check(!editor.IsShowingSiteSettings(), "the pane shows the page to start");
    editor.ShowSiteSettings();
    Check(editor.IsShowingSiteSettings() && editor.SelectedBlock() == -1, "Site settings... shows the site, no block selected");
    Check(editor.SetSiteProperty("name", "Looks") && editor.CurrentSite().name == "Looks", "the name is written");
    Check(editor.SetSiteProperty("url", "https://looks.example/") && editor.CurrentSite().url == "https://looks.example",
          "the address loses its trailing slash");
    Check(editor.SetSiteProperty("tagline", "A tagline") && editor.SetSiteProperty("language", "de") &&
              editor.SetSiteProperty("owner", "Looks Ltd") && editor.CurrentSite().tagline == "A tagline" &&
              editor.CurrentSite().language == "de" && editor.CurrentSite().owner == "Looks Ltd",
          "tagline, language and owner are written");
    Check(!editor.SetSiteProperty("colour", "red"), "an unknown setting is refused");
    editor.ShowPage("home");
    editor.ShowSiteSettings();
    editor.SelectBlock(0);
    Check(!editor.IsShowingSiteSettings() && editor.SelectedBlock() == 0, "selecting a block leaves the settings");
    editor.ShowSiteSettings();
    editor.ShowPage("home");
    Check(!editor.IsShowingSiteSettings(), "and so does showing a page");
}

static void TestEditor() {
    std::printf("The editor without a window\n");
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() /
        ("ultrapress-editor-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    fs::create_directories(dir, ec);
    std::vector<std::string> errors;
    Check(SaveSite(UltraCanvas::PathToUtf8(dir), CreateStarterSite("Edit", "https://edit.example"), errors), "a site to edit");

    Site site;
    Check(LoadSite(UltraCanvas::PathToUtf8(dir), site, errors), "it loads");
    EditorWindow editor(site, UltraCanvas::PathToUtf8(dir));
    editor.ShowPage("home");
    Check(editor.CurrentPage() == "home" && editor.SelectedBlock() == -1, "the front page is shown, no block selected");
    Check(editor.CurrentSite().FindPage("home")->blocks.size() == 5, "five blocks to start");

    editor.AddBlock("quote");
    Check(editor.CurrentSite().FindPage("home")->blocks.size() == 6 && editor.SelectedBlock() == 5 &&
              editor.CurrentSite().FindPage("home")->blocks[5].type == "quote",
          "a block is appended and selected when none was selected");
    editor.SelectBlock(0);
    editor.AddBlock("cta");
    const Page* home = editor.CurrentSite().FindPage("home");
    Check(home->blocks.size() == 7 && home->blocks[1].type == "cta" && editor.SelectedBlock() == 1,
          "a block is inserted after the selected one");
    Check(ValidateSite(editor.CurrentSite()).empty(), "new blocks carry defaults that validate");
    editor.AddBlock("no-such-block");
    Check(editor.CurrentSite().FindPage("home")->blocks.size() == 7, "an unknown type adds nothing");

    editor.MoveBlock(1, 1);
    home = editor.CurrentSite().FindPage("home");
    Check(home->blocks[2].type == "cta" && home->blocks[1].type == "text" && editor.SelectedBlock() == 2, "a block moves down and stays selected");
    editor.MoveBlock(0, -1);
    Check(editor.CurrentSite().FindPage("home")->blocks[0].type == "hero", "the first block cannot move up");
    editor.RemoveBlock(2);
    home = editor.CurrentSite().FindPage("home");
    Check(home->blocks.size() == 6 && home->blocks[2].type == "features", "a block is removed");
    editor.RemoveBlock(99);
    Check(editor.CurrentSite().FindPage("home")->blocks.size() == 6, "an index past the end removes nothing");

    std::printf("Text edited in place\n");
    editor.ShowPage("home");
    editor.SelectBlock(-1);
    const RenderedPage& shown = editor.Shown();
    Check(!shown.bindings.empty(), "the preview is rendered with bindings: " + std::to_string(shown.bindings.size()));
    int titleBinding = -1;
    for (size_t i = 0; i < shown.bindings.size(); ++i) {
        if (shown.bindings[i].blockPath == "blocks[0]" && shown.bindings[i].where.property == "title") titleBinding = static_cast<int>(i);
    }
    Check(titleBinding >= 0 && shown.bindings[static_cast<size_t>(titleBinding)].text == "Edit" &&
              !shown.bindings[static_cast<size_t>(titleBinding)].multiline &&
              shown.bindings[static_cast<size_t>(titleBinding)].slot && shown.bindings[static_cast<size_t>(titleBinding)].element,
          "the hero's title is a single-line binding with its slot and label");
    int leadBinding = -1;
    for (size_t i = 0; i < shown.bindings.size(); ++i) {
        if (shown.bindings[i].blockPath == "blocks[0]" && shown.bindings[i].where.property == "text" && shown.bindings[i].where.paragraph == 0)
            leadBinding = static_cast<int>(i);
    }
    Check(leadBinding >= 0 && shown.bindings[static_cast<size_t>(leadBinding)].multiline, "the hero's lead is a paragraph binding, multi-line");
    Check(shown.bindings[static_cast<size_t>(titleBinding)].slot->GetChildren().size() == 1, "the slot holds the label");

    editor.BeginTextEdit(titleBinding);
    Check(editor.IsEditingText() && editor.SelectedBlock() == 0, "a click on the title starts an edit and selects the hero");
    const auto slot = editor.Shown().bindings[static_cast<size_t>(titleBinding)].slot;
    Check(slot->GetChildren().size() == 1 && std::dynamic_pointer_cast<UltraCanvas::UltraCanvasTextInput>(slot->GetChildren()[0]) != nullptr,
          "the label gave way to a text input");
    editor.CancelTextEdit();
    Check(!editor.IsEditingText() && slot->GetChildren().size() == 1 &&
              std::dynamic_pointer_cast<UltraCanvas::UltraCanvasLabel>(slot->GetChildren()[0]) != nullptr,
          "Escape puts the label back");
    editor.BeginTextEdit(titleBinding);
    Check(editor.CommitTextEdit("Edited in place") && !editor.IsEditingText() &&
              editor.CurrentSite().FindPage("home")->blocks[0].Text("title") == "Edited in place",
          "Enter writes the title into the block");
    Check(FindLabel(editor.Shown().root, "Edited in place") != nullptr, "and the page shows it");
    editor.BeginTextEdit(leadBinding);
    Check(std::dynamic_pointer_cast<UltraCanvas::UltraCanvasTextArea>(
              editor.Shown().bindings[static_cast<size_t>(leadBinding)].slot->GetChildren()[0]) != nullptr,
          "a paragraph gets an area");
    Check(editor.CommitTextEdit("A new first paragraph.") &&
              editor.CurrentSite().FindPage("home")->blocks[0].Text("text").rfind("A new first paragraph.", 0) == 0,
          "the paragraph is written back: " + editor.CurrentSite().FindPage("home")->blocks[0].Text("text"));
    editor.BeginTextEdit(leadBinding);
    Check(!editor.CommitTextEdit("A new first paragraph.") && !editor.IsEditingText(), "the same text again is a cancel, not a change");
    editor.BeginTextEdit(999);
    Check(!editor.IsEditingText(), "a binding past the end starts nothing");
    int questionBinding = -1;
    for (size_t i = 0; i < editor.Shown().bindings.size(); ++i) {
        const TextBinding& b = editor.Shown().bindings[i];
        if (b.where.property == "items" && b.where.key == "q" && b.where.item == 0) questionBinding = static_cast<int>(i);
    }
    Check(questionBinding >= 0 && std::dynamic_pointer_cast<UltraCanvas::UltraCanvasButton>(
                                      editor.Shown().bindings[static_cast<size_t>(questionBinding)].element) != nullptr,
          "the FAQ's first question is a binding whose element is its button");
    editor.BeginTextEdit(questionBinding);
    Check(editor.IsEditingText() && editor.CommitTextEdit("Is it edited?") &&
              editor.CurrentSite().FindPage("home")->blocks[editor.SelectedBlock()].Items("items")[0]["q"].GetString() == "Is it edited?",
          "and it is edited in place like the rest");

    std::printf("Rich text edited in place\n");
    editor.SelectBlock(-1);
    editor.AddBlock("richtext");
    Check(editor.SetProperty("html", "<p>Hello <b>there</b></p>"), "a richtext block with HTML");
    int richBinding = -1;
    for (size_t i = 0; i < editor.Shown().bindings.size(); ++i) {
        if (editor.Shown().bindings[i].rich) richBinding = static_cast<int>(i);
    }
    Check(richBinding >= 0 && editor.Shown().bindings[static_cast<size_t>(richBinding)].where.property == "html" &&
              editor.Shown().bindings[static_cast<size_t>(richBinding)].text == "<p>Hello <b>there</b></p>",
          "the richtext block is a binding of its HTML");
    editor.BeginTextEdit(richBinding);
    {
        const auto& children = editor.Shown().bindings[static_cast<size_t>(richBinding)].slot->GetChildren();
        bool rich = false, toolbar = false;
        for (const auto& child : children) {
            rich = rich || std::dynamic_pointer_cast<UltraCanvas::UltraCanvasRichTextEdit>(child) != nullptr;
            toolbar = toolbar || std::dynamic_pointer_cast<UltraCanvas::UltraCanvasToolbar>(child) != nullptr;
        }
        Check(editor.IsEditingText() && rich, "the slot holds the rich text editor");
        Check(toolbar && children.size() == 3 && std::dynamic_pointer_cast<UltraCanvas::UltraCanvasToolbar>(children[0]) != nullptr,
              "with its toolbar above it and the buttons below");
    }
    editor.CommitTextEdit();   // what the editor's document gives back, whether or not it reads as a change
    Check(!editor.IsEditingText(), "Done closes the editor");
    const std::string roundTrip = editor.CurrentSite().FindPage("home")->blocks[editor.SelectedBlock()].Text("html");
    Check(roundTrip.find("Hello") != std::string::npos && roundTrip.find("<b>there</b>") != std::string::npos,
          "the HTML survives the editor's document and back: " + roundTrip);
    editor.BeginTextEdit(richBinding);
    Check(editor.CommitTextEdit("<p>Changed</p>") && editor.CurrentSite().FindPage("home")->blocks[editor.SelectedBlock()].Text("html") == "<p>Changed</p>",
          "Done writes the editor's HTML into the block");
    editor.BeginTextEdit(richBinding);
    editor.CancelTextEdit();
    Check(!editor.IsEditingText() && editor.Shown().bindings[static_cast<size_t>(richBinding)].slot->GetChildren().size() == 2,
          "Cancel puts the content and its handle back");
    editor.RemoveBlock(editor.SelectedBlock());   // the page as the checks below expect it

    std::printf("The editor's media library\n");
    Check(editor.Media().empty(), "no media to start");
    const fs::path source = dir / "A Photo.PNG";
    {
        // A real 1x1 PNG: the preview loads the picture once it is set.
        std::ofstream png(source, std::ios::binary);
        const unsigned char bytes[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
                                       0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4,
                                       0x89, 0x00, 0x00, 0x00, 0x0A, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0x00, 0x01, 0x00, 0x00,
                                       0x05, 0x00, 0x01, 0x0D, 0x0A, 0x2D, 0xB4, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE,
                                       0x42, 0x60, 0x82};
        png.write(reinterpret_cast<const char*>(bytes), sizeof bytes);
    }
    std::string mediaPath, error;
    Check(editor.AddMedia(UltraCanvas::PathToUtf8(source), mediaPath, error) && mediaPath == "media/a-photo.png",
          "a picture is added under a clean name: " + mediaPath + " " + error);
    Check(editor.Media().size() == 1 && editor.Media()[0].usedBy == 0, "it is listed, unused");
    editor.SelectBlock(0);
    Check(editor.SetProperty("picture", mediaPath), "the hero's picture is set to it");
    Check(editor.Media()[0].usedBy == 1 && editor.CurrentSite().FindPage("home")->blocks[0].Text("picture") == mediaPath,
          "and the library counts the use");
    Check(!editor.RemoveMediaFile(mediaPath, error) && error.find("is used by home") != std::string::npos,
          "a used picture is not removed: " + error);
    Check(editor.SetProperty("picture", "") && editor.RemoveMediaFile(mediaPath, error) && editor.Media().empty(),
          "unused, it is: " + error);
    editor.SelectBlock(-1);
    Check(!editor.SetProperty("picture", "x"), "no block selected, nothing set");

    Check(editor.Save(), "the site saves");
    Site saved;
    Check(LoadSite(UltraCanvas::PathToUtf8(dir), saved, errors) && saved.FindPage("home")->blocks.size() == 6 &&
              saved.FindPage("home")->blocks[5].type == "quote",
          "the saved site has the edits");
    editor.ShowPage("about");
    Check(editor.CurrentPage() == "about", "another page can be shown");
    editor.ShowPage("missing");
    editor.AddBlock("text");
    Check(editor.CurrentPage() == "missing" && ValidateSite(editor.CurrentSite()).empty(), "a page that does not exist takes no block");
    fs::remove_all(dir, ec);
}

// The start window's page, without a window: what it says, the sites opened
// last as tiles, a gone one said and dropped, an existing one handed over,
// the name field filled from the folder that was given.
static void TestStartWindow() {
    namespace fs = std::filesystem;
    std::printf("The start window\n");
    std::error_code ec;
    const fs::path dir = fs::temp_directory_path() /
        ("ultrapress-start-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const fs::path shop = dir / "my-shop";
    fs::create_directories(shop, ec);
    WriteTextFile(UltraCanvas::PathToUtf8(shop / "site.json"), "{}\n");
    const std::string shopDir = UltraCanvas::PathToUtf8(shop);
    const std::string goneDir = UltraCanvas::PathToUtf8(dir / "gone");

    StartWindow start;
    std::vector<std::string> chosen, gone;
    start.onSiteChosen = [&chosen](const std::string& siteDir) { chosen.push_back(siteDir); return std::string(); };
    start.onSiteGone = [&gone](const std::string& siteDir) { gone.push_back(siteDir); };
    const std::string hint = "No site is open yet. Open a site folder, or create a new site.";
    auto page = start.BuildPage(hint, "", {shopDir, goneDir});
    Check(page != nullptr && page->Width() == 980 && page->SideWidth() == 260 && page->PreferredHeight() > 300 &&
              page->PreferredHeight() < 800,
          "the page is 980 wide, the title in a column at the left, and about a window tall: " +
              std::to_string(page ? page->PreferredHeight() : 0));
    Check(FindLabel(page, "UltraPress") != nullptr && FindLabel(page, hint) != nullptr &&
              FindLabel(page, "Opened last") != nullptr && FindLabel(page, "A new site") != nullptr &&
              FindLabel(page, "Site name") != nullptr,
          "the title, the hint, both headings and the name caption are on it");
    Check(FindButton(page, "Open a site folder\xE2\x80\xA6") != nullptr && FindButton(page, "Create it in a folder\xE2\x80\xA6") != nullptr,
          "and the two buttons");
    Check(start.SiteName() == "My site", "the name field offers \"My site\" with no folder given");

    std::shared_ptr<UltraCanvas::UltraCanvasCard> shopButton, goneButton;
    Walk(page, [&](const auto& element) {
        if (auto card = std::dynamic_pointer_cast<UltraCanvas::UltraCanvasCard>(element)) {
            if (card->GetTooltip() == shopDir) shopButton = card;
            if (card->GetTooltip() == goneDir) goneButton = card;
        }
    });
    Check(shopButton != nullptr && goneButton != nullptr && FindLabel(page, "my-shop") != nullptr,
          "the sites opened last are tiles, the folder name under each, the whole path as tooltip");
    if (shopButton && shopButton->onClick) shopButton->onClick();
    Check(chosen == std::vector<std::string>{shopDir} && gone.empty(), "the one holding a site is handed over");
    if (goneButton && goneButton->onClick) goneButton->onClick();
    Check(chosen.size() == 1 && gone == std::vector<std::string>{goneDir}, "the one holding none is dropped");
    auto status = FindById<UltraCanvas::UltraCanvasLabel>(page, "Start.status");
    Check(status != nullptr && status->GetText().find("holds no site any more") != std::string::npos, "and said so");

    StartWindow refused;
    refused.onSiteChosen = [](const std::string&) { return std::string("written by a newer UltraPress"); };
    auto refusedPage = refused.BuildPage("x", "", {shopDir});
    std::shared_ptr<UltraCanvas::UltraCanvasCard> again;
    Walk(refusedPage, [&](const auto& element) {
        if (auto card = std::dynamic_pointer_cast<UltraCanvas::UltraCanvasCard>(element)) {
            if (card->GetTooltip() == shopDir) again = card;
        }
    });
    if (again && again->onClick) again->onClick();
    auto refusedStatus = FindById<UltraCanvas::UltraCanvasLabel>(refusedPage, "Start.status");
    Check(refusedStatus != nullptr && refusedStatus->GetText() == "written by a newer UltraPress",
          "what the editor answers is shown on the page");

    // A folder of HTML pages - a website that already exists - is opened too.
    const fs::path web = dir / "old-site";
    fs::create_directories(web, ec);
    WriteTextFile(UltraCanvas::PathToUtf8(web / "index.html"), "<html><body><p>Hello</p></body></html>\n");
    const std::string webDir = UltraCanvas::PathToUtf8(web);
    StartWindow existing;
    std::vector<std::string> opened, dropped;
    existing.onSiteChosen = [&opened](const std::string& siteDir) { opened.push_back(siteDir); return std::string(); };
    existing.onSiteGone = [&dropped](const std::string& siteDir) { dropped.push_back(siteDir); };
    auto existingPage = existing.BuildPage("x", "", {webDir});
    std::shared_ptr<UltraCanvas::UltraCanvasCard> webTile;
    Walk(existingPage, [&](const auto& element) {
        if (auto card = std::dynamic_pointer_cast<UltraCanvas::UltraCanvasCard>(element)) {
            if (card->GetTooltip() == webDir) webTile = card;
        }
    });
    if (webTile && webTile->onClick) webTile->onClick();
    Check(opened == std::vector<std::string>{webDir} && dropped.empty(), "a folder of HTML pages is handed over like a site");

    StartWindow suggested;
    auto suggestedPage = suggested.BuildPage("\"" + shopDir + "\" holds no site.", shopDir);
    Check(suggestedPage != nullptr && suggested.SiteName() == "My shop" && suggestedPage->PreferredHeight() < page->PreferredHeight(),
          "a folder given names the new site, and without a recent list the page is shorter");
    fs::remove_all(dir, ec);
}

// The website editor, without a window: an existing website's page built on
// real elements, walked by its links, a line of it edited through the field
// and without one, undone, and saved into the files - which differ from
// what they were by the words changed and nothing else.
static void TestWebsiteEditor() {
    namespace fs = std::filesystem;
    std::printf("The website editor without a window\n");
    std::error_code ec;
    const fs::path dir = fs::temp_directory_path() /
        ("ultrapress-website-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir / "css", ec);
    const std::string index =
        "<!DOCTYPE html>\n<html>\n<head>\n  <meta charset=\"utf-8\">\n  <title>Miller &amp; Sons</title>\n"
        "  <link rel=\"stylesheet\" href=\"css/style.css\">\n</head>\n<body>\n"
        "  <nav>\n    <a href=\"index.html\">Home</a>\n    <a href=\"about.html\">About us</a>\n"
        "    <a href=\"https://example.org/shop\">Shop</a>\n  </nav>\n"
        "  <h1 id=\"welcome\">Welcome to our bakery</h1>\n"
        "  <p>We bake <b>fresh bread</b> every morning &mdash; since 1921.</p>\n"
        "  <p id=\"hours\">Mon&ndash;Fri 6&ndash;18<br>Sat 7&ndash;13</p>\n</body>\n</html>\n";
    const std::string about =
        "<html><head><title>About us</title></head><body>\n<h1>About us</h1>\n<p>Four generations of bakers.</p>\n"
        "<p><a href=\"index.html#hours\">Our hours</a></p>\n</body></html>\n";
    const std::string japanese = "<html><head><meta charset=\"shift_jis\"></head><body><p>\x93\xFA\x96\x7B</p></body></html>";
    auto write = [](const fs::path& file, const std::string& bytes) {
        std::ofstream out(file, std::ios::binary);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    };
    auto read = [](const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    write(dir / "index.html", index);
    write(dir / "about.html", about);
    write(dir / "japanese.html", japanese);
    write(dir / "css" / "style.css", "h1 { color: #1d3557; font-size: 30px; }\nnav a { font-weight: bold; }\n");

    HtmlSite site;
    std::string error;
    Check(site.Open(UltraCanvas::PathToUtf8(dir), error), "the folder opens: " + error);
    HtmlSiteWindow editor(std::move(site));
    std::vector<std::string> outside;
    editor.onExternalLink = [&outside](const std::string& url) { outside.push_back(url); };

    // ----- the page, on real elements -----
    Check(editor.ShowPage("index.html") && editor.CurrentPage() == "index.html" && editor.Page() != nullptr,
          "the front page is shown");
    Check(editor.TextCount() >= 4, "its lines of text are there: " + std::to_string(editor.TextCount()));
    const int heading = editor.IndexOfText("Welcome to our bakery");
    const int paragraph = editor.IndexOfText("We bake fresh bread every morning \xE2\x80\x94 since 1921.");
    const int hours = editor.IndexOfText("Mon\xE2\x80\x93" "Fri 6\xE2\x80\x93" "18\nSat 7\xE2\x80\x93" "13");
    const int menu = editor.IndexOfText("Home About us Shop");
    Check(heading >= 0 && paragraph >= 0 && hours >= 0 && menu >= 0,
          "each line reads as a field shows it: entities read, a <br> a line, the menu one line");
    Check(editor.FollowsLinks() && !editor.CanGoBack() && !editor.CanGoForward() && editor.ModifiedPages().empty(),
          "links are followed, nothing is changed, there is nowhere to go back to");

    // ----- a line edited through the field -----
    editor.BeginTextEdit(heading);
    Check(editor.IsEditingText(), "a click on a line opens the field");
    Check(!editor.CommitTextEdit("Welcome to our bakery") && !editor.IsEditingText() && editor.ModifiedPages().empty(),
          "the same text kept changes nothing");
    editor.BeginTextEdit(heading);
    editor.CancelTextEdit();
    Check(!editor.IsEditingText() && editor.IndexOfText("Welcome to our bakery") == heading, "Escape drops the field");
    editor.BeginTextEdit(heading);
    Check(editor.CommitTextEdit("Welcome to Miller & Sons") && !editor.IsEditingText(), "Enter keeps the text");
    Check(editor.IndexOfText("Welcome to Miller & Sons") >= 0 && editor.IndexOfText("Welcome to our bakery") < 0,
          "the page is shown again with it");
    Check(editor.ModifiedPages() == std::vector<std::string>{"index.html"} && read(dir / "index.html") == index,
          "the page is changed, its file not yet");
    // ... and without one; a field left open is kept by the next thing done.
    Check(editor.SetText(editor.IndexOfText("We bake fresh bread every morning \xE2\x80\x94 since 1921."),
                         "We bake fresh rolls every morning \xE2\x80\x94 since 1921."), "a line set without a field");
    editor.BeginTextEdit(editor.IndexOfText("Mon\xE2\x80\x93" "Fri 6\xE2\x80\x93" "18\nSat 7\xE2\x80\x93" "13"));
    Check(editor.IsEditingText(), "a field is open");

    // ----- walking the site by its links -----
    editor.FollowLink("about.html");
    Check(editor.CurrentPage() == "about.html" && !editor.IsEditingText() && editor.CanGoBack(),
          "the menu's link shows the page it leads to");
    Check(editor.IndexOfText("Four generations of bakers.") >= 0, "... its text on labels");
    Check(editor.SetText(editor.IndexOfText("About us"), "Our story"), "a line of the second page is changed");
    editor.FollowLink("https://example.org/shop");
    editor.FollowLink("mailto:anna@example.org");
    editor.FollowLink("javascript:alert(1)");
    Check(outside == std::vector<std::string>({"https://example.org/shop", "mailto:anna@example.org"}) &&
              editor.CurrentPage() == "about.html",
          "an address outside the folder goes to the system, a script nowhere");
    editor.FollowLink("gone.html");
    Check(editor.CurrentPage() == "about.html" && editor.StatusLine().find("not in the folder") != std::string::npos,
          "a link to nothing is said: " + editor.StatusLine());
    editor.FollowLink("index.html#hours");
    Check(editor.CurrentPage() == "index.html" && editor.IndexOfText("Welcome to Miller & Sons") >= 0,
          "back on the first page, its unsaved change is still there");
    editor.GoBack();
    Check(editor.CurrentPage() == "about.html" && editor.CanGoForward() && editor.IndexOfText("Our story") >= 0, "Back goes back");
    editor.GoForward();
    Check(editor.CurrentPage() == "index.html" && !editor.CanGoForward(), "Forward goes forward");
    Check(editor.ModifiedPages() == std::vector<std::string>({"about.html", "index.html"}), "two pages are changed");

    // A click on a link: followed, or - the menu's words - edited.
    auto linkLabels = [&]() {
        int withLinks = 0, following = 0;
        Walk(editor.PageRoot(), [&](const auto& element) {
            if (auto label = std::dynamic_pointer_cast<UltraCanvas::UltraCanvasLabel>(element)) {
                if (label->GetTextLinks().empty()) return;
                ++withLinks;
                if (label->onLinkActivated) ++following;
            }
        });
        return std::make_pair(withLinks, following);
    };
    Check(linkLabels().first >= 1 && linkLabels().first == linkLabels().second, "every link is followed on a click");
    editor.SetFollowLinks(false);
    Check(linkLabels().second == 0, "... or none, and the click edits its text");
    Check(editor.SetText(editor.IndexOfText("Home About us Shop"), "Home About Shop"), "the menu's words are edited");
    editor.SetFollowLinks(true);

    // ----- undo, the title, save -----
    Check(editor.Undo() && editor.IndexOfText("Home About us Shop") >= 0, "Undo takes the last change of the page back");
    Check(editor.Redo() && editor.IndexOfText("Home About Shop") >= 0, "Redo brings it back");
    Check(editor.SetPageTitle("Miller & Sons, bakers") && editor.Page()->Title() == "Miller & Sons, bakers", "the title is changed");
    Check(!editor.SetPageTitle("Miller & Sons, bakers"), "the same title changes nothing");
    Check(editor.IndexOfText("Welcome to Miller & Sons") >= 0, "the lines are still the page's after its title changed");
    Check(editor.Save() && editor.ModifiedPages().empty(), "Save writes every changed page: " + editor.StatusLine());
    std::string expected = index;
    auto swap = [&expected](const std::string& from, const std::string& to) {
        const size_t at = expected.find(from);
        if (at != std::string::npos) expected.replace(at, from.size(), to);
    };
    swap("<title>Miller &amp; Sons</title>", "<title>Miller &amp; Sons, bakers</title>");
    swap(">About us</a>", ">About</a>");
    swap("Welcome to our bakery", "Welcome to Miller &amp; Sons");
    swap("<b>fresh bread</b>", "<b>fresh rolls</b>");
    Check(read(dir / "index.html") == expected, "the file differs by the words changed and nothing else");
    std::string expectedAbout = about;
    expectedAbout.replace(expectedAbout.find("<h1>About us</h1>"), 17, "<h1>Our story</h1>");
    Check(read(dir / "about.html") == expectedAbout, "... and so does the second page's");
    Check(editor.StatusLine().find("2") != std::string::npos, "the status says how many: " + editor.StatusLine());

    // Read again from its file, a page drops what was not saved.
    Check(editor.SetText(editor.IndexOfText("Welcome to Miller & Sons"), "Changed and dropped"), "one more change");
    editor.ReloadPage();
    Check(editor.ModifiedPages().empty() && editor.IndexOfText("Welcome to Miller & Sons") >= 0, "the file read again drops it");

    // A page in a charset that cannot be written back is shown, not edited.
    Check(editor.ShowPage("japanese.html") && !editor.Page()->CanEdit() &&
              editor.StatusLine().find("shift_jis") != std::string::npos,
          "a Shift_JIS page is shown, and said to be read-only: " + editor.StatusLine());
    Check(editor.TextCount() == 1 && !editor.SetText(0, "x") && !editor.IsEditingText() && editor.ModifiedPages().empty(),
          "... and no field opens on it");
    Check(!editor.ShowPage("nowhere.html") && editor.CurrentPage() == "japanese.html", "a page that is not there is not shown");
    fs::remove_all(dir, ec);
}

int main() {
    // The preview loads pictures through libvips, which the application
    // initialises at start-up (UltraCanvasApplication::Initialize); a test
    // without an application does it here.
    UltraCanvas::UCImage::InitializeImageSubsysterm("UltraPressRenderTests");
    TestStarterSite();
    TestEveryBlock();
    TestPaletteAndExample();
    TestLook();
    TestEditor();
    TestStartWindow();
    TestWebsiteEditor();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
