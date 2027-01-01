// OS/Linux/Wayland/UltraCanvasWaylandScreenCopy.cpp
// The screen from the compositor itself (see the header): every monitor the
// rectangle touches is copied into shared memory - only the part of it that is
// needed where the monitor's scale is a whole number - and laid into the
// picture, turned upright where the monitor stands on its side and enlarged
// where another one has a larger scale.
//
// It runs on a connection of its own, under a mutex of its own: a copy waits
// for the monitor's next refresh, and neither the application's event loop nor
// the shell's window list (UltraCanvasWaylandDesktopShell.cpp) should wait
// with it.
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasWaylandScreenCopy.h"

#include "wlr-screencopy-unstable-v1-client-protocol.h"
#include "xdg-output-unstable-v1-client-protocol.h"

#include <wayland-client.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <vector>

#include <poll.h>
#include <sys/mman.h>
#include <unistd.h>

namespace UltraCanvas {
namespace DesktopShellBackend {
namespace WaylandScreenCopy {

namespace {
    // A monitor: its picture in its own pixels, and where the compositor has
    // laid it in the desktop (xdg-output's logical rectangle; wl_output's own
    // position is 0,0 on a wlroots compositor).
    struct Output {
        wl_output* output = nullptr;
        zxdg_output_v1* logical = nullptr;
        uint32_t registryName = 0;
        int modeWidth = 0, modeHeight = 0;
        int transform = WL_OUTPUT_TRANSFORM_NORMAL;
        int x = 0, y = 0, width = 0, height = 0;

        bool IsKnown() const { return width > 0 && height > 0 && modeWidth > 0 && modeHeight > 0; }
        bool OnItsSide() const { return (transform & 1) != 0; }   // 90, 270 and their mirrored forms
        // Pixels per unit of the desktop: 1.5 for 3840 pixels across 2560
        double Scale() const { return static_cast<double>(OnItsSide() ? modeHeight : modeWidth) / width; }
    };

    // Shared memory the compositor copies into. Kept between the frames of a
    // recording: a large picture's memory costs milliseconds to set up.
    struct Buffer {
        uint32_t format = 0;
        int width = 0, height = 0, stride = 0;
        void* data = MAP_FAILED;
        size_t size = 0;
        wl_buffer* buffer = nullptr;
        Buffer() = default;
        Buffer(const Buffer&) = delete;
        Buffer& operator=(const Buffer&) = delete;
        ~Buffer() {
            if (buffer) wl_buffer_destroy(buffer);
            if (data != MAP_FAILED) ::munmap(data, size);
        }
        bool Create(wl_shm* shm, uint32_t pixelFormat, int w, int h, int bytesPerRow) {
            format = pixelFormat;
            width = w;
            height = h;
            stride = bytesPerRow;
            size = static_cast<size_t>(stride) * static_cast<size_t>(height);
            if (size > static_cast<size_t>(INT32_MAX)) return false;
            const int fd = ::memfd_create("ultracanvas-screen", MFD_CLOEXEC);
            if (fd < 0) return false;
            if (::ftruncate(fd, static_cast<off_t>(size)) == 0) {
                data = ::mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            }
            if (data != MAP_FAILED) {
                wl_shm_pool* pool = wl_shm_create_pool(shm, fd, static_cast<int32_t>(size));
                buffer = wl_shm_pool_create_buffer(pool, 0, width, height, stride, format);
                wl_shm_pool_destroy(pool);      // the buffer keeps the memory
            }
            ::close(fd);
            return buffer != nullptr;
        }
    };

    struct Connection {
        wl_display* display = nullptr;
        wl_registry* registry = nullptr;
        wl_shm* shm = nullptr;
        zwlr_screencopy_manager_v1* copier = nullptr;
        uint32_t copierName = 0;
        zxdg_output_manager_v1* logicalOutputs = nullptr;
        std::vector<std::unique_ptr<Output>> outputs;
        std::vector<std::unique_ptr<Buffer>> buffers;
        std::chrono::steady_clock::time_point lastCapture{};

