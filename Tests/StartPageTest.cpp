// Tests/StartPageTest.cpp
// UltraCanvasStartPage without a window: the parts are laid out top to
// bottom in the order they are added, the preferred height grows by what
// each part takes, the recent entries become buttons that hand back the
// whole entry, the action is as wide as the column, a section sits at the
// margin at the height asked for or grows with the rows put in it, and
// the status line takes the theme's error colour for an error and the
// muted one otherwise. Headless.
// Version: 1.7.0 - a recent tile's name whole and in the theme's font; the rows fitted again on a theme change
// Version: 1.6.0 - SetLogo: the logo above the title
// Version: 1.5.0 - on Windows the process ends without its DLL unload
// Version: 1.4.0 - StartPageRecentTiles: a name of the caller's under a tile
// Version: 1.3.0 - AddActionBeside; the recent files in a scrolled box
// Version: 1.2.0 - the title in a column at the left; the recent files and a choice as tiles
// Version: 1.1.0 - the rows a section is laid out with
// Version: 1.0.0
// Author: UltraCanvas Framework
#include "UltraCanvasButton.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasStartPage.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "TestProcessExit.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int g_checks = 0;
static int g_failures = 0;

static void Check(bool condition, const std::string& what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }
}

static bool Check_BesideNone(const std::shared_ptr<UltraCanvasStartPage>& page) {
    return page->AddActionBeside("x", [] {}) == nullptr;
}

template <typename T>
static std::vector<std::shared_ptr<T>> ChildrenOf(const std::shared_ptr<UltraCanvasContainer>& page) {
    std::vector<std::shared_ptr<T>> found;
    for (const auto& child : page->GetChildren()) {
        if (auto typed = std::dynamic_pointer_cast<T>(child)) found.push_back(typed);
    }
    return found;
}

static std::shared_ptr<UltraCanvasLabel> LabelWithText(const std::shared_ptr<UltraCanvasContainer>& page, const std::string& text) {
    for (const auto& label : ChildrenOf<UltraCanvasLabel>(page)) {
        if (label->GetText() == text) return label;
    }
    return nullptr;
}

