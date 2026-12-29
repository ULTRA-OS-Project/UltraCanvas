// Tests/ClipboardTargetsTest.cpp
// Every format another program offers on the clipboard is seen (X11).
//
// A TARGETS list is a property of format 32, which Xlib hands back as an
// array of C longs - 8 bytes each on a 64-bit system. The X11 backend copied
// it at 4 bytes an item and then read 8-byte atoms from the copy, so
// GetAvailableFormats() and IsFormatAvailable() saw the first half of the
// list only: UltraFiler's Paste stayed off when the image or text type was in
// the second half.
//
// The program offering the formats is a second X connection in this process,
// on a thread of its own: it owns CLIPBOARD and answers TARGETS with eight
// atoms. Runs headless under Xvfb; skips when there is no display.
//
// The same program answers every other request with its one picture, the
// property typed "image/png" - what xclip does when it was given a PNG. Text,
// HTML and a file list asked of it are then no text, no HTML and no files
// (the PNG's bytes were pasted into a document as text), and the picture is
// still the picture.
//
// A program that offers a picture as GIF, WebP or TIFF alone is read as
// that, one that offers several formats hands over the best of them.
// Version: 1.2.0 - GIF, WebP and TIFF, and which of several formats is taken
// Version: 1.1.0 - a program that answers every target with its picture: only GetImage takes it
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboard.h"
#include "DisplayRequired.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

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

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: " << reason << std::endl;                         \
        return 0;                                                             \
    } while (0)

namespace {

const std::vector<std::string> kOffered = {
    "TARGETS", "UTF8_STRING", "STRING", "text/plain",
    "text/html", "image/png", "application/x-ultracanvas-test-a", "application/x-ultracanvas-test-b"};

// A 1x1 PNG.
const std::vector<unsigned char> kDotPng = {
    0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
    0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x08,0x02,0x00,0x00,0x00,0x90,0x77,0x53,
    0xDE,0x00,0x00,0x00,0x0C,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0xF8,0xCF,0xC0,0x00,
    0x00,0x03,0x01,0x01,0x00,0xC9,0xFE,0x92,0xEF,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,
    0x44,0xAE,0x42,0x60,0x82};

// Another program on the clipboard: owns CLIPBOARD and answers TARGETS, and
// every other target with its picture (typed image/png, as xclip does) - or,
// started with `perTarget`, only the picture formats it offers, each with its
// own name for bytes.
class OtherProgram {
public:
    bool Start(const std::vector<std::string>& offered = kOffered, bool perTarget = false) {
        ownBytes = perTarget;
        display = XOpenDisplay(nullptr);
        if (!display) return false;
        window = XCreateSimpleWindow(display, DefaultRootWindow(display), 0, 0, 1, 1, 0, 0, 0);
        clipboard = XInternAtom(display, "CLIPBOARD", False);
        targets = XInternAtom(display, "TARGETS", False);
        png = XInternAtom(display, "image/png", False);
        for (const std::string& name : offered) atoms.push_back(XInternAtom(display, name.c_str(), False));
        XSetSelectionOwner(display, clipboard, window, CurrentTime);
        XSync(display, False);
        if (XGetSelectionOwner(display, clipboard) != window) return false;
        worker = std::thread([this]() { Serve(); });
        return true;
    }