        ~Connection() {
            buffers.clear();
            for (auto& o : outputs) Release(*o);
            if (logicalOutputs) zxdg_output_manager_v1_destroy(logicalOutputs);
            if (copier) zwlr_screencopy_manager_v1_destroy(copier);
            if (shm) wl_shm_destroy(shm);
            if (registry) wl_registry_destroy(registry);
            if (display) wl_display_disconnect(display);
        }
        static void Release(Output& o) {
            if (o.logical) zxdg_output_v1_destroy(o.logical);
            if (o.output) wl_output_destroy(o.output);
            o.logical = nullptr;
            o.output = nullptr;
        }
    };

    std::mutex g_mutex;
    std::unique_ptr<Connection> g_connection;

    // ----- the monitors -----
    void OutputGeometry(void* data, wl_output*, int32_t, int32_t, int32_t, int32_t, int32_t, const char*, const char*,
                        int32_t transform) {
        static_cast<Output*>(data)->transform = transform;
    }
    void OutputMode(void* data, wl_output*, uint32_t flags, int32_t width, int32_t height, int32_t) {
        if (!(flags & WL_OUTPUT_MODE_CURRENT)) return;
        static_cast<Output*>(data)->modeWidth = width;
        static_cast<Output*>(data)->modeHeight = height;
    }
    void OutputDone(void*, wl_output*) {}
    void OutputScale(void*, wl_output*, int32_t) {}
    void OutputName(void*, wl_output*, const char*) {}
    void OutputDescription(void*, wl_output*, const char*) {}
    const wl_output_listener kOutputListener = {
            OutputGeometry, OutputMode, OutputDone, OutputScale, OutputName, OutputDescription,
    };

    void LogicalPosition(void* data, zxdg_output_v1*, int32_t x, int32_t y) {
        static_cast<Output*>(data)->x = x;
        static_cast<Output*>(data)->y = y;
    }
    void LogicalSize(void* data, zxdg_output_v1*, int32_t width, int32_t height) {
        static_cast<Output*>(data)->width = width;
        static_cast<Output*>(data)->height = height;
    }
    void LogicalDone(void*, zxdg_output_v1*) {}
    void LogicalName(void*, zxdg_output_v1*, const char*) {}
    void LogicalDescription(void*, zxdg_output_v1*, const char*) {}
    const zxdg_output_v1_listener kLogicalListener = {
            LogicalPosition, LogicalSize, LogicalDone, LogicalName, LogicalDescription,
    };

    // Whichever the registry names first, the monitors or the manager
    void AskLogicalSizes(Connection& c) {
        if (!c.logicalOutputs) return;
        for (auto& o : c.outputs) {
            if (o->logical) continue;
            o->logical = zxdg_output_manager_v1_get_xdg_output(c.logicalOutputs, o->output);
            zxdg_output_v1_add_listener(o->logical, &kLogicalListener, o.get());
        }
    }

    void RegistryGlobal(void* data, wl_registry* registry, uint32_t name, const char* interfaceName, uint32_t version) {
        auto& c = *static_cast<Connection*>(data);
        const std::string what = interfaceName ? interfaceName : "";
        if (what == wl_output_interface.name) {
            auto o = std::make_unique<Output>();
            o->registryName = name;
            o->output = static_cast<wl_output*>(
                    wl_registry_bind(registry, name, &wl_output_interface, std::min<uint32_t>(version, 2)));
            wl_output_add_listener(o->output, &kOutputListener, o.get());
            c.outputs.push_back(std::move(o));
            AskLogicalSizes(c);
        } else if (what == wl_shm_interface.name && !c.shm) {
            c.shm = static_cast<wl_shm*>(wl_registry_bind(registry, name, &wl_shm_interface, 1));
        } else if (what == zwlr_screencopy_manager_v1_interface.name && !c.copier) {
            c.copier = static_cast<zwlr_screencopy_manager_v1*>(
                    wl_registry_bind(registry, name, &zwlr_screencopy_manager_v1_interface, 1));
            c.copierName = name;
        } else if (what == zxdg_output_manager_v1_interface.name && !c.logicalOutputs) {
            c.logicalOutputs = static_cast<zxdg_output_manager_v1*>(wl_registry_bind(
                    registry, name, &zxdg_output_manager_v1_interface, std::min<uint32_t>(version, 2)));
            AskLogicalSizes(c);
        }
    }
    void RegistryGlobalRemove(void* data, wl_registry*, uint32_t name) {
        auto& c = *static_cast<Connection*>(data);
        if (c.copier && name == c.copierName) {
            zwlr_screencopy_manager_v1_destroy(c.copier);
            c.copier = nullptr;
        }
        for (auto it = c.outputs.begin(); it != c.outputs.end(); ++it) {
            if ((*it)->registryName != name) continue;
            Connection::Release(**it);
            c.outputs.erase(it);
            break;
        }
    }
    const wl_registry_listener kRegistryListener = {RegistryGlobal, RegistryGlobalRemove};