int main() {
    std::printf("An empty page\n");
    auto page = std::make_shared<UltraCanvasStartPage>("start", 620);
    page->SetTitle("UltraPress");
    page->SetHint("No site is open yet.");
    Check(page->Width() == 620 && page->ContentWidth() == 620 - 2 * UltraCanvasStartPage::Margin(),
          "the page is as wide as asked, the column two margins narrower");
    const int empty = page->PreferredHeight();
    Check(empty > 2 * UltraCanvasStartPage::Margin() && static_cast<int>(page->GetHeight()) == empty,
          "the title and the hint alone have a height, and the page is that tall");
    Check(LabelWithText(page, "UltraPress") != nullptr && LabelWithText(page, "No site is open yet.") != nullptr,
          "the title and the hint are labels on the page");
    Check(LabelWithText(page, "UltraPress")->GetX() == UltraCanvasStartPage::Margin() &&
              LabelWithText(page, "No site is open yet.")->GetY() > LabelWithText(page, "UltraPress")->GetY(),
          "the title at the margin, the hint under it");

    std::printf("The recent entries\n");
    page->SetRecent("Opened last", {}, [](const std::string&) {});
    Check(page->PreferredHeight() == empty && ChildrenOf<UltraCanvasButton>(page).empty(),
          "an empty list adds nothing, not even its heading");
    std::vector<std::string> entries;
    for (int i = 0; i < 7; ++i) entries.push_back("/home/erika/sites/site" + std::to_string(i));
    std::string picked;
    page->SetRecent("Opened last", entries, [&picked](const std::string& entry) { picked = entry; });
    const auto recent = ChildrenOf<UltraCanvasButton>(page);
    Check(recent.size() == 5, "five of seven entries become buttons");
    Check(LabelWithText(page, "Opened last") != nullptr, "under their heading");
    Check(recent.size() == 5 && recent[0]->GetTooltip() == entries[0] &&
              recent[0]->GetText().find("site0") == 0 && recent[0]->GetText().find(entries[0]) != std::string::npos,
          "a button shows the last path part and the whole entry, the whole entry as its tooltip");
    Check(recent.size() == 5 && recent[0]->GetStyle().ellipsize == EllipsizeMode::EllipsizeMiddle &&
              recent[0]->GetStyle().textAlign == TextAlignment::Left,
          "a long entry loses its middle, not its end, and reads from the left");
    Check(recent.size() == 5 && static_cast<int>(recent[0]->GetWidth()) == page->ContentWidth() &&
              recent[4]->GetY() > recent[0]->GetY(),
          "the buttons are as wide as the column, one under the other");
    if (recent.size() == 5 && recent[3]->onClick) recent[3]->onClick();
    Check(picked == entries[3], "a click hands back the whole entry: " + picked);
    const int afterRecent = page->PreferredHeight();
    Check(afterRecent > empty, "the page grew for them");

    std::printf("The action\n");
    bool opened = false;
    auto action = page->AddAction("Open a site folder\xE2\x80\xA6", [&opened]() { opened = true; },
                                  "A folder with a site.json in it.");
    Check(action != nullptr && static_cast<int>(action->GetWidth()) == page->ContentWidth() &&
              action->GetX() == UltraCanvasStartPage::Margin() && action->GetY() >= afterRecent - UltraCanvasStartPage::Margin(),
          "the action is a button as wide as the column, under the recent entries");
    Check(action != nullptr && action->GetStyle().fontWeight == FontWeight::Bold, "the primary action is bold");
    if (action && action->onClick) action->onClick();
    Check(opened, "and its click reaches the callback");
    Check(LabelWithText(page, "A folder with a site.json in it.") != nullptr, "the note is a label under it");
    const int afterAction = page->PreferredHeight();
    Check(afterAction > afterRecent, "the page grew for the action and its note");
    auto plain = page->AddAction("Something else", []() {}, "", false);
    Check(plain != nullptr && plain->GetStyle().fontWeight != FontWeight::Bold &&
              page->PreferredHeight() - afterAction < afterAction - afterRecent,
          "a secondary action without a note is not bold and takes less room");
    const int beforeSection = page->PreferredHeight();

    std::printf("A section\n");
    auto section = page->AddSection("A new site", 90);
    Check(section != nullptr && section->GetX() == UltraCanvasStartPage::Margin() &&
              static_cast<int>(section->GetWidth()) == page->ContentWidth() && static_cast<int>(section->GetHeight()) == 90,
          "the section is a container at the margin, as wide as the column, as tall as asked");
    Check(LabelWithText(page, "A new site") != nullptr && section != nullptr &&
              LabelWithText(page, "A new site")->GetY() < section->GetY(),
          "its heading sits above it");
    Check(page->PreferredHeight() >= beforeSection + 90 + 24, "the page grew by the section and its heading");
    section->AddChild(CreateLabel("field", 0, 0, 100, 20, "Name"));
    Check(section->GetChildren().size() == 1, "the application's fields go into it");

    std::printf("A section laid out by the page\n");
    auto laid = std::make_shared<UltraCanvasStartPage>("laid", 560);
    const int bare = laid->PreferredHeight();
    Check(laid->AddField("Nothing", CreateLabel("x", 0, 0, 10, 10, ""), 100) == -1 && laid->AddNote("x") == nullptr &&
              laid->AddButton("x", []() {}) == nullptr && laid->PreferredHeight() == bare,
          "without a section the row calls add nothing");
    auto fields = laid->AddSection("Neue Buchhaltung anlegen");
    const int sectionY = static_cast<int>(fields->GetY());
    Check(fields != nullptr && static_cast<int>(fields->GetHeight()) == 0 && laid->PreferredHeight() == bare + 24 + 6 + 8,
          "a section without a height is empty, and the page has its heading only");
    auto firma = CreateTextInput("firma", 0, 0, 0, 0);
    Check(laid->AddField("Firma", firma, 190) == 0, "the first row is at the section's top");
    Check(firma->GetX() == 190 && firma->GetY() == 0 && static_cast<int>(firma->GetWidth()) == laid->ContentWidth() - 190 &&
              static_cast<int>(firma->GetHeight()) == UltraCanvasStartPage::RowHeight(),
          "an input without a size gets the rest of the column, a row tall");
    Check(static_cast<int>(fields->GetHeight()) == UltraCanvasStartPage::RowHeight() &&
              laid->PreferredHeight() == bare + 24 + 6 + UltraCanvasStartPage::RowHeight() + 8,
          "the section and the page grew by the row");
    auto caption = LabelWithText(fields, "Firma");
    Check(caption != nullptr && caption->GetX() == 0 && caption->GetY() == 0 && static_cast<int>(caption->GetWidth()) == 190,
          "the caption is a label at the left, as wide as asked");
    auto picker = CreateTextInput("beginn", 0, 0, 160, 28);
    const int second = laid->AddField("Geschäftsjahr beginnt am", picker, 190);
    Check(second == UltraCanvasStartPage::RowHeight() + 10 && picker->GetX() == 190 && picker->GetY() == second &&
              static_cast<int>(picker->GetWidth()) == 160 && static_cast<int>(picker->GetHeight()) == 28,
          "the next row is a gap lower, and an input with a size keeps it");
    const int beforeNote = static_cast<int>(fields->GetHeight());
    auto note = laid->AddNote("Anschrift und Bankverbindung lassen sich später ergänzen.", 36);
    Check(note != nullptr && note->GetY() == beforeNote + 10 && static_cast<int>(note->GetWidth()) == laid->ContentWidth() &&
              static_cast<int>(note->GetHeight()) == 36 && note->GetFollowTheme(),
          "a note is a muted label across the section, as tall as asked");
    bool created = false;
    auto button = laid->AddButton("Anlegen und speichern unter ...", [&created]() { created = true; }, 300);
    Check(button != nullptr && static_cast<int>(button->GetWidth()) == 300 && button->GetX() == 0 &&
              static_cast<int>(button->GetHeight()) == UltraCanvasStartPage::RowHeight() &&
              button->GetStyle().fontWeight != FontWeight::Bold,
          "a button is as wide as asked, not bold");
    if (button && button->onClick) button->onClick();
    Check(created, "and its click reaches the callback");
    auto wide = laid->AddButton("Wide", []() {});
    Check(wide != nullptr && static_cast<int>(wide->GetWidth()) == laid->ContentWidth(), "or as wide as the column");
    Check(fields->GetChildren().size() == 7 && static_cast<int>(fields->GetHeight()) == static_cast<int>(wide->GetY()) + UltraCanvasStartPage::RowHeight() &&
              laid->PreferredHeight() == sectionY + static_cast<int>(fields->GetHeight()) + 8 + UltraCanvasStartPage::Margin(),
          "every row is in the section, which ends under the last, the page 8 px under it");
    laid->AddStatusLine();
    Check(laid->AddField("Late", CreateTextInput("late", 0, 0, 0, 0), 100) == -1, "after the status line the section is closed");
    laid->AddSection("Placed by hand", 90);
    Check(laid->AddNote("x") == nullptr, "and a section with a height is the application's to lay out");

    std::printf("The status line\n");
    const int beforeStatus = page->PreferredHeight();
    auto status = page->AddStatusLine();
    Check(status != nullptr && status->GetText().empty() && page->PreferredHeight() > beforeStatus,
          "the status line is an empty label that takes room");
    page->Say("The folder could not be read.", true);
    Check(status != nullptr && status->GetText() == "The folder could not be read." &&
              status->GetStyle().textColor == UltraCanvasTheme::Current().roles.danger && !status->GetFollowTheme(),
          "an error is said in the theme's error colour");
    page->Say("Creating the site\xE2\x80\xA6", false);
    Check(status != nullptr && status->GetText() == "Creating the site\xE2\x80\xA6" && status->GetFollowTheme(),
          "a plain message follows the theme again");
    Check(static_cast<int>(page->GetHeight()) == page->PreferredHeight(), "the page is always exactly its preferred height");

    std::printf("Said before any status line\n");
    auto late = std::make_shared<UltraCanvasStartPage>("late", 400);
    const int before = late->PreferredHeight();
    late->Say("Too early", true);
    Check(late->PreferredHeight() > before && ChildrenOf<UltraCanvasLabel>(late).size() == 3,
          "Say without a status line adds one");

    std::printf("The title in a column at the left\n");
    {
        auto wide = std::make_shared<UltraCanvasStartPage>("wide", 1100, 260);
        wide->SetTitle("UltraOffice");
        wide->SetHint("Documents, spreadsheets and presentations in one window.");
        Check(wide->SideWidth() == 260 && wide->ContentLeft() == UltraCanvasStartPage::Margin() + 260 + UltraCanvasStartPage::SideGap() &&
                  wide->ContentWidth() == 1100 - wide->ContentLeft() - UltraCanvasStartPage::Margin(),
              "the content column starts after the title's column and the gap");
        auto title = ChildrenOf<UltraCanvasLabel>(wide);
        Check(!title.empty() && static_cast<int>(title[0]->GetX()) == UltraCanvasStartPage::Margin() &&
                  static_cast<int>(title[0]->GetWidth()) == 260,
              "the title sits in its own column at the margin");
        const int heightBefore = wide->PreferredHeight();
        Check(heightBefore > UltraCanvasStartPage::Margin() + 100, "the page is at least as tall as the title's column");

        // The recent files as tiles: one row of six of the seven, each handing
        // back its whole entry.
        std::vector<std::string> files;
        for (int i = 1; i <= 7; ++i) files.push_back("/home/erika/Brief " + std::to_string(i) + ".odt");
        std::string picked;
        wide->SetRecentTiles("Recent", files, [&picked](const std::string& path) { picked = path; }, 6, 6);
        std::vector<UltraCanvasCard*> recent;
        for (int i = 0; i < 7; ++i)
            if (auto* card = dynamic_cast<UltraCanvasCard*>(wide->FindChildById("wide.recent" + std::to_string(i)))) recent.push_back(card);
        Check(recent.size() == 6, "six of the seven entries are tiles");
        // Laid out by the flex row they are in (the window test sees them in
        // one row): here, each is a sixth of the column wide.
        bool sixth = recent.size() == 6;
        for (auto* card : recent) sixth = sixth && static_cast<int>(card->size.width.value) == wide->TileWidth(6);
        Check(sixth && 6 * wide->TileWidth(6) + 5 * UltraCanvasStartPage::TileGap() <= wide->ContentWidth(),
              "each a sixth of the column, the six fitting in one row");
        auto* heading = dynamic_cast<UltraCanvasLabel*>(wide->FindChildById("wide.recent"));
        Check(heading && static_cast<int>(heading->GetX()) == wide->ContentLeft() &&
                  static_cast<int>(heading->GetY()) == UltraCanvasStartPage::Margin(),
              "the recent files start at the top, beside the title");
        if (!recent.empty() && recent[2]->onClick) recent[2]->onClick();
        Check(picked == files[2], "a tile hands back its whole entry");
        auto* name = dynamic_cast<UltraCanvasLabel*>(wide->FindChildById("wide.recent2.name"));
        Check(name && name->GetText() == "Brief 3" && recent.size() > 2 && recent[2]->GetTooltip() == files[2],
              "under the picture the name without its extension; the tooltip has the whole path");

        // The new things as tiles with an icon each, three to a row.
        int clicked = -1;
        auto tiles = wide->AddTiles("Start something new",
                                    {{"New document", "", "An empty document", [&clicked] { clicked = 0; }},
                                     {"New spreadsheet", "", "", [&clicked] { clicked = 1; }},
                                     {"New presentation", "", "", [&clicked] { clicked = 2; }}},
                                    3);
        Check(tiles && tiles->GetChildren().size() == 3 && static_cast<int>(tiles->GetX()) == wide->ContentLeft(),
              "three tiles in the content column");
        auto* second = tiles && tiles->GetChildren().size() == 3 ? dynamic_cast<UltraCanvasCard*>(tiles->GetChildren()[1].get()) : nullptr;
        if (second && second->onClick) second->onClick();
        Check(clicked == 1 && second && static_cast<int>(second->size.width.value) == wide->TileWidth(3) &&
                  second->GetAccessibleName() == "New spreadsheet",
              "each tile is a third of the column, named by its text, and runs its action");
        Check(wide->PreferredHeight() > heightBefore && static_cast<int>(wide->GetHeight()) == wide->PreferredHeight(),
              "the page grows with the tiles");
    }

    std::printf("A button beside the action; the recent files in a scrolled box\n");
    {
        auto page2 = std::make_shared<UltraCanvasStartPage>("more", 1100, 260);
        std::vector<std::string> files;
        for (int i = 0; i < 20; ++i) files.push_back("/home/erika/File " + std::to_string(i) + ".odt");
        page2->SetRecentTiles("Recent", files, nullptr, 50, 6, nullptr, 2.5f);
        auto* box = dynamic_cast<UltraCanvasContainer*>(page2->FindChildById("more.recent-scroll"));
        int tiles = 0;
        for (int i = 0; i < 20; ++i) if (page2->FindChildById("more.recent" + std::to_string(i))) ++tiles;
        auto* tile = dynamic_cast<UltraCanvasCard*>(page2->FindChildById("more.recent0"));
        const float tileHeight = tile ? tile->size.height.value : 0.0f;
        Check(box && tiles == 20 && tileHeight > 0 &&
                  std::abs(box->GetHeight() - 2.5f * (tileHeight + static_cast<float>(UltraCanvasStartPage::TileGap()))) < 1.5f,
              "four rows in a box two and a half rows tall");
        Check(Check_BesideNone(page2), "nothing beside when the part added last is no action");
        auto open = page2->AddAction("Open a file...", [] {});
        int clicked = 0;
        auto more = page2->AddActionBeside("Show more recent files", [&clicked] { ++clicked; });
        Check(open && more && static_cast<int>(more->GetY()) == static_cast<int>(open->GetY()) &&
                  static_cast<int>(open->GetWidth()) + 10 + static_cast<int>(more->GetWidth()) == page2->ContentWidth() &&
                  static_cast<int>(more->GetX()) == page2->ContentLeft() + static_cast<int>(open->GetWidth()) + 10,
              "the second button on the action's row, at its right; the two fill the column");
        if (more && more->onClick) more->onClick();
        Check(clicked == 1, "and it runs its action");
        auto narrowPage = std::make_shared<UltraCanvasStartPage>("short", 620);
        narrowPage->SetRecentTiles("Recent", {"/a.odt", "/b.odt"}, nullptr, 6, 6, nullptr, 2.5f);
        Check(!narrowPage->FindChildById("short.recent-scroll"), "rows that fit need no box");

        // A name of the caller's under each tile.
        auto named = std::make_shared<UltraCanvasStartPage>("named", 900, 220);
        StartPageRecentTiles options;
        options.shown = 5;
        options.perRow = 5;
        options.nameFor = [](const std::string& entry) { return entry == "/a/buch.db" ? std::string("Muster GmbH") : std::string(); };
        named->SetRecentTiles("Recent", {"/a/buch.db", "/b/other.db"}, nullptr, options);
        auto* first = dynamic_cast<UltraCanvasLabel*>(named->FindChildById("named.recent0.name"));
        auto* card = dynamic_cast<UltraCanvasCard*>(named->FindChildById("named.recent0"));
        Check(first && first->GetText() == "Muster GmbH" && card && card->GetTooltip() == "/a/buch.db" &&
                  static_cast<int>(card->size.width.value) == named->TileWidth(5),
              "nameFor names the tile; the tooltip keeps the whole entry");
    }

    std::printf("The logo above the title\n");
    {
        const int margin = UltraCanvasStartPage::Margin();
        // A picture of the test's own: SVG, which the framework draws itself.
        const std::filesystem::path file = std::filesystem::temp_directory_path() / "ultracanvas-startpage-logo.svg";
        {
            std::ofstream out(file, std::ios::binary | std::ios::trunc);
            out << "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 16 16\" width=\"16\" height=\"16\">"
                   "<rect width=\"16\" height=\"16\" fill=\"#2e66bf\"/></svg>";
        }
        const std::string picture = PathToUtf8(file);
        // Beside the content: the title's column alone moves down.
        auto wide = std::make_shared<UltraCanvasStartPage>("logo", 1100, 260);
        wide->SetTitle("UltraOffice");
        wide->AddAction("Open a file", [] {});
        auto* title = dynamic_cast<UltraCanvasLabel*>(wide->FindChildById("logo.title"));
        auto* hint = dynamic_cast<UltraCanvasLabel*>(wide->FindChildById("logo.hint"));
        auto* action = dynamic_cast<UltraCanvasButton*>(wide->FindChildById("logo.action0"));
        const int titleY = title ? static_cast<int>(title->GetY()) : -1;
        const int hintY = hint ? static_cast<int>(hint->GetY()) : -1;
        const int heightBefore = wide->PreferredHeight();
        Check(wide->SetLogo(PathToUtf8(file.parent_path() / "no-such-logo.svg"), 72) == nullptr &&
                  wide->PreferredHeight() == heightBefore && title && static_cast<int>(title->GetY()) == titleY,
              "a picture that is not there adds nothing");
        auto logo = wide->SetLogo(picture, 72);
        Check(logo && wide->FindChildById("logo.logo") == logo.get() && static_cast<int>(logo->GetX()) == margin &&
                  static_cast<int>(logo->GetY()) == margin && static_cast<int>(logo->GetWidth()) == 72 &&
                  static_cast<int>(logo->GetHeight()) == 72,
              "the logo is an image at the margin where the title was, as large as asked");
        Check(logo && logo->GetAccessibleName() == "UltraOffice", "named after the title");
        Check(title && hint && static_cast<int>(title->GetY()) == titleY + 72 + 12 &&
                  static_cast<int>(hint->GetY()) == hintY + 72 + 12,
              "the title and the hint are under it, a gap lower");
        Check(action && static_cast<int>(action->GetY()) == margin && wide->PreferredHeight() == heightBefore + 72 + 12 &&
                  static_cast<int>(wide->GetHeight()) == wide->PreferredHeight(),
              "the content beside them stays at the top; the page grew by the title's column");
        wide->SetTitle("UltraOffice 2");
        Check(logo && logo->GetAccessibleName() == "UltraOffice 2", "a later title renames it");
        auto smaller = wide->SetLogo(picture, 48);
        Check(smaller && title && static_cast<int>(title->GetY()) == titleY + 48 + 12 &&
                  wide->PreferredHeight() == heightBefore + 48 + 12 && ChildrenOf<UltraCanvasImageElement>(wide).size() == 1,
              "a second logo replaces the first");
        Check(wide->SetLogo("") == nullptr && title && static_cast<int>(title->GetY()) == titleY &&
                  wide->PreferredHeight() == heightBefore && !wide->FindChildById("logo.logo"),
              "an empty path takes it away, the page as it was");

        // In one column: every part moves down with the title.
        auto narrow = std::make_shared<UltraCanvasStartPage>("one", 620);
        auto open = narrow->AddAction("Open a file", [] {});
        const int openY = static_cast<int>(open->GetY());
        const int narrowBefore = narrow->PreferredHeight();
        narrow->SetLogo(picture);
        Check(static_cast<int>(open->GetY()) == openY + 64 + 12 && narrow->PreferredHeight() == narrowBefore + 64 + 12,
              "without a side column the parts added before move down too, by the default 64 px and the gap");
        auto next = narrow->AddAction("Another", [] {}, "", false);
        Check(next && next->GetY() > open->GetY(), "and the next part goes under them");
        std::error_code ec;
        std::filesystem::remove(file, ec);
    }

    std::printf("A recent tile's name, whole and in the theme's font\n");
    {
        const UltraCanvasTheme before = UltraCanvasTheme::Current();
        auto page3 = std::make_shared<UltraCanvasStartPage>("names", 1100, 260);
        const std::string longName =
            "75245 - Vollmacht Hausverwaltung Mustermann und Partner Rechtsanwaltsgesellschaft "
            "Jahresabschlussunterlagen_und_Nebenkostenabrechnung_2026_final_ueberarbeitet";
        // Two rows of three: the long name in the first, short ones in the second.
        page3->SetRecentTiles("Recent", {"/home/erika/" + longName + ".odt", "/home/erika/Brief.odt", "/home/erika/Budget.ods",
                                         "/home/erika/a.odt", "/home/erika/b.odt"},
                              nullptr, 6, 3);
        auto open = page3->AddAction("Open a file", [] {});
        auto card = [&](int i) { return dynamic_cast<UltraCanvasCard*>(page3->FindChildById("names.recent" + std::to_string(i))); };
        auto name = [&](int i) {
            return dynamic_cast<UltraCanvasLabel*>(page3->FindChildById("names.recent" + std::to_string(i) + ".name"));
        };
        auto* grid = dynamic_cast<UltraCanvasContainer*>(page3->FindChildById("names.recent-tiles"));
        Check(name(0) && name(0)->GetText() == longName && name(0)->GetStyle().wrap == TextWrap::WrapWordChar,
              "a long name is shown whole, wrapped - inside a word too, where one is longer than a line");
        Check(name(0) && name(1) && name(0)->GetFollowTheme() &&
                  std::abs(name(0)->GetStyle().fontStyle.fontSize - before.FontSize(ThemeTextRole::Body)) < 0.01 &&
                  name(0)->GetStyle().fontStyle.fontFamily == before.Font(ThemeTextRole::Body).fontFamily,
              "in the theme's body font and size, which it follows");
        const float line = name(3) ? name(3)->size.height.value : 0.0f;
        Check(name(0) && name(3) && line > 0 && name(0)->size.height.value >= 4 * line,
              "the long name's label is as many lines tall as it has, a short one a line");
        Check(card(0) && card(1) && card(2) && card(0)->size.height.value == card(1)->size.height.value &&
                  card(1)->size.height.value == card(2)->size.height.value && name(1) &&
                  name(1)->size.height.value == name(0)->size.height.value,
              "every tile of its row is as tall as it");
        Check(card(0) && card(3) && card(4) && card(3)->size.height.value == card(4)->size.height.value &&
                  card(3)->size.height.value < card(0)->size.height.value &&
                  card(0)->size.height.value - card(3)->size.height.value == name(0)->size.height.value - line,
              "the row of short names stays short: a row is as tall as its own longest name needs");
        Check(grid && card(0) && card(3) && static_cast<int>(grid->GetHeight()) ==
                  static_cast<int>(card(0)->size.height.value + card(3)->size.height.value) + UltraCanvasStartPage::TileGap(),
              "the grid holds both rows and the gap between them");
        Check(grid && open && static_cast<int>(open->GetY()) == static_cast<int>(grid->GetY() + grid->GetHeight()) + 16 &&
                  static_cast<int>(page3->GetHeight()) == page3->PreferredHeight(),
              "the next part starts under the grid, however tall the names made it");

        // A theme with larger text: the names take its size, the rows grow
        // and what is under them moves down.
        const float nameBefore = name(0) ? name(0)->size.height.value : 0.0f;
        const int gridBefore = grid ? static_cast<int>(grid->GetHeight()) : 0;
        const int openBefore = open ? static_cast<int>(open->GetY()) : 0;
        const int pageBefore = page3->PreferredHeight();
        auto* title = dynamic_cast<UltraCanvasLabel*>(page3->FindChildById("names.title"));
        const int titleBefore = title ? static_cast<int>(title->GetY()) : -1;
        UltraCanvasTheme larger = before;
        larger.fonts.scale = 1.5;
        UltraCanvasTheme::SetCurrent(larger);
        page3->OnThemeChanged(larger);
        Check(name(0) && std::abs(name(0)->GetStyle().fontStyle.fontSize - larger.FontSize(ThemeTextRole::Body)) < 0.01 &&
                  name(0)->size.height.value > nameBefore,
              "at a larger text size the name is in it, and its label taller");
        const int grown = grid ? static_cast<int>(grid->GetHeight()) - gridBefore : 0;
        Check(grown > 0 && open && static_cast<int>(open->GetY()) == openBefore + grown &&
                  page3->PreferredHeight() == pageBefore + grown && static_cast<int>(page3->GetHeight()) == page3->PreferredHeight(),
              "the rows grew, and the action under them and the page's height with them");
        Check(title && static_cast<int>(title->GetY()) == titleBefore, "the title's column stays where it was");
        UltraCanvasTheme::SetCurrent(before);
        page3->OnThemeChanged(before);
        Check(grid && static_cast<int>(grid->GetHeight()) == gridBefore && open && static_cast<int>(open->GetY()) == openBefore &&
                  page3->PreferredHeight() == pageBefore,
              "and back at the first theme everything is as it was");

        // In a scrolled box: two rows and half of the third, each as tall as it is.
        auto boxed = std::make_shared<UltraCanvasStartPage>("boxed", 1100, 260);
        std::vector<std::string> many = {"/home/erika/" + longName + ".odt"};
        for (int i = 1; i < 12; ++i) many.push_back("/home/erika/Brief " + std::to_string(i) + ".odt");
        boxed->SetRecentTiles("Recent", many, nullptr, 12, 3, nullptr, 2.5f);
        auto* box = dynamic_cast<UltraCanvasContainer*>(boxed->FindChildById("boxed.recent-scroll"));
        auto* first = dynamic_cast<UltraCanvasCard*>(boxed->FindChildById("boxed.recent0"));
        auto* fourth = dynamic_cast<UltraCanvasCard*>(boxed->FindChildById("boxed.recent3"));
        const int gap = UltraCanvasStartPage::TileGap();
        Check(box && first && fourth && first->size.height.value > fourth->size.height.value &&
                  static_cast<int>(box->GetHeight()) == static_cast<int>(first->size.height.value) + gap +
                                                            static_cast<int>(fourth->size.height.value) + gap +
                                                            static_cast<int>(0.5f * (fourth->size.height.value + static_cast<float>(gap))),
              "the box shows the tall first row, the second and half of the third");
    }

    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    // On Windows without the DLL unload that hung after the last line (TestProcessExit.h).
    return UltraCanvasTest::EndTest(g_failures == 0 ? 0 : 1);
}
