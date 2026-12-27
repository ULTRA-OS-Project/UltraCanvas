// Tests/UltraAlbumWindowTest.cpp
// UltraAlbum's window over a gallery the test plays: what each answer to the
// permission question shows, and how the photos follow the gallery.
//
//   - before the question: the page that says what for, and no listing;
//   - refused: ask again; refused for good: the settings;
//   - "Select photos": the chosen ones, the line that says so, and
//     "Choose more", which reads the gallery again though access stays the
//     same;
//   - access taken away while the app was in the background: the page again;
//   - an older listing's answer never replaces a newer one's;
//   - only the thumbnails in view are asked for, and one that arrives is shown;
//   - a change of the gallery waits while photos are being selected;
//   - Android's back key (the window's close) ends selecting first;
//   - the grouping and the columns come back at the next start;
//   - a photo whose file is gone is said, not shown as an empty viewer;
//   - an open photo is followed by the grid's next one.
//
// ULTRAALBUM_TEST_SHOTS=<folder> pauses at each page while an ImageMagick
// `import` writes its picture there - for looking, not for checking.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.1.0 - an open photo is followed by the grid's next one
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS

#include "DisplayTestSupport.h"
#include "ui/UltraAlbumWindow.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

static int testCount = 0;
static int failCount = 0;

static void Test(const std::string& name, bool passed) {
    std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl;
    if (!passed) ++failCount;
    ++testCount;
}

namespace {

class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
};

// The gallery: everything is answered when the test says so.
class TestLibrary : public UltraCanvasPhotoLibrary {
public:
    struct State {
        PhotoLibraryAccess access = PhotoLibraryAccess::NotAsked;
        PhotoLibraryAccess answer = PhotoLibraryAccess::Full;   // to the next question
        std::vector<PhotoLibraryItem> items;
        std::vector<std::function<void(std::vector<PhotoLibraryItem>)>> listings;
        std::vector<std::pair<std::string, std::function<void(bool)>>> thumbnails;
        std::vector<std::string> thumbnailPaths;
        std::vector<int> thumbnailSides;
        int asked = 0, settingsOpened = 0, files = 0;
        std::string file;                       // every item's file; "" = gone
        std::vector<std::string> filesAsked;    // the items' ids
        TestLibrary* library = nullptr;
    };
    explicit TestLibrary(State& state) : state_(state) { state_.library = this; }

    PhotoLibraryAccess GetAccess() override { return state_.access; }
    void RequestAccess(std::function<void(PhotoLibraryAccess)> done) override {
        ++state_.asked;
        state_.access = state_.answer;
        done(state_.access);
    }
    bool OpenAccessSettings() override {
        ++state_.settingsOpened;
        return true;
    }
    void ListItems(std::function<void(std::vector<PhotoLibraryItem>)> done) override {
        state_.listings.push_back(std::move(done));
    }
    void RequestThumbnail(const PhotoLibraryItem& item, int side, const std::string& path,
                          std::function<void(bool)> done) override {
        state_.thumbnails.emplace_back(item.id, std::move(done));
        state_.thumbnailPaths.push_back(path);
        state_.thumbnailSides.push_back(side);
    }
    void RequestFile(const PhotoLibraryItem& item, const std::string&,
                     std::function<void(std::string)> done) override {
        ++state_.files;
        state_.filesAsked.push_back(item.id);
        done(state_.file);
    }

private:
    State& state_;
};

std::vector<PhotoLibraryItem> Photos(int count, int videoEvery = 9) {
    std::vector<PhotoLibraryItem> out;
    // The same photos each time: their dates name their thumbnails.
    static const int64_t now = static_cast<int64_t>(std::time(nullptr));
    for (int i = 0; i < count; ++i) {
        PhotoLibraryItem item;
        item.id = std::to_string(100000 - i);
        item.takenAt = now - int64_t(i) * 4 * 3600;
        item.modifiedAt = item.takenAt;
        item.width = 3000;
        item.height = 4000;
        item.isVideo = videoEvery > 0 && i % videoEvery == 4;
        item.durationMs = item.isVideo ? 24000 + i * 1000 : 0;
        item.favourite = i % 7 == 2;
        item.name = "IMG_" + item.id + ".jpg";
        out.push_back(item);
    }
    return out;
}