    void Stop() {
        running = false;
        if (worker.joinable()) worker.join();
        if (display) XCloseDisplay(display);
        display = nullptr;
    }

private:
    void Serve() {
        while (running) {
            while (XPending(display) > 0) {
                XEvent event;
                XNextEvent(display, &event);
                if (event.type != SelectionRequest) continue;
                const XSelectionRequestEvent& request = event.xselectionrequest;
                XSelectionEvent reply = {};
                reply.type = SelectionNotify;
                reply.display = request.display;
                reply.requestor = request.requestor;
                reply.selection = request.selection;
                reply.target = request.target;
                reply.time = request.time;
                reply.property = None;
                if (request.target == targets && request.property != None) {
                    // Format 32 is passed to Xlib as longs, whatever their size.
                    std::vector<long> list(atoms.begin(), atoms.end());
                    XChangeProperty(display, request.requestor, request.property, XA_ATOM, 32,
                                    PropModeReplace, reinterpret_cast<unsigned char*>(list.data()),
                                    static_cast<int>(list.size()));
                    reply.property = request.property;
                } else if (ownBytes && request.property != None) {
                    if (std::find(atoms.begin(), atoms.end(), request.target) != atoms.end()) {
                        char* name = XGetAtomName(display, request.target);
                        XChangeProperty(display, request.requestor, request.property, request.target, 8,
                                        PropModeReplace, reinterpret_cast<unsigned char*>(name),
                                        static_cast<int>(std::char_traits<char>::length(name)));
                        XFree(name);
                        reply.property = request.property;
                    }
                } else if (request.property != None) {
                    XChangeProperty(display, request.requestor, request.property, png, 8, PropModeReplace,
                                    kDotPng.data(), static_cast<int>(kDotPng.size()));
                    reply.property = request.property;
                }
                XSendEvent(display, request.requestor, False, 0, reinterpret_cast<XEvent*>(&reply));
                XFlush(display);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    Display* display = nullptr;
    Window window = 0;
    Atom clipboard = 0;
    Atom targets = 0;
    Atom png = 0;
    std::vector<Atom> atoms;
    bool ownBytes = false;
    std::atomic<bool> running{true};
    std::thread worker;
};

} // namespace

int main() {
    std::cerr << "=== Clipboard targets (X11) ===" << std::endl;
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");
    if (!XInitThreads()) SKIP_ALL("XInitThreads failed");

    UltraCanvasApplication app;
    if (!app.Initialize("ClipboardTargetsTest")) SKIP_ALL("application would not initialise");
    UltraCanvasClipboard* clipboard = GetClipboard();
    if (!clipboard) SKIP_ALL("no clipboard");

    OtherProgram other;
    if (!other.Start()) {
        other.Stop();
        SKIP_ALL("could not own the clipboard from a second connection");
    }

    const std::vector<std::string> formats = clipboard->GetAvailableFormats();
    std::string seen;
    for (const std::string& f : formats) seen += (seen.empty() ? "" : ", ") + f;
    TEST("all eight offered formats are seen (got " + std::to_string(formats.size()) + ": " + seen + ")",
         formats.size() == kOffered.size());
    for (const std::string& name : kOffered) {
        TEST("offered: " + name, std::find(formats.begin(), formats.end(), name) != formats.end());
    }
    TEST("the last one answers IsFormatAvailable", clipboard->IsFormatAvailable("application/x-ultracanvas-test-b"));
    TEST("one not offered does not", !clipboard->IsFormatAvailable("image/jpeg"));

    // The program's one flavour is a picture, whatever it is asked for.
    std::string text = "untouched";
    const bool gotText = clipboard->GetText(text);
    TEST("a picture is no answer to a request for text (got " + std::to_string(text.size()) + " bytes)",
         !gotText || text.empty());
    std::string html;
    TEST("...nor for HTML", !clipboard->GetHtml(html) || html.empty());
    std::vector<std::string> files;
    TEST("...nor for a file list", !clipboard->GetFiles(files) || files.empty());
    std::vector<uint8_t> image;
    std::string imageFormat;
    TEST("the picture is read as the picture",
         clipboard->GetImage(image, imageFormat) && image == std::vector<uint8_t>(kDotPng.begin(), kDotPng.end()));
    TEST("...its format said [" + imageFormat + "]", imageFormat.find("png") != std::string::npos);

    other.Stop();

    // What is offered, and the format the picture is read in.
    struct Offer { std::vector<std::string> formats; std::string taken; };
    const std::vector<Offer> offers = {
        {{"TARGETS", "image/gif"}, "image/gif"},
        {{"TARGETS", "image/webp"}, "image/webp"},
        {{"TARGETS", "image/tiff", "text/html"}, "image/tiff"},
        {{"TARGETS", "image/gif", "image/tiff", "image/webp"}, "image/webp"},
        {{"TARGETS", "image/gif", "image/png"}, "image/png"},
        {{"TARGETS", "text/html"}, ""},
    };
    for (const Offer& offer : offers) {
        OtherProgram program;
        if (!program.Start(offer.formats, true)) {
            program.Stop();
            TEST("a second program owns the clipboard", false);
            continue;
        }
        image.clear();
        imageFormat.clear();
        const bool read = clipboard->GetImage(image, imageFormat);
        const std::string bytes(image.begin(), image.end());
        std::string names;
        for (size_t i = 1; i < offer.formats.size(); ++i) names += (i > 1 ? ", " : "") + offer.formats[i];
        TEST("offered " + names + ": read [" + (read ? imageFormat : std::string()) + "]",
             read == !offer.taken.empty() && (!read || (imageFormat == offer.taken && bytes == offer.taken)));
        program.Stop();
    }

    std::cerr << "\n" << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
