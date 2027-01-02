// Apps/UltraFeedback/ui/FeedbackFiles.h
// The files of an item - a screenshot, a log - as both applications handle
// them: picked with the file dialog and read, listed with their sizes, shown
// (a picture, a text, a PDF) and saved. Every file goes through
// UltraCanvasFileLoader.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAFEEDBACK_FEEDBACKFILES_H
#define ULTRAFEEDBACK_FEEDBACKFILES_H

#include "FeedbackUi.h"

#include "UltraCanvasWindow.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraFeedback {

// A file a person picked to send along.
struct PickedFile {
    std::string name;             // without its folders
    std::vector<uint8_t> bytes;
};

// What the service takes unless it is set up otherwise (config.py): the
// service decides, these spare an upload it would refuse.
constexpr int64_t kMaxAttachmentBytes = int64_t(10) << 20;
constexpr int kMaxAttachments = 8;

namespace Files {

// Asks for files and reads them. `onPicked` gets those that could be read
// and, in `problem`, what could not be ("" when all were); it is not called
// when the person cancels. `alive` switched off: the answer is dropped.
void Pick(std::shared_ptr<bool> alive, std::function<void(std::vector<PickedFile>, const std::string& problem)> onPicked);

// "shot.png (120 KB), run.log (2 KB)".
std::string Names(const std::vector<PickedFile>& files);

// Whether Show has something to show for a file of that name.
bool Showable(const std::string& name);
// A picture, a text or a PDF, in a dialog. Nothing of the file runs: a
// picture is decoded, a text shown as text, a PDF drawn page by page.
void Show(UltraCanvas::UltraCanvasWindowBase* parent, const std::string& name, const std::vector<uint8_t>& bytes);
void ShowPicture(UltraCanvas::UltraCanvasWindowBase* parent, const std::string& title, const std::vector<uint8_t>& bytes);

// Fetches a file; runs on a worker thread.
using Fetch = std::function<Result<std::vector<uint8_t>>(const Attachment&)>;
using FetchOne = std::function<Result<std::vector<uint8_t>>()>;

// One file: what is read of it ("shot.png (120 KB)"), and with `fetch`
// "Open", where there is something to show for its `name`, and "Save" under
// that name. `note` is read over the two buttons: what opening it does.
std::shared_ptr<UltraCanvas::UltraCanvasContainer>
MakeFileRow(const std::string& id, UltraCanvas::UltraCanvasWindowBase* parent, Async& async, const std::string& text, const std::string& name, FetchOne fetch,
            std::function<void(const std::string&)> notice, const std::string& note = {});

// An item's files, a row each: the name, the size, and for whoever may fetch
// it "Open" (a picture or a text, shown in a dialog) and "Save". `notice`
// gets what happened ("Saved shot.png", a refusal).
std::shared_ptr<UltraCanvas::UltraCanvasContainer>
MakeList(const std::string& id, UltraCanvas::UltraCanvasWindowBase* parent, Async& async, const std::vector<Attachment>& files,
         Fetch fetch, std::function<void(const std::string&)> notice);

} // namespace Files
} // namespace UltraFeedback

#endif // ULTRAFEEDBACK_FEEDBACKFILES_H