template <typename T> std::shared_ptr<T> Find(UltraCanvasContainer* in, const std::string& id) {
    for (const auto& child : in->GetChildren()) {
        if (child->GetIdentifier() == id) return std::dynamic_pointer_cast<T>(child);
        if (auto* inner = dynamic_cast<UltraCanvasContainer*>(child.get()))
            if (auto found = Find<T>(inner, id)) return found;
    }
    return nullptr;
}

struct Bench {
    TestApplication& app;
    TestLibrary::State& gallery;
    UltraAlbum::UltraAlbumWindow album;

    Bench(TestApplication& a, TestLibrary::State& state, const std::string& folder)
        : app(a), gallery(state), album(a, {}) {
        album.UseLibrary(std::make_unique<TestLibrary>(state), folder + "/thumbnails", folder + "/settings");
    }
    void Open() {
        album.Create();
        album.Show();
        Frame();
    }
    // What the event loop would do between two events.
    void Frame() {
        for (int i = 0; i < 3; ++i) {
            app.ProcessPostedTasks();
            album.Window()->UpdateAndRender();
        }
        app.ProcessPostedTasks();
    }
    bool Until(const std::function<bool()>& done) {
        for (int i = 0; i < 300 && !done(); ++i) {
            app.ProcessPostedTasks();
            app.ProcessTimers();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return done();
    }
    // The oldest listing still waiting is answered with what is there now.
    void AnswerListing() {
        auto done = std::move(gallery.listings.front());
        gallery.listings.erase(gallery.listings.begin());
        done(gallery.items);
        Frame();
    }
    void ComeBack() {
        album.Window()->onWindowFocus();
        Frame();
    }
    std::shared_ptr<UltraCanvasLabel> Label(const std::string& id) {
        return Find<UltraCanvasLabel>(album.Window(), id);
    }
    std::shared_ptr<UltraCanvasButton> Button(const std::string& id) {
        return Find<UltraCanvasButton>(album.Window(), id);
    }
    bool Shown(const std::string& id) {
        const auto element = Find<UltraCanvasContainer>(album.Window(), id);
        return element && element->IsVisible();
    }
    void Shot(const std::string& name) {
        const char* folder = std::getenv("ULTRAALBUM_TEST_SHOTS");
        if (!folder) return;
        // Twice: without an event loop a frame reaches the display with the
        // next one.
        for (int i = 0; i < 2; ++i) {
            album.Window()->RequestRedraw();
            Frame();
        }
        const std::string command = "import -window root '" + std::string(folder) + "/" + name + ".png'";
        if (std::system(command.c_str()) != 0) std::cerr << "no picture of " << name << std::endl;
    }
};

} // namespace

