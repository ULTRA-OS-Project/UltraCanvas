// include/UltraCanvasPictureDecodeQueue.h
// Decodes the pictures a scrolling view draws on worker threads, each to the
// exact pixels it covers on the screen, and keeps them within a budget.
//
// UCImage::Get() and DrawImage() read and decode a picture where they are
// called. In a paint that is one stop of several milliseconds for each new
// picture, and a row of them is a scroll that stutters. A view that owns one
// of these asks Find() for what it draws - a lookup, never a decode - paints a
// quiet tile where the answer is nothing yet, and hands Want() what was
// missing once the paint is over: what is in view first, then what a scroll
// reaches next. onReady comes on the UI thread, once for all that is done by
// then, and the view repaints.
//
// Want() replaces what was asked for before and has not begun, so a fast
// scroll never leaves a queue of pictures behind it that nobody sees.
//
// Used by UltraCanvasAlbum (AlbumConfig::decodeInBackground).
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASPICTUREDECODEQUEUE_H
#define ULTRACANVASPICTUREDECODEQUEUE_H

#include "UltraCanvasFileStamp.h"
#include "UltraCanvasImage.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace UltraCanvas {

    class UltraCanvasPictureDecodeQueue {
    public:
        // A picture as it is drawn. Two requests that differ in anything are
        // two pictures.
        struct Request {
            std::string path;                        // UTF-8
            int width = 0;                           // the box, in the screen's pixels
            int height = 0;
            ImageFitMode fit = ImageFitMode::Cover;  // Cover, Contain or Fill
            float zoom = 1.0f;                       // Cover: enlarged by this ...
            float focusX = 0.5f;                     // ... and cut around this point (0..1)
            float focusY = 0.5f;

            bool operator==(const Request&) const = default;
        };

        struct Picture {
            // Null: the file cannot be decoded. Cover and Fill are the box's
            // size exactly, Contain fits within it.
            std::shared_ptr<UCPixmap> pixmap;
            FileStamp stamp;         // the version of the file it was read from
            bool exact = false;      // false: another size of it, until the wanted one is there
        };

        // `onReady` is called on the UI thread.
        explicit UltraCanvasPictureDecodeQueue(std::function<void()> onReady);
        ~UltraCanvasPictureDecodeQueue();
        UltraCanvasPictureDecodeQueue(const UltraCanvasPictureDecodeQueue&) = delete;
        UltraCanvasPictureDecodeQueue& operator=(const UltraCanvasPictureDecodeQueue&) = delete;

        // False while nothing of the file is there. No file is looked at.
        bool Find(const Request& request, Picture& out);

        // These are wanted now, the most urgent first, in place of what was
        // asked for before and has not begun. What is there already, or being
        // decoded, is left out.
        void Want(const std::vector<Request>& requests);

        // The file was written anew: its pictures are forgotten.
        void Forget(const std::string& path);
        void Clear();

        // The most the decoded pictures may take; those not drawn for longest
        // go first. A few views' worth: what a scroll back finds.
        void SetBudget(size_t bytes);

        size_t Waiting() const;      // asked for and not decoded yet
        size_t BytesHeld() const;

    private:
        struct Entry {
            Request request;
            std::shared_ptr<UCPixmap> pixmap;
            FileStamp stamp;
            size_t bytes = 0;
            uint64_t used = 0;
        };
        void Work();
        void TrimLocked();
        const Entry* FindLocked(const Request& request) const;

        mutable std::mutex mutex_;
        std::condition_variable wake_;
        std::vector<Request> queue_;                                  // the next one last
        std::vector<Request> running_;
        std::unordered_map<std::string, std::vector<Entry>> held_;    // by path
        // Raised by Forget and Clear: a decode begun before is not kept.
        uint64_t generation_ = 0;
        uint64_t clock_ = 0;
        size_t bytes_ = 0;
        size_t budget_ = 64u * 1024 * 1024;
        bool stop_ = false;
        std::vector<std::thread> workers_;                            // begun by the first Want

        // Shared with the tasks posted to the UI thread, which may run after
        // the queue is gone.
        struct Teller {
            std::function<void()> onReady;           // UI thread only; empty once the queue is gone
            std::atomic<bool> posted{false};
        };
        std::shared_ptr<Teller> teller_;
    };

} // namespace UltraCanvas

#endif // ULTRACANVASPICTUREDECODEQUEUE_H
