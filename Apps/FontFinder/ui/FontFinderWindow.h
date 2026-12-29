// Apps/FontFinder/ui/FontFinderWindow.h
// FontFinder's window.
//
//   +------------+---------------------------------------------------------+
//   | All fonts  | FontFinder  1,834 families            [ Search      ]   |
//   | Categories | [ Type your own sample text                ]  --o-- 36 |
//   |  Serif     | +----------+ +----------+ +----------+  +-------------+ |
//   |  Sans serif| | Card     | | Card     | | Card     |  | The family  | |
//   |  Display   | | preview  | | preview  | | preview  |  | samples     | |
//   |  Handwrit. | | [Install]| | [Install]| | [Remove] |  | styles      | |
//   |  Monospace | +----------+ +----------+ +----------+  | licence     | |
//   | Library    |                                          | [Install]   | |
//   |  Installed |               [ Show 60 more ]           +-------------+ |
//   | Filters    |                                                         |
//   |  [Script]  |                                                         |
//   |  [Order]   |                                                         |
//   |  Variable  |                                                         |
//   |  Hide inst.|                                                         |
//   +------------+---------------------------------------------------------+
//
// The side bar chooses all families, one category, or the installed ones.
// A card shows the family's name drawn in itself - the mirror's preview
// strip, tinted to the theme's ink - or, once the font can be drawn here
// (installed, or tried on its page), the sample text in the font. A click on
// a card opens the family's page on the right: it downloads the regular
// style into the cache at once and draws the sample text in it, in the
// weights the family has, before anything is installed.
//
// "Goes well with" on a family's page suggests partners (FontPairing.h);
// Compare puts up to four families side by side in the grid's place, each
// column the sample in its weights, the families downloaded to draw them.
//
// Everything that waits for the network or the disk runs on worker threads
// (FontJobs.h) and reports back on the UI thread (PostToUIThread); the
// window's parts are only touched there.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "FontJobs.h"

#include "core/FontCatalog.h"
#include "core/FontFinderSettings.h"
#include "core/FontInstaller.h"
#include "core/FontQuery.h"
#include "core/MirrorClient.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasCard;
    class UltraCanvasContainer;
    class UltraCanvasDropdown;
    class UltraCanvasImageElement;
    class UltraCanvasLabel;
    class UltraCanvasSidebarNavigation;
    class UltraCanvasSlider;
    class UltraCanvasSwitch;
    class UltraCanvasTextInput;
    class UltraCanvasUIElement;
}

namespace FontFinder {

// What main() was given on the command line.
struct StartOptions {
    std::vector<std::string> mirrors;   // --mirror: tried before the others
    PublicKeys extraKeys;               // --trust-key
};

class FontFinderWindow {
public:
    FontFinderWindow(UltraCanvas::UltraCanvasApplication& app, StartOptions options);
    ~FontFinderWindow();

    bool Create();
    void Show();
    // Another start handed over (UltraCanvasSingleInstance): forward.
    void Present();

private:
    // ----- The parts -----
    std::shared_ptr<UltraCanvas::UltraCanvasSidebarNavigation> BuildSidebar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildHeader();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildControls();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildFilters();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildNotice();
    std::shared_ptr<UltraCanvas::UltraCanvasCard> BuildCard(const FontFamilyEntry& family);
    // `size` 0: the sample size of the settings.
    std::shared_ptr<UltraCanvas::UltraCanvasUIElement> BuildSample(const FontFamilyEntry& family, const std::string& id,
                                                                   float width, float size = 0.0f);
    void BuildDetail();
    // "Goes well with" on a family's page (FontPairing.h).
    void BuildPairings(const FontFamilyEntry& family, float width);
    void FillScripts();

    // ----- Side by side: up to kMaxCompare families, in columns -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildCompareBar();
    void ToggleCompare(const std::string& id);
    void CompareWith(const std::string& a, const std::string& b);   // just these two, shown at once
    void ShowComparison(bool show);
    void BuildCompare();
    void UpdateCompareBar();
    // The sample labels registered under an id that starts with `prefix`
    // are forgotten (their elements are about to go).
    void DropSampleLabels(const std::string& prefix);

    // ----- What is shown -----
    void ApplyFilter();             // the results again, the first page of cards
    void ShowMore();                // the next page of cards
    void AddCards(size_t from, size_t to);
    void UpdateCounts();
    // The cards' width: as many columns of at least 280 px as the grid has
    // room for, sharing its width; again when the window or the page changes it.
    float GridRoom() const;   // a guess at the grid's width for cards, before the layout
    static float CardWidthFor(float room);
    void LayoutCards();
    bool FitCards(float width);
    // A preview strip drawn so its letters match text at `size`: the factor,
    // and the strip's whole width at it.
    float PreviewScale(const FontFamilyEntry& family, float size) const;
    float PreviewWidth(const FontFamilyEntry& family, float size) const;     // every card this wide; false when they already are
    // What a sample shows: the user's text, or the name (cards, by the setting).
    std::string SampleTextFor(const std::string& id, const FontFamilyEntry& family) const;
    void UpdateSampleText();        // the sample labels in place, as the user types
    void UpdateCardState(const std::string& id);
    void Select(const std::string& id);
    void SetNotice(const std::string& text, bool offerRetry);
    void ApplyLook();
    void SaveSettings();