static void TestAccess(TestApplication& app, const std::string& folder) {
    TestLibrary::State gallery;
    gallery.items = Photos(60);
    Bench b(app, gallery, folder);
    b.Open();
    Test("before the question the page is shown", b.Shown("ua-message") && !b.album.Album()->IsVisible());
    Test("its button allows access", b.Button("ua-message-button")->GetText() == "Allow access");
    Test("the gallery is not read before the user allowed it", gallery.listings.empty() && gallery.asked == 0);
    b.Shot("ask");

    gallery.answer = PhotoLibraryAccess::Denied;
    b.Button("ua-message-button")->onClick();
    b.Frame();
    Test("refused: it can be asked again", b.Button("ua-message-button")->GetText() == "Ask again" && gallery.asked == 1);
    Test("refused: still nothing read", gallery.listings.empty());

    gallery.answer = PhotoLibraryAccess::Blocked;
    b.Button("ua-message-button")->onClick();
    b.Frame();
    Test("refused for good: the settings", b.Button("ua-message-button")->GetText() == "Open settings");
    b.Shot("blocked");
    b.Button("ua-message-button")->onClick();
    Test("the button opens them and does not ask", gallery.settingsOpened == 1 && gallery.asked == 2);

    // Allowed there, for chosen photos, and back.
    gallery.access = PhotoLibraryAccess::Limited;
    gallery.items = Photos(3);
    b.ComeBack();
    Test("back from the settings the gallery is read", gallery.listings.size() == 1);
    b.AnswerListing();
    Test("the chosen photos are shown", b.album.Album()->IsVisible() && b.album.Album()->GetItems().size() == 3);
    Test("and that they are not all", b.Shown("ua-notice") && b.Button("ua-notice-button")->GetText() == "Choose more");
    b.Shot("limited");
    gallery.answer = PhotoLibraryAccess::Limited;
    b.Button("ua-notice-button")->onClick();
    gallery.items = Photos(5);
    Test("Choose more asks the phone, and reads again", gallery.asked == 3 && gallery.listings.size() == 1);
    b.AnswerListing();
    Test("with the photos chosen now", b.album.Album()->GetItems().size() == 5);

    gallery.items.clear();
    b.ComeBack();
    b.AnswerListing();
    Test("none chosen: a page to choose some", b.Shown("ua-message") && !b.Shown("ua-notice") &&
                                                   b.Button("ua-message-button")->GetText() == "Choose photos");

    gallery.access = PhotoLibraryAccess::Full;
    gallery.items = Photos(60);
    b.ComeBack();
    b.AnswerListing();
    Test("everything allowed: no line about it", b.album.Album()->GetItems().size() == 60 && !b.Shown("ua-notice"));
    b.ComeBack();
    Test("coming back with full access does not read again", gallery.listings.empty());

    gallery.access = PhotoLibraryAccess::Blocked;
    b.ComeBack();
    Test("access taken away: the page again", b.Shown("ua-message") && !b.album.Album()->IsVisible());
}

