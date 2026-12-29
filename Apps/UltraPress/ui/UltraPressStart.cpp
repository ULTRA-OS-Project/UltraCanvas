// Apps/UltraPress/ui/UltraPressStart.cpp
// See UltraPressStart.h.
// Version: 0.9.1 - the window takes the page's height again when it changes (a larger text size while it
//                  is open, a message of more lines)
// Version: 0.9.0 - the title and the hint in a column at the left; the sites opened last as tiles, each with a
//                  picture of the site (its front page's social card or first picture) and its folder's name
// Version: 0.8.6 - the form's rows laid out by the page (AddField, AddButton, AddNote)
// Version: 0.8.5 - BuildPage builds the page without a window
// Version: 0.8.4 - on the framework's UltraCanvasStartPage
// Version: 0.8.3 - a recent site's button names its whole path in a tooltip
// Version: 0.8.2 - the sites opened last, offered first
// Version: 0.8.1
// Author: UltraCanvas Framework / ULTRA OS
// (0.10: a folder of HTML pages - a website that already exists - is opened
// like a site, and every text of the window goes through Tr. Said here and
// not as a history line at the top, where the start page's text-size work
// adds its own: two lines added at one place are a merge conflict.)
#include "UltraPressStart.h"

#include "UltraPressHtmlSite.h"
#include "UltraPressModel.h"
#include "UltraPressPublish.h"

#include "UltraCanvasConfig.h"   // GetResourcesDir: the sign of a site with no picture
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"   // NormalizePath
#include "UltraLocalisation/UltraLocalisation.h"

#include <filesystem>
#include <functional>

#ifndef ULTRAPRESS_VERSION
#error "ULTRAPRESS_VERSION comes from the first line of Docs/UltraPress/CHANGELOG.md through CMake; never a literal here"
#endif

using namespace UltraCanvas;

