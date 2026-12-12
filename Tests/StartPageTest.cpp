// Tests/StartPageTest.cpp
// UltraCanvasStartPage without a window: the parts are laid out top to
// bottom in the order they are added, the preferred height grows by what
// each part takes, the recent entries become buttons that hand back the
// whole entry, the action is as wide as the column, a section sits at the
// margin at the height asked for or grows with the rows put in it, and
// the status line takes the theme's error colour for an error and the
// muted one otherwise. Headless.
// Version: 1.9.1 - the logo and button checks hold in a wider font (DejaVu on the Linux CI rows)
// Version: 1.9.0 - no text cut, whatever its length (a caption, a heading and a title on more lines);
//                  every label has the room its text takes on a surface like a window's at 1x to 3x
// Version: 1.8.0 - every text at the theme's size and no part cut at a larger one; onHeightChanged; a
//                  tile's text whole; a picture that cannot be read without the image library started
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
#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasStartPage.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTextLayoutCache.h"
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

// Every label under `box`, the ones in its sections and tiles too.
static void LabelsUnder(const std::shared_ptr<UltraCanvasContainer>& box, std::vector<std::shared_ptr<UltraCanvasLabel>>& found) {
    for (const auto& child : box->GetChildren()) {
        if (auto label = std::dynamic_pointer_cast<UltraCanvasLabel>(child)) found.push_back(label);
        else if (auto inner = std::dynamic_pointer_cast<UltraCanvasContainer>(child)) LabelsUnder(inner, found);
    }
}

// The room the page gave `label`: its bounds, or - under a tile, which a
// layout pass places - the size asked of that pass.
static Size2Df RoomOf(const UltraCanvasLabel& label) {
    return Size2Df(label.size.width.value > 0 ? label.size.width.value : label.GetWidth(),
                   label.size.height.value > 0 ? label.size.height.value : label.GetHeight());
}

// The size `label`'s text takes when it is laid out on `ctx` the way the
// label draws it: in its font, wrapped at its width where it wraps.
static Size2Df TextSizeOn(IRenderContext* ctx, const UltraCanvasLabel& label) {
    const LabelStyle& style = label.GetStyle();
    TextLayoutKey key;
    key.text = label.GetText();
    key.font = style.fontStyle;
    key.wrap = style.wrap;
    key.insertHyphens = style.insertHyphens;
    if (style.wrap != TextWrap::WrapNone) key.width = static_cast<int>(RoomOf(label).width);
    UltraCanvasTextLayoutCache layout;
    if (key.text.empty() || !ctx || !layout.Get(ctx, key)) return Size2Df(0.0f, 0.0f);
    return Size2Df(static_cast<float>(layout->GetLayoutWidth()), static_cast<float>(layout->GetLayoutHeight()));
}