static void TestPhotos(TestApplication& app, const std::string& folder) {
    TestLibrary::State gallery;
    gallery.access = PhotoLibraryAccess::Full;
    gallery.items = Photos(400);
    Bench b(app, gallery, folder);
    b.Open();
    Test("allowed before: no question", gallery.asked == 0 && gallery.listings.size() == 1);
    b.AnswerListing();
    UltraCanvasAlbum& grid = *b.album.Album();
    Test("every photo is in the grid", grid.GetItems().size() == 400);
    Test("under its day", grid.GetItems()[0].section == "Today");
    Test("a video shows its length", grid.GetItems()[4].badgeText == "0:28" &&
                                         grid.GetItems()[4].mediaType == AlbumMediaType::Video);
    Test("a favourite its heart", grid.GetItems()[2].favourite && !grid.GetItems()[1].favourite);
    Test("photos and videos are counted", b.Label("ua-count")->GetText() == "356 photos, 44 videos");
    Test("four columns on a phone", grid.GetConfig().itemsPerRow == 4);

    // Six at once, and no more than a view above and below waits.
    Test("thumbnails are asked for", gallery.thumbnails.size() == 6 && gallery.thumbnails[0].first == "100000");
    Test("those near the view only", b.album.ThumbnailsWaiting() > 10 && b.album.ThumbnailsWaiting() < 150);
    std::error_code ec;
    fs::copy_file(PathFromUtf8(GetResourcesDir() + "media/appicon/UltraAlbum.png"),
                  PathFromUtf8(gallery.thumbnailPaths[0]), ec);
    gallery.thumbnails[0].second(true);
    b.Frame();
    Test("one that arrives is the tile's picture", !ec && grid.GetItems()[0].thumbnailPath == gallery.thumbnailPaths[0]);
    Test("and the next is asked for", gallery.thumbnails.size() == 7);
    b.Shot("photos");

    // The gallery changes twice; the first listing answers last.
    gallery.library->onChanged();
    gallery.library->onChanged();
    Test("each change reads the gallery", gallery.listings.size() == 2);
    auto late = std::move(gallery.listings[0]);
    gallery.listings.erase(gallery.listings.begin());
    gallery.items = Photos(401);
    b.AnswerListing();
    late(Photos(400));
    b.Frame();
    Test("an older listing never replaces a newer one", grid.GetItems().size() == 401);

    // Selecting.
    b.Button("ua-select")->onClick();
    grid.SelectAll();
    b.Frame();
    Test("the title counts what is selected", b.Label("ua-title")->GetText() == "401 selected");
    b.Shot("selecting");
    gallery.items = Photos(402);
    gallery.library->onChanged();
    Test("the gallery is not read under a selection", gallery.listings.empty() && grid.GetSelectedIndices().size() == 401);
    Test("the back key ends selecting and keeps the window", !b.album.Window()->onWindowClosing() && !grid.IsSelecting());
    b.Frame();
    Test("the title is the library's again", b.Label("ua-title")->GetText() == "Library");
    Test("and now it is read", gallery.listings.size() == 1);
    b.AnswerListing();
    Test("with the new photo", grid.GetItems().size() == 402);

    grid.onItemClicked(0);
    b.Frame();
    Test("a photo whose file is gone is said", gallery.files == 1 && b.Shown("ua-notice") &&
                                                   !b.Label("ua-notice-text")->GetText().empty() &&
                                                   !b.Button("ua-notice-button")->IsVisible());

    // Opened, the viewer walks the library in the grid's order, asking for a
    // photo's file when it is reached.
    gallery.file = PathToUtf8(PathFromUtf8(folder) / "photo.ppm");
    {
        std::ofstream out(PathFromUtf8(gallery.file), std::ios::binary);
        out << "P6\n4 3\n255\n" << std::string(4 * 3 * 3, 'a');
    }
    gallery.filesAsked.clear();
    grid.onItemClicked(5);
    UltraCanvasMediaViewer* viewer = nullptr;
    for (const auto& window : app.GetWindows())
        if (auto found = Find<UltraCanvasMediaViewer>(static_cast<UltraCanvasWindow*>(window.get()),
                                                      "MediaViewerWindowView")) viewer = found.get();
    const bool opened = viewer && b.Until([&] { return !viewer->IsLoading() && viewer->GetCount() > 0; });
    Test("a tapped photo opens with the whole library behind it",
         opened && viewer->GetCount() == 402 && viewer->GetCurrentIndex() == 5 && viewer->CanSwipe());
    if (viewer) viewer->GetWindow()->UpdateAndRender();
    const auto display = viewer ? viewer->FindChildById("MV_Surface") : nullptr;
    Test("and fits its window", display && display->GetWidth() == viewer->GetWindow()->GetWidth());
    const auto text = [&viewer](const char* id) {
        const auto* label = viewer ? dynamic_cast<UltraCanvasLabel*>(viewer->FindChildById(id)) : nullptr;
        return label ? label->GetText() : std::string();
    };
    const PhotoLibraryItem& fifth = gallery.items[5];
    Test("in the layout for a phone", viewer && viewer->IsPhoneLayout());
    Test("under its day", text("MV_CaptionTitle") ==
                                  UltraAlbum::GroupTitle(fifth.takenAt, UltraAlbum::Grouping::Days, std::time(nullptr)));
    Test("and its time and album", text("MV_CaptionDetail").rfind(UltraLocalisation::FormatTime(
                                           static_cast<std::time_t>(fifth.takenAt)), 0) == 0 &&
                                   (fifth.album.empty() ||
                                    text("MV_CaptionDetail").find(fifth.album) != std::string::npos));
    for (int i = 0; viewer && i < 3; ++i) {
        viewer->RequestRedraw();
        viewer->GetWindow()->UpdateAndRender();
    }
    b.Shot("opened");
    if (viewer) viewer->Next();
    Test("the next one is the grid's next", viewer && viewer->GetCurrentIndex() == 6 &&
                                            viewer->GetCurrentPath() == gallery.file &&
                                            gallery.filesAsked == std::vector<std::string>{
                                                    gallery.items[5].id, gallery.items[6].id });
    auto* back = viewer ? dynamic_cast<UltraCanvasButton*>(viewer->FindChildById("MV_Back")) : nullptr;
    Test("Back is there", back && back->IsVisible());
    if (back) {
        std::weak_ptr<UltraCanvasWindowBase> shown = viewer->GetWindow()->GetWindowWeakPtr();
        back->onClick();
        const auto closed = [&shown] {
            const auto window = shown.lock();
            return !window || window->GetState() == WindowState::Closed;
        };
        Test("and returns to the grid", b.Until(closed) && b.album.Window()->GetState() != WindowState::Closed);
    }

    // Grouped by month, five columns, and at the next start again.
    Find<UltraCanvasSegmentedControl>(b.album.Window(), "ua-grouping")->SetSelectedIndex(1);
    b.Frame();
    Test("by month", grid.GetItems()[0].section == UltraAlbum::MonthTitle(gallery.items[0].takenAt));
    grid.onItemsPerRowPinched(5);
    b.Shot("months");
}

