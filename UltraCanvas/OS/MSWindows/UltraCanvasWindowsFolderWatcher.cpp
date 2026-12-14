// OS/MSWindows/UltraCanvasWindowsFolderWatcher.cpp
// ReadDirectoryChangesW backend for UltraCanvasFolderWatcher: watches one
// directory (not its subtree) and reports every change to its entries.
//
// The directory handle is opened with FILE_SHARE_DELETE alongside read and
// write sharing, so watching a folder never stops anyone - this process
// included - from renaming or deleting it. The read loop runs on its own
// thread and waits on two events at once, the overlapped read's and a stop
// event, so Stop() returns promptly instead of waiting out the next change.
//
// The first read is issued by Start() itself, not by the thread: the system
// only collects changes for a handle from its first ReadDirectoryChangesW
// call on, and a change made between Start() returning and the thread getting
// round to that call was lost - the gap a caller listing the folder right
// after Watch() fell into.
//
// A watch lets go of its drive when the drive is to be removed. The handle on
// the folder is what Windows' "Safely Remove Hardware" (and every other
// program's eject - UltraFiler's, Explorer's) runs into: an open handle vetoes
// the removal. So the handle is registered for the device's removal events
// (CM_Register_Notification on the handle): asked whether the drive may go
// (DEVICEQUERYREMOVE) the watch closes it and waits; if the removal is then
// refused (QUERYREMOVEFAILED) it opens the folder again and reports one
// change, since what happened meanwhile was not seen; if the drive goes
// (REMOVEPENDING / REMOVECOMPLETE) the watch is over and `onFailed` runs, as
// for a stick pulled out.
// Version: 1.2.0 - the watch closes its handle when the drive it is on is to be removed
//                  (CM_Register_Notification), so it no longer vetoes "Safely remove"
// Version: 1.1.0 - the first read is issued before Start() returns
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

// CM_NOTIFY_FILTER and the rest are declared from Windows 8 on.
#if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0A00
#  undef _WIN32_WINNT
#  define _WIN32_WINNT 0x0A00
#endif

#include "UltraCanvasFolderWatcher.h"
#include "UltraCanvasUtils.h"   // Utf8ToWide

#include <atomic>
#include <thread>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cfgmgr32.h>   // CM_NOTIFY_FILTER: the drive's removal events

namespace UltraCanvas {

    namespace {

        // Everything that changes what a file display shows: names appearing,
        // disappearing and changing, sizes, write times and attributes.
        constexpr DWORD kWatchFilter =
                FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME |
                FILE_NOTIFY_CHANGE_ATTRIBUTES | FILE_NOTIFY_CHANGE_SIZE |
                FILE_NOTIFY_CHANGE_LAST_WRITE;

        // How long a removal is held up while the watch thread closes its
        // handle - it is waiting on the event anyway, so this is a ceiling
        // for a thread busy reporting a change, never the usual wait.
        constexpr DWORD kReleaseTimeoutMs = 3000;

        // CM_Register_Notification and CM_Unregister_Notification, from
        // cfgmgr32.dll at run time: not every SDK's import library and
        // header (older mingw-w64) carries them, and a watch without them
        // is a watch as before - one that vetoes a removal.
        using RegisterNotificationFn = CONFIGRET(WINAPI*)(PCM_NOTIFY_FILTER, PVOID,
                                                          PCM_NOTIFY_CALLBACK,
                                                          PHCMNOTIFICATION);
        using UnregisterNotificationFn = CONFIGRET(WINAPI*)(HCMNOTIFICATION);
        struct DeviceNotifyApi {
            RegisterNotificationFn registerFn = nullptr;
            UnregisterNotificationFn unregisterFn = nullptr;
        };
        const DeviceNotifyApi& NotifyApi() {
            static const DeviceNotifyApi api = []() {
                DeviceNotifyApi a;
                if (HMODULE dll = ::LoadLibraryExW(L"cfgmgr32.dll", nullptr,
                                                   LOAD_LIBRARY_SEARCH_SYSTEM32)) {
                    a.registerFn = reinterpret_cast<RegisterNotificationFn>(
                            reinterpret_cast<void*>(::GetProcAddress(dll, "CM_Register_Notification")));
                    a.unregisterFn = reinterpret_cast<UnregisterNotificationFn>(
                            reinterpret_cast<void*>(::GetProcAddress(dll, "CM_Unregister_Notification")));
                    if (!a.registerFn || !a.unregisterFn) a = DeviceNotifyApi{};
                }
                return a;
            }();
            return api;
        }

        class WindowsFolderWatchBackend final : public IFolderWatchBackend {
        public:
            ~WindowsFolderWatchBackend() override { Stop(); }

            bool Start(const std::string& path,
                       std::function<void()> onChanged,
                       std::function<void()> onFailed) override {
                Stop();

                widePath = Utf8ToWide(path);
                if (!OpenDirectory()) return false;

                // Manual-reset, initially unsignalled - both are waited on
                // together and neither may auto-reset behind the other.
                readEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
                stopEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
                // The drive's removal events, set by DeviceEvent on a pool
                // thread for the watch thread: asked to let go (auto-reset,
                // one ask is one release), let go (manual, the asker waits
                // for it), the removal refused (auto-reset), the drive gone
                // (manual: it stays gone).
                releaseEvent = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);
                releasedEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
                resumeEvent = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);
                goneEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
                if (!readEvent || !stopEvent || !releaseEvent || !releasedEvent ||
                    !resumeEvent || !goneEvent) {
                    CloseHandles();
                    return false;
                }