    bool CanCopy(const Connection& c) {
        return c.copier && c.shm && !c.outputs.empty() &&
               std::all_of(c.outputs.begin(), c.outputs.end(), [](const auto& o) { return o->IsKnown(); });
    }

    // The connection with everything the compositor has said up to now;
    // opened on first use and again after it broke. nullptr without a
    // compositor. The caller holds g_mutex.
    Connection* Connect() {
        if (!g_connection) {
            auto c = std::make_unique<Connection>();
            c->display = wl_display_connect(nullptr);
            if (!c->display) return nullptr;
            c->registry = wl_display_get_registry(c->display);
            wl_registry_add_listener(c->registry, &kRegistryListener, c.get());
            // The first round trip names the globals, the second brings what
            // the monitors say of themselves (made below)
            if (wl_display_roundtrip(c->display) < 0) return nullptr;
            g_connection = std::move(c);
        }
        bool alive = wl_display_roundtrip(g_connection->display) >= 0;
        // A monitor plugged in just now was named by that, and says what it
        // is in the next
        if (alive && !CanCopy(*g_connection)) alive = wl_display_roundtrip(g_connection->display) >= 0;
        if (!alive) {
            g_connection.reset();
            return nullptr;
        }
        return g_connection.get();
    }

    // ----- one monitor's copy -----
    struct Frame {
        uint32_t format = 0;
        int width = 0, height = 0, stride = 0;
        bool described = false, upsideDown = false, ready = false, failed = false;
    };
    void FrameBuffer(void* data, zwlr_screencopy_frame_v1*, uint32_t format, uint32_t width, uint32_t height,
                     uint32_t stride) {
        auto* f = static_cast<Frame*>(data);
        f->format = format;
        f->width = static_cast<int>(width);
        f->height = static_cast<int>(height);
        f->stride = static_cast<int>(stride);
        f->described = true;
    }
    void FrameFlags(void* data, zwlr_screencopy_frame_v1*, uint32_t flags) {
        static_cast<Frame*>(data)->upsideDown = (flags & ZWLR_SCREENCOPY_FRAME_V1_FLAGS_Y_INVERT) != 0;
    }
    void FrameReady(void* data, zwlr_screencopy_frame_v1*, uint32_t, uint32_t, uint32_t) {
        static_cast<Frame*>(data)->ready = true;
    }
    void FrameFailed(void* data, zwlr_screencopy_frame_v1*) { static_cast<Frame*>(data)->failed = true; }
    const zwlr_screencopy_frame_v1_listener kFrameListener = {FrameBuffer, FrameFlags, FrameReady, FrameFailed};

    // Reads and dispatches until `done` is set or the frame failed, two
    // seconds at most (a monitor that is asleep refreshes no more).
    bool Await(wl_display* display, const Frame& frame, const bool& done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (!done && !frame.failed) {
            while (wl_display_prepare_read(display) != 0) {
                if (wl_display_dispatch_pending(display) < 0) return false;
                if (done || frame.failed) return done;
            }
            wl_display_flush(display);
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
                    deadline - std::chrono::steady_clock::now()).count();
            pollfd fd = {wl_display_get_fd(display), POLLIN, 0};
            const int n = left > 0 ? ::poll(&fd, 1, static_cast<int>(left)) : 0;
            if (n <= 0) {
                wl_display_cancel_read(display);
                if (n < 0 && errno == EINTR) continue;
                return false;
            }
            if (wl_display_read_events(display) < 0 || wl_display_dispatch_pending(display) < 0) return false;
        }
        return done;
    }

