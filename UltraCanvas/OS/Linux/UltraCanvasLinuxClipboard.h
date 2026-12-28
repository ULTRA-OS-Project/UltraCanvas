// OS/Linux/UltraCanvasLinuxClipboard.h - Fixed X11 Clipboard Implementation
// X11-specific clipboard implementation with proper write support.
// Serves multiple targets per selection (UTF8_STRING / STRING / text/plain
// variants for text; text/uri-list + x-special/gnome-copied-files +
// application/x-kde-cutselection for file copy/cut) so files copied here
// paste into external file managers and vice versa. A secret copy also
// offers x-kde-passwordManagerHint = "secret", the marker KDE's Klipper,
// KeePassXC and this framework's own clipboard history agree on.
// Changes are noticed through XFixes when the library is there: a listener on
// a connection and thread of its own, started the first time something asks
// whether the clipboard changed, reports every new owner - an image or a file
// copy as much as a text. Without XFixes the text is compared as before.
// A copy too large for one X request travels in pieces (ICCCM INCR), both
// ways: one read from another program is followed piece by piece, and one
// served from here is sent that way above IncrChunkSize().
// Version: 1.4.2 - OfferedTargets; the picture formats in UltraCanvasLinuxImageTypes
// Version: 1.4.1 - the file URI helpers forward to UltraCanvasLinuxUriList
// Version: 1.4.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#pragma once

#include "../../include/UltraCanvasClipboard.h"
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <atomic>
#include <memory>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {

// ===== X11 CLIPBOARD BACKEND =====
    class UltraCanvasLinuxClipboard : public UltraCanvasClipboardBackend {
    private:
        // ===== X11 RESOURCES =====
        Display* display;
        Window window;
        XEvent currentEvent;

        // ===== X11 ATOMS =====
        Atom atomClipboard;
        Atom atomPrimary;
        Atom atomTargets;
        Atom atomText;
        Atom atomUtf8String;
        Atom atomString;
        Atom atomTextPlain;
        Atom atomTextPlainUtf8;
        Atom atomTextUriList;
        Atom atomApplicationOctetStream;
        Atom atomGnomeCopiedFiles;   // x-special/gnome-copied-files ("copy\n<uris>" / "cut\n<uris>")
        Atom atomKdeCutSelection;    // application/x-kde-cutselection ("0" copy / "1" cut)
        Atom atomPasswordManagerHint; // x-kde-passwordManagerHint ("secret": keep out of histories)
        Atom atomIncr;                // INCR: the copy follows in pieces

        // ===== CLIPBOARD STATE =====
        std::chrono::steady_clock::time_point lastChangeCheck;
        std::string lastClipboardText;
        bool clipboardChanged;

        // ===== CHANGE LISTENER (XFixes) =====
        bool changeListenerTried = false;
        std::atomic<bool> changeListenerAlive{false};
        std::atomic<uint64_t> ownerChanges{0};
        uint64_t ownerChangesSeen = 0;
        Display* changeDisplay = nullptr;
        int changeWakePipe[2] = {-1, -1};
        std::thread changeThread;

        // ===== SELECTION HANDLING (reading other apps' clipboards) =====
        std::vector<uint8_t> selectionData;
        std::string selectionFormat;
        bool selectionReady;
        bool reading = false;          // a ReadClipboardData is waiting for its answer
        Atom readTarget = None;        // ...for this target
        std::chrono::steady_clock::time_point readDeadline;
        // An answer arriving in pieces (INCR): the owner writes each piece to
        // incrProperty on our window, we read and delete it, an empty piece ends it.
        bool incrReceiving = false;
        Atom incrProperty = None;
        Atom incrType = None;
        std::vector<uint8_t> incrData;

        // ===== SELECTION SERVING IN PIECES (INCR) =====
        // One per requestor still taking a large copy: the next piece is
        // written when the requestor deletes the last one.
        struct OutgoingIncr {
            Window requestor = 0;
            Atom property = None;
            Atom type = None;
            std::shared_ptr<const std::vector<uint8_t>> payload;
            size_t offset = 0;
            long savedEventMask = 0;   // what this client listened to on the requestor before
            std::chrono::steady_clock::time_point lastActivity;
        };
        std::vector<OutgoingIncr> outgoingIncr;

        // ===== SELECTION SERVING (we own the clipboard) =====
        // Everything the current clipboard contents can be delivered as:
        // one payload per target atom, served on SelectionRequest and listed
        // in TARGETS. A text copy offers the string under several text
        // atoms; a file copy offers URI lists plus the cut/copy marker.
        std::vector<std::pair<Atom, std::vector<uint8_t>>> offeredTargets;

        // ===== OWNERSHIP TRACKING =====
        bool ownsClipboard = false;
        bool ownsPrimary = false;
        std::string clipboardTextData;  // Our clipboard data when we own it

        // ===== CONSTANTS =====
        static constexpr int SELECTION_TIMEOUT_MS = 1000;
        // Between two pieces of a copy arriving in pieces.
        static constexpr int INCR_STALL_TIMEOUT_MS = 3000;
        // A requestor that stops taking pieces for this long is given up on.
        static constexpr int OUTGOING_INCR_TIMEOUT_MS = 10000;
        // The largest copy read from another program (a large photo as PNG).
        static constexpr size_t MAX_CLIPBOARD_SIZE = 128 * 1024 * 1024;
        static UltraCanvasLinuxClipboard* instance;

    public:
        UltraCanvasLinuxClipboard();
        ~UltraCanvasLinuxClipboard() override;

        static UltraCanvasLinuxClipboard* GetInstance() { return instance; }

        // ===== INITIALIZATION =====
        bool Initialize() override;
        void Shutdown() override;

        // ===== CLIPBOARD OPERATIONS =====
        bool GetClipboardText(std::string& text) override;
        bool SetClipboardText(const std::string& text) override;
        bool SetClipboardSecretText(const std::string& text) override;
        bool IsClipboardMarkedSecret() override;
        bool HasClipboardOwner() override;
        bool SetClipboardHtml(const std::string& html, const std::string& plainText) override;
        bool GetClipboardHtml(std::string& html) override;
        bool GetClipboardImage(std::vector<uint8_t>& imageData, std::string& format) override;
        bool SetClipboardImage(const std::vector<uint8_t>& imageData, const std::string& format) override;
        bool GetClipboardFiles(std::vector<std::string>& filePaths) override;
        bool SetClipboardFiles(const std::vector<std::string>& filePaths) override;
        bool GetClipboardFiles(std::vector<std::string>& filePaths, bool& cutOperation) override;
        bool SetClipboardFiles(const std::vector<std::string>& filePaths, bool cutOperation) override;

        // ===== MONITORING =====
        bool HasClipboardChanged() override;
        void ResetChangeState() override;

        // ===== FORMAT DETECTION =====
        std::vector<std::string> GetAvailableFormats() override;
        bool IsFormatAvailable(const std::string& format) override;

        // ===== EVENT PROCESSING =====
        static void ProcessClipboardEvent(const XEvent& event);
        // A PropertyNotify that belongs to a transfer in pieces (or to the
        // clipboard's own window); true when it was the clipboard's.
        static bool ProcessClipboardPropertyEvent(const XEvent& event);

        // Payloads larger than this are served in pieces of this size.
        size_t IncrChunkSize() const;
    private:
        // ===== INITIALIZATION HELPERS =====
        void InitializeAtoms();
        void StartChangeListener();
        void StopChangeListener();
        Window CreateHelperWindow();
        bool GetDisplayFromApplication();

        // ===== CORE SELECTION OPERATIONS =====
//        bool TakeSelectionOwnership(Atom selection);
//        bool ReadTextFromSelection(Atom selection, std::string& text);
//        void ProcessSelectionEvents();

        // ===== EVENT HANDLING =====
        bool HandleSelectionEvent(const XSelectionRequestEvent& request);
        void HandleSelectionClear(const XSelectionClearEvent& clear);
        bool HandleSelectionNotify(const XSelectionEvent & event);
        bool HandlePropertyNotify(const XPropertyEvent& event);
        static Bool IsClipboardEvent(Display* display, XEvent* event, XPointer self);

        // ===== LOW-LEVEL SELECTION HANDLING =====
        bool ReadClipboardData(Atom selection, Atom target, std::vector<uint8_t>& data, std::string& format);
        bool WriteClipboardData(Atom selection, Atom target, const std::vector<uint8_t>& data);
        // Own `selection` and serve every (target, payload) pair given.
        bool WriteClipboardTargets(Atom selection,
                                   std::vector<std::pair<Atom, std::vector<uint8_t>>> offers);
        bool WaitForSelectionNotify(std::vector<uint8_t>& data, std::string& format);
        // Read `property` from our window and delete it. False when it could
        // not be read or is larger than MAX_CLIPBOARD_SIZE; `type` None when
        // it does not exist.
        bool TakeProperty(Atom property, std::vector<uint8_t>& data, Atom& type);
        void FinishRead(std::vector<uint8_t> data, Atom type);
        // Answer with the INCR marker and send `payload` in pieces from here
        // on; false when the requestor's window is gone.
        bool StartOutgoingIncr(Window requestor, Atom property, Atom type, const std::vector<uint8_t>& payload);
        void EndOutgoingIncr(size_t index);
        void ExpireOutgoingIncr();

        // ===== TEXT OPERATIONS =====
        bool ReadTextFromClipboard(Atom selection, std::string& text);
        bool WriteTextToClipboard(Atom selection, const std::string& text, bool secret = false);

        // ===== IMAGE OPERATIONS =====
        bool ReadImageFromClipboard(Atom selection, std::vector<uint8_t>& imageData, std::string& format);
        bool WriteImageToClipboard(Atom selection, const std::vector<uint8_t>& imageData, const std::string& format);

        // ===== FILE OPERATIONS =====
        bool ReadFilesFromClipboard(Atom selection, std::vector<std::string>& filePaths, bool& cutOperation);
        bool WriteFilesToClipboard(Atom selection, const std::vector<std::string>& filePaths, bool cutOperation);
        // file:// URI helpers (percent-encoding aware)
        static std::string EncodeFileUri(const std::string& path);
        static std::string DecodeFileUri(const std::string& uri);
        static std::vector<std::string> ParseUriListPaths(const std::string& uriList);

        // ===== UTILITY FUNCTIONS =====
        std::string AtomToString(Atom atom);
        Atom StringToAtom(const std::string& str, bool createIfMissing = false);
        std::string FormatToMimeType(const std::string& format);
        std::string MimeTypeToFormat(const std::string& mimeType);
        void LogError(const std::string& function, const std::string& message);
//        void LogInfo(const std::string& function, const std::string& message);
        bool CheckXError();

        // ===== FORMAT VALIDATION =====
        bool IsTextFormat(Atom target);
        bool IsImageFormat(Atom target);
        // What the owner of `selection` says it can hand over, by name.
        std::vector<std::string> OfferedTargets(Atom selection);
        bool IsFileFormat(Atom target);

        // ===== DATA CONVERSION =====
        std::vector<uint8_t> StringToBytes(const std::string& str);
        std::string BytesToString(const std::vector<uint8_t>& bytes);
    };

} // namespace UltraCanvas