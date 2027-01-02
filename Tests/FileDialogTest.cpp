// Tests/FileDialogTest.cpp
// The framework file dialog: what it shows, and the name a Save hands back.
//
// Two glyphs were off centre. The Up button was created without a label, so
// it carried UltraCanvasButton's default "Button" and was laid out as an icon
// beside text: the arrow started at the 8px left padding, 6px right of centre
// in the 28px button, and lost its right arm to the button's clip. The view
// buttons are an UltraCanvasSegmentedControl, which put an icon-only
// segment's glyph at the left padding instead of the segment's centre, 3px
// right of centre in a 30px segment.
//
// The glyphs are masks in the text colour, so they read in the dark look: the
// selected view's is looked for as what stands apart from the accent face.
//
// The tree opens with the folders pinned into UltraFiler's tree
// (UltraCanvasFilerPins.h): a "Pinned" section, open, above the places -
// the tree's pins only, not UltraFiler's favourite folders, and none whose
// folder is gone.
//
// The hover icon menu (Copy / Cut / Rename / Delete on the hovered file) is a
// file manager's toolbar; a picker turns it off unless the caller asks for it
// (FileDialogConfig::hoverIconMenu).
//
// A Save handed back the name exactly as typed. Applications pick the format
// from the extension, so "photo" with JPEG chosen came back without one and
// each application added its own default - UltraPaint ".png" - after the
// dialog had asked about replacing "photo", not the file actually written.
// The name now takes the chosen type's extension (ApplySaveExtension) before
// the "Replace it?" question.
//
// FileDialogConfig::validateNames and addToRecent were declared and never
// read: a name the file system cannot hold reached the caller's write, and a
// dialog made without UltraCanvasFileLoader added nothing to the recent
// files. The dialog now refuses such a name (InvalidFileNameReason) and adds
// what it accepts to the recent files itself.
//
// A Save dialog puts the big icon of the type being saved left of the name
// and type rows, "Drag to Folder" under it. Dragged onto a folder of the
// listing or of the folder tree, it opens that folder - the one the file is
// saved in. Typing a name narrows the listing to the entries that have it in.
// A Settings button at the end of the type row edits the type's save settings (UltraCanvasFileLoader's SAVE SETTINGS):
// greyed out for a type that has none, and stored on OK where every
// application's writer reads them - UCRasterDocument::SaveToFile among them.
//
// The picture's size, when the caller gives it, makes a bitmap type's Settings
// start with a Size row: width x height, Keep proportions. The size is for
// that save only and comes back with it (GetSaveImageSize, and the
// SaveFileDialog that reports a FileSaveImageSize), never stored. A drawing
// (SetDrawingSize) has no pixel size of its own and gets the row all the same,
// opened on the size it is drawn at. The settings dialog has no text above its
// controls and no empty room above its buttons.
//
// The toolbar is UltraFiler's navigation row: Home, Computer, Back, Forward,
// History, Favorites, Up, the path, Sort and the views. Computer shows the
// page of this machine's folders and drives (UltraCanvasComputerPage) in the
// listing's place, where no file can be named but by its whole path; the clock
// and the heart list what UltraFiler recorded and has pinned
// (UltraCanvasFilerHistory.h, UltraCanvasFilerPins.h); the home folder is
// listed the way UltraFiler is set to (UltraCanvasFilerHome.h). The order is
// remembered, and the window's size once the user has given it one: 900 x 600
// until then, also where a settings file still holds the former default. Set
// to a percentage of the screen, it opens at that share of the monitor of the
// window it belongs to, and no other size is remembered.
//
// The naming rule and the settings store are checked on their own and always
// run; the dialog itself is read back from the composited pixels, so that
// part runs under Xvfb and skips - rather than fails - without a display,
// unless ULTRACANVAS_TEST_DISPLAY_REQUIRED=1 (CI's virtual-display step),
// where a skip would read as a pass and fails instead. Plain ctest has no
// display, so until that step ran it nothing did: "its rows scaled down with
// the type" failed on every display from 0.9.541 to 2026-11-15 unseen.
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasBreadcrumb.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasComputerPage.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFileDragIcon.h"
#include "UltraCanvasFileDialogSettings.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasFilerHistory.h"
#include "UltraCanvasFilerHome.h"
#include "UltraCanvasFilerPins.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRasterDocument.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasVolumeMonitor.h"
#ifdef HAS_LIBVIPS
#include "../dialogs/UltraCanvasImageExportDialog.h"
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <glib.h>   // drives GTK's recent-files store, which saves on the main loop
#endif

using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

// The dialog half cannot run. Where a display was asked for that is a
// failure, not a skip (DisplayTest::DisplayRequired); either way a check of
// the half that did run and failed still fails the suite.
#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (DisplayTest::DisplayRequired()) {                                 \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: the dialog itself (" << reason << ")" << std::endl; \
        std::cerr << "\n   " << (testCount - failCount) << "/" << testCount   \
                  << " passed" << std::endl;                                  \
        return failCount == 0 ? 0 : 1;                                        \
    } while (0)

namespace {

// Exposes the drain of what worker threads post to the UI, which a real
// application runs once per event-loop iteration.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
};

// The glyphs are drawn in the text colour, as masks: black on the light
// faces, which with the borders are all lighter than this.
bool IsInk(const Color& px) {
    return px.r < 100 && px.g < 100 && px.b < 100;
}

// The selected segment's glyph is in its own text colour on the accent - white
// on blue in the light look, dark on a lighter blue in the dark: ink is what
// stands well apart from that face.
bool IsOffAccent(const Color& px) {
    const Color face = UltraCanvasTheme::Current().roles.accent;
    return std::abs(px.r - face.r) + std::abs(px.g - face.g) + std::abs(px.b - face.b) > 150;
}

struct InkBox {
    bool found = false;
    int left = 0, top = 0, right = 0, bottom = 0;   // inclusive
    float CenterX() const { return (left + right) / 2.0f; }
    float CenterY() const { return (top + bottom) / 2.0f; }
};

// The dark pixels inside `area` (window coordinates).
InkBox FindInk(UltraCanvasWindow* window, int x0, int y0, int x1, int y1,
               bool (*isInk)(const Color&) = IsInk) {
    InkBox box;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            Color px;
            if (!window->GetPixelColor(x, y, px) || !isInk(px)) continue;
            if (!box.found) {
                box = {true, x, y, x, y};
            } else {
                box.left = std::min(box.left, x);
                box.right = std::max(box.right, x);
                box.top = std::min(box.top, y);
                box.bottom = std::max(box.bottom, y);
            }
        }
    }
    return box;
}

void Report(const char* what, float glyph, float cell) {
    std::cerr << "      " << what << ": glyph centre " << glyph
              << ", cell centre " << cell << std::endl;
}

// The UltraCanvas settings folder (UltraCanvasFileDialogSettings.h), moved
// into `root` so the test never touches a real installation's FileDialog.conf.
void RedirectSettingsFolder(const std::filesystem::path& root) {
    const std::string path = PathToUtf8(root);
#if defined(_WIN32) || defined(_WIN64)
    _putenv_s("APPDATA", path.c_str());
#elif defined(__APPLE__)
    setenv("HOME", path.c_str(), 1);
#else
    setenv("XDG_CONFIG_HOME", path.c_str(), 1);
    // GTK's recent files (recently-used.xbel), where an accepted file goes.
    setenv("XDG_DATA_HOME", path.c_str(), 1);
#endif
}