                // DWORD-aligned, as ReadDirectoryChangesW requires of its
                // buffer. 64 KiB is the documented ceiling that still works on
                // a network share; a batch too large to fit simply arrives as
                // an overflow, which we treat as "something changed" anyway.
                buffer.assign(64 * 1024 / sizeof(DWORD), 0);
                if (!IssueRead()) {
                    CloseHandles();
                    return false;
                }
                // Not having it (a network share has no device to remove, an
                // old Windows no API) leaves the watch as it always was.
                RegisterDeviceEvents();

                callback = std::move(onChanged);
                failedCallback = std::move(onFailed);
                failureReported = false;
                stopping.store(false);
                worker = std::thread([this]() { Run(); });
                return true;
            }

            void Stop() override {
                if (worker.joinable()) {
                    stopping.store(true);
                    // The thread waits on the stop event alongside its read,
                    // and cancels the read itself. Not cancelled from here:
                    // the thread closes and reopens the handle around a
                    // refused removal, so this thread's copy could name a
                    // handle that is already gone.
                    if (stopEvent) ::SetEvent(stopEvent);
                    worker.join();
                }
                // A removal waiting in DeviceEvent is let through, and only
                // then is the registration dropped: unregistering waits for a
                // callback that is running, and this thread is never one.
                if (releasedEvent) ::SetEvent(releasedEvent);
                UnregisterDeviceEvents();
                CloseHandles();
                callback = nullptr;
                failedCallback = nullptr;
                failureReported = false;
            }

        private:
            void CloseHandles() {
                CloseDirectory();
                for (HANDLE* event : {&readEvent, &stopEvent, &releaseEvent, &releasedEvent,
                                      &resumeEvent, &goneEvent}) {
                    if (*event) { ::CloseHandle(*event); *event = nullptr; }
                }
            }

            void CloseDirectory() {
                if (directory != INVALID_HANDLE_VALUE) {
                    ::CloseHandle(directory);
                    directory = INVALID_HANDLE_VALUE;
                }
            }

            // FILE_LIST_DIRECTORY + BACKUP_SEMANTICS is what opening a
            // directory handle requires; OVERLAPPED lets the read be
            // cancelled by the stop event instead of blocking forever.
            bool OpenDirectory() {
                directory = ::CreateFileW(
                        widePath.c_str(),
                        FILE_LIST_DIRECTORY,
                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        nullptr,
                        OPEN_EXISTING,
                        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
                        nullptr);
                return directory != INVALID_HANDLE_VALUE;
            }

            // ===== THE DRIVE'S REMOVAL EVENTS =====
            void RegisterDeviceEvents() {
                const DeviceNotifyApi& api = NotifyApi();
                if (!api.registerFn || directory == INVALID_HANDLE_VALUE) return;
                CM_NOTIFY_FILTER filter{};
                filter.cbSize = sizeof(filter);
                filter.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEHANDLE;
                filter.u.DeviceHandle.hTarget = directory;
                HCMNOTIFICATION handle = nullptr;
                if (api.registerFn(&filter, this, &WindowsFolderWatchBackend::DeviceEvent,
                                   &handle) == CR_SUCCESS)
                    notification = handle;
            }

            // Never from DeviceEvent: unregistering waits for the callbacks
            // that are running to return.
            void UnregisterDeviceEvents() {
                if (notification && NotifyApi().unregisterFn)
                    NotifyApi().unregisterFn(notification);
                notification = nullptr;
            }

            // On a thread of the system's pool. Only sets events: the handle
            // belongs to the watch thread, which may be in the middle of a
            // read on it.
            static DWORD CALLBACK DeviceEvent(HCMNOTIFICATION, PVOID context,
                                              CM_NOTIFY_ACTION action,
                                              PCM_NOTIFY_EVENT_DATA, DWORD) {
                auto* self = static_cast<WindowsFolderWatchBackend*>(context);
                switch (action) {
                    case CM_NOTIFY_ACTION_DEVICEQUERYREMOVE:
                        // The drive may go once the handle is closed: the
                        // removal waits for that, or for the ceiling.
                        ::ResetEvent(self->releasedEvent);
                        ::SetEvent(self->releaseEvent);
                        ::WaitForSingleObject(self->releasedEvent, kReleaseTimeoutMs);
                        break;
                    case CM_NOTIFY_ACTION_DEVICEQUERYREMOVEFAILED:
                        ::SetEvent(self->resumeEvent);
                        break;
                    case CM_NOTIFY_ACTION_DEVICEREMOVEPENDING:
                    case CM_NOTIFY_ACTION_DEVICEREMOVECOMPLETE:
                        ::SetEvent(self->goneEvent);
                        break;
                    default:
                        break;
                }
                return ERROR_SUCCESS;
            }