    // ----- The catalogue -----
    void SetupMirror();
    void LoadCatalogue();           // the cached one at once, then a refresh in the background
    void StartRefresh();
    void TakeCatalogue(std::shared_ptr<const FontCatalog> catalog);
    void ReadSystemFonts();

    // ----- Downloads, installs -----
    void RequestPreview(const FontFamilyEntry& family);
    void OnPreviewReady(const std::string& id, const std::string& path);
    void TryFamily(const FontFamilyEntry& family);   // the regular style into the cache, drawn here
    void Install(const std::string& id);
    void Remove(const std::string& id);
    void ShowLicence(const std::string& id);
    void ShowInfo(const std::string& id);     // the info button: source, files
    // Installed (on the system or by FontFinder) or tried here: the engine draws it.
    bool CanDraw(const FontFamilyEntry& family) const {
        return drawable_.count(family.id) != 0 || installed_.OnSystem(family);
    }
    // FontFinder installed it and the list has another version, which this
    // computer can install: the family's button says Update.
    bool NeedsUpdateHere(const FontFamilyEntry& family) const;
    bool Busy(const std::string& id) const { return busy_.count(id) != 0; }
    // Runs `task` on the UI thread if the window still exists then.
    void OnUiThread(std::function<void()> task);

    const FontFamilyEntry* FindFamily(const std::string& id) const;

    UltraCanvas::UltraCanvasApplication& app_;
    StartOptions start_;
    std::string dataFolder_;
    FontFinderSettings settings_;
    InstallManifest manifest_;
    std::unique_ptr<MirrorClient> mirror_;
    std::shared_ptr<const FontCatalog> catalog_;
    bool haveCatalogue_ = false;
    bool refreshing_ = false;

    InstallState installed_;
    std::set<std::string> drawable_;           // families this program can draw (installed or tried)
    std::set<std::string> blank_;              // fonts whose preview has no ink: nothing to see
    std::set<std::string> trying_;             // downloading to try
    std::map<std::string, std::string> busy_;  // installing / removing: id -> what the card says
    std::set<std::string> previewAsked_;
    std::map<std::string, std::string> previews_;   // id -> the cached strip

    FontFilter filter_;
    std::vector<const FontFamilyEntry*> results_;
    size_t shown_ = 0;
    int windowWidth_ = 0;
    float cardWidth_ = 280.0f;
    std::string selected_;

    // The cards of the page, by family id: the parts that change.
    struct CardParts {
        UltraCanvas::UltraCanvasCard* card = nullptr;
        UltraCanvas::UltraCanvasContainer* sample = nullptr;
        UltraCanvas::UltraCanvasButton* action = nullptr;
        UltraCanvas::UltraCanvasUIElement* badge = nullptr;   // Installed, beside the button
    };
    std::map<std::string, CardParts> cards_;
    std::vector<UltraCanvas::UltraCanvasLabel*> sampleLabels_;   // in the cards and the page
    std::vector<std::string> sampleIds_;                          // their families

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> left_;
    std::shared_ptr<UltraCanvas::UltraCanvasSidebarNavigation> sidebar_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> heading_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> count_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> sample_;
    std::shared_ptr<UltraCanvas::UltraCanvasSlider> size_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> sizeValue_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> script_;
    std::vector<std::string> scriptIds_;       // the dropdown's rows: "" then the subsets
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> sort_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> cardText_;
    std::shared_ptr<UltraCanvas::UltraCanvasSwitch> variable_;
    std::shared_ptr<UltraCanvas::UltraCanvasSwitch> hideInstalled_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> notice_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> noticeText_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> retry_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> grid_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> more_;   // "Show 60 more" after the page
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> detail_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> detailStatus_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> detailAction_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> detailCompare_;

    std::vector<std::string> compare_;         // the families side by side, in the order added
    bool comparing_ = false;                   // the comparison is shown in the grid's place
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> compareBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> compareText_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> compareShow_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> compareView_;

    int themeHandler_ = 0;
    std::shared_ptr<int> alive_ = std::make_shared<int>(0);
    // Declared last: destroyed first, so no job outlives what it uses.
    JobQueue previewJobs_{3};
    JobQueue workJobs_{1};
};

} // namespace FontFinder