namespace UltraPress {

namespace {

// The window: the title and the hint in a column at the left, the sites
// opened last as tiles beside them, five to a row, and the new site's form.
const int kWidth = 980;
const int kSideWidth = 260;
const int kRecentShown = 5;

// Whether a folder holds a site of UltraPress's own: the one file every
// site has.
bool HoldsSite(const std::string& dir) {
    std::error_code ec;
    return std::filesystem::is_regular_file(PathFromUtf8(dir) / "site.json", ec);
}

// Whether a folder can be opened: a site, or a website that already exists
// (HTML pages; the website editor, UltraPressHtmlSiteWindow.h).
bool CanOpen(const std::string& dir) {
    return HoldsSite(dir) || HtmlSite::HoldsPages(dir);
}

// A picture of the site for its tile: the front page's social card
// picture, else the first picture on it - else UltraPress's own sign.
std::string SitePicture(const std::string& dir) {
    Site site;
    std::vector<std::string> errors;
    if (LoadSite(dir, site, errors)) {
        const Page* page = site.FindPage("home");
        if (!page && !site.pages.empty()) page = &site.pages.front();
        auto existing = [&dir](const std::string& relative) {
            if (relative.empty()) return std::string();
            std::error_code ec;
            const std::filesystem::path file = PathFromUtf8(dir) / PathFromUtf8(relative);
            return std::filesystem::is_regular_file(file, ec) ? PathToUtf8(file) : std::string();
        };
        if (page) {
            if (std::string picture = existing(page->seo.image); !picture.empty()) return picture;
            std::function<std::string(const std::vector<Block>&)> first = [&](const std::vector<Block>& blocks) {
                for (const Block& block : blocks) {
                    if (std::string picture = existing(block.Text("picture")); !picture.empty()) return picture;
                    if (std::string picture = first(block.children); !picture.empty()) return picture;
                }
                return std::string();
            };
            if (std::string picture = first(page->blocks); !picture.empty()) return picture;
        }
    }
    return NormalizePath(GetResourcesDir() + "media/appicon/UltraPress.svg");
}

// The site's name from its folder's name, for a new site: "my-shop" is "My shop".
std::string NameFromFolder(const std::string& dir) {
    std::string name = PathToUtf8(PathFromUtf8(dir).filename());
    if (name.empty()) return Tr("My site");
    for (char& c : name) if (c == '-' || c == '_') c = ' ';
    if (name[0] >= 'a' && name[0] <= 'z') name[0] = static_cast<char>(name[0] - 'a' + 'A');
    return name;
}

} // namespace

std::shared_ptr<UltraCanvasWindow> StartWindow::Build(const std::string& hint, const std::string& suggestion,
                                                      const std::vector<std::string>& recent) {
    // The page first, the window at the height it needs.
    BuildPage(hint, suggestion, recent);
    WindowConfig config;
    config.title = "UltraPress " ULTRAPRESS_VERSION;
    config.width = page_->Width();
    config.height = page_->PreferredHeight();
    config.backgroundColor = UltraCanvasTheme::Current().roles.panel;
    window_ = CreateWindow(config);
    if (!window_) return nullptr;
    window_->AddChild(page_);
    // A larger text size while the window is open, a message of more lines:
    // the page says its height changed, and the window takes it.
    page_->onHeightChanged = [this]() {
        if (window_ && page_) window_->SetWindowSize(page_->Width(), page_->PreferredHeight());
    };
    return window_;
}

std::shared_ptr<UltraCanvasStartPage> StartWindow::BuildPage(const std::string& hint, const std::string& suggestion,
                                                             const std::vector<std::string>& recent) {
    suggestion_ = suggestion;
    page_ = std::make_shared<UltraCanvasStartPage>("Start", kWidth, kSideWidth);
    page_->SetTitle("UltraPress");
    page_->SetHint(hint);
    page_->SetRecentTiles(Tr("Opened last"), recent, [this](const std::string& dir) {
        if (CanOpen(dir)) {
            HandOver(dir);
            return;
        }
        // Gone since: said here, and dropped from the list for next time.
        Say(TrF("\"{0}\" holds no site any more.", dir), true);
        if (onSiteGone) onSiteGone(dir);
    }, kRecentShown, kRecentShown, SitePicture);
    page_->AddAction(Tr("Open a site folder\xE2\x80\xA6"), [this]() { OpenExisting(); },
                     // Kept to two lines at the page's width: a note's box is two lines
                     // tall until the start page measures its texts.
                     Tr("A folder with a site.json, or the folder of a website that already exists: its HTML "
                        "pages are shown as they are, and their text is edited in place and saved back."));

    // ---- a new site: its name, and the folder it goes into ----
    page_->AddSection(Tr("A new site"));
    name_ = CreateTextInput("StartName", 0, 0, 0, 0);
    name_->SetFontSize(14);
    name_->SetFollowTheme(true);
    name_->SetText(suggestion.empty() ? Tr("My site") : NameFromFolder(suggestion));
    page_->AddField(Tr("Site name"), name_, 96);
    page_->AddButton(Tr("Create it in a folder\xE2\x80\xA6"), [this]() { CreateNew(); }, 300);
    page_->AddNote(Tr("The starter site - a front page, an about page, a contact form - goes into the "
                      "folder you choose; an empty or a new folder, so nothing there is overwritten."));
    page_->AddStatusLine();
    return page_;
}

void StartWindow::Close() {
    if (window_) window_->PerformClose();
}

std::string StartWindow::SiteName() const { return name_ ? name_->GetText() : std::string(); }

void StartWindow::Say(const std::string& text, bool error) {
    if (page_) page_->Say(text, error);
}

void StartWindow::OpenExisting() {
    FileDialogOptions opts;
    opts.SetTitle(Tr("Open a site folder")).SetRegisterAsRecent(false).SetParentWindow(window_.get());
    if (!suggestion_.empty()) opts.SetInitialDirectory(suggestion_);
    UltraCanvasFileLoader::SelectFolderDialog(opts, [this](DialogResult result, const std::string& dir) {
        if (result != DialogResult::OK || dir.empty()) return;
        if (!CanOpen(dir)) {
            // Said here, with the way on: the form below makes a site there.
            Say(TrF("\"{0}\" holds no site (no site.json, no HTML pages). A new site can be created in it below.", dir), true);
            suggestion_ = dir;
            if (name_) name_->SetText(NameFromFolder(dir));
            return;
        }
        HandOver(dir);
    });
}

void StartWindow::CreateNew() {
    FileDialogOptions opts;
    opts.SetTitle(Tr("The folder for the new site")).SetRegisterAsRecent(false).SetParentWindow(window_.get());
    if (!suggestion_.empty()) opts.SetInitialDirectory(suggestion_);
    UltraCanvasFileLoader::SelectFolderDialog(opts, [this](DialogResult result, const std::string& dir) {
        if (result != DialogResult::OK || dir.empty()) return;
        if (CanOpen(dir)) {
            Say(TrF("\"{0}\" already holds a site; open it instead.", dir), true);
            return;
        }
        std::string name = name_ ? name_->GetText() : std::string();
        if (name.empty()) name = NameFromFolder(dir);
        Say(Tr("Creating the site\xE2\x80\xA6"), false);
        const Site site = CreateStarterSite(name, "https://example.org");
        std::vector<std::string> errors;
        if (!SaveSite(dir, site, errors)) {
            Say(errors.empty() ? TrF("The site could not be written to {0}", dir) : errors.front(), true);
            return;
        }
        HandOver(dir);
    });
}

void StartWindow::HandOver(const std::string& siteDir) {
    const std::string error = onSiteChosen ? onSiteChosen(siteDir) : std::string("nobody opens the site");
    if (!error.empty()) {
        Say(error, true);
        return;
    }
    // Only now: the editor's window is open, so closing this one does not
    // leave the application without a window.
    Close();
}

} // namespace UltraPress