            // Cancels the read in flight and waits until the system is done
            // with the buffer.
            void DrainRead() {
                if (directory == INVALID_HANDLE_VALUE) return;
                DWORD bytes = 0;
                ::CancelIoEx(directory, &overlapped);
                ::GetOverlappedResult(directory, &overlapped, &bytes, TRUE);
            }

            // The drive is to be removed: the handle goes, and the thread
            // waits to hear whether the drive went. True to carry on
            // watching (the removal was refused and the folder is open
            // again), false when the watch is over.
            bool ReleaseForRemoval() {
                DrainRead();
                CloseDirectory();
                ::SetEvent(releasedEvent);
                HANDLE waits[3] = {stopEvent, goneEvent, resumeEvent};
                const DWORD signalled = ::WaitForMultipleObjects(3, waits, FALSE, INFINITE);
                if (signalled == WAIT_OBJECT_0) return false;   // Stop()
                if (signalled != WAIT_OBJECT_0 + 2) {
                    ReportFailure();   // the drive went: the folder is gone
                    return false;
                }
                // Refused - by another program's handle, or by the person.
                // The registration was on the closed handle: a new one for
                // the new handle (from this thread, never the callback's).
                UnregisterDeviceEvents();
                if (!OpenDirectory() || !IssueRead()) {
                    ReportFailure();
                    return false;
                }
                RegisterDeviceEvents();
                // What changed while nothing was watching is not known.
                if (callback && !stopping.load()) callback();
                return true;
            }

            // Tell the caller the watch is over, exactly once, and never
            // because of Stop() - a failure it asked for is a failure it can
            // act on, a Stop() it performed is not news.
            void ReportFailure() {
                if (failureReported || stopping.load() || !failedCallback) return;
                failureReported = true;
                failedCallback();
            }

            // Queue the next overlapped read. The system keeps collecting
            // changes for the handle between one completion and the next
            // call, so nothing is lost while a batch is being reported.
            bool IssueRead() {
                overlapped = OVERLAPPED{};
                overlapped.hEvent = readEvent;
                ::ResetEvent(readEvent);
                DWORD bytes = 0;
                return ::ReadDirectoryChangesW(
                        directory, buffer.data(),
                        static_cast<DWORD>(buffer.size() * sizeof(DWORD)),
                        FALSE,          // this folder only, not the subtree
                        kWatchFilter, &bytes, &overlapped, nullptr) != FALSE;
            }

            // Starts with a read already pending - Start() issued it. Leaves
            // only through a path that has none pending any more, so the
            // buffer is never written after the thread has gone; a Stop() is
            // seen by the wait, which is what drains the read.
            void Run() {
                for (;;) {
                    DWORD bytes = 0;
                    HANDLE waits[4] = {readEvent, stopEvent, releaseEvent, goneEvent};
                    const DWORD signalled =
                            ::WaitForMultipleObjects(4, waits, FALSE, INFINITE);
                    if (signalled == WAIT_OBJECT_0 + 2) {
                        // Asked to let go of the drive.
                        if (!ReleaseForRemoval()) return;
                        continue;
                    }
                    if (signalled != WAIT_OBJECT_0) {
                        // Stop, or the wait itself failed: cancel the pending
                        // read and let it drain before the buffer goes away.
                        ::CancelIoEx(directory, &overlapped);
                        ::GetOverlappedResult(directory, &overlapped, &bytes, TRUE);
                        ReportFailure();        // no-op when this was Stop()
                        return;
                    }

                    DWORD transferred = 0;
                    if (!::GetOverlappedResult(directory, &overlapped, &transferred, FALSE)) {
                        ReportFailure();        // cancelled or broken
                        return;
                    }
                    if (stopping.load()) return;

                    // One report per batch: a single save produces several
                    // records, and `transferred == 0` is the overflow case -
                    // the folder changed, we just do not know how.
                    if (callback) callback();

                    if (stopping.load()) return;
                    if (!IssueRead()) {
                        // The handle went bad under us: the volume was
                        // removed, the share dropped, the folder deleted.
                        ReportFailure();
                        return;
                    }
                }
            }

            HANDLE directory = INVALID_HANDLE_VALUE;
            std::wstring widePath;   // to open the folder again after a refused removal
            HCMNOTIFICATION notification = nullptr;
            HANDLE releaseEvent = nullptr;
            HANDLE releasedEvent = nullptr;
            HANDLE resumeEvent = nullptr;
            HANDLE goneEvent = nullptr;
            // The read in flight. Members, not locals, because Start() issues
            // the first one and the thread picks it up.
            OVERLAPPED overlapped{};
            std::vector<DWORD> buffer;
            HANDLE readEvent = nullptr;
            HANDLE stopEvent = nullptr;
            std::atomic<bool> stopping{false};
            std::thread worker;
            std::function<void()> callback;
            std::function<void()> failedCallback;
            bool failureReported = false;   // worker thread only
        };

    } // namespace

    std::unique_ptr<IFolderWatchBackend> CreateNativeFolderWatchBackend() {
        return std::make_unique<WindowsFolderWatchBackend>();
    }

} // namespace UltraCanvas