static void TestNextStart(TestApplication& app, const std::string& folder) {
    TestLibrary::State gallery;
    gallery.access = PhotoLibraryAccess::Full;
    gallery.items = Photos(400);
    Bench b(app, gallery, folder);
    b.Open();
    b.AnswerListing();
    Test("the columns of the last start", b.album.Album()->GetConfig().itemsPerRow == 5);
    Test("and its grouping", b.album.Album()->GetItems()[0].section == UltraAlbum::MonthTitle(gallery.items[0].takenAt));
    Test("a thumbnail made then is there at once", !b.album.Album()->GetItems()[0].thumbnailPath.empty());
    if (std::getenv("ULTRAALBUM_TEST_SHOTS")) {
        b.album.Window()->SetWindowSize(1100, 800);
        b.Shot("tablet");
    }
    b.album.Window()->onWindowResize(1100, 800);
    Test("a tablet has more columns, not larger tiles", b.album.Album()->GetConfig().itemsPerRow == 13);
}

// One photo in a row: whole, and from a thumbnail made for that size. The
// texts in the theme's sizes, with the phone's own text size in them.
static void TestOnePerRowAndText(TestApplication& app, const std::string& folder) {
    TestLibrary::State gallery;
    gallery.access = PhotoLibraryAccess::Full;
    gallery.items = Photos(40);
    Bench b(app, gallery, folder);
    b.Open();
    b.AnswerListing();
    UltraCanvasAlbum& grid = *b.album.Album();
    Test("a pinch may go down to one in a row", grid.GetConfig().pinchMinItemsPerRow == 1);

    std::error_code ec;
    const fs::path picture = PathFromUtf8(GetResourcesDir() + "media/appicon/UltraAlbum.png");
    const auto answerAll = [&] {
        while (!gallery.thumbnails.empty()) {
            auto done = std::move(gallery.thumbnails.front().second);
            gallery.thumbnails.erase(gallery.thumbnails.begin());
            fs::copy_file(picture, PathFromUtf8(gallery.thumbnailPaths.front()), ec);
            gallery.thumbnailPaths.erase(gallery.thumbnailPaths.begin());
            done(!ec);
        }
    };
    for (int i = 0; i < 20 && (i == 0 || !gallery.thumbnails.empty()); ++i) {
        answerAll();
        b.Frame();
    }
    Test("four in a row need the grid's own size only", !gallery.thumbnailSides.empty() &&
         std::all_of(gallery.thumbnailSides.begin(), gallery.thumbnailSides.end(),
                     [](int side) { return side == UltraAlbum::ThumbnailStore::kSide; }));
    gallery.thumbnailSides.clear();
    grid.SetItemsPerRow(1);
    b.Frame();
    Test("one in a row asks for a sharper one", !gallery.thumbnailSides.empty() && gallery.thumbnailSides[0] == 512);
    const std::string before = grid.GetItems()[0].thumbnailPath;
    Test("and shows the other until it comes", !before.empty());
    answerAll();
    b.Frame();
    Test("then that one", grid.GetItems()[0].thumbnailPath != before && grid.GetItems()[0].thumbnailSide == 512);
    gallery.thumbnailSides.clear();
    answerAll();
    b.Frame();
    b.Frame();
    Test("and asks no more for it", std::none_of(gallery.thumbnails.begin(), gallery.thumbnails.end(),
         [&](const auto& asked) { return asked.first == gallery.items[0].id; }));
    b.Shot("one-per-row");

    const auto points = [](ThemeTextRole role) { return static_cast<float>(UltraCanvasTheme::Current().FontSize(role)); };
    const auto shown = [&b](const std::string& id) { return b.Label(id)->GetStyle().fontStyle.fontSize; };
    Test("the title and the count in the theme's sizes",
         std::abs(shown("ua-title") - points(ThemeTextRole::Title)) < 0.01 &&
             std::abs(shown("ua-count") - points(ThemeTextRole::Small)) < 0.01);
    const float title = static_cast<float>(shown("ua-title")), section = grid.GetConfig().sectionFontSize;
    const UltraCanvasTheme before2 = UltraCanvasTheme::Current();
    UltraCanvasTheme larger = before2;
    larger.fonts.scale *= 1.5;
    UltraCanvasTheme::SetCurrent(larger);
    b.Frame();
    Test("a larger text size on the phone makes them larger",
         std::abs(shown("ua-title") - title * 1.5f) < 0.01 &&
             std::abs(grid.GetConfig().sectionFontSize - section * 1.5f) < 0.01);
    b.Shot("large-text");
    UltraCanvasTheme::SetCurrent(before2);
    b.Frame();
}

// The spec's large library. The time is printed, not checked: a CI machine's
// says nothing about a phone's.
static void TestLarge(TestApplication& app, const std::string& folder) {
    TestLibrary::State gallery;
    gallery.access = PhotoLibraryAccess::Full;
    gallery.items = Photos(20000);
    Bench b(app, gallery, folder);
    b.Open();
    const auto start = std::chrono::steady_clock::now();
    b.AnswerListing();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    Test("20,000 photos are shown", b.album.Album()->GetItems().size() == 20000);
    Test("and only those near the view are asked for", b.album.ThumbnailsWaiting() < 150);
    std::cerr << "   20,000 photos from the listing to the third frame: " << ms.count() << " ms" << std::endl;
}

int main() {
    if (!std::getenv("DISPLAY")) {
        if (DisplayTest::DisplayRequired()) {
            std::cerr << "FAIL: a display was required, and there is no DISPLAY" << std::endl;
            return 1;
        }
        std::cerr << "SKIP: whole suite (no DISPLAY)" << std::endl;
        return 0;
    }
    TestApplication app;
    if (!app.Initialize("UltraAlbum")) {
        std::cerr << "FAIL: the application would not initialise" << std::endl;
        return 1;
    }
    // The checks read the English texts; the pictures are in the language of
    // whoever takes them.
    if (!std::getenv("ULTRAALBUM_TEST_SHOTS")) UltraLocalisation::SetLanguage("en");
    app.SetThemePolicy(ThemePolicy::Own);
    UltraCanvasUIElement::SetFollowThemeByDefault(true);
    app.SetThemeProvider(UltraAlbum::ThemeFor);

    const fs::path root = fs::temp_directory_path() /
        ("ultraalbum-window-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root);
    TestAccess(app, PathToUtf8(root / "access"));
    TestPhotos(app, PathToUtf8(root / "photos"));
    TestNextStart(app, PathToUtf8(root / "photos"));
    TestOnePerRowAndText(app, PathToUtf8(root / "photos") + "/one");
    TestLarge(app, PathToUtf8(root / "large"));
    std::error_code ec;
    fs::remove_all(root, ec);
    std::cerr << "\n   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