// Whether GTK's recent files hold `path` - after running the main loop
// until the store has been written (it is added and saved asynchronously).
// Linux only; elsewhere the answer is not looked for.
bool InRecentFiles(const std::filesystem::path& dataHome, const std::string& path) {
#if defined(__linux__)
    gchar* uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
    if (!uri) return false;
    const std::string wanted = uri;
    g_free(uri);
    for (int pass = 0; pass < 300; ++pass) {   // up to about 3 s
        while (g_main_context_iteration(nullptr, FALSE)) {}
        std::ifstream in(dataHome / "recently-used.xbel");
        const std::string xbel((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (xbel.find(wanted) != std::string::npos) return true;
        g_usleep(10000);
    }
#else
    (void)dataHome; (void)path;
#endif
    return false;
}

// The names of the entries a listing shows, in its order, joined by ", ".
std::string ShownNames(const UltraCanvasFilerWidget& listing) {
    std::string names;
    for (const FilerEntry& entry : listing.GetEntries()) {
        if (!names.empty()) names += ", ";
        names += entry.name;
    }
    return names;
}

// The element of this identifier in `dialog`, as the type it has.
template <class Element>
Element* Part(const std::shared_ptr<UltraCanvasFileDialog>& dialog, const std::string& id) {
    return dialog ? dynamic_cast<Element*>(dialog->FindChildById(id)) : nullptr;
}

// A click on a toolbar button, as the button runs it.
void Click(const std::shared_ptr<UltraCanvasFileDialog>& dialog, const std::string& id) {
    auto* button = Part<UltraCanvasButton>(dialog, id);
    if (button && !button->IsDisabled() && button->onClick) button->onClick();
}

// What is drawn where `element` lies, to tell two looks of it apart.
std::string PixelsOf(const std::shared_ptr<UltraCanvasFileDialog>& dialog, const UltraCanvasUIElement& element) {
    for (int frame = 0; frame < 2; ++frame) dialog->UpdateAndRender();
    const Rect2Df r = element.GetBoundsInWindow();
    std::string pixels;
    for (int y = static_cast<int>(r.y); y < static_cast<int>(r.y + r.height); ++y) {
        for (int x = static_cast<int>(r.x); x < static_cast<int>(r.x + r.width); ++x) {
            Color px;
            dialog->GetPixelColor(x, y, px);
            pixels += {static_cast<char>(px.r), static_cast<char>(px.g), static_cast<char>(px.b)};
        }
    }
    return pixels;
}

// Runs what worker threads post until `done`, for up to ten seconds.
bool PumpUntil(TestApplication& app, const std::function<bool()>& done) {
    for (int pass = 0; pass < 1000; ++pass) {
        app.ProcessPostedTasks();
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

// The window as a binary PPM, for a human to look at.
void WritePpm(UltraCanvasWindow* window, int width, int height, const std::string& path) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return;
    out << "P6\n" << width << " " << height << "\n255\n";
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Color px;
            if (!window->GetPixelColor(x, y, px)) px = Colors::Black;
            out.put(static_cast<char>(px.r)).put(static_cast<char>(px.g)).put(static_cast<char>(px.b));
        }
    }
}

// The types UltraPaint offers when saving, cut down.
std::vector<FileFilter> ImageTypes() {
    return {FileFilter("PNG", "png"),
            FileFilter("JPEG", std::vector<std::string>{"jpg", "jpeg"}),
            FileFilter("Archive", "tar.gz"),
            FileFilter("All files", "*")};
}

void CheckName(const std::string& typed, int type, const std::string& expected) {
    const auto types = ImageTypes();
    const std::string got = ApplySaveExtension(typed, types[type], types);
    TEST("\"" + typed + "\" as " + types[type].description + " -> \"" + expected + "\"",
         got == expected);
    if (got != expected) std::cerr << "      got \"" << got << "\"" << std::endl;
}

// Shows a Save dialog, types `name` and presses Enter. Answers the path the
// dialog accepted, or "" when it accepted none (it asked a question instead).
struct SaveRun {
    std::shared_ptr<UltraCanvasFileDialog> dialog;
    UltraCanvasTextInput* nameField = nullptr;
    std::shared_ptr<std::string> accepted = std::make_shared<std::string>();
};

SaveRun ShowSave(const std::string& folder, const std::string& defaultName, int selectedType = 0,
                 const std::string& defaultExtension = "",
                 const std::function<void(FileDialogConfig&)>& adjust = nullptr) {
    FileDialogConfig config;
    config.title = "Save test";
    config.dialogType = FileDialogType::Save;
    config.initialDirectory = folder;
    config.defaultFileName = defaultName;
    config.defaultExtension = defaultExtension;
    config.filters = ImageTypes();
    config.selectedFilterIndex = selectedType;
    config.addToRecent = false;   // the recent-files case turns it on itself
    if (adjust) adjust(config);
    SaveRun run;
    run.dialog = UltraCanvasDialogManager::CreateFileDialog(config);
    auto accepted = run.accepted;
    run.dialog->onFileSelected = [accepted](const std::string& path) { *accepted = path; };
    UltraCanvasDialogManager::ShowDialog(run.dialog, nullptr, nullptr);
    run.nameField = dynamic_cast<UltraCanvasTextInput*>(run.dialog->FindChildById("FileDialogName"));
    return run;
}

void PressEnter(SaveRun& run, const std::string& name) {
    if (!run.nameField || !run.nameField->onEnterPressed) return;
    run.nameField->SetText(name);
    run.nameField->onEnterPressed(name);
}

// The name typed into the field: SetText, then what an edit fires.
void TypeName(SaveRun& run, const std::string& name) {
    if (!run.nameField) return;
    run.nameField->SetText(name);
    if (run.nameField->onTextChanged) run.nameField->onTextChanged(name);
}

// A pointer or key event delivered to `window` through the application's own
// dispatch, as the backend delivers it.
void SendMouse(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindow>& window,
               UCEventType type, const Point2Di& p) {
    UCEvent e;
    e.type = type;
    e.button = UCMouseButton::Left;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    e.pointerWindow = p;
    e.pointer = p;
    app.DispatchEvent(e);
}

void SendKey(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindow>& window,
             UCKeys key) {
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = key;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    app.DispatchEvent(e);
}

Point2Di CentreOf(const UltraCanvasUIElement& element) {
    const Rect2Df r = element.GetBoundsInWindow();
    return Point2Di(static_cast<int>(r.x + r.width / 2), static_cast<int>(r.y + r.height / 2));
}

// Picks the Save icon up and carries it over `area` in steps until `found`
// says the pointer is where it should be; the button stays down. True when
// it got there.
bool DragIconUntil(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindow>& window,
                   const UltraCanvasFileDragIcon& icon, const Rect2Df& area,
                   const std::function<bool()>& found, Point2Di& at) {
    const Point2Di from = CentreOf(icon);
    SendMouse(app, window, UCEventType::MouseDown, from);
    SendMouse(app, window, UCEventType::MouseMove, Point2Di(from.x + 12, from.y - 12));   // past the slop
    for (int y = static_cast<int>(area.y) + 6; y < static_cast<int>(area.y + area.height) - 6; y += 5) {
        for (int x = static_cast<int>(area.x) + 8; x < static_cast<int>(area.x + area.width) - 8; x += 12) {
            at = Point2Di(x, y);
            SendMouse(app, window, UCEventType::MouseMove, at);
            if (found()) return true;
        }
    }
    return false;
}

// The folder the dialog shows, as its path breadcrumb has it - the whole
// path is its tooltip. (Not the dialog's GetCurrentDirectory: windows.h
// renames that, and new callers are not added.)
std::string ShownFolder(const SaveRun& run) {
    auto* crumb = run.dialog ? dynamic_cast<UltraCanvasBreadcrumb*>(run.dialog->FindChildById("FileDialogPath"))
                             : nullptr;
    return crumb ? crumb->GetTooltip() : std::string();
}

std::string Canonical(const std::filesystem::path& p) {
    std::error_code ec;
    const std::filesystem::path c = std::filesystem::canonical(p, ec);
    return PathToUtf8(ec ? p : c);
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   File Dialog Suite"                     << std::endl;
    std::cerr << "========================================" << std::endl;

    std::cerr << "\n--- Save names ---" << std::endl;
    CheckName("photo", 0, "photo.png");
    CheckName("photo.", 0, "photo.png");
    CheckName("photo.png", 0, "photo.png");
    CheckName("photo.PNG", 0, "photo.PNG");
    CheckName("photo.jpg", 0, "photo.png");                 // another offered type's
    CheckName("photo.jpeg", 1, "photo.jpeg");               // any of the type's own
    CheckName("photo.png", 1, "photo.jpg");                 // the type's first
    CheckName("Report v1.2", 0, "Report v1.2.png");         // not an offered type's
    CheckName("backup.tar.gz", 0, "backup.png");            // the longest that matches
    CheckName("backup", 2, "backup.tar.gz");
    CheckName("anything.xyz", 3, "anything.xyz");           // all files: as typed
    CheckName("noext", 3, "noext");
    CheckName(".png", 0, ".png.png");                       // a name, not an extension
    CheckName("/home/me/my.pictures/photo", 0, "/home/me/my.pictures/photo.png");
    CheckName("C:\\Users\\me\\photo.jpg", 0, "C:\\Users\\me\\photo.png");
    {
        const auto types = ImageTypes();
        TEST("A JPEG name finds the JPEG type", FindFilterForName("holiday.JPEG", types) == 1);
        TEST("A name of no offered type finds none", FindFilterForName("notes.txt", types) == -1);
        TEST("The all-files type is never the one found", FindFilterForName("notes", types) == -1);
    }

    std::cerr << "\n--- Default extension ---" << std::endl;
    TEST("A bare name takes the default", ApplyDefaultExtension("photo", "png") == "photo.png");
    TEST("... dotted or not", ApplyDefaultExtension("photo", ".png") == "photo.png");
    TEST("... without its trailing dot", ApplyDefaultExtension("photo.", "png") == "photo.png");
    TEST("A name with an extension keeps it", ApplyDefaultExtension("notes.txt", "png") == "notes.txt");
    TEST("A dot-file is a bare name", ApplyDefaultExtension(".profile", "png") == ".profile.png");
    TEST("Only the last component counts",
         ApplyDefaultExtension("/home/me/my.pictures/photo", "png") == "/home/me/my.pictures/photo.png");
    TEST("No default changes nothing", ApplyDefaultExtension("photo", "") == "photo");

    std::cerr << "\n--- File names ---" << std::endl;
    {
        auto refused = [](const std::string& name, FileNameRules rules) {
            return !InvalidFileNameReason(name, rules).empty();
        };
        const auto win = FileNameRules::Windows;
        const auto posix = FileNameRules::Posix;
        TEST("An ordinary name is a file name everywhere",
             !refused("Report v1.2.png", win) && !refused("Report v1.2.png", posix));
        TEST("So is one in Thai with an emoji", !refused("รายงาน 📷.png", win) && !refused("รายงาน 📷.png", posix));
        TEST("Empty, \".\" and \"..\" are not", refused("", posix) && refused(".", posix) && refused("..", win));
        TEST("A control character is refused everywhere", refused("a\tb", posix) && refused("a\tb", win));
        TEST("\"a:b\" is a name on POSIX, not on Windows", !refused("a:b", posix) && refused("a:b", win));
        TEST("... as are < > \" | ? * on Windows",
             refused("a<b", win) && refused("a>b", win) && refused("a\"b", win) &&
             refused("a|b", win) && refused("a?b", win) && refused("a*b", win));
        TEST("Windows refuses a trailing dot or space", refused("photo.", win) && refused("photo ", win));
        TEST("... and the device names, with any extension",
             refused("CON", win) && refused("con.txt", win) && refused("Lpt1.png", win) &&
             refused("NUL .txt", win) && !refused("CONSOLE.txt", win) && !refused("COM0", win));
        TEST("... which POSIX allows", !refused("CON", posix) && !refused("photo.", posix));
        TEST("The reason names the character", InvalidFileNameReason("a:b", win) == "contains \":\"");
        const std::string long255(255, 'a'), long256(256, 'a');
        TEST("255 bytes fit on POSIX, 256 do not", !refused(long255, posix) && refused(long256, posix));
        std::string thai;   // 100 Thai letters: 300 bytes, 100 UTF-16 units
        for (int i = 0; i < 100; ++i) thai += "ก";
        TEST("Windows counts characters, POSIX bytes", !refused(thai, win) && refused(thai, posix));
    }

    std::cerr << "\n--- Size settings ---" << std::endl;
    {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path store = fs::temp_directory_path(ec) / "FileDialogTest-size";
        fs::remove_all(store, ec);
        fs::create_directories(store, ec);
        RedirectSettingsFolder(store);
        const auto is = [](const Size2Di& size, int width, int height) {
            return size.width == width && size.height == height;
        };
        const Size2Di screen(1920, 1080);

        FileDialogSettings settings = FileDialogSettings::Load();
        TEST("With no settings the size is the default",
             settings.sizing == FileDialogSizing::Custom && is(settings.SizeOn(screen), 900, 600));
        TEST("... or the one the application asked for", is(settings.SizeOn(screen, Size2Di(700, 480)), 700, 480));
        settings.width = 1100;
        settings.height = 700;
        TEST("Customised, it is the user's size", is(settings.SizeOn(screen), 1100, 700));
        TEST("... on a smaller screen no larger than that", is(settings.SizeOn(Size2Di(1024, 640)), 1024, 640));
        TEST("... and as it is where the screen is not known", is(settings.SizeOn(Size2Di()), 1100, 700));
        settings.sizing = FileDialogSizing::PercentOfScreen;
        settings.percent = 50;
        TEST("A percentage is of the screen's width and height", is(settings.SizeOn(screen), 960, 540));
        TEST("... never smaller than the dialog can be", is(settings.SizeOn(Size2Di(800, 600)), 520, 380));
        TEST("The size settings are written and read back", settings.Save() && FileDialogSettings::Load() == settings);

        const auto read = [](const char* text) {
            std::ofstream(FileDialogSettings::FilePath(), std::ios::trunc) << text;
            return FileDialogSettings::Load();
        };
        TEST("The former default size, which every close wrote, is no size the user chose",
             !read("view=0\nwidth=900\nheight=560\n").HasCustomSize());
        TEST("... but it is one that was set since", read("size.mode=custom\nwidth=900\nheight=560\n").HasCustomSize());
        TEST("A percentage out of range is not taken",
             read("size.mode=percent\nsize.percent=400\n").percent == FileDialogSettings::kDefaultPercent);
        fs::remove_all(store, ec);
    }

    std::cerr << "\n--- Save settings ---" << std::endl;
    {
        // Kept away from the user's SaveSettings.conf.
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path store = fs::temp_directory_path(ec) / "FileDialogTest-settings";
        fs::remove_all(store, ec);
        fs::create_directories(store, ec);
        RedirectSettingsFolder(store);

        TEST("JPEG has save settings, by any of its extensions",
             UltraCanvasFileLoader::HasSaveSettings("jpg") &&
             UltraCanvasFileLoader::HasSaveSettings(".JPEG") &&
             UltraCanvasFileLoader::HasSaveSettings("/home/me/my.pictures/photo.jpe"));
        TEST("Radiance HDR is written without options, so it has none",
             !UltraCanvasFileLoader::HasSaveSettings("picture.hdr"));
        {
            // What can hold an alpha channel offers to leave it out.
            std::string without, with;
            for (const char* ext : {"png", "webp", "avif", "heif", "gif", "tif", "jxl", "jp2", "bmp", "ico", "qoi",
                                    "tga", "exr", "psd", "sgi", "ff"}) {
                FileSaveFormat format;
                if (!UltraCanvasFileLoader::FindSaveFormat(ext, format) || !format.FindSetting("transparency"))
                    without += std::string(" ") + ext;
            }
            for (const char* ext : {"jpg", "ppm", "pcx", "hdr", "fits", "dpx", "cin"}) {
                FileSaveFormat format;
                if (UltraCanvasFileLoader::FindSaveFormat(ext, format) && format.FindSetting("transparency"))
                    with += std::string(" ") + ext;
            }
            TEST("Every format with transparency can leave it out" + (without.empty() ? "" : " - not:" + without),
                 without.empty());
            TEST("It is kept unless told otherwise, but in a BMP, which few programs read with it",
                 UltraCanvasFileLoader::GetSaveSettings("qoi").GetBool("transparency") &&
                 !UltraCanvasFileLoader::GetSaveSettings("bmp").GetBool("transparency", true));
            TEST("... and none without it offers to" + (with.empty() ? "" : " - but:" + with), with.empty());
        }
        TEST("Neither has a type the framework does not write",
             !UltraCanvasFileLoader::HasSaveSettings("notes.txt") &&
             !UltraCanvasFileLoader::HasSaveSettings("noextension"));

        FileSaveSettings jpeg = UltraCanvasFileLoader::GetSaveSettings("photo.jpeg");
        TEST("The settings are kept under the format's first extension", jpeg.format == "jpg");
        TEST("Unset, they are the defaults",
             jpeg.GetInt("quality") == 85 && jpeg.GetBool("optimize") && !jpeg.GetBool("progressive"));
        TEST("... and nothing is stored", !UltraCanvasFileLoader::HasStoredSaveSettings("jpg"));

        FileSaveSettings change;
        change.format = "Joint Photographic";   // a name, not an extension
        TEST("Settings naming no format are refused", !UltraCanvasFileLoader::SetSaveSettings(change));
        change.format = "jpeg";
        change.Set("quality", "150");      // out of range
        change.Set("progressive", "yes");
        change.Set("bogus", "1");          // no such setting
        TEST("Settings are stored by any extension of the format",
             UltraCanvasFileLoader::SetSaveSettings(change));
        jpeg = UltraCanvasFileLoader::GetSaveSettings("jpg");
        TEST("A number is clamped into its range", jpeg.GetInt("quality") == 100);
        TEST("An on/off is read as one", jpeg.GetBool("progressive"));
        TEST("A key the format does not have is dropped", jpeg.values.count("bogus") == 0);
        TEST("... and what was not set keeps its default", jpeg.GetBool("optimize"));
        TEST("The format now has stored settings", UltraCanvasFileLoader::HasStoredSaveSettings("jpe"));
        {
            std::ifstream in(UltraCanvasSettingsFolder() / "SaveSettings.conf");
            const std::string conf((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            TEST("They are in SaveSettings.conf, one line each",
                 conf.find("jpg.quality=100\n") != std::string::npos &&
                 conf.find("jpg.progressive=true\n") != std::string::npos);
        }

        UCImageSave::ImageExportOptions options;
        TEST("The image writer's options come from them",
             UltraCanvasFileLoader::GetImageExportOptions("/tmp/out.JPG", options) &&
             options.format == UCImageSaveFormat::JPEG && options.jpeg.quality == 100 &&
             options.jpeg.progressive && options.jpeg.optimizeHuffman);
        TEST("A format without settings still has the writer's format",
             UltraCanvasFileLoader::GetImageExportOptions("x.hdr", options) &&
             options.format == UCImageSaveFormat::HDR);
        TEST("A type the image writer does not write has no options",
             !UltraCanvasFileLoader::GetImageExportOptions("notes.txt", options));
        {
            FileSaveFormat hdr;
            TEST("Radiance HDR is a bitmap format with no settings",
                 UltraCanvasFileLoader::FindSaveFormat("x.hdr", hdr) && hdr.bitmap && hdr.settings.empty());
            FileSaveImageSize half;
            half.width = 300;
            half.height = 200;
            TEST("A chosen size is the writer's target size",
                 UltraCanvasFileLoader::GetImageExportOptions("x.png", half, options) &&
                 options.targetWidth == 300 && options.targetHeight == 200 && !options.maintainAspectRatio);
            TEST("... and the picture's own size is none",
                 UltraCanvasFileLoader::GetImageExportOptions("x.png", FileSaveImageSize(), options) &&
                 options.targetWidth == 0 && options.targetHeight == 0);
        }

        // A plugin's own format.
        FileSaveFormat custom;
        custom.name = "Test format";
        custom.extensions = {"TST", ".ts2"};
        custom.settings = {
                FileSaveSettingSpec::Number("level", "Level", 1, 5, 9),     // default clamped to 5
                FileSaveSettingSpec::Choice("mode", "Mode", {{"a", "A"}, {"b", "B"}}, "c"),
                FileSaveSettingSpec::Toggle("bad.key", "Bad", true)};       // a dot cannot be stored
        UltraCanvasFileLoader::RegisterSaveFormat(custom);
        FileSaveFormat found;
        TEST("A registered format is found by any of its extensions",
             UltraCanvasFileLoader::FindSaveFormat("file.TS2", found) && found.Key() == "tst");
        TEST("... with a key that cannot be stored left out",
             found.settings.size() == 2 && !found.FindSetting("bad.key"));
        const FileSaveSettings fresh = UltraCanvasFileLoader::GetSaveSettings("tst");
        TEST("... and defaults that fit their settings",
             fresh.GetInt("level") == 5 && fresh.Get("mode") == "a");

        TEST("Resetting forgets what was stored", UltraCanvasFileLoader::ResetSaveSettings("jpg") &&
             !UltraCanvasFileLoader::HasStoredSaveSettings("jpg") &&
             UltraCanvasFileLoader::GetSaveSettings("jpg").GetInt("quality") == 85);

#ifdef HAS_LIBVIPS
        // The raster writer uses the stored settings when the caller passes
        // none: the same picture at quality 5 and at 100.
        {
            UCRasterDocument doc(64, 64, RasterPixel(30, 60, 90, 255));
            for (int y = 0; y < 64; ++y)
                for (int x = 0; x < 64; ++x)
                    doc.GetLayer(0)->SetPixel(x, y, RasterPixel(static_cast<uint8_t>(x * 4),
                                                               static_cast<uint8_t>(y * 4),
                                                               static_cast<uint8_t>((x * y) & 255), 255));
            auto sizeAt = [&](int quality) -> uintmax_t {
                FileSaveSettings q;
                q.format = "jpg";
                q.SetInt("quality", quality);
                UltraCanvasFileLoader::SetSaveSettings(q);
                const fs::path file = store / ("q" + std::to_string(quality) + ".jpg");
                std::string error;
                if (!doc.SaveToFile(PathToUtf8(file), error)) return 0;
                std::error_code sec;
                return fs::file_size(file, sec);
            };
            const uintmax_t low = sizeAt(5);
            const uintmax_t high = sizeAt(100);
            TEST("SaveToFile writes with the stored settings", low > 0 && high > low);
            UltraCanvasFileLoader::ResetSaveSettings("jpg");

            // At a chosen size: 64 x 64 written as 32 x 16.
            FileSaveImageSize smaller;
            smaller.width = 32;
            smaller.height = 16;
            UCImageSave::ImageExportOptions sized;
            const std::string file = PathToUtf8(store / "smaller.png");
            std::string error;
            UCRasterDocument reopened;
            TEST("A picture is written at the size chosen for it",
                 UltraCanvasFileLoader::GetImageExportOptions(file, smaller, sized) &&
                 doc.SaveToFile(file, error, &sized) && reopened.LoadFromFile(file, error) &&
                 reopened.GetWidth() == 32 && reopened.GetHeight() == 16);

            // Keep transparency does what it says in every format this build
            // writes that has it: on, a see-through picture reads back
            // see-through; off, it is opaque, on white.
            std::string lost, kept;
            for (const FileSaveFormat& format : UltraCanvasFileLoader::GetSaveFormats()) {
                if (!format.FindSetting("transparency") || !UltraCanvasFileLoader::CanSaveImage(format.Key())) continue;
                for (const bool keep : {true, false}) {
                    // Red on the left, see-through on the right.
                    UCRasterDocument clear(48, 48, RasterPixel(0, 0, 0, 0));
                    for (int y = 0; y < 48; ++y)
                        for (int x = 0; x < 16; ++x) clear.GetActiveLayer()->SetPixel(x, y, RasterPixel(200, 30, 30));
                    const std::string out = PathToUtf8(store / (std::string(keep ? "keep." : "drop.") + format.Key()));
                    FileSaveSettings s = UltraCanvasFileLoader::GetSaveSettings(format.Key());
                    s.SetBool("transparency", keep);
                    UCImageSave::ImageExportOptions o;
                    UCRasterDocument back;
                    if (!UltraCanvasFileLoader::GetImageExportOptions(out, s, o) || !clear.SaveToFile(out, error, &o)) {
                        lost += " " + format.Key() + "(not written)";
                        break;
                    }
                    // A type this build writes and does not read is not looked at.
                    if (!back.LoadFromFile(out, error)) break;
                    const RasterPixel p = back.Flatten()->GetPixel(40, 24);
                    if (keep && p.a != 0) lost += " " + format.Key();
                    if (!keep && (p.a != 255 || p.r < 250 || p.g < 250 || p.b < 250)) kept += " " + format.Key();
                }
            }
            TEST("Keep transparency keeps it, in every format this build writes" +
                 (lost.empty() ? "" : " - not:" + lost), lost.empty());
            TEST("... and without it the picture is on white" + (kept.empty() ? "" : " - not:" + kept), kept.empty());
        }
#endif

        // The other way: an image writer's options stored as the format's
        // settings, as the image export dialog does on Save.
        {
            UCImageSave::ImageExportOptions tiff;
            tiff.format = UCImageSaveFormat::TIFF;
            tiff.tiff.compression = UCImageSave::TiffCompression::DeflateCompression;
            tiff.preserveTransparency = false;
            UCImageSave::ImageExportOptions back;
            TEST("Image writer options are stored as the format's settings",
                 UltraCanvasFileLoader::SetImageExportOptions(tiff) &&
                 UltraCanvasFileLoader::GetSaveSettings("tiff").Get("compression") == "deflate" &&
                 !UltraCanvasFileLoader::GetSaveSettings("tif").GetBool("transparency", true));
            TEST("... and read back as they were",
                 UltraCanvasFileLoader::GetImageExportOptions("x.tif", back) &&
                 back.tiff.compression == UCImageSave::TiffCompression::DeflateCompression &&
                 !back.preserveTransparency);
            UCImageSave::ImageExportOptions gif;
            gif.format = UCImageSaveFormat::GIF;
            gif.gif.colorDepth = UCImageSave::ColorDepth::Indexed_4bit;
            TEST("A GIF's colour depth is its colours",
                 UltraCanvasFileLoader::SetImageExportOptions(gif) &&
                 UltraCanvasFileLoader::GetSaveSettings("gif").Get("colours") == "16");
            UCImageSave::ImageExportOptions bmp;
            bmp.format = UCImageSaveFormat::BMP;
            bmp.preserveTransparency = true;
            TEST("A BMP's one setting is its transparency",
                 UltraCanvasFileLoader::SetImageExportOptions(bmp) &&
                 UltraCanvasFileLoader::GetImageExportOptions("x.bmp", back) && back.preserveTransparency);
            UltraCanvasFileLoader::ResetSaveSettings("bmp");
            UCImageSave::ImageExportOptions hdr;
            hdr.format = UCImageSaveFormat::HDR;
            TEST("A format written without options has nothing to store",
                 !UltraCanvasFileLoader::SetImageExportOptions(hdr));
            UltraCanvasFileLoader::ResetSaveSettings("tif");
            UltraCanvasFileLoader::ResetSaveSettings("gif");
        }
        fs::remove_all(store, ec);
    }

    std::cerr << "\n--- Icon buttons ---" << std::endl;
    {
        // The Up button is made without a label; it used to default to
        // "Button", which laid its arrow out beside text, off centre.
        UltraCanvasButton plain("plain", 0, 0, 28, 28);
        TEST("A button made without a label has none", plain.GetText().empty());
        TEST("... nor one from CreateButton", CreateButton("made", 0, 0, 28, 28)->GetText().empty());
    }

    if (!std::getenv("DISPLAY")) SKIP_ALL("there is no DISPLAY");

    // The dialog remembers its view and size in the settings folder: keep
    // the test's copy away from the user's, and start from the defaults.
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path scratch = fs::temp_directory_path(ec) / "FileDialogTest";
    fs::remove_all(scratch, ec);
    fs::create_directories(scratch / "config", ec);
    fs::create_directories(scratch / "listing" / "A folder", ec);
    std::ofstream(scratch / "listing" / "picture.png") << "not really";
    std::ofstream(scratch / "listing" / "other.png") << "not really either";
    RedirectSettingsFolder(scratch / "config");

    // A home folder of the test's own, as the platforms that read $HOME have
    // it: two of the main folders, one the user made and a hidden one.
#if !defined(_WIN32) && !defined(_WIN64)
    const fs::path home = scratch / "home";
    for (const char* leaf : {"Documents", "Pictures", "Workshop", ".hidden"})
        fs::create_directories(home / leaf, ec);
    std::ofstream(home / "letter.txt") << "Dear all";
    setenv("HOME", PathToUtf8(home).c_str(), 1);
    RedirectSettingsFolder(scratch / "config");   // on macOS HOME is where it is
#endif

    // UltraFiler's pins, as it writes them (UltraFilerFavorites.h): a folder
    // pinned into its tree, a folder that is only a favourite, and a tree pin
    // whose folder is gone.
    fs::create_directories(scratch / "pinned" / "Projects" / "Inside", ec);
    const std::string pinnedFolder = PathToUtf8(scratch / "pinned" / "Projects");
    {
        const fs::path pins = FilerPinsFile();
        fs::create_directories(pins.parent_path(), ec);
        std::ofstream out(pins);
        out << "# UltraFiler Favorites\n"
            << "folder\t1700000000\t" << PathToUtf8(scratch / "listing") << "\n"
            << "tree\t1700000001\t" << pinnedFolder << "\n"
            << "tree\t1700000002\t" << PathToUtf8(scratch / "pinned" / "Gone") << "\n";
    }

    TestApplication app;
    if (!app.Initialize("FileDialogTest")) SKIP_ALL("the application would not initialise");
    UltraCanvasDialogManager::SetUseNativeDialogs(false);

    FileDialogConfig config;
    config.title = "File dialog layout";
    config.dialogType = FileDialogType::Open;
    config.initialDirectory = PathToUtf8(scratch / "listing");
    auto dialog = UltraCanvasDialogManager::CreateFileDialog(config);
    if (!dialog) SKIP_ALL("the file dialog could not be created");
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, nullptr);
    for (int frame = 0; frame < 4; ++frame) dialog->UpdateAndRender();

    std::cerr << "\n--- Pinned folders ---" << std::endl;
    {
        TEST("The pins read are the tree's, of folders that exist",
             ReadFilerTreePins() == std::vector<std::string>{pinnedFolder});
        auto* tree = dynamic_cast<UltraCanvasTreeView*>(dialog->FindChildById("FileDialogFolders"));
        TreeNode* root = tree ? tree->GetRootNode() : nullptr;
        TreeNode* section = root && !root->children.empty() ? root->children.front().get() : nullptr;
        TEST("The tree opens with a Pinned section", section && section->data.text == "Pinned");
        if (section && tree) {
            TEST("... open", section->IsExpanded());
            TEST("... holding the one folder pinned into UltraFiler's tree",
                 section->children.size() == 1 &&
                 section->children.front()->data.text == "Projects");
            TreeNode* pin = section->children.size() == 1 ? section->children.front().get() : nullptr;
            if (pin) {
                TEST("The pinned folder shows its path on hover", pin->data.tooltip == pinnedFolder);
                tree->ExpandNode(pin);
                TEST("... and opens to its own folders",
                     pin->children.size() == 1 && pin->children.front()->data.text == "Inside");
                auto* crumb = dynamic_cast<UltraCanvasBreadcrumb*>(dialog->FindChildById("FileDialogPath"));
                tree->SelectNode(pin);
                TEST("A click on it opens it in the dialog",
                     crumb && crumb->GetTooltip() == Canonical(PathFromUtf8(pinnedFolder)));
                // Back for what follows.
                dialog->SetCurrentDirectory(config.initialDirectory);   // win32-name-ok: the test includes no <windows.h> and calls the name UltraCanvasModalDialog.h declares
            }
        }
    }

    std::cerr << "\n--- Up button ---" << std::endl;
    {
        auto* up = dynamic_cast<UltraCanvasButton*>(dialog->FindChildById("FileDialogUp"));
        TEST("The dialog has its Up button", up != nullptr);
        if (up) {
            const Rect2Df r = up->GetBoundsInWindow();
            // Inside the border and the focus ring.
            const int x0 = static_cast<int>(std::lround(r.x)) + 2;
            const int y0 = static_cast<int>(std::lround(r.y)) + 2;
            const int x1 = static_cast<int>(std::lround(r.x + r.width)) - 2;
            const int y1 = static_cast<int>(std::lround(r.y + r.height)) - 2;
            const InkBox ink = FindInk(dialog.get(), x0, y0, x1, y1);
            TEST("The arrow is drawn", ink.found);
            if (ink.found) {
                const float cx = r.x + r.width / 2.0f - 0.5f;
                const float cy = r.y + r.height / 2.0f - 0.5f;
                Report("horizontal", ink.CenterX(), cx);
                Report("vertical", ink.CenterY(), cy);
                TEST("The arrow is centred across the button", std::fabs(ink.CenterX() - cx) <= 1.0f);
                TEST("The arrow is centred down the button", std::fabs(ink.CenterY() - cy) <= 1.0f);
                // The arrow is 16px wide (24px icon, ink from 4 to 20): none
                // of it is cut off by the button's edge.
                TEST("The arrow is drawn whole", ink.right - ink.left + 1 >= 15);
            }
        }
    }

    std::cerr << "\n--- View buttons ---" << std::endl;
    {
        auto* views = dynamic_cast<UltraCanvasSegmentedControl*>(dialog->FindChildById("FileDialogView"));
        TEST("The dialog has its view buttons", views != nullptr);
        if (views) {
            const Rect2Df r = views->GetBoundsInWindow();
            const int y0 = static_cast<int>(std::lround(r.y)) + 2;
            const int y1 = static_cast<int>(std::lround(r.y + r.height)) - 2;
            const int count = views->GetSegmentCount();
            TEST("There are six views", count == 6);
            TEST("The views share the width equally",
                 views->GetWidthMode() == SegmentWidthMode::Equal);
            // Equal segments: the width shared out in whole pixels after the
            // spacing, starting inside the control's left border.
            const SegmentedControlStyle st = views->GetStyle();
            const int spacing = st.segmentSpacing;
            const int segmentWidth = count > 0
                    ? (static_cast<int>(r.width) - spacing * (count - 1)) / count : 0;
            for (int i = 0; i < count; ++i) {
                const int first = static_cast<int>(st.borderWidth) + i * (segmentWidth + spacing);
                const int last = first + segmentWidth - 1;
                const int left = static_cast<int>(std::lround(r.x)) + first;
                const int right = static_cast<int>(std::lround(r.x)) + last;
                // One pixel in from each side: the separators are not ink.
                // The selected segment's light glyph is looked for inside its
                // rounded corners, outside which the light panel shows.
                const bool selected = i == views->GetSelectedIndex();
                const int inset = selected ? static_cast<int>(std::ceil(ThemeCorners(static_cast<float>(st.cornerRadius)))) : 0;
                const InkBox ink = FindInk(dialog.get(), left + 1 + inset, y0, right - inset, y1,
                                           selected ? IsOffAccent : IsInk);
                const std::string name = "View " + std::to_string(i + 1);
                TEST(name + ": its glyph is drawn", ink.found);
                if (!ink.found) continue;
                const float cx = (left + right) / 2.0f;
                const float cy = r.y + r.height / 2.0f - 0.5f;
                Report("horizontal", ink.CenterX(), cx);
                TEST(name + ": its glyph is centred across the segment",
                     std::fabs(ink.CenterX() - cx) <= 1.0f);
                TEST(name + ": its glyph is centred down the segment",
                     std::fabs(ink.CenterY() - cy) <= 1.0f);
            }
        }
    }

    std::cerr << "\n--- Listing ---" << std::endl;
    {
        auto* listing = dynamic_cast<UltraCanvasFilerWidget*>(dialog->FindChildById("FileDialogListing"));
        TEST("The dialog has its listing", listing != nullptr);
        if (listing) {
            TEST("The listing has no hover icon menu", !listing->IsHoverIconMenuEnabled());
        }
    }
    {
        FileDialogConfig withMenu = config;
        withMenu.hoverIconMenu = true;
        auto other = UltraCanvasDialogManager::CreateFileDialog(withMenu);
        auto* listing = other ? dynamic_cast<UltraCanvasFilerWidget*>(other->FindChildById("FileDialogListing"))
                              : nullptr;
        TEST("A caller that asks for the hover icon menu gets it",
             listing && listing->IsHoverIconMenuEnabled());
    }

    std::cerr << "\n--- Home and Computer ---" << std::endl;
    {
        auto* home = dynamic_cast<UltraCanvasButton*>(dialog->FindChildById("FileDialogHome"));
        auto* computer = dynamic_cast<UltraCanvasButton*>(dialog->FindChildById("FileDialogComputer"));
        auto* up = dynamic_cast<UltraCanvasButton*>(dialog->FindChildById("FileDialogUp"));
        TEST("The dialog has its Home and Computer buttons", home && computer && up);
        if (home && computer && up) {
            const float homeX = home->GetBoundsInWindow().x;
            const float computerX = computer->GetBoundsInWindow().x;
            const float upX = up->GetBoundsInWindow().x;
            TEST("Home comes first, Computer second, then Up", homeX < computerX && computerX < upX);
            float left = -1.0f;
            std::string outOfOrder;
            for (const char* id : {"FileDialogHome", "FileDialogComputer", "FileDialogBack", "FileDialogForward",
                                   "FileDialogHistory", "FileDialogFavorites", "FileDialogUp", "FileDialogPath",
                                   "FileDialogSort", "FileDialogView"}) {
                auto* part = dialog->FindChildById(id);
                const Rect2Df r = part ? part->GetBoundsInWindow() : Rect2Df(0, 0, 0, 0);
                if (!part || r.x < left) outOfOrder += std::string(" ") + id;
                left = r.x + r.width;
                if (part && left > static_cast<float>(dialog->GetWidth())) outOfOrder += std::string(" ") + id;
            }
            TEST("Back, Forward, History and Favorites lie between them, Sort before the views" +
                 (outOfOrder.empty() ? std::string() : " - not:" + outOfOrder), outOfOrder.empty());
            TEST("Home and Computer show a glyph",
                 FindInk(dialog.get(), static_cast<int>(homeX) + 2,
                         static_cast<int>(home->GetBoundsInWindow().y) + 2,
                         static_cast<int>(homeX + home->GetBoundsInWindow().width) - 2,
                         static_cast<int>(home->GetBoundsInWindow().y + home->GetBoundsInWindow().height) - 2).found &&
                 FindInk(dialog.get(), static_cast<int>(computerX) + 2,
                         static_cast<int>(computer->GetBoundsInWindow().y) + 2,
                         static_cast<int>(computerX + computer->GetBoundsInWindow().width) - 2,
                         static_cast<int>(computer->GetBoundsInWindow().y + computer->GetBoundsInWindow().height) - 2).found);
            const char* homeVar =
#if defined(_WIN32) || defined(_WIN64)
                    std::getenv("USERPROFILE");
#else
                    std::getenv("HOME");
#endif
            auto* crumb = dynamic_cast<UltraCanvasBreadcrumb*>(dialog->FindChildById("FileDialogPath"));
            if (homeVar && *homeVar && crumb && home->onClick) {
                home->onClick();
                TEST("Home opens the home folder", crumb->GetTooltip() == Canonical(PathFromUtf8(homeVar)));
            }
        }
        TEST("The file dialog's window can be resized, minimized and maximized",
             config.resizable && config.maximizable && config.minimizable && config.minWidth >= 520);
    }
    {
        // A fresh settings folder: nothing remembered, no folder given.
        const char* homeVar =
#if defined(_WIN32) || defined(_WIN64)
                std::getenv("USERPROFILE");
#else
                std::getenv("HOME");
#endif
        FileDialogConfig unnamed;
        unnamed.dialogType = FileDialogType::Open;
        auto first = UltraCanvasDialogManager::CreateFileDialog(unnamed);
        auto* crumb = first ? dynamic_cast<UltraCanvasBreadcrumb*>(first->FindChildById("FileDialogPath"))
                            : nullptr;
        if (homeVar && *homeVar && crumb) {
            TEST("With no folder given and none remembered it opens in the home folder",
                 crumb->GetTooltip() == Canonical(PathFromUtf8(homeVar)));
        }
    }

    const auto openDialog = [&](const std::string& folder, FileDialogType type = FileDialogType::Open) {
        FileDialogConfig c;
        c.title = "File dialog toolbar";
        c.dialogType = type;
        c.initialDirectory = folder;
        c.addToRecent = false;
        auto made = UltraCanvasDialogManager::CreateFileDialog(c);
        UltraCanvasDialogManager::ShowDialog(made, nullptr, nullptr);
        for (int frame = 0; frame < 2; ++frame) made->UpdateAndRender();
        return made;
    };
    const auto shownPath = [](const std::shared_ptr<UltraCanvasFileDialog>& shown) {
        auto* crumb = Part<UltraCanvasBreadcrumb>(shown, "FileDialogPath");
        return crumb ? crumb->GetTooltip() : std::string();
    };
    const auto isOff = [](const std::shared_ptr<UltraCanvasFileDialog>& shown, const std::string& id) {
        auto* part = shown ? shown->FindChildById(id) : nullptr;
        return !part || part->IsDisabled();
    };
    const auto shoot = [](const std::shared_ptr<UltraCanvasFileDialog>& shown, const std::string& name) {
        const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR");
        if (!shotDir) return;
        for (int frame = 0; frame < 4; ++frame) shown->UpdateAndRender();
        WritePpm(shown.get(), static_cast<int>(shown->GetWidth()), static_cast<int>(shown->GetHeight()),
                 std::string(shotDir) + "/" + name + ".ppm");
    };
    const std::string listingFolder = Canonical(scratch / "listing");

    std::cerr << "\n--- Window size ---" << std::endl;
    {
        TEST("A file dialog is 900 x 600",
             std::lround(FileDialogConfig().width) == 900 && std::lround(FileDialogConfig().height) == 600);
        TEST("... and opens at that size", std::lround(dialog->GetWidth()) == 900 &&
                                           std::lround(dialog->GetHeight()) == 600);
        openDialog(listingFolder)->CloseDialog(DialogResult::Cancel);
        FileDialogSettings kept = FileDialogSettings::Load();
        TEST("A dialog closed at the size it opened with remembers none", kept.width == 0 && kept.height == 0);

        const auto sizeAfter = [&](int width, int height) {
            FileDialogSettings::Update([&](FileDialogSettings& s) { s.width = width; s.height = height; });
            auto shown = openDialog(listingFolder);
            const std::pair<int, int> size(static_cast<int>(std::lround(shown->GetWidth())),
                                           static_cast<int>(std::lround(shown->GetHeight())));
            shown->CloseDialog(DialogResult::Cancel);
            return size;
        };
        TEST("A size the user chose is opened at again", sizeAfter(960, 640) == std::make_pair(960, 640));
        kept = FileDialogSettings::Load();
        TEST("... and stays remembered", kept.width == 960 && kept.height == 640);
        FileDialogSettings::Update([](FileDialogSettings& s) { s.width = 0; s.height = 0; });

        auto resized = openDialog(listingFolder);
        resized->SetSize(880, 620);
        resized->CloseDialog(DialogResult::Cancel);
        kept = FileDialogSettings::Load();
        TEST("A dialog given another size remembers it", kept.width == 880 && kept.height == 620);

        // A percentage of the screen, which wins over that size but keeps it.
        FileDialogSettings::Update([](FileDialogSettings& s) {
            s.sizing = FileDialogSizing::PercentOfScreen;
            s.percent = 50;
        });
        int screenX = 0, screenY = 0, screenWidth = 0, screenHeight = 0;
        dialog->GetScreenBounds(screenX, screenY, screenWidth, screenHeight);
        const Size2Di half = FileDialogSettings::Load().SizeOn(
                Size2Di(dialog->PhysicalToLogical(screenWidth), dialog->PhysicalToLogical(screenHeight)));
        auto share = openDialog(listingFolder);
        TEST("Set to 50 % of the screen, a dialog opens at half its width and height",
             std::abs(std::lround(share->GetWidth()) - half.width) <= 1 &&
             std::abs(std::lround(share->GetHeight()) - half.height) <= 1 && half.width != 880);
        int dialogX = 0, dialogY = 0, dialogWidth = 0, dialogHeight = 0;
        share->GetWindowPosition(dialogX, dialogY);
        share->GetNativeWindowSize(dialogWidth, dialogHeight);
        TEST("... and lies wholly on it", dialogX >= screenX && dialogY >= screenY &&
                                          dialogX + dialogWidth <= screenX + screenWidth &&
                                          dialogY + dialogHeight <= screenY + screenHeight);
        share->SetSize(700, 500);
        share->CloseDialog(DialogResult::Cancel);
        kept = FileDialogSettings::Load();
        TEST("... and given another size, it does not remember that",
             kept.width == 880 && kept.height == 620 && kept.percent == 50);
        FileDialogSettings::Update([](FileDialogSettings& s) { s.sizing = FileDialogSizing::Custom; });
        auto custom = openDialog(listingFolder);
        TEST("Set back, the size chosen before is there again",
             std::lround(custom->GetWidth()) == 880 && std::lround(custom->GetHeight()) == 620);
        custom->CloseDialog(DialogResult::Cancel);
        FileDialogSettings::Update([](FileDialogSettings& s) { s.width = 0; s.height = 0; });
    }

    std::cerr << "\n--- Back and Forward ---" << std::endl;
    {
        auto shown = openDialog(listingFolder);
        const std::string inner = Canonical(scratch / "listing" / "A folder");
        const std::string projects = Canonical(PathFromUtf8(pinnedFolder));
        TEST("Nothing to go back or forward to in a dialog just opened",
             isOff(shown, "FileDialogBack") && isOff(shown, "FileDialogForward"));
        auto* listing = Part<UltraCanvasFilerWidget>(shown, "FileDialogListing");
        if (listing) listing->SetPath(inner);   // as a double-click on the folder does
        TEST("A folder opened in the listing can be left with Back",
             shownPath(shown) == inner && !isOff(shown, "FileDialogBack") && isOff(shown, "FileDialogForward"));
        Click(shown, "FileDialogBack");
        TEST("Back shows the folder before", shownPath(shown) == listingFolder &&
             isOff(shown, "FileDialogBack") && !isOff(shown, "FileDialogForward"));
        Click(shown, "FileDialogForward");
        TEST("Forward returns to the one Back left", shownPath(shown) == inner && isOff(shown, "FileDialogForward"));
        Click(shown, "FileDialogBack");
        shown->SetCurrentDirectory(projects);   // win32-name-ok: the test includes no <windows.h> and calls the name UltraCanvasModalDialog.h declares
        TEST("Opening another folder ends what Forward led to", isOff(shown, "FileDialogForward"));
        Click(shown, "FileDialogBack");
        TEST("... and Back still leads to the one before it", shownPath(shown) == listingFolder);

        const fs::path passing = scratch / "pinned" / "Passing";
        fs::create_directories(passing, ec);
        shown->SetCurrentDirectory(PathToUtf8(passing));   // win32-name-ok: the test includes no <windows.h> and calls the name UltraCanvasModalDialog.h declares
        shown->SetCurrentDirectory(projects);   // win32-name-ok: the test includes no <windows.h> and calls the name UltraCanvasModalDialog.h declares
        fs::remove_all(passing, ec);
        Click(shown, "FileDialogBack");
        TEST("Back steps over a folder that is gone", shownPath(shown) == listingFolder);
        Click(shown, "FileDialogForward");
        TEST("... and Forward leads on from there", shownPath(shown) == projects);
        shown->CloseDialog(DialogResult::Cancel);
    }

    std::cerr << "\n--- Computer page ---" << std::endl;
    {
        auto shown = openDialog(listingFolder);
        auto accepted = std::make_shared<std::string>();
        shown->onFileSelected = [accepted](const std::string& path) { *accepted = path; };
        auto* listing = Part<UltraCanvasFilerWidget>(shown, "FileDialogListing");
        auto* name = Part<UltraCanvasTextInput>(shown, "FileDialogName");
        Click(shown, "FileDialogComputer");
        auto* page = Part<UltraCanvasComputerPage>(shown, "FileDialogComputerPage");
        TEST("Computer shows its page in the listing's place",
             page && page->IsVisible() && listing && !listing->IsVisible());
        TEST("... with Computer alone as the path", shownPath(shown) == "Computer");
        if (page) {
            const auto& cards = page->GetDriveCards();
            TEST("The page has a card for every mounted drive",
                 !cards.empty() && cards.size() == ListMountedVolumes().size());
            TEST("... and the home folder first under Folders",
                 !page->GetFolderTiles()->GetEntries().empty() &&
                 page->GetFolderTiles()->GetEntries().front().path == Canonical(PathFromUtf8(GetEnvUtf8(
#if defined(_WIN32) || defined(_WIN64)
                         "USERPROFILE"
#else
                         "HOME"
#endif
                 ))));
            TEST("The drives' sizes arrive", PumpUntil(app, [&]() {
                for (const auto& card : page->GetDriveCards())
                    if (card->GetSpace().known) return true;
                return false;
            }));
            shoot(shown, "computer-page");
            // The sizes can be there before the page was laid out.
            for (int frame = 0; frame < 2; ++frame) shown->UpdateAndRender();
            std::string wide;
            const Rect2Df frame = page->GetBoundsInWindow();
            for (const auto& card : page->GetDriveCards()) {
                const Rect2Df r = card->GetBoundsInWindow();
                if (r.x < frame.x || r.x + r.width > frame.x + frame.width) wide += " " + card->GetDriveName();
            }
            TEST("Every card lies inside the page" + (wide.empty() ? "" : " - not:" + wide), wide.empty());
        }
        TEST("Nothing is above it, and there is no order or view to choose",
             isOff(shown, "FileDialogUp") && isOff(shown, "FileDialogSort") && isOff(shown, "FileDialogView"));
        // The chosen view is filled with the accent; greyed out it is not.
        const auto accentInViews = [&]() {
            for (int frame = 0; frame < 2; ++frame) shown->UpdateAndRender();
            const Rect2Df r = shown->FindChildById("FileDialogView")->GetBoundsInWindow();
            const Color accent = UltraCanvasTheme::Current().roles.accent;
            int count = 0;
            for (int y = static_cast<int>(r.y); y < static_cast<int>(r.y + r.height); ++y) {
                for (int x = static_cast<int>(r.x); x < static_cast<int>(r.x + r.width); ++x) {
                    Color px;
                    if (shown->GetPixelColor(x, y, px) && px.r == accent.r && px.g == accent.g && px.b == accent.b)
                        ++count;
                }
            }
            return count;
        };
        const int whileOff = accentInViews();
        TEST("The views look greyed out there", whileOff == 0);
        TEST("A file cannot be opened from no folder", !shown->ActivateButton(DialogButton::OK));
        if (name) {
            name->SetText("picture.png");
            if (name->onTextChanged) name->onTextChanged("picture.png");
            if (name->onEnterPressed) name->onEnterPressed("picture.png");
            TEST("... nor by a bare name", accepted->empty() && shown->IsWindowVisible());
            name->SetText("");
            if (name->onTextChanged) name->onTextChanged("");
        }
        Click(shown, "FileDialogBack");
        TEST("Back leaves the page for the folder before it",
             shownPath(shown) == listingFolder && listing && listing->IsVisible() && page && !page->IsVisible());
        TEST("... where the chosen view has its colour again", accentInViews() > 100);
        Click(shown, "FileDialogForward");
        TEST("... and Forward returns to it", page && page->IsVisible() && shownPath(shown) == "Computer");
        if (page && !page->GetDriveCards().empty() && page->GetDriveCards().front()->onOpen) {
            const std::string root = page->GetDriveCards().front()->GetDrivePath();
            page->GetDriveCards().front()->onOpen();
            TEST("A click on a drive opens it",
                 shownPath(shown) == Canonical(PathFromUtf8(root)) && listing->IsVisible() && !page->IsVisible());
#if !defined(_WIN32) && !defined(_WIN64)
            shown->SetCurrentDirectory("/");   // win32-name-ok: the test includes no <windows.h> and calls the name UltraCanvasModalDialog.h declares
#endif
            Click(shown, "FileDialogUp");
            TEST("Up from a drive's root leads to the page", page->IsVisible());
        }
        if (name) {
            const std::string whole = PathToUtf8(scratch / "listing" / "picture.png");
            name->SetText(whole);
            if (name->onTextChanged) name->onTextChanged(whole);
            TEST("A whole path is a file on the page too",
                 shown->ActivateButton(DialogButton::OK) && *accepted == whole);
        }
        if (shown->IsWindowVisible()) shown->CloseDialog(DialogResult::Cancel);
    }

#if !defined(_WIN32) && !defined(_WIN64)
    std::cerr << "\n--- Home folder ---" << std::endl;
    {
        const std::string homeFolder = Canonical(home);
        auto shown = openDialog(listingFolder);
        Click(shown, "FileDialogHome");
        auto* listing = Part<UltraCanvasFilerWidget>(shown, "FileDialogListing");
#if !defined(__APPLE__)
        TEST("Home lists the whole home folder where UltraFiler does",
             listing && ShownNames(*listing) == "Documents, Pictures, Workshop, letter.txt");
#endif
        TEST("... and says that something is hidden",
             listing && listing->GetHiddenItemCount() > 0 &&
             listing->GetHiddenItemsNotice() == FilerHiddenNotice::WhenAnyHidden);
        if (listing && listing->folderIconProvider && !listing->GetEntries().empty()) {
            const std::string icon = listing->folderIconProvider(listing->GetEntries().front());
            TEST("Documents has its own picture", icon.find("folder-documents.svg") != std::string::npos);
        }
        shoot(shown, "home-folder");
        shown->SetCurrentDirectory(listingFolder);   // win32-name-ok: the test includes no <windows.h> and calls the name UltraCanvasModalDialog.h declares
        TEST("The notice is the home folder's alone",
             listing && listing->GetHiddenItemsNotice() == FilerHiddenNotice::NoNotice);
        shown->CloseDialog(DialogResult::Cancel);

        // UltraFiler > Settings > Display > Home folder: predefined folders.
        fs::create_directories(FilerSettingsFile().parent_path(), ec);
        std::ofstream(FilerSettingsFile()) << "display.home.content = predefined\n";
        shown = openDialog(listingFolder);
        Click(shown, "FileDialogHome");
        listing = Part<UltraCanvasFilerWidget>(shown, "FileDialogListing");
        TEST("UltraFiler set to the main folders alone is followed",
             listing && ShownNames(*listing) == "Documents, Pictures, letter.txt");
        shown->CloseDialog(DialogResult::Cancel);
        fs::remove(FilerSettingsFile(), ec);
    }
#endif

    std::cerr << "\n--- History and Favorites ---" << std::endl;
    {
        const std::string picture = Canonical(scratch / "listing" / "picture.png");
        const std::string other = Canonical(scratch / "listing" / "other.png");
        const std::string inner = Canonical(scratch / "listing" / "A folder");
        {
            std::ofstream out(FilerHistoryFile());
            out << "# UltraFiler History\n"
                << "file\t1700000100\t1\t" << other << "\n"
                << "file\t1700000200\t3\t" << picture << "\n"
                << "file\t1700000300\t1\t" << PathToUtf8(scratch / "listing" / "gone.png") << "\n"
                << "folder\t1700000100\t2\t" << inner << "\n";
        }
        {
            std::ofstream out(FilerPinsFile(), std::ios::app);
            out << "file\t1700000003\t" << picture << "\n";
        }
        auto shown = openDialog(listingFolder);
        auto accepted = std::make_shared<std::string>();
        shown->onFileSelected = [accepted](const std::string& path) { *accepted = path; };
        auto* listing = Part<UltraCanvasFilerWidget>(shown, "FileDialogListing");
        Click(shown, "FileDialogHistory");
        auto* pane = shown->FindChildById("FileDialogPlaces");
        auto* places = Part<UltraCanvasFilerWidget>(shown, "FileDialogPlacesList");
        auto* kind = Part<UltraCanvasSegmentedControl>(shown, "FileDialogPlacesKind");
        auto* name = Part<UltraCanvasTextInput>(shown, "FileDialogName");
        TEST("History takes the listing's place", places && pane && pane->IsVisible() && listing && !listing->IsVisible());
        // Its own entries come among those the system recorded (none here but
        // what this test saved), newest first, without the one that is gone.
        const auto position = [&](const std::string& path) {
            const auto& entries = places->GetEntries();
            const auto it = std::find_if(entries.begin(), entries.end(),
                                         [&](const FilerEntry& e) { return e.path == path; });
            return it == entries.end() ? -1 : static_cast<int>(it - entries.begin());
        };
        if (places && kind) {
            TEST("History lists the files used", PumpUntil(app, [&]() { return position(picture) >= 0; }));
            TEST("... newest first", position(picture) >= 0 && position(picture) < position(other));
            TEST("... without one that is gone", ShownNames(*places).find("gone.png") == std::string::npos);
            places->SelectPath(picture);
            TEST("A file selected there is the name", name && name->GetText() == "picture.png");
            shoot(shown, "history");
            kind->SetSelectedIndex(1);
            if (kind->onSegmentSelected) kind->onSegmentSelected(1);
            TEST("Folders lists the folders used", position(inner) >= 0 && position(picture) < 0);
            TEST("... and the file selected before is no longer the name", name && name->GetText().empty());
            places->SetPath(inner);   // as a double-click on the folder does
            TEST("A folder opened there is shown in the listing",
                 shownPath(shown) == inner && listing->IsVisible() && !pane->IsVisible());
        }
        Click(shown, "FileDialogFavorites");
        if (places && kind) {
            TEST("Favorites lists the pinned folders", PumpUntil(app, [&]() { return !places->GetEntries().empty(); }) &&
                 ShownNames(*places) == "listing");
            kind->SetSelectedIndex(0);
            if (kind->onSegmentSelected) kind->onSegmentSelected(0);
            TEST("... and the pinned files", ShownNames(*places) == "picture.png");
            shoot(shown, "favorites");
            Click(shown, "FileDialogFavorites");
            TEST("The heart again shows the folder it lay over",
                 listing->IsVisible() && !pane->IsVisible() && shownPath(shown) == inner);
            Click(shown, "FileDialogFavorites");
            places->SelectPath(picture);
            TEST("OK takes the file selected among the favorites",
                 shown->ActivateButton(DialogButton::OK) && *accepted == picture);
        }
        if (shown->IsWindowVisible()) shown->CloseDialog(DialogResult::Cancel);

        // A dialog given a theme of its own keeps it when a page comes up.
        shown = openDialog(listingFolder);
        shown->ApplyTheme(UltraCanvasTheme::DarkHighContrast());
        const auto panelColour = [&]() {
            for (int frame = 0; frame < 2; ++frame) shown->UpdateAndRender();
            Color px;
            shown->GetPixelColor(4, 4, px);
            return px;
        };
        const Color given = panelColour();
        Click(shown, "FileDialogHistory");
        TEST("A theme the dialog was given stays when a list comes up", panelColour() == given);
        shown->CloseDialog(DialogResult::Cancel);

        shown = openDialog(listingFolder, FileDialogType::SelectFolder);
        *accepted = "";
        shown->onFileSelected = [accepted](const std::string& path) { *accepted = path; };
        Click(shown, "FileDialogFavorites");
        places = Part<UltraCanvasFilerWidget>(shown, "FileDialogPlacesList");
        TEST("A folder picker's favorites are folders alone",
             places && !shown->FindChildById("FileDialogPlacesKind") &&
             PumpUntil(app, [&]() { return ShownNames(*places) == "listing"; }));
        shown->CloseDialog(DialogResult::Cancel);
    }

    std::cerr << "\n--- Sort ---" << std::endl;
    {
        // The smaller of the two files has the later name.
        auto shown = openDialog(listingFolder);
        auto* listing = Part<UltraCanvasFilerWidget>(shown, "FileDialogListing");
        auto* sort = Part<UltraCanvasButton>(shown, "FileDialogSort");
        TEST("A listing starts by name", listing && ShownNames(*listing) == "A folder, other.png, picture.png");
        Click(shown, "FileDialogSort");
        shoot(shown, "sort-menu");
        PopupElement* popup = shown->GetActivePopupElement();
        auto* menu = popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
        TEST("Sort opens a menu", menu != nullptr);
        if (menu && listing && sort) {
            std::string labels;
            for (const MenuItemData& item : menu->GetItems())
                if (!item.label.empty()) labels += (labels.empty() ? "" : ", ") + item.label;
            TEST("... of UltraFiler's orders and both ways",
                 labels == "Name, Size, Type, Date modified, Date created, Ascending, Descending");
            const auto bySize = menu->GetItems()[1].onClick;
            menu->CloseMenu();
            if (bySize) bySize();
            const std::string ascending = PixelsOf(shown, *sort);
            TEST("Size orders by size", ShownNames(*listing) == "A folder, picture.png, other.png");
            listing->SetSortAscending(false);   // as a click on a column header does
            TEST("The arrow shows the way the listing is ordered, however it was set",
                 ShownNames(*listing) == "A folder, other.png, picture.png" &&
                 PixelsOf(shown, *sort) != ascending);
        }
        shown->CloseDialog(DialogResult::Cancel);
        shown = openDialog(listingFolder);
        listing = Part<UltraCanvasFilerWidget>(shown, "FileDialogListing");
        TEST("The next dialog has the same order",
             listing && listing->GetSortField() == FilerSortField::Size && !listing->IsSortAscending());
        if (listing) listing->SetSort(FilerSortField::Name, true);
        shown->CloseDialog(DialogResult::Cancel);
    }

    std::cerr << "\n--- Save dialog ---" << std::endl;
    {
        const std::string folder = PathToUtf8(scratch / "listing");
        auto expect = [&](const char* leaf) { return PathToUtf8(scratch / "listing" / leaf); };

        SaveRun run = ShowSave(folder, "untitled.png");
        PressEnter(run, "photo");
        TEST("A name typed without an extension gets the chosen type's",
             *run.accepted == expect("photo.png"));

        run = ShowSave(folder, "untitled", 1);
        PressEnter(run, "photo");
        TEST("... the type chosen, not the first in the list", *run.accepted == expect("photo.jpg"));

        run = ShowSave(folder, "photo.jpg", 1);
        PressEnter(run, "photo.png");
        TEST("An extension of another type gives way to the chosen one's",
             *run.accepted == expect("photo.jpg"));

        // All files names no extension: a bare name stays bare, unless the
        // caller gave a default extension (FileDialogConfig::defaultExtension).
        run = ShowSave(folder, "untitled", 3);
        PressEnter(run, "photo");
        TEST("All files leaves a bare name bare", *run.accepted == expect("photo"));
        run = ShowSave(folder, "untitled", 3, "png");
        PressEnter(run, "photo");
        TEST("... unless the dialog has a default extension", *run.accepted == expect("photo.png"));
        run = ShowSave(folder, "untitled", 3, "png");
        PressEnter(run, "notes.txt");
        TEST("... which a name with an extension does not get", *run.accepted == expect("notes.txt"));
        run = ShowSave(folder, "untitled", 1, "png");
        PressEnter(run, "photo");
        TEST("... nor one the chosen type gave one", *run.accepted == expect("photo.jpg"));

        // A name the file system cannot hold is refused, with the dialog left
        // open on it; validateNames off lets it through to the caller.
        const std::string tooLong(300, 'x');
        run = ShowSave(folder, "untitled");
        PressEnter(run, tooLong);
        TEST("A name too long for a file is refused", run.accepted->empty() && run.dialog->IsWindowVisible());
        for (const auto& open : UltraCanvasDialogManager::GetActiveDialogs()) {
            if (open && open != dialog) open->CloseDialog(DialogResult::Cancel);
        }
        run = ShowSave(folder, "untitled", 0, "",
                       [](FileDialogConfig& c) { c.validateNames = false; });
        PressEnter(run, tooLong);
        TEST("... unless validateNames is off", *run.accepted == expect((tooLong + ".png").c_str()));

#if defined(__linux__)
        // What a Save accepts goes on the recent files when addToRecent is
        // on (as UltraCanvasFileLoader sets it), and not when it is off.
        run = ShowSave(folder, "untitled", 0, "",
                       [](FileDialogConfig& c) { c.addToRecent = true; });
        PressEnter(run, "remembered");
        TEST("addToRecent puts the saved file on the recent files",
             InRecentFiles(scratch / "config", expect("remembered.png")));
        run = ShowSave(folder, "untitled");
        PressEnter(run, "forgotten");
        TEST("... and leaves it off when it is off",
             !InRecentFiles(scratch / "config", expect("forgotten.png")));
#endif

        // Through UltraCanvasFileLoader: FileDialogOptions::defaultExtension
        // reaches the framework dialog.
        {
            UltraCanvasDialogManager::SetUseNativeDialogs(false);
            auto saved = std::make_shared<std::string>();
            FileDialogOptions opts;
            opts.SetTitle("Loader save").SetInitialDirectory(folder)
                .AddFilter("All files", std::string("*"))
                .SetDefaultExtension("png").SetRegisterAsRecent(false);
            UltraCanvasFileLoader::SaveFileDialog(opts, [saved](DialogResult r, const std::string& path) {
                if (r == DialogResult::OK) *saved = path;
            });
            const auto open = UltraCanvasDialogManager::GetActiveDialogs();
            auto* shown = open.empty() ? nullptr : dynamic_cast<UltraCanvasFileDialog*>(open.back().get());
            auto* field = shown ? dynamic_cast<UltraCanvasTextInput*>(shown->FindChildById("FileDialogName"))
                                : nullptr;
            TEST("UltraCanvasFileLoader shows the framework Save dialog", field != nullptr);
            if (field && field->onEnterPressed) {
                field->SetText("loader");
                field->onEnterPressed("loader");
            }
            TEST("... which gives a bare name FileDialogOptions' default extension",
                 *saved == expect("loader.png"));
        }

        // ----- the icon beside the name and type, the Settings button on the type row -----
        {
            run = ShowSave(folder, "untitled.png");
            for (int frame = 0; frame < 3; ++frame) run.dialog->UpdateAndRender();
            auto* icon = dynamic_cast<UltraCanvasFileDragIcon*>(run.dialog->FindChildById("FileDialogFileIcon"));
            auto* settings = dynamic_cast<UltraCanvasButton*>(run.dialog->FindChildById("FileDialogSaveSettings"));
            auto* listing = dynamic_cast<UltraCanvasFilerWidget*>(run.dialog->FindChildById("FileDialogListing"));
            auto* tree = dynamic_cast<UltraCanvasTreeView*>(run.dialog->FindChildById("FileDialogFolders"));
            TEST("A Save dialog has the file icon and the Settings button", icon && settings);
            if (icon && settings && run.nameField) {
                const Rect2Df iconBox = icon->GetBoundsInWindow();
                const Rect2Df nameBox = run.nameField->GetBoundsInWindow();
                const Rect2Df buttonBox = settings->GetBoundsInWindow();
                auto* nameLabel = run.dialog->FindChildById("FileDialogNameLabel");
                auto* typeBox = run.dialog->FindChildById("FileDialogType");
                auto* caption = dynamic_cast<UltraCanvasLabel*>(run.dialog->FindChildById("FileDialogFileIconCaption"));
                TEST("... the big icon left of the name and type, the button after the type",
                     nameLabel && typeBox && iconBox.x + iconBox.width <= nameLabel->GetBoundsInWindow().x &&
                     typeBox->GetBoundsInWindow().x + typeBox->GetBoundsInWindow().width <= buttonBox.x);
                TEST("... the icon as tall as both rows, from the name's line",
                     typeBox && std::fabs(iconBox.y - nameBox.y) <= 1.0f &&
                     iconBox.y + iconBox.height >= typeBox->GetBoundsInWindow().y + typeBox->GetBoundsInWindow().height - 1.0f);
                TEST("... and the button on the type's line",
                     typeBox && std::fabs(buttonBox.y - typeBox->GetBoundsInWindow().y) <= 1.0f);
                TEST("\"Drag to Folder\" is written under the icon",
                     caption && caption->GetText() == "Drag to Folder" &&
                     caption->GetBoundsInWindow().y >= iconBox.y + iconBox.height - 1.0f);
                TEST("The icon is the type being saved", icon->GetFileName() == "untitled.png");
                TEST("PNG has settings, so the button can be used", !settings->IsDisabled());
                TypeName(run, "photo");
                TEST("The icon follows the name, with the type's extension",
                     icon->GetFileName() == "photo.png");
                if (auto* types = dynamic_cast<UltraCanvasDropdown*>(run.dialog->FindChildById("FileDialogType"))) {
                    types->SetSelectedIndex(3);                 // All files
                    TypeName(run, "notes.txt");
                    TEST("A type without settings greys the button out", settings->IsDisabled());
                    TypeName(run, "photo.jpg");
                    TEST("... and a name's own type is the one that counts",
                         !settings->IsDisabled() && icon->GetFileName() == "photo.jpg");
                    TypeName(run, "noext");
                    TEST("... a name of no type has none", settings->IsDisabled());
                    types->SetSelectedIndex(0);
                }
                // Typing a name narrows the listing to what has it in.
                if (listing) {
                    auto names = [listing]() {
                        std::vector<std::string> shown;
                        for (const FilerEntry& e : listing->GetEntries()) shown.push_back(e.name);
                        return shown;
                    };
                    auto has = [](const std::vector<std::string>& v, const char* n) {
                        return std::find(v.begin(), v.end(), n) != v.end();
                    };
                    TypeName(run, "");   // what the type tests above typed
                    for (int frame = 0; frame < 3; ++frame) run.dialog->UpdateAndRender();
                    const auto all = names();
                    TEST("Before typing the listing shows the folder",
                         has(all, "picture.png") && has(all, "other.png") && has(all, "A folder"));
                    TypeName(run, "PICT");
                    auto shown = names();
                    TEST("Typing a name filters the listing, whatever the case",
                         has(shown, "picture.png") && !has(shown, "other.png") && !has(shown, "A folder"));
                    TypeName(run, "fold");
                    shown = names();
                    TEST("... folders included", has(shown, "A folder") && !has(shown, "picture.png"));
                    TypeName(run, "");
                    shown = names();
                    TEST("An empty name shows everything again", shown.size() == all.size());
                    TypeName(run, "pic");
                    run.dialog->SetDefaultFileName("chosen.png");   // the dialog's own change, no search
                    TEST("A name the dialog puts in leaves the filter as typed",
                         has(names(), "picture.png") && !has(names(), "other.png"));
                    TypeName(run, "");
                }
                if (const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR")) {
                    run.dialog->SetDefaultFileName("holiday photo");   // put in, not typed: no filter
                    for (int frame = 0; frame < 3; ++frame) run.dialog->UpdateAndRender();
                    WritePpm(run.dialog.get(), static_cast<int>(run.dialog->GetWidth()),
                             static_cast<int>(run.dialog->GetHeight()),
                             std::string(shotDir) + "/save-dialog.ppm");
                }
            }

            // Dropped on "A folder" in the listing: that is where the file goes.
            if (icon && listing) {
                const std::string target = Canonical(scratch / "listing" / "A folder");
                Point2Di at;
                const bool over = DragIconUntil(app, run.dialog, *icon, listing->GetBoundsInWindow(),
                        [&]() { return Canonical(PathFromUtf8(listing->GetIncomingDropFolder())) == target; },
                        at);
                TEST("Dragged over the listing, the icon frames the folder under it", over);
                TEST("... while the icon is being dragged", icon->IsDragging());
                if (const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR")) {
                    for (int frame = 0; frame < 2; ++frame) run.dialog->UpdateAndRender();
                    WritePpm(run.dialog.get(), static_cast<int>(run.dialog->GetWidth()),
                             static_cast<int>(run.dialog->GetHeight()),
                             std::string(shotDir) + "/save-dialog-drag.ppm");
                }
                SendMouse(app, run.dialog, UCEventType::MouseUp, at);
                TEST("Dropped on a folder of the listing, the dialog opens it",
                     Canonical(PathFromUtf8(ShownFolder(run))) == target);
                TEST("... and the drag is over", !icon->IsDragging() && listing->GetIncomingDropFolder().empty());
                PressEnter(run, "inside");
                TEST("... so the file is saved there",
                     Canonical(PathFromUtf8(*run.accepted).parent_path()) == target);
            }

            // Escape ends the drag, not the dialog.
            run = ShowSave(folder, "untitled.png");
            for (int frame = 0; frame < 3; ++frame) run.dialog->UpdateAndRender();
            icon = dynamic_cast<UltraCanvasFileDragIcon*>(run.dialog->FindChildById("FileDialogFileIcon"));
            listing = dynamic_cast<UltraCanvasFilerWidget*>(run.dialog->FindChildById("FileDialogListing"));
            tree = dynamic_cast<UltraCanvasTreeView*>(run.dialog->FindChildById("FileDialogFolders"));
            if (icon && listing) {
                const std::string start = ShownFolder(run);
                Point2Di at;
                DragIconUntil(app, run.dialog, *icon, listing->GetBoundsInWindow(),
                              [&]() { return !listing->GetIncomingDropFolder().empty(); }, at);
                SendKey(app, run.dialog, UCKeys::Escape);
                TEST("Escape ends the drag", !icon->IsDragging());
                TEST("... and leaves the dialog open", run.dialog->IsWindowVisible() && run.accepted->empty());
                SendMouse(app, run.dialog, UCEventType::MouseUp, at);
                TEST("... and the release after it drops nothing", ShownFolder(run) == start);
            }
            // Dropped on a row of the folder tree: that folder.
            if (icon && tree) {
                const std::string start = ShownFolder(run);
                Point2Di at;
                const bool over = DragIconUntil(app, run.dialog, *icon, tree->GetBoundsInWindow(),
                        [&]() { return tree->GetDropTargetNode() != nullptr; }, at);
                TEST("Dragged over the folder tree, a folder row takes the drop", over);
                SendMouse(app, run.dialog, UCEventType::MouseUp, at);
                std::error_code dec;
                const std::string now = ShownFolder(run);
                TEST("Dropped on it, the dialog opens that folder",
                     over && now != start && std::filesystem::is_directory(PathFromUtf8(now), dec));
                TEST("... and the row is no longer highlighted", tree->GetDropTargetNode() == nullptr);
            }
            // Out of the window the drag is the platform's, and the window it
            // lands on answers with a folder: a file display names the one
            // under the pointer (DeliverSaveDrop, as the platform calls it).
            if (listing) {
                const Rect2Di lb = listing->GetBoundsInWindow();
                const std::string named = run.dialog->DeliverSaveDrop(
                        "untitled.png", Point2Di(lb.x + lb.width / 2, lb.y + lb.height / 2));
                std::error_code dec;
                TEST("A save drag dropped on a file display is told its folder",
                     !named.empty() && std::filesystem::is_directory(PathFromUtf8(named), dec));
                TEST("... and the display shows no drop after it", listing->GetIncomingDropFolder().empty());
            }
            if (icon && icon->onDroppedOnFolder) {
                const std::filesystem::path other = PathFromUtf8(folder) / "Dropped elsewhere";
                std::error_code dec;
                std::filesystem::create_directories(other, dec);
                icon->onDroppedOnFolder(PathToUtf8(other));
                TEST("The folder another program names becomes the dialog's",
                     Canonical(PathFromUtf8(ShownFolder(run))) == Canonical(other));
                auto* crumb = dynamic_cast<UltraCanvasBreadcrumb*>(run.dialog->FindChildById("FileDialogPath"));
                TEST("The path is a breadcrumb, as in UltraFiler, ending in that folder",
                     crumb && crumb->GetItemCount() >= 2 &&
                     crumb->GetItem(static_cast<int>(crumb->GetItemCount()) - 1)->text == "Dropped elsewhere");
                std::vector<MenuItemData> menu;
                if (crumb && crumb->GetItemCount())
                    if (const auto& items = crumb->GetItem(static_cast<int>(crumb->GetItemCount()) - 1)->contextMenuProvider)
                        menu = items();
                TEST("... with Open folder and Copy path on a right-click",
                     menu.size() == 2 && menu[0].label == "Open folder" && menu[1].label == "Copy path");
            }
            run.dialog->CloseDialog(DialogResult::Cancel);

            // The Settings button: the type's settings, stored on OK.
            run = ShowSave(folder, "untitled.jpg", 1);
            for (int frame = 0; frame < 3; ++frame) run.dialog->UpdateAndRender();
            settings = dynamic_cast<UltraCanvasButton*>(run.dialog->FindChildById("FileDialogSaveSettings"));
            const size_t before = UltraCanvasDialogManager::GetActiveDialogs().size();
            if (settings && settings->onClick) settings->onClick();
            const auto open = UltraCanvasDialogManager::GetActiveDialogs();
            auto top = open.size() > before ? open.back() : nullptr;
            TEST("The Settings button opens the type's settings",
                 top && top->GetDialogTitle() == "JPEG settings");
            if (top) {
                auto* quality = dynamic_cast<UltraCanvasSlider*>(top->FindChildById("SaveSetting_quality"));
                auto* progressive = dynamic_cast<UltraCanvasCheckbox*>(top->FindChildById("SaveSetting_progressive"));
                TEST("... one control per setting", quality && progressive);
                if (!quality || !progressive)
                    std::cerr << "      quality " << top->FindChildById("SaveSetting_quality")
                              << ", progressive " << top->FindChildById("SaveSetting_progressive") << std::endl;
                if (quality && progressive) {
                    TEST("... showing the current values", std::lround(quality->GetValue()) == 85 &&
                                                          !progressive->IsChecked());
                    quality->SetValue(42);
                    progressive->SetChecked(true);
                    if (const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR")) {
                        for (int frame = 0; frame < 3; ++frame) top->UpdateAndRender();
                        WritePpm(top.get(), static_cast<int>(top->GetWidth()),
                                 static_cast<int>(top->GetHeight()),
                                 std::string(shotDir) + "/save-settings.ppm");
                    }
                    top->ActivateButton(DialogButton::OK);
                    const FileSaveSettings stored = UltraCanvasFileLoader::GetSaveSettings("jpg");
                    TEST("OK stores them for every application",
                         stored.GetInt("quality") == 42 && stored.GetBool("progressive"));
                }
            }
            UltraCanvasFileLoader::ResetSaveSettings("jpg");
            run.dialog->CloseDialog(DialogResult::Cancel);

            // From a settings window: the window's type size (UltraSnip's
            // File type page), every control inside a window no wider than
            // the captions and controls need. That size is the theme's body
            // size since the kit follows the theme (0.9.541) - 12 where no
            // desktop names a font, as under Xvfb - so it is not always
            // smaller than the dialog's own 12; the rows are measured below,
            // at a size that is.
            {
                const size_t count = UltraCanvasDialogManager::GetActiveDialogs().size();
                SettingsPageKit::ShowSaveSettingsDialog("jpg", nullptr);
                const auto now = UltraCanvasDialogManager::GetActiveDialogs();
                auto small = now.size() > count ? now.back() : nullptr;
                TEST("A settings window opens a type's settings in its own type size",
                     small && small->GetStyle().messageFontSize == SettingsPageKit::TextFontSize());
                if (small) {
                    for (int frame = 0; frame < 3; ++frame) small->UpdateAndRender();
                    auto* box = small->FindChildById("SaveSetting_progressive");
                    auto* slider = small->FindChildById("SaveSetting_quality");
                    auto* defaults = small->FindChildById("SaveSettingsDefaults");
                    const float width = static_cast<float>(small->GetWidth());
                    TEST("... every control inside the window",
                         slider && box && slider->GetBoundsInWindow().Right() <= width &&
                         box->GetBoundsInWindow().Right() <= width);
                    TEST("... and Defaults as wide as the buttons beside it, at least",
                         defaults && defaults->GetWidth() >= small->GetStyle().buttonWidth);
                    if (const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR")) {
                        WritePpm(small.get(), static_cast<int>(small->GetWidth()),
                                 static_cast<int>(small->GetHeight()),
                                 std::string(shotDir) + "/save-settings-small.ppm");
                    }
                    small->CloseDialog(DialogResult::Cancel);
                }
            }

            // At a type size below the dialog's own 12 - the 10 the settings
            // windows had before they followed the theme - its rows scale
            // down with the type and it is as wide as its content: at the
            // dialog's own 12 and a fixed 420 it towered over the 10-point
            // window it came from. Measured against the dialog at its own
            // size rather than a pixel count, so it holds at any desktop's.
            {
                struct Measured { float row = 0.0f; float width = 0.0f; };
                auto measure = [](float fontSize) -> Measured {
                    Measured m;
                    const size_t count = UltraCanvasDialogManager::GetActiveDialogs().size();
                    UltraCanvasFileLoader::ShowSaveSettingsDialog("jpg", FileSavePicture(), FileSaveImageSize(),
                                                                  nullptr, nullptr, fontSize);
                    const auto now = UltraCanvasDialogManager::GetActiveDialogs();
                    auto shown = now.size() > count ? now.back() : nullptr;
                    if (!shown) return m;
                    for (int frame = 0; frame < 3; ++frame) shown->UpdateAndRender();
                    if (auto* box = shown->FindChildById("SaveSetting_progressive")) m.row = box->GetHeight();
                    m.width = static_cast<float>(shown->GetWidth());
                    shown->CloseDialog(DialogResult::Cancel);
                    return m;
                };
                const Measured own = measure(0.0f);
                const Measured smaller = measure(10.0f);
                TEST("A type's settings at a smaller type size: its rows scaled down with the type",
                     own.row > 0.0f && smaller.row > 0.0f && smaller.row < own.row);
                TEST("... as wide as its content, not a fixed 420",
                     smaller.width > 0.0f && smaller.width < own.width && smaller.width < 420.0f);
                if (smaller.row >= own.row || smaller.width >= own.width)
                    std::cerr << "      row " << smaller.row << " / " << own.row
                              << ", width " << smaller.width << " / " << own.width << std::endl;
            }

            // The dialog is sized for its rows before anything is measured, so
            // a control taller than the row it was counted as pushes the last
            // ones out: at Windows' 9 a slider's value stood 24 px in a 21 px
            // row, and WebP's three sliders cut Keep transparency in half.
            {
                std::string cut;
                for (const char* type : {"webp", "avif", "jxl", "png", "jpg", "tiff"}) {
                    for (float fontSize : {9.0f, 10.0f, 12.0f, 15.0f}) {
                        FileSaveFormat format;
                        if (!UltraCanvasFileLoader::FindSaveFormat(type, format) || format.settings.empty()) continue;
                        FileSavePicture picture;
                        picture.width = 794;
                        picture.height = 1123;
                        const size_t count = UltraCanvasDialogManager::GetActiveDialogs().size();
                        UltraCanvasFileLoader::ShowSaveSettingsDialog(type, picture, FileSaveImageSize(),
                                                                      nullptr, nullptr, fontSize);
                        const auto now = UltraCanvasDialogManager::GetActiveDialogs();
                        auto shown = now.size() > count ? now.back() : nullptr;
                        if (!shown) { cut += std::string(" ") + type + " (not shown)"; continue; }
                        for (int frame = 0; frame < 3; ++frame) shown->UpdateAndRender();
                        auto* form = shown->FindChildById("SaveSettingsForm");
                        auto* last = shown->FindChildById("SaveSetting_" + format.settings.back().key);
                        const float over = form && last ? last->GetBoundsInWindow().Bottom() -
                                                          form->GetBoundsInWindow().Bottom() : 1000.0f;
                        if (over > 0.5f)
                            cut += " " + std::string(type) + "@" + std::to_string(static_cast<int>(fontSize)) + ":" +
                                   std::to_string(static_cast<int>(std::lround(over))) + "px";
                        const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR");
                        if (shotDir && std::string(type) == "webp" && fontSize == 9.0f) {
                            WritePpm(shown.get(), static_cast<int>(shown->GetWidth()),
                                     static_cast<int>(shown->GetHeight()),
                                     std::string(shotDir) + "/save-settings-webp-9.ppm");
                        }
                        shown->CloseDialog(DialogResult::Cancel);
                    }
                }
                TEST("Every setting is inside the dialog, at any type size", cut.empty());
                if (!cut.empty()) std::cerr << "      past the end of the form:" << cut << std::endl;
            }

            // The picture's size given: a Size row first, for this save only.
            auto openSettings = [&](SaveRun& r) -> std::shared_ptr<UltraCanvasModalDialog> {
                auto* button = dynamic_cast<UltraCanvasButton*>(r.dialog->FindChildById("FileDialogSaveSettings"));
                const size_t count = UltraCanvasDialogManager::GetActiveDialogs().size();
                if (!button || button->IsDisabled() || !button->onClick) return nullptr;
                button->onClick();
                const auto now = UltraCanvasDialogManager::GetActiveDialogs();
                return now.size() > count ? now.back() : nullptr;
            };
            run = ShowSave(folder, "picture.png", 0, "", [](FileDialogConfig& c) {
                c.imageWidth = 640;
                c.imageHeight = 480;
            });
            TEST("Nothing chosen, the size is the picture's own", run.dialog->GetSaveImageSize().IsOriginal());
            auto sizeLine = [&run]() {
                auto* label = dynamic_cast<UltraCanvasLabel*>(run.dialog->FindChildById("FileDialogPictureSize"));
                return label ? label->GetText() : std::string("<none>");
            };
            TEST("Under the type: the pixels and the proportions of a bitmap",
                 sizeLine() == "640 \xC3\x97 480 pixels (4:3)");
            if (const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR")) {
                for (int frame = 0; frame < 3; ++frame) run.dialog->UpdateAndRender();
                WritePpm(run.dialog.get(), static_cast<int>(run.dialog->GetWidth()),
                         static_cast<int>(run.dialog->GetHeight()), std::string(shotDir) + "/save-dialog-size.ppm");
            }
            top = openSettings(run);
            auto* sizeW = top ? dynamic_cast<UltraCanvasSpinner*>(top->FindChildById("SaveSizeWidth")) : nullptr;
            auto* sizeH = top ? dynamic_cast<UltraCanvasSpinner*>(top->FindChildById("SaveSizeHeight")) : nullptr;
            auto* keep = top ? dynamic_cast<UltraCanvasCheckbox*>(top->FindChildById("SaveSizeKeepProportions"))
                             : nullptr;
            TEST("With the picture's size, a bitmap's settings have a Size row", sizeW && sizeH && keep);
            // At the Save dialog's type size, fields and lists included: at a
            // fixed 12 its captions, checkboxes and buttons towered over the
            // Save dialog (and its own fields) where the theme's body text is
            // smaller, as on Windows.
            if (top && sizeW) {
                const float typeSize = run.dialog->GetStyle().messageFontSize;
                auto* list = dynamic_cast<UltraCanvasDropdown*>(top->FindChildById("SaveSetting_colours"));
                TEST("The settings are at the Save dialog's type size",
                     top->GetStyle().messageFontSize == typeSize &&
                     sizeW->GetStyle().fontStyle.fontSize == typeSize &&
                     (!list || list->GetStyle().fontSize == typeSize));
            }
            if (sizeW && sizeH && keep) {
                TEST("... opened on the picture's size, proportions kept",
                     sizeW->GetIntValue() == 640 && sizeH->GetIntValue() == 480 && keep->IsChecked());
                sizeW->SetValue(320);
                TEST("... and the height follows the width", sizeH->GetIntValue() == 240);
                sizeH->SetValue(120);
                TEST("... and the width the height", sizeW->GetIntValue() == 160);
                if (auto* defaults = dynamic_cast<UltraCanvasButton*>(top->FindChildById("SaveSettingsDefaults"))) {
                    if (defaults->onClick) defaults->onClick();
                }
                TEST("Defaults puts the picture's size back", sizeW->GetIntValue() == 640 &&
                                                              sizeH->GetIntValue() == 480);
                keep->SetChecked(false);
                sizeW->SetValue(100);
                sizeH->SetValue(50);
                TEST("Without Keep proportions the sides are free",
                     sizeW->GetIntValue() == 100 && sizeH->GetIntValue() == 50);
                if (const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR")) {
                    for (int frame = 0; frame < 3; ++frame) top->UpdateAndRender();
                    WritePpm(top.get(), static_cast<int>(top->GetWidth()), static_cast<int>(top->GetHeight()),
                             std::string(shotDir) + "/save-settings-size.ppm");
                }
                top->ActivateButton(DialogButton::OK);
                const FileSaveImageSize picked = run.dialog->GetSaveImageSize();
                TEST("OK makes it this save's size", picked.width == 100 && picked.height == 50 &&
                                                     !picked.keepProportions);
                TEST("... and the line under the type says so", sizeLine() == "100 \xC3\x97 50 pixels (2:1)");
                TEST("... without storing it as a setting", !UltraCanvasFileLoader::HasStoredSaveSettings("png") ||
                     UltraCanvasFileLoader::GetSaveSettings("png").values.count("width") == 0);
                TypeName(run, "notes.txt");
                if (auto* types = dynamic_cast<UltraCanvasDropdown*>(run.dialog->FindChildById("FileDialogType")))
                    types->SetSelectedIndex(3);   // All files: a text file is no picture
                TEST("A type that is not a bitmap is saved at no size",
                     run.dialog->GetSaveImageSize().IsOriginal());
                TEST("... and shows no size", sizeLine().empty());
                const std::vector<std::string> drawings = UltraCanvasFileLoader::GetVectorSaveExtensions();
                if (!drawings.empty()) {
                    TypeName(run, "picture." + drawings.front());
                    TEST("A drawing type shows the proportions alone", sizeLine() == "(4:3)");
                }
                TypeName(run, "picture.hdr");
                TEST("Radiance HDR has no settings but its size: the button can be used",
                     !dynamic_cast<UltraCanvasButton*>(run.dialog->FindChildById("FileDialogSaveSettings"))->IsDisabled());
                TEST("... and the size chosen holds for it", run.dialog->GetSaveImageSize().width == 100);
            }
            run.dialog->CloseDialog(DialogResult::Cancel);

            // Proportions that do not reduce to short numbers, as a decimal.
            run = ShowSave(folder, "screen.png", 0, "", [](FileDialogConfig& c) {
                c.imageWidth = 1366;
                c.imageHeight = 768;
            });
            {
                auto* label = dynamic_cast<UltraCanvasLabel*>(run.dialog->FindChildById("FileDialogPictureSize"));
                TEST("1366 x 768 reads (1.78:1)", label && label->GetText() == "1366 \xC3\x97 768 pixels (1.78:1)");
            }
            run.dialog->CloseDialog(DialogResult::Cancel);

            // Without the picture's size: no Size row, and HDR has nothing.
            run = ShowSave(folder, "picture.png");
            TEST("Without the picture's size there is no size line",
                 run.dialog->FindChildById("FileDialogPictureSize") == nullptr);
            top = openSettings(run);
            TEST("Without the picture's size there is no Size row",
                 top && top->FindChildById("SaveSizeWidth") == nullptr);
            if (top) top->CloseDialog(DialogResult::Cancel);
            if (auto* types = dynamic_cast<UltraCanvasDropdown*>(run.dialog->FindChildById("FileDialogType")))
                types->SetSelectedIndex(3);
            TypeName(run, "picture.hdr");
            TEST("... and a bitmap without settings has none to show",
                 dynamic_cast<UltraCanvasButton*>(run.dialog->FindChildById("FileDialogSaveSettings"))->IsDisabled());
            run.dialog->CloseDialog(DialogResult::Cancel);

            // Through UltraCanvasFileLoader: the size comes back with the save.
            {
                auto saved = std::make_shared<std::string>();
                auto savedSize = std::make_shared<FileSaveImageSize>();
                FileDialogOptions opts;
                opts.SetTitle("Loader save").SetInitialDirectory(folder)
                    .AddFilter("PNG", std::string("png"))
                    .SetDefaultFileName("scaled.png").SetImageSize(800, 600).SetRegisterAsRecent(false);
                UltraCanvasFileLoader::SaveFileDialog(opts, [saved, savedSize](DialogResult r, const std::string& path,
                                                                               const FileSaveImageSize& size) {
                    if (r != DialogResult::OK) return;
                    *saved = path;
                    *savedSize = size;
                });
                const auto open = UltraCanvasDialogManager::GetActiveDialogs();
                auto shown = open.empty() ? nullptr : std::dynamic_pointer_cast<UltraCanvasFileDialog>(open.back());
                SaveRun loaderRun;
                loaderRun.dialog = shown;
                loaderRun.nameField = shown ? dynamic_cast<UltraCanvasTextInput*>(shown->FindChildById("FileDialogName"))
                                            : nullptr;
                auto settingsDialog = shown ? openSettings(loaderRun) : nullptr;
                auto* w = settingsDialog ? dynamic_cast<UltraCanvasSpinner*>(settingsDialog->FindChildById("SaveSizeWidth"))
                                         : nullptr;
                TEST("SetImageSize reaches the framework dialog's settings", w != nullptr);
                if (w) {
                    w->SetValue(400);
                    settingsDialog->ActivateButton(DialogButton::OK);
                }
                PressEnter(loaderRun, "scaled");
                TEST("... and the size chosen comes back with the path",
                     *saved == expect("scaled.png") && savedSize->width == 400 && savedSize->height == 300);
            }

            // A drawing has no pixel size of its own: SetDrawingSize gives the
            // size it is drawn at, and the Size row is offered all the same.
            {
                FileDialogOptions opts;
                opts.SetTitle("Drawing save").SetInitialDirectory(folder)
                    .AddFilter("PNG", std::string("png"))
                    .SetDefaultFileName("drawing.png").SetDrawingSize(300, 200).SetRegisterAsRecent(false);
                TEST("SetDrawingSize marks the picture a drawing",
                     opts.imageIsDrawing && opts.imageWidth == 300 && opts.imageHeight == 200);
                TEST("... and SetImageSize a bitmap again",
                     !FileDialogOptions(opts).SetImageSize(30, 20).imageIsDrawing);
                auto savedSize = std::make_shared<FileSaveImageSize>();
                UltraCanvasFileLoader::SaveFileDialog(opts, [savedSize](DialogResult r, const std::string&,
                                                                        const FileSaveImageSize& size) {
                    if (r == DialogResult::OK) *savedSize = size;
                });
                const auto open = UltraCanvasDialogManager::GetActiveDialogs();
                auto shown = open.empty() ? nullptr : std::dynamic_pointer_cast<UltraCanvasFileDialog>(open.back());
                SaveRun drawingRun;
                drawingRun.dialog = shown;
                drawingRun.nameField = shown ? dynamic_cast<UltraCanvasTextInput*>(shown->FindChildById("FileDialogName"))
                                             : nullptr;
                auto settingsDialog = shown ? openSettings(drawingRun) : nullptr;
                auto* w = settingsDialog ? dynamic_cast<UltraCanvasSpinner*>(settingsDialog->FindChildById("SaveSizeWidth"))
                                         : nullptr;
                TEST("A drawing's settings have the Size row", w != nullptr);
                if (w) {
                    TEST("... opened on the size it is drawn at", w->GetIntValue() == 300);
                    TEST("... saying a drawing is drawn sharp at any size",
                         w->GetTooltip().find("drawing") != std::string::npos);
                    auto* message = settingsDialog->FindChildById("MessageArea");
                    TEST("No text above the settings: the title names the format",
                         message && !message->IsVisible());
                    for (int frame = 0; frame < 3; ++frame) settingsDialog->UpdateAndRender();
                    auto* form = settingsDialog->FindChildById("SaveSettingsForm");
                    auto* footer = settingsDialog->FindChildById("FooterSection");
                    if (form && footer) {
                        const float gap = footer->GetBoundsInWindow().y -
                                          (form->GetBoundsInWindow().y + form->GetBoundsInWindow().height);
                        std::cerr << "      settings form to buttons: " << gap << " px" << std::endl;
                        TEST("... and no empty room between the settings and the buttons", gap >= 0 && gap <= 32);
                    }
                    // A horizontal slider draws along its bottom edge: sized
                    // to its handle, it sits level with its caption.
                    auto* slider = dynamic_cast<UltraCanvasSlider*>(settingsDialog->FindChildById("SaveSetting_compression"));
                    auto* sliderCaption = settingsDialog->FindChildById("SaveSetting_compression-caption");
                    if (slider && sliderCaption) {
                        const Rect2Df s = slider->GetBoundsInWindow(), c = sliderCaption->GetBoundsInWindow();
                        const SliderVisualStyle& look = slider->GetStyle();
                        const float handleRow = std::ceil(std::max(look.handleSize,
                                                                   look.trackHeight + 2.0f * look.borderWidth));
                        const float off = (s.y + s.height / 2) - (c.y + c.height / 2);
                        std::cerr << "      slider " << s.height << " px tall (handle row " << handleRow
                                  << "), centre to caption centre " << off << " px" << std::endl;
                        TEST("A slider is level with its caption: as tall as its handle, centred on the row",
                             std::abs(s.height - handleRow) <= 0.5f && std::abs(off) <= 1.0f);
                    }
                    if (const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR")) {
                        WritePpm(settingsDialog.get(), static_cast<int>(settingsDialog->GetWidth()),
                                 static_cast<int>(settingsDialog->GetHeight()),
                                 std::string(shotDir) + "/save-settings-drawing.ppm");
                    }
                    w->SetValue(1200);
                    settingsDialog->ActivateButton(DialogButton::OK);
                }
                PressEnter(drawingRun, "drawing");
                TEST("... and the drawing comes back at the size chosen",
                     savedSize->width == 1200 && savedSize->height == 800);
            }

            // A caller whose writer does not read the settings turns it off.
            run = ShowSave(folder, "untitled.png", 0, "",
                           [](FileDialogConfig& c) { c.saveSettingsButton = false; });
            TEST("saveSettingsButton off leaves the button out",
                 run.dialog->FindChildById("FileDialogSaveSettings") == nullptr &&
                 run.dialog->FindChildById("FileDialogFileIcon") != nullptr);
            run.dialog->CloseDialog(DialogResult::Cancel);
            TEST("An Open dialog has neither", dialog->FindChildById("FileDialogFileIcon") == nullptr &&
                                               dialog->FindChildById("FileDialogSaveSettings") == nullptr);
        }

        run = ShowSave(folder, "holiday.jpg");
        TEST("The dialog opens on the type of the name it suggests",
             run.dialog->GetSelectedFilterIndex() == 1);
        PressEnter(run, "holiday.jpg");
        TEST("... so that name is saved as it is", *run.accepted == expect("holiday.jpg"));

        run = ShowSave(folder, "untitled.png");
        auto* types = dynamic_cast<UltraCanvasDropdown*>(run.dialog->FindChildById("FileDialogType"));
        TEST("The Save dialog has its type dropdown", types != nullptr);
        if (types && run.nameField) {
            run.nameField->SetText("photo.png");
            types->SetSelectedIndex(1);
            TEST("Switching the type swaps the name's extension",
                 run.nameField->GetText() == "photo.jpg");
            types->SetSelectedIndex(3);
            TEST("... and All files leaves the name alone", run.nameField->GetText() == "photo.jpg");
        }
        run.dialog->CloseDialog(DialogResult::Cancel);

        // picture.png is in the folder: "picture" means that file, so the
        // dialog asks before replacing it rather than accepting the name.
        run = ShowSave(folder, "untitled.png");
        PressEnter(run, "picture");
        TEST("A name that becomes an existing file is asked about first", run.accepted->empty());
        TEST("... and the name field shows the name that would be written",
             run.nameField && run.nameField->GetText() == "picture.png");
        // The question and the Save dialog under it; the Open dialog stays
        // up for the screenshot below.
        for (const auto& open : UltraCanvasDialogManager::GetActiveDialogs()) {
            if (open && open != dialog) open->CloseDialog(DialogResult::Cancel);
        }
    }

#ifdef HAS_LIBVIPS
    std::cerr << "\n--- Image export dialog ---" << std::endl;
    {
        // It opens on the format of the name it is given and on that
        // format's save settings, and stores them back on Save.
        FileSaveSettings jpeg;
        jpeg.format = "jpg";
        jpeg.SetInt("quality", 42);
        jpeg.SetBool("progressive", true);
        UltraCanvasFileLoader::SetSaveSettings(jpeg);

        vips::VImage picture = vips::VImage::black(64, 32, vips::VImage::option()->set("bands", 3));
        auto exportDialog = std::make_shared<UltraCanvasImageExportDialog>(picture);
        exportDialog->Create();
        exportDialog->Show();
        exportDialog->SetFileName(PathToUtf8(scratch / "holiday.jpg"));
        for (int frame = 0; frame < 2; ++frame) exportDialog->UpdateAndRender();
        TEST("The export dialog takes the format from the file name",
             exportDialog->GetFormat() == UCImageSaveFormat::JPEG);
        const UCImageSave::ImageExportOptions opened = exportDialog->GetOptions();
        TEST("... and opens on that format's save settings",
             opened.jpeg.quality == 42 && opened.jpeg.progressive);
        auto* quality = dynamic_cast<UltraCanvasSlider*>(exportDialog->FindChildById("QualitySlider"));
        auto* progressive = dynamic_cast<UltraCanvasCheckbox*>(exportDialog->FindChildById("JpegProgressive"));
        TEST("... which its controls show",
             quality && std::lround(quality->GetValue()) == 42 && progressive && progressive->IsChecked());

        exportDialog->SetTargetSize(20, 20);   // not the picture's 2:1
        TEST("A size in another shape turns Keep proportions off",
             !exportDialog->GetOptions().maintainAspectRatio);

        auto saved = std::make_shared<UCImageSave::ImageExportOptions>();
        exportDialog->onSave = [saved](const UCImageSave::ImageExportOptions& o) { *saved = o; };
        if (quality) quality->SetValue(77);
        auto* save = dynamic_cast<UltraCanvasButton*>(exportDialog->FindChildById("SaveButton"));
        if (save && save->onClick) save->onClick();
        TEST("Save hands the options on, at the size chosen",
             saved->format == UCImageSaveFormat::JPEG && saved->jpeg.quality == 77 &&
             saved->targetWidth == 20 && saved->targetHeight == 20);
        const FileSaveSettings stored = UltraCanvasFileLoader::GetSaveSettings("jpg");
        TEST("... and stores the format's settings for the next save",
             stored.GetInt("quality") == 77 && stored.GetBool("progressive") &&
             stored.values.count("width") == 0);
        UltraCanvasFileLoader::ResetSaveSettings("jpg");

        auto other = std::make_shared<UltraCanvasImageExportDialog>(picture);
        other->SetFileName("notes.xyz");
        TEST("A name of no format the dialog offers leaves the format alone",
             other->GetFormat() == UCImageSaveFormat::PNG);
    }
#endif

    if (const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR")) {
        WritePpm(dialog.get(), static_cast<int>(dialog->GetWidth()), static_cast<int>(dialog->GetHeight()),
                 std::string(shotDir) + "/file-dialog.ppm");
    }

    dialog->CloseDialog(DialogResult::Cancel);
    fs::remove_all(scratch, ec);

    std::cerr << "\n========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
