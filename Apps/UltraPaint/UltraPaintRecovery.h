// Apps/UltraPaint/UltraPaintRecovery.h
// The copies UltraPaint keeps of images with unsaved changes: every few
// minutes while it runs, against a crash or a power cut, and when it has to
// quit and nobody can answer "Save?" - the system tells it to (a logout), a
// newer UltraPaint takes over, or the display is gone. The next start offers
// them (UltraPaintWindow::OfferKeptImages).
//
// A copy is an UltraCanvas layered image (*.ucd) - layers and text stay, and
// a password-protected image is protected in its copy too - with a small
// *.json beside it: the file the image belongs to, its number while it is
// untitled, and when it was kept. They lie in a folder of the person's own,
// UltraPaint/Recovery under the machine-local data folder
// (UltraCanvasDataFolder.h): ~/.local/share/UltraPaint/Recovery on Linux.
// A copy stays until its image is saved, closed without saving, or deleted
// in the offer.
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasRasterDocument.h"

#include <ctime>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

struct PaintRecoveryCopy {
    std::string path;                 // the copy
    std::string imagePath;            // the file the image belongs to; empty for an untitled one
    int untitledNumber = 0;           // of an untitled one: "Untitled 2"
    std::time_t keptAt = 0;           // 0: not known
    bool imageChangedSince = false;   // that file was written after the copy was taken

    // What the person calls the image: "photo.jpg", "Untitled 2".
    std::string Name() const;
};

// A copy taken of an image and not written yet.
struct PaintRecoveryWork {
    std::string path;                            // where it goes
    std::shared_ptr<const UCD::Writer> contents;
};

class PaintRecovery {
public:
    // Empty when the environment names no place for it.
    static std::filesystem::path Folder();

    // Writes a copy of `doc`, whose file and unsaved changes stay as they
    // are. `copyPath` receives the copy's path; false with `error` filled when
    // it could not be written - a copy is there whole or not at all.
    static bool Keep(const UCRasterDocument& doc, int untitledNumber, std::string& copyPath, std::string& error);

    // Keep in two steps, for a program that goes on meanwhile. Take is quick
    // and for the document's thread: the image as it is now - with `stack`,
    // when it is not empty, in place of its layers - and the note of whose
    // copy it is. Write then packs and writes it, on any thread.
    static bool Take(const UCRasterDocument& doc, int untitledNumber,
                     const std::vector<std::shared_ptr<UCRasterLayer>>& stack,
                     PaintRecoveryWork& work, std::string& error);
    static bool Write(const PaintRecoveryWork& work, std::string& error);

    // Whether a copy is there: somebody may have emptied the folder.
    static bool IsThere(const std::string& copyPath);

    // Every copy, the one kept first at the front. For the one running
    // UltraPaint: what a start cut off while writing left behind is removed.
    static std::vector<PaintRecoveryCopy> List();

    // The image of a copy, with its unsaved changes and the file it belongs
    // to - none when that file has been written since (imageChangedSince), so
    // Save asks where instead of putting the older image over it. Null with
    // `error` filled as UCRasterDocument::LoadUCD does: a protected copy
    // needs its `password`.
    static std::shared_ptr<UCRasterDocument> Open(const PaintRecoveryCopy& copy, const std::string& password,
                                                  std::string& error);

    static void Remove(const std::string& copyPath);
};

} // namespace UltraCanvas