    // How a pixel in the shared memory becomes B, G, R, x
    enum class Layout { Same, RedFirst, TenBit, TenBitRedFirst, Unknown };
    Layout LayoutOf(uint32_t format) {
        switch (format) {
            case WL_SHM_FORMAT_XRGB8888:
            case WL_SHM_FORMAT_ARGB8888:    return Layout::Same;
            case WL_SHM_FORMAT_XBGR8888:
            case WL_SHM_FORMAT_ABGR8888:    return Layout::RedFirst;
            case WL_SHM_FORMAT_XRGB2101010:
            case WL_SHM_FORMAT_ARGB2101010: return Layout::TenBit;
            case WL_SHM_FORMAT_XBGR2101010:
            case WL_SHM_FORMAT_ABGR2101010: return Layout::TenBitRedFirst;
            default:                        return Layout::Unknown;
        }
    }
    inline uint32_t Convert(uint32_t p, Layout layout) {
        switch (layout) {
            case Layout::RedFirst:
                return (p & 0xFF00FF00u) | ((p & 0xFF) << 16) | ((p >> 16) & 0xFF);
            case Layout::TenBit:
                return (((p >> 22) & 0xFF) << 16) | (((p >> 12) & 0xFF) << 8) | ((p >> 2) & 0xFF);
            case Layout::TenBitRedFirst:
                return (((p >> 2) & 0xFF) << 16) | (((p >> 12) & 0xFF) << 8) | ((p >> 22) & 0xFF);
            default:
                return p;
        }
    }

    Buffer* BufferFor(Connection& c, const Frame& f, bool keep) {
        if (!keep) c.buffers.clear();
        for (auto& b : c.buffers) {
            if (b->format == f.format && b->width == f.width && b->height == f.height && b->stride == f.stride)
                return b.get();
        }
        // As many as a recording over several monitors uses, no more
        if (c.buffers.size() >= std::max<size_t>(1, c.outputs.size())) c.buffers.erase(c.buffers.begin());
        auto b = std::make_unique<Buffer>();
        if (!b->Create(c.shm, f.format, f.width, f.height, f.stride)) return nullptr;
        c.buffers.push_back(std::move(b));
        return c.buffers.back().get();
    }

    struct Rect { int left = 0, top = 0, right = 0, bottom = 0; };