// True where `label` has the room its text takes on `ctx`: the height, and
// on one line the width.
static bool WholeOn(IRenderContext* ctx, const UltraCanvasLabel& label) {
    const Size2Df text = TextSizeOn(ctx, label);
    const bool wraps = label.GetStyle().wrap != TextWrap::WrapNone;
    const Size2Df room = RoomOf(label);
    return text.height <= room.height + 0.5f && (wraps || text.width <= room.width + 0.5f);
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
    // The heading is as tall as its text in the theme's heading size, 24 px at least.
    auto fieldsHeading = LabelWithText(laid, "Neue Buchhaltung anlegen");
    const int headingHeight = fieldsHeading ? static_cast<int>(fieldsHeading->GetHeight()) : 0;
    Check(fieldsHeading && headingHeight >= 24 &&
              std::abs(fieldsHeading->GetStyle().fontStyle.fontSize - UltraCanvasTheme::Current().FontSize(ThemeTextRole::Heading)) < 0.01,
          "a section's heading is in the theme's heading size, as tall as that needs");
    Check(fields != nullptr && static_cast<int>(fields->GetHeight()) == 0 && laid->PreferredHeight() == bare + headingHeight + 6 + 8,
          "a section without a height is empty, and the page has its heading only");
    auto firma = CreateTextInput("firma", 0, 0, 0, 0);
    Check(laid->AddField("Firma", firma, 190) == 0, "the first row is at the section's top");
    Check(firma->GetX() == 190 && firma->GetY() == 0 && static_cast<int>(firma->GetWidth()) == laid->ContentWidth() - 190 &&
              static_cast<int>(firma->GetHeight()) >= UltraCanvasStartPage::RowHeight(),
          "an input without a size gets the rest of the column, a row tall");
    // A row is RowHeight() tall, taller only where the theme's text needs it.
    const int row = static_cast<int>(firma->GetHeight());
    Check(static_cast<int>(fields->GetHeight()) == row &&
              laid->PreferredHeight() == bare + headingHeight + 6 + row + 8,
          "the section and the page grew by the row");
    auto caption = LabelWithText(fields, "Firma");
    Check(caption != nullptr && caption->GetX() == 0 && caption->GetY() == 0 && static_cast<int>(caption->GetWidth()) == 190,
          "the caption is a label at the left, as wide as asked");
    auto picker = CreateTextInput("beginn", 0, 0, 160, 28);
    const int second = laid->AddField("Geschäftsjahr beginnt am", picker, 190);
    Check(second == row + 10 && picker->GetY() == second &&
              static_cast<int>(picker->GetWidth()) == 160 && static_cast<int>(picker->GetHeight()) == 28,
          "the next row is a gap lower, and an input with a size keeps it");
    // A caption that needs more than the width asked for in the theme's
    // font widens the captions' column for every row of the section.
    auto longCaption = LabelWithText(fields, "Geschäftsjahr beginnt am");
    Check(longCaption && picker->GetX() >= 190 && picker->GetX() == longCaption->GetWidth() && firma->GetX() == picker->GetX() &&
              caption->GetWidth() == longCaption->GetWidth() &&
              static_cast<int>(firma->GetX() + firma->GetWidth()) == laid->ContentWidth(),
          "the captions are as wide as asked or as the widest needs, the inputs in line after them");
    const int beforeNote = static_cast<int>(fields->GetHeight());
    auto note = laid->AddNote("Später ergänzen.", 36);
    Check(note != nullptr && note->GetY() == beforeNote + 10 && static_cast<int>(note->GetWidth()) == laid->ContentWidth() &&
              static_cast<int>(note->GetHeight()) == 36 && note->GetFollowTheme(),
          "a note is a muted label across the section, as tall as asked");
    bool created = false;
    auto button = laid->AddButton("Anlegen ...", [&created]() { created = true; }, 300);
    Check(button != nullptr && static_cast<int>(button->GetWidth()) == 300 && button->GetX() == 0 &&
              static_cast<int>(button->GetHeight()) == row &&
              button->GetStyle().fontWeight != FontWeight::Bold,
          "a button is as wide as asked, not bold");
    if (button && button->onClick) button->onClick();
    Check(created, "and its click reaches the callback");
    auto wide = laid->AddButton("Wide", []() {});
    Check(wide != nullptr && static_cast<int>(wide->GetWidth()) == laid->ContentWidth(), "or as wide as the column");
    Check(fields->GetChildren().size() == 7 && static_cast<int>(fields->GetHeight()) == static_cast<int>(wide->GetY()) + row &&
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
        // The first title again: a longer one may be set smaller to fit its
        // column in the font at hand, and the heights below are the first's.
        wide->SetTitle("UltraOffice");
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
        Check(grown > 0 && open && static_cast<int>(open->GetY()) >= openBefore + grown &&
                  static_cast<int>(open->GetY()) == static_cast<int>(grid->GetY() + grid->GetHeight()) + 16 &&
                  page3->PreferredHeight() >= pageBefore + grown && static_cast<int>(page3->GetHeight()) == page3->PreferredHeight(),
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

    std::printf("Every text at the theme's size, no part cut at a larger one\n");
    {
        const UltraCanvasTheme before = UltraCanvasTheme::Current();
        const double body = before.FontSize(ThemeTextRole::Body);
        auto sized = std::make_shared<UltraCanvasStartPage>("sized", 620);
        sized->SetTitle("UltraPress");
        sized->SetHint("No site is open yet.");
        sized->SetRecent("Opened last", {"/home/erika/sites/shop"}, nullptr);
        auto action = sized->AddAction("Open a site folder", [] {}, "A folder with a site.json in it.");
        auto beside = sized->AddActionBeside("More", [] {});
        auto tiles = sized->AddTiles("Start something new", {{"New document", "", "", [] {}},
                                                             {"Eine neue Tabellenkalkulation mit Diagrammvorlagen und "
                                                              "Beispielrechnungen", "", "", [] {}}}, 3);
        auto fields = sized->AddSection("A new site");
        auto input = CreateTextInput("name", 0, 0, 0, 0);
        sized->AddField("Site name", input, 96);
        auto dated = CreateTextInput("when", 0, 0, 160, 28);
        sized->AddField("When", dated, 96);
        auto note = sized->AddNote("The starter site goes into the folder you choose.", 20);
        auto button = sized->AddButton("Create it", [] {}, 200);
        auto status = sized->AddStatusLine();
        auto* title = dynamic_cast<UltraCanvasLabel*>(sized->FindChildById("sized.title"));
        auto* hint = dynamic_cast<UltraCanvasLabel*>(sized->FindChildById("sized.hint"));
        auto* recentHeading = dynamic_cast<UltraCanvasLabel*>(sized->FindChildById("sized.recent"));
        auto* recent = dynamic_cast<UltraCanvasButton*>(sized->FindChildById("sized.recent0"));
        auto actionNote = LabelWithText(sized, "A folder with a site.json in it.");
        auto caption = LabelWithText(fields, "Site name");
        auto closeTo = [](double a, double b) { return std::abs(a - b) < 0.01; };
        Check(title && hint && closeTo(title->GetStyle().fontStyle.fontSize, std::round(body * 22.0 / 12.0 * 4.0) / 4.0) &&
                  closeTo(hint->GetStyle().fontStyle.fontSize, std::round(body * 14.0 / 12.0 * 4.0) / 4.0),
              "the title and the hint are the theme's body size a fixed number of times over");
        Check(recentHeading && closeTo(recentHeading->GetStyle().fontStyle.fontSize, before.FontSize(ThemeTextRole::Heading)),
              "a heading is the theme's heading size");
        Check(actionNote && note && caption && status && closeTo(actionNote->GetStyle().fontStyle.fontSize, body) &&
                  closeTo(note->GetStyle().fontStyle.fontSize, body) && closeTo(caption->GetStyle().fontStyle.fontSize, body) &&
                  closeTo(status->GetStyle().fontStyle.fontSize, body),
              "the notes, a field's caption and the status line are its body size");
        Check(action && recent && button && beside && closeTo(action->GetStyle().fontStyle.fontSize, body) &&
                  closeTo(recent->GetStyle().fontStyle.fontSize, body) && closeTo(button->GetStyle().fontStyle.fontSize, body) &&
                  closeTo(beside->GetStyle().fontStyle.fontSize, body),
              "and so is every button's text");
        // The two tiles: the long text makes its row as tall as it needs.
        auto* shortText = dynamic_cast<UltraCanvasLabel*>(tiles->FindChildById(tiles->GetChildren()[0]->GetIdentifier() + ".text"));
        auto* longText = dynamic_cast<UltraCanvasLabel*>(tiles->FindChildById(tiles->GetChildren()[1]->GetIdentifier() + ".text"));
        auto* longCard = dynamic_cast<UltraCanvasCard*>(tiles->GetChildren()[1].get());
        auto* shortCard = dynamic_cast<UltraCanvasCard*>(tiles->GetChildren()[0].get());
        Check(shortText && longText && closeTo(longText->GetStyle().fontStyle.fontSize, body) &&
                  longText->GetStyle().fontStyle.fontWeight == FontWeight::Bold && longText->size.height.value > 40 &&
                  shortText->size.height.value == longText->size.height.value && longCard && shortCard &&
                  longCard->size.height.value == shortCard->size.height.value &&
                  static_cast<int>(tiles->GetHeight()) == static_cast<int>(longCard->size.height.value),
              "a tile's text is the body size, bold and whole: its row is as tall as the longest text needs");

        // Top to bottom: no part reaches into the next one.
        auto inOrder = [&]() {
            std::vector<UltraCanvasUIElement*> column = {title, hint, recentHeading, recent, action.get(), actionNote.get(),
                                                         LabelWithText(sized, "Start something new").get(), tiles.get(),
                                                         LabelWithText(sized, "A new site").get(), fields.get(), status.get()};
            bool ok = true;
            for (size_t i = 0; i + 1 < column.size(); ++i)
                ok = ok && column[i] && column[i + 1] && column[i]->GetY() + column[i]->GetHeight() <= column[i + 1]->GetY();
            ok = ok && static_cast<int>(status->GetY() + status->GetHeight()) + UltraCanvasStartPage::Margin() == sized->PreferredHeight();
            // In the section: the caption's row, the note, the button.
            ok = ok && caption->GetY() + caption->GetHeight() <= note->GetY() && note->GetY() + note->GetHeight() <= button->GetY() &&
                 button->GetY() + button->GetHeight() <= fields->GetHeight();
            return ok;
        };
        Check(inOrder(), "each part ends before the next begins, the page under the last");
        Check(beside && action && beside->GetY() == action->GetY() && beside->GetHeight() == action->GetHeight(),
              "the button beside the action is on its row, as tall as it");

        // The host's text twice as large: every text takes it, every part
        // is as tall as that needs, and the window is told.
        const int heightBefore = sized->PreferredHeight();
        const float rowBefore = action->GetHeight();
        const float noteBefore = note->GetHeight();
        const float titleBefore = title->GetHeight();
        int told = 0;
        sized->onHeightChanged = [&told]() { ++told; };
        UltraCanvasTheme large = before;
        large.fonts.scale = 2.0;
        UltraCanvasTheme::SetCurrent(large);
        sized->OnThemeChanged(large);
        const double largeBody = large.FontSize(ThemeTextRole::Body);
        Check(closeTo(largeBody, 2 * body) && closeTo(title->GetStyle().fontStyle.fontSize, std::round(largeBody * 22.0 / 12.0 * 4.0) / 4.0) &&
                  closeTo(recentHeading->GetStyle().fontStyle.fontSize, large.FontSize(ThemeTextRole::Heading)) &&
                  closeTo(note->GetStyle().fontStyle.fontSize, largeBody) && closeTo(action->GetStyle().fontStyle.fontSize, largeBody) &&
                  closeTo(longText->GetStyle().fontStyle.fontSize, largeBody),
              "at twice the text size every text is twice as large");
        Check(action->GetHeight() > rowBefore && recent->GetHeight() == action->GetHeight() &&
                  button->GetHeight() == action->GetHeight() && input->GetHeight() == action->GetHeight() &&
                  beside->GetHeight() == action->GetHeight() && beside->GetY() == action->GetY() &&
                  note->GetHeight() > noteBefore && title->GetHeight() > titleBefore,
              "the rows, the note and the title are taller for it");
        Check(inOrder() && sized->PreferredHeight() > heightBefore && static_cast<int>(sized->GetHeight()) == sized->PreferredHeight(),
              "still each part ends before the next begins, on a taller page");
        Check(caption->GetWidth() > 96 && input->GetX() == caption->GetWidth() &&
                  static_cast<int>(input->GetX() + input->GetWidth()) == sized->ContentWidth() && button->GetWidth() >= 200 &&
                  static_cast<int>(action->GetWidth() + 10 + beside->GetWidth()) == sized->ContentWidth(),
              "a caption wider than its column widens it, the input the rest; the buttons keep their row");
        Check(static_cast<int>(dated->GetWidth()) == 320 && static_cast<int>(dated->GetHeight()) == 56 &&
                  dated->GetX() == input->GetX(),
              "an input with a size of its own is twice as large too, in line with the other");
        Check(told == 1, "and onHeightChanged said so once");
        UltraCanvasTheme::SetCurrent(before);
        sized->OnThemeChanged(before);
        Check(sized->PreferredHeight() == heightBefore && action->GetHeight() == rowBefore && told == 2 && inOrder() &&
                  static_cast<int>(dated->GetWidth()) == 160 && static_cast<int>(dated->GetHeight()) == 28,
              "back at the first theme the page is as it was");

        // A title too wide for its column at a very large text size is as
        // large as fits, never cut.
        auto column = std::make_shared<UltraCanvasStartPage>("column", 1100, 260);
        column->SetTitle("UltraOffice");
        auto* columnTitle = dynamic_cast<UltraCanvasLabel*>(column->FindChildById("column.title"));
        UltraCanvasTheme huge = before;
        huge.fonts.scale = 3.0;
        UltraCanvasTheme::SetCurrent(huge);
        column->OnThemeChanged(huge);
        const double hugeBody = huge.FontSize(ThemeTextRole::Body);
        Check(columnTitle && columnTitle->GetStyle().fontStyle.fontSize < hugeBody * 30.0 / 12.0 - 1 &&
                  columnTitle->GetStyle().fontStyle.fontSize >= hugeBody - 0.01,
              "a title wider than its column at that text size is as large as fits, the body size at least");
        UltraCanvasTheme::SetCurrent(before);
        column->OnThemeChanged(before);

        // A hint and a message of more lines than their room take them.
        const int statusY = static_cast<int>(status->GetY());
        std::string longHint;
        for (int i = 0; i < 12; ++i) longHint += "The folder that was open last holds no site any more. ";
        sized->SetHint(longHint);
        Check(hint->GetHeight() > 70 && static_cast<int>(status->GetY()) > statusY && inOrder() && told == 3,
              "a hint of more than three lines has them all, and what is under it moves down");
        const int statusHeight = static_cast<int>(status->GetHeight());
        sized->Say(longHint, true);
        Check(static_cast<int>(status->GetHeight()) > statusHeight && inOrder() && told == 4,
              "a long message makes the status line as tall as it needs");
        // A text the application changes itself: Refit gives it the room.
        const float noteHeight = note->GetHeight();
        note->SetText(longHint);
        sized->Refit();
        Check(note->GetHeight() > noteHeight && inOrder() && told == 5, "Refit fits a note whose text the application changed");
        sized->onHeightChanged = nullptr;
    }

    std::printf("No text cut, whatever its length\n");
    {
        // A caption, a heading and a title in a language with longer words,
        // or at a larger text size: each goes on as many lines as it takes.
        auto plain = CreateRenderContext(Size2Di(8, 8), nullptr);
        auto longPage = std::make_shared<UltraCanvasStartPage>("long", 620);
        longPage->SetTitle("UltraPress");
        longPage->AddSection("Eine neue Internetpräsenz mit Startseite, Kontaktformular und Impressum in einem Ordner anlegen");
        auto* heading = dynamic_cast<UltraCanvasLabel*>(longPage->FindChildById("long.section0"));
        std::shared_ptr<UltraCanvasContainer> fields;
        for (const auto& box : ChildrenOf<UltraCanvasContainer>(longPage)) fields = box;
        auto shortInput = CreateTextInput("short", 0, 0, 0, 0);
        longPage->AddField("Name", shortInput, 96);
        const int row = static_cast<int>(shortInput->GetHeight());
        const std::string longText = "Bezeichnung der Internetpräsenz, wie sie in der Titelzeile des Browsers und in den Suchergebnissen steht";
        auto longInput = CreateTextInput("longer", 0, 0, 0, 0);
        longPage->AddField(longText, longInput, 96);
        auto note = longPage->AddNote("Später ergänzen.", 0);
        auto shortCaption = fields ? LabelWithText(fields, "Name") : nullptr;
        auto longCaption = fields ? LabelWithText(fields, longText) : nullptr;
        Check(heading && heading->GetHeight() > 30 && WholeOn(plain.get(), *heading) && fields &&
                  fields->GetY() >= heading->GetY() + heading->GetHeight(),
              "a heading longer than the column has a second line, and the section starts under it");
        Check(longCaption && shortCaption && longCaption->GetStyle().wrap != TextWrap::WrapNone &&
                  static_cast<int>(longCaption->GetHeight()) > row && WholeOn(plain.get(), *longCaption),
              "a caption longer than half the row is on several lines, all of them in its label");
        Check(longCaption && shortCaption && shortCaption->GetStyle().wrap == TextWrap::WrapNone && WholeOn(plain.get(), *shortCaption) &&
                  static_cast<int>(shortCaption->GetHeight()) == row,
              "a short caption beside it stays one line, a row tall");
        Check(longCaption && static_cast<int>(longInput->GetX()) == longPage->ContentWidth() / 2 && shortInput->GetX() == longInput->GetX() &&
                  longCaption->GetX() + longCaption->GetWidth() <= longInput->GetX() &&
                  static_cast<int>(longInput->GetX() + longInput->GetWidth()) == longPage->ContentWidth() &&
                  static_cast<int>(longInput->GetHeight()) == row,
              "the inputs keep half the row, in line with each other, the long caption ending before its input");
        Check(longCaption && longInput->GetY() > longCaption->GetY() &&
                  std::abs((longInput->GetY() + longInput->GetHeight() / 2) - (longCaption->GetY() + longCaption->GetHeight() / 2)) <= 1.0f &&
                  note && note->GetY() >= longCaption->GetY() + longCaption->GetHeight(),
              "its input sits in the middle of the caption's lines, and the next row starts under them");
        Check(static_cast<int>(longPage->GetHeight()) == longPage->PreferredHeight() &&
                  fields->GetY() + fields->GetHeight() <= longPage->GetHeight(),
              "and the page is as tall as all of it");
        // The same caption at a size where even the short one is too wide
        // for the width asked: the column grows for both, to half at most.
        const UltraCanvasTheme before = UltraCanvasTheme::Current();
        UltraCanvasTheme large = before;
        large.fonts.scale = 2.5;
        UltraCanvasTheme::SetCurrent(large);
        longPage->OnThemeChanged(large);
        Check(longCaption && shortCaption && WholeOn(plain.get(), *longCaption) && WholeOn(plain.get(), *shortCaption) &&
                  heading && WholeOn(plain.get(), *heading) && shortInput->GetX() == longInput->GetX() &&
                  static_cast<int>(longInput->GetX()) <= longPage->ContentWidth() / 2 && longInput->GetWidth() >= 40,
              "at two and a half times the text size both captions and the heading are still whole");
        UltraCanvasTheme::SetCurrent(before);
        longPage->OnThemeChanged(before);

        // A title that does not fit its column even at the body size.
        auto narrow = std::make_shared<UltraCanvasStartPage>("narrow", 1100, 200);
        narrow->SetTitle("Finanzbuchhaltung und Rechnungswesen für kleine Unternehmen");
        auto* narrowTitle = dynamic_cast<UltraCanvasLabel*>(narrow->FindChildById("narrow.title"));
        auto* narrowHint = dynamic_cast<UltraCanvasLabel*>(narrow->FindChildById("narrow.hint"));
        Check(narrowTitle && narrowTitle->GetStyle().wrap != TextWrap::WrapNone && WholeOn(plain.get(), *narrowTitle) &&
                  narrowHint && narrowHint->GetY() >= narrowTitle->GetY() + narrowTitle->GetHeight(),
              "a title too long for its column at any size goes on to more lines, the hint under them");
        narrow->SetTitle("UltraFIBU");
        Check(narrowTitle && narrowTitle->GetStyle().wrap == TextWrap::WrapNone && WholeOn(plain.get(), *narrowTitle),
              "and a short one after it is one line again");
    }

    std::printf("The same room on a window's own surface\n");
    {
        // The page measures on a surface of its own, at one pixel a unit. A
        // window draws on its own: at 1.25 to 3 device pixels a unit on a
        // scaled Windows display or a Retina one, with the fonts and the
        // text shaping of that system. Every label of a page - the title,
        // the hint, the headings, the captions, the notes, the names under
        // the tiles - has the room its text takes there, at the usual text
        // size and at a larger one. This runs on each system's CI row.
        auto plain = CreateRenderContext(Size2Di(8, 8), nullptr);
        const UltraCanvasTheme before = UltraCanvasTheme::Current();
        int labels = 0;
        int cut = 0;
        int differ = 0;
        std::string firstCut;
        for (const double textScale : {1.0, 1.5, 2.0}) {
            UltraCanvasTheme theme = before;
            theme.fonts.scale = textScale;
            UltraCanvasTheme::SetCurrent(theme);
            for (const int sideWidth : {0, 260}) {
                auto page = std::make_shared<UltraCanvasStartPage>("surface", sideWidth > 0 ? 1100 : 620, sideWidth);
                page->SetTitle("UltraOffice");
                page->SetHint("Open a document, a spreadsheet or a presentation, or start a new one.");
                page->SetRecentTiles("Zuletzt verwendet",
                                     {"/home/erika/Quartalsbericht_2026_Entwurf_final_ueberarbeitet_v12.docx",
                                      "/home/erika/Protokoll der Gesellschafterversammlung.odt", "/home/erika/a.txt"},
                                     [](const std::string&) {}, 3);
                page->AddAction("Open a site folder...", [] {}, "A folder with a site.json - one made by UltraPress, or by the command line.");
                page->AddSection("Eine neue Internetpräsenz anlegen");
                page->AddField("Site name", CreateTextInput("surface-name", 0, 0, 0, 0), 96);
                page->AddField("Geschäftsjahr beginnt am", CreateTextInput("surface-date", 0, 0, 160, 28), 96);
                page->AddField("Bezeichnung der Internetpräsenz in der Titelzeile des Browsers",
                               CreateTextInput("surface-long", 0, 0, 0, 0), 96);
                page->AddNote("The starter site - a front page, an about page, a contact form - goes into the folder you choose; "
                              "an empty or a new folder, so nothing there is overwritten.", 0);
                page->AddTiles("Start something new", {{"Neues Dokument", "", "", [] {}},
                                                       {"Neue Tabellenkalkulation", "", "", [] {}},
                                                       {"Neue Präsentation aus einer Vorlage", "", "", [] {}}}, 3);
                page->AddStatusLine();
                page->Say("The folder that was open last holds no site any more; choose another one or create a new site.", true);
                std::vector<std::shared_ptr<UltraCanvasLabel>> found;
                LabelsUnder(page, found);
                for (const double deviceScale : {1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0}) {
                    // A surface like a window's at that scale, and a context on it.
                    UCPixmap like(64, 64);
                    like.SetDeviceScale(deviceScale);
                    auto window = CreateRenderContext(Size2Di(16, 16), like.GetSurface());
                    if (!window) { ++cut; continue; }
                    for (const auto& label : found) {
                        if (label->GetText().empty()) continue;
                        ++labels;
                        if (!WholeOn(window.get(), *label)) {
                            if (cut++ == 0) firstCut = label->GetText();
                        }
                        const Size2Df there = TextSizeOn(window.get(), *label);
                        const Size2Df here = TextSizeOn(plain.get(), *label);
                        if (std::abs(there.width - here.width) > 0.01f || std::abs(there.height - here.height) > 0.01f) ++differ;
                    }
                }
            }
        }
        UltraCanvasTheme::SetCurrent(before);
        if (cut > 0) std::printf("  cut on a scaled surface: %d of %d, the first \"%s\"\n", cut, labels, firstCut.c_str());
        if (differ > 0) std::printf("  measured differently on a scaled surface: %d of %d\n", differ, labels);
        Check(labels > 300 && cut == 0, "every label has the room its text takes on a surface at 1x to 3x");
        Check(differ == 0, "and a text measures the same there as on the page's own surface");
    }

    std::printf("A picture that cannot be read\n");
    {
        // Nothing has started the image library in this process: a file
        // that is no picture, and one that is not there, are refused - not
        // a crash in the decoder.
        const std::filesystem::path broken = std::filesystem::temp_directory_path() / "ultracanvas-startpage-broken.png";
        {
            std::ofstream out(broken, std::ios::binary | std::ios::trunc);
            out << "not a picture";
        }
        auto image = std::make_shared<UltraCanvasImageElement>("broken", 32.0f, 32.0f);
        Check(!image->LoadFromFile(PathToUtf8(broken)), "a file that is no picture is refused");
        Check(!image->LoadFromFile(PathToUtf8(broken.parent_path() / "ultracanvas-no-such-picture.png")),
              "and so is a raster file that is not there");
        auto withLogo = std::make_shared<UltraCanvasStartPage>("broken-logo", 620);
        Check(withLogo->SetLogo(PathToUtf8(broken), 48) != nullptr, "a logo that cannot be read still has its square");
        std::error_code ec;
        std::filesystem::remove(broken, ec);
    }

    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    // On Windows without the DLL unload that hung after the last line (TestProcessExit.h).
    return UltraCanvasTest::EndTest(g_failures == 0 ? 0 : 1);
}
