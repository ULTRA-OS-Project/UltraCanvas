// Apps/UltraPress/ui/UltraPressHtmlSiteWindow.h
// The window on a website that already exists (engine/UltraPressHtmlSite.h):
// the folder's pages in the side column, the page on show in the middle,
// built by the HTML reader into real elements with the site's own style
// sheets and pictures - what a visitor sees, without scripts.
//
// The site is walked by its own links: a click on a link of the menu (or
// anywhere else) shows the page it leads to, Back and Forward go where a
// browser's do. A click on any other text puts a field where the text was;
// Enter keeps the change, Escape drops it. The change goes into the page's
// source at once - only the characters that differ - and the page is shown
// again from it. Save writes every changed page back to its file; until
// then a changed page is marked in the list and can be undone step by step.
// With "a click on a link edits its text" the menu's words can be changed
// too.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraPressHtmlSite.h"

#include "HTMLReader/HTMLElementBuilder.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace UltraPress {

class HtmlSiteWindow {
public:
    explicit HtmlSiteWindow(HtmlSite site);
    ~HtmlSiteWindow();

    // Builds the side column and the page into `window`, and shows the
    // site's front page; call once. The window asks before it closes over
    // changes that are not saved. Without Build the model side works all the
    // same (the tests edit and save through it).
    void Build(const std::shared_ptr<UltraCanvas::UltraCanvasWindow>& window);

    const HtmlSite& Site() const { return site; }

    // ----- walking the site ---------------------------------------------------
    // Shows a page of the folder (relative path), at `fragment` when given.
    // False, with the status line saying why, when it cannot be read.
    bool ShowPage(const std::string& page, const std::string& fragment = std::string());
    // Follows a link as the page on show writes it: another page is shown, a
    // #fragment scrolled to, an address outside the folder opened by the
    // system; a link to nothing is said in the status line.
    void FollowLink(const std::string& href);
    bool CanGoBack() const { return historyAt > 0; }
    bool CanGoForward() const { return historyAt + 1 < static_cast<int>(history.size()); }
    void GoBack();
    void GoForward();
    // Reads the page on show from its file again; its unsaved changes go.
    void ReloadPage();
    const std::string& CurrentPage() const { return current; }
    // The page on show, or null before one is.
    HtmlPage* Page() { return PageOf(current); }

    // A click on a link follows it (the default), or edits its text like
    // any other text - the way to change the words of a menu.
    void SetFollowLinks(bool follow);
    bool FollowsLinks() const { return followLinks; }
    // Style sheets and pictures a page takes from the web (a CDN's CSS, web
    // fonts' sheets) are fetched, once each (the default), or left out.
    void SetLoadsWebResources(bool load);
    bool LoadsWebResources() const { return webResources; }

    // ----- text edited in place -----------------------------------------------
    // The lines of text of the page on show, in document order: one per
    // label (HTML::BuiltTextRun).
    int TextCount() const { return static_cast<int>(runs.size()); }
    // Line `index` as a field edits it; empty when there is no such line.
    std::string TextAt(int index) const;
    // The first line that reads `text`, or -1.
    int IndexOfText(const std::string& text) const;
    // Puts a field where line `index` is shown. Enter keeps the text,
    // Shift+Enter starts a new line in it, Escape drops the change; leaving
    // the field keeps it.
    void BeginTextEdit(int index);
    bool IsEditingText() const { return editing >= 0; }
    // True when the page was changed (and is shown again); false when the
    // text was the same, and the label is simply back.
    bool CommitTextEdit();                        // what the field holds
    bool CommitTextEdit(const std::string& text); // this text (tests)
    void CancelTextEdit();
    // Line `index` rewritten without a field: BeginTextEdit and
    // CommitTextEdit(text) in one.
    bool SetText(int index, const std::string& text);
    // The page's <title>.
    bool SetPageTitle(const std::string& title);

    bool Undo();
    bool Redo();

    // ----- the files ------------------------------------------------------------
    // The pages changed and not yet saved.
    std::vector<std::string> ModifiedPages() const;
    // Writes every changed page to its file. False when one could not be
    // written; the status line says which and why, and the rest are saved.
    bool Save();

    // The look (UltraPressTheme.h): the window's frame and the side column
    // take the look the theme has. The page keeps the site's own colours.
    void SetDark(bool dark);
    bool IsDark() const { return dark; }

    // The page on show as built: the tree its labels are in (the tests
    // read it); null before a page is shown.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> PageRoot() const { return pageRoot; }

    // Where an address outside the folder goes (a web address, mailto:, a
    // file shown by the browser). Unset: the system opens it (OpenURL).
    std::function<void(const std::string& url)> onExternalLink;

    // What the status line says.
    const std::string& StatusLine() const { return statusText; }

private:
    using Container = std::shared_ptr<UltraCanvas::UltraCanvasContainer>;

    HtmlPage* PageOf(const std::string& page);
    bool Open(const std::string& page, const std::string& fragment, bool remember);
    void RenderPage();
    void RebuildSide();
    void ApplyLook();
    void Later(std::function<void()> task);
    void SetStatus(const std::string& text);
    void ScrollToFragment(const std::string& fragment);
    void EndEdit(bool restoreLabel);

    HtmlSite site;
    std::map<std::string, std::unique_ptr<HtmlPage>> pages;   // every page opened, with its unsaved changes
    std::string current;
    std::vector<std::pair<std::string, std::string>> history; // page, fragment
    int historyAt = -1;
    bool followLinks = true;
    bool webResources = true;
    bool dark = false;
    std::string statusText;

    Container side;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> pageArea;   // the scrolling pane the page is built into
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> titleField; // the page's title in the side column
    Container statusBar;                                           // under the page: what happened, where a link leads
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> status;
    std::weak_ptr<UltraCanvas::UltraCanvasWindow> windowRef;

    // The page as built: its labels with the nodes they show, and where its
    // #fragments are. Built again after every change; `generation` counts
    // the builds, so a click that was queued on the page before knows.
    Container pageRoot;
    std::vector<UltraCanvas::HTML::BuiltTextRun> runs;
    std::unordered_map<std::string, std::shared_ptr<UltraCanvas::UltraCanvasUIElement>> anchors;
    unsigned generation = 0;
    float builtWidth = 0;

    int editing = -1;                                         // the line being edited, or -1
    std::string editingWas;                                   // its text as the field got it
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> editArea;
    // Expires with this: an answer, or what Later posted, can come after it.
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};

} // namespace UltraPress