    // The part of `o` under `out` copied and laid into it. `place`: where the
    // monitor lies in the whole desktop's picture, whose scale is `scale`.
    bool CopyOutput(Connection& c, const Output& o, const Rect& place, double scale, bool withPointer, bool keep,
                    DesktopScreenImage& out, std::string& error) {
        const Rect part = {std::max(place.left, out.x), std::max(place.top, out.y),
                           std::min(place.right, out.x + out.width), std::min(place.bottom, out.y + out.height)};
        const double own = o.Scale();
        const int whole = static_cast<int>(std::lround(own));
        // Upright pixels of the monitor: all of them, or the part's alone
        // where a unit of the desktop is a whole number of them
        int fromX = 0, fromY = 0;
        int uprightWidth = o.OnItsSide() ? o.modeHeight : o.modeWidth;
        int uprightHeight = o.OnItsSide() ? o.modeWidth : o.modeHeight;
        Frame frame;
        zwlr_screencopy_frame_v1* copy = nullptr;
        if (whole >= 1 && o.width * whole == uprightWidth && o.height * whole == uprightHeight) {
            const int x0 = std::clamp(static_cast<int>(std::floor((part.left - place.left) / scale)), 0, o.width - 1);
            const int y0 = std::clamp(static_cast<int>(std::floor((part.top - place.top) / scale)), 0, o.height - 1);
            const int x1 = std::clamp(static_cast<int>(std::ceil((part.right - place.left) / scale)), x0 + 1, o.width);
            const int y1 = std::clamp(static_cast<int>(std::ceil((part.bottom - place.top) / scale)), y0 + 1, o.height);
            fromX = x0 * whole;
            fromY = y0 * whole;
            uprightWidth = (x1 - x0) * whole;
            uprightHeight = (y1 - y0) * whole;
            copy = zwlr_screencopy_manager_v1_capture_output_region(c.copier, withPointer ? 1 : 0, o.output, x0, y0,
                                                                    x1 - x0, y1 - y0);
        } else {
            copy = zwlr_screencopy_manager_v1_capture_output(c.copier, withPointer ? 1 : 0, o.output);
        }
        zwlr_screencopy_frame_v1_add_listener(copy, &kFrameListener, &frame);
        const auto refuse = [&](const char* why) {
            zwlr_screencopy_frame_v1_destroy(copy);
            error = why;
            return false;
        };
        if (!Await(c.display, frame, frame.described)) return refuse("The compositor did not answer the capture.");
        const Layout layout = LayoutOf(frame.format);
        const int bufferWidth = o.OnItsSide() ? uprightHeight : uprightWidth;
        const int bufferHeight = o.OnItsSide() ? uprightWidth : uprightHeight;
        if (layout == Layout::Unknown || frame.width != bufferWidth || frame.height != bufferHeight ||
            frame.stride < frame.width * 4) {
            return refuse("The compositor offers the screen only in a format not read here.");
        }
        Buffer* buffer = BufferFor(c, frame, keep);
        if (!buffer) return refuse("No shared memory for the screen's picture.");
        zwlr_screencopy_frame_v1_copy(copy, buffer->buffer);
        if (!Await(c.display, frame, frame.ready)) {
            const bool failed = frame.failed;
            c.buffers.clear();          // the compositor may still write into it
            return refuse(failed ? "The compositor could not copy the screen."
                                 : "The compositor did not copy the screen in time.");
        }
        zwlr_screencopy_frame_v1_destroy(copy);

        // Which upright pixel each column and row of the part shows: its own
        // where the scales are the same, else the nearest
        const auto nearest = [&](int at, int start, int from, int size) {
            const double pixel = (at - start + 0.5) * own / scale;
            return std::clamp(static_cast<int>(std::floor(pixel)) - from, 0, size - 1);
        };
        const int columns = part.right - part.left;
        std::vector<int> column(static_cast<size_t>(columns));
        for (int i = 0; i < columns; ++i) column[i] = nearest(part.left + i, place.left, fromX, uprightWidth);
        const auto* bytes = static_cast<const uint8_t*>(buffer->data);
        const auto line = [&](int row) {
            const int stored = frame.upsideDown ? frame.height - 1 - row : row;
            return reinterpret_cast<const uint32_t*>(bytes + static_cast<size_t>(stored) * frame.stride);
        };
        const bool straight = o.transform == WL_OUTPUT_TRANSFORM_NORMAL && layout == Layout::Same &&
                              column.back() - column.front() == columns - 1;
        for (int i = part.top; i < part.bottom; ++i) {
            const int row = nearest(i, place.top, fromY, uprightHeight);
            auto* to = reinterpret_cast<uint32_t*>(out.pixels.data() +
                                                   static_cast<size_t>(i - out.y) * out.stride) + (part.left - out.x);
            if (straight) {
                std::memcpy(to, line(row) + column.front(), static_cast<size_t>(columns) * 4);
                continue;
            }
            // The memory holds the picture as the panel scans it out; a
            // monitor on its side, upside down or mirrored is turned back
            for (int k = 0; k < columns; ++k) {
                const int x = column[k];
                uint32_t pixel = 0;
                switch (o.transform) {
                    case WL_OUTPUT_TRANSFORM_90:          pixel = line(uprightWidth - 1 - x)[row]; break;
                    case WL_OUTPUT_TRANSFORM_180:         pixel = line(uprightHeight - 1 - row)[uprightWidth - 1 - x]; break;
                    case WL_OUTPUT_TRANSFORM_270:         pixel = line(x)[uprightHeight - 1 - row]; break;
                    case WL_OUTPUT_TRANSFORM_FLIPPED:     pixel = line(row)[uprightWidth - 1 - x]; break;
                    case WL_OUTPUT_TRANSFORM_FLIPPED_90:  pixel = line(x)[row]; break;
                    case WL_OUTPUT_TRANSFORM_FLIPPED_180: pixel = line(uprightHeight - 1 - row)[x]; break;
                    case WL_OUTPUT_TRANSFORM_FLIPPED_270: pixel = line(uprightWidth - 1 - x)[uprightHeight - 1 - row]; break;
                    default:                              pixel = line(row)[x]; break;
                }
                to[k] = Convert(pixel, layout);
            }
        }
        return true;
    }
} // namespace

bool IsAvailable() {
    std::lock_guard<std::mutex> lock(g_mutex);
    const Connection* c = Connect();
    return c && CanCopy(*c);
}

bool Capture(int x, int y, int width, int height, bool withPointer, DesktopScreenImage& out, std::string& error,
             bool* offScreen) {
    out = DesktopScreenImage();
    if (offScreen) *offScreen = false;
    std::lock_guard<std::mutex> lock(g_mutex);
    Connection* c = Connect();
    if (!c || !CanCopy(*c)) {
        error = "The compositor offers no screen capture (wlr-screencopy-unstable-v1).";
        return false;
    }
    // The whole desktop's picture: from the monitors' common corner, at the
    // largest scale among them
    int cornerX = c->outputs.front()->x, cornerY = c->outputs.front()->y;
    double scale = 0.0;
    for (const auto& o : c->outputs) {
        cornerX = std::min(cornerX, o->x);
        cornerY = std::min(cornerY, o->y);
        scale = std::max(scale, o->Scale());
    }
    const auto at = [scale](int units) { return static_cast<int>(std::lround(units * scale)); };
    Rect desktop;
    std::vector<Rect> places;
    for (const auto& o : c->outputs) {
        const Rect place = {at(o->x - cornerX), at(o->y - cornerY), at(o->x - cornerX + o->width),
                            at(o->y - cornerY + o->height)};
        desktop.right = std::max(desktop.right, place.right);
        desktop.bottom = std::max(desktop.bottom, place.bottom);
        places.push_back(place);
    }
    const Rect area = {std::max(x, 0), std::max(y, 0),
                       static_cast<int>(std::min<int64_t>(static_cast<int64_t>(x) + width, desktop.right)),
                       static_cast<int>(std::min<int64_t>(static_cast<int64_t>(y) + height, desktop.bottom))};
    if (area.right <= area.left || area.bottom <= area.top) {
        if (offScreen) *offScreen = true;
        error = "Nothing of the area is on the screen.";
        return false;
    }
    out.x = area.left;
    out.y = area.top;
    out.width = area.right - area.left;
    out.height = area.bottom - area.top;
    out.stride = out.width * 4;
    try {
        out.pixels.assign(static_cast<size_t>(out.stride) * out.height, 0);   // black between monitors
    } catch (const std::bad_alloc&) {
        out = DesktopScreenImage();
        error = "Not enough memory for the screen's picture.";
        return false;
    }
    // A recording asks many times a second: its shared memory stays from one
    // frame to the next. A single capture leaves none behind.
    const auto now = std::chrono::steady_clock::now();
    const bool recording = now - c->lastCapture < std::chrono::seconds(2);
    c->lastCapture = now;
    for (size_t i = 0; i < c->outputs.size(); ++i) {
        const Rect& place = places[i];
        if (place.left >= area.right || place.right <= area.left || place.top >= area.bottom ||
            place.bottom <= area.top) {
            continue;
        }
        if (!CopyOutput(*c, *c->outputs[i], place, scale, withPointer, recording, out, error)) {
            out = DesktopScreenImage();
            if (wl_display_get_error(c->display) != 0) g_connection.reset();
            return false;
        }
    }
    if (!recording) c->buffers.clear();
    return true;
}

} // namespace WaylandScreenCopy
} // namespace DesktopShellBackend
} // namespace UltraCanvas
