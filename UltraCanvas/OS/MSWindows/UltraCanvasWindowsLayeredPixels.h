// OS/MSWindows/UltraCanvasWindowsLayeredPixels.h
// A window shown with its pixels' own transparency: a window made with
// WS_EX_LAYERED whose picture is given to Windows with UpdateLayeredWindow,
// which blends it over whatever is behind - soft edges and rounded corners
// without the steps a window region (SetWindowRgn) cuts.
//
// The pointer: Windows gives such a window the pointer wherever its picture
// is not wholly transparent, and lets it through elsewhere. A part that is to
// have the pointer although nothing is seen there (the strip at the screen's
// edge that calls a hidden dock) is made transparent but for 1 / 255, which
// nobody sees. The other way round - seen, and not for the pointer - is the
// window's WM_NCHITTEST (TakesPointerAt): HTTRANSPARENT hands the pointer to
// the windows of the same program behind it; over another program's it is then
// nobody's.
//
// Plain Win32, nothing of the framework: Tests/WindowsLayeredPixelsTest.cpp
// builds from this header alone.
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVAS_WINDOWS_LAYERED_PIXELS_H
#define ULTRACANVAS_WINDOWS_LAYERED_PIXELS_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace UltraCanvas {

    class WindowsLayeredPixels {
    public:
        WindowsLayeredPixels() = default;
        WindowsLayeredPixels(const WindowsLayeredPixels&) = delete;
        WindowsLayeredPixels& operator=(const WindowsLayeredPixels&) = delete;
        ~WindowsLayeredPixels() { Release(); }

        // Where the window takes the pointer, in its own pixels; none given:
        // wherever something of it is seen.
        void SetPointerParts(std::vector<RECT> parts) {
            pointerParts_ = std::move(parts);
            pointerPartsGiven_ = !pointerParts_.empty();
        }

        // Whether the pointer is the window's there (its own pixels), for
        // WM_NCHITTEST.
        bool TakesPointerAt(int x, int y) const {
            if (!pointerPartsGiven_) return true;
            return std::any_of(pointerParts_.begin(), pointerParts_.end(), [x, y](const RECT& r) {
                return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
            });
        }

        // Shows the picture: `height` rows of `stride` bytes from the top,
        // each pixel 0xAARRGGBB with its colours multiplied by its alpha (what
        // Cairo's ARGB32 holds). The window takes the picture's size. False:
        // Windows refused it; GetLastError() has the reason.
        bool Show(HWND window, const unsigned char* pixels, int stride, int width, int height) {
            if (!window || !pixels || width <= 0 || height <= 0 || !Room(width, height)) return false;
            GdiFlush();
            for (int y = 0; y < height; ++y) {
                std::memcpy(bits_ + static_cast<size_t>(y) * static_cast<size_t>(width),
                            pixels + static_cast<size_t>(y) * static_cast<size_t>(stride),
                            static_cast<size_t>(width) * sizeof(uint32_t));
            }
            for (const RECT& part : pointerParts_) {
                for (int y = std::max<int>(0, part.top); y < std::min<int>(height, part.bottom); ++y) {
                    uint32_t* row = bits_ + static_cast<size_t>(y) * static_cast<size_t>(width);
                    for (int x = std::max<int>(0, part.left); x < std::min<int>(width, part.right); ++x) {
                        if ((row[x] >> 24) == 0) row[x] = 0x01000000u;
                    }
                }
            }
            SIZE size = {width, height};
            POINT from = {0, 0};
            BLENDFUNCTION blend = {};
            blend.BlendOp = AC_SRC_OVER;
            blend.SourceConstantAlpha = 255;
            blend.AlphaFormat = AC_SRC_ALPHA;
            return UpdateLayeredWindow(window, nullptr, nullptr, &size, dc_, &from, 0, &blend, ULW_ALPHA) != FALSE;
        }

        void Release() {
            if (dc_ && before_) SelectObject(dc_, before_);
            if (bitmap_) DeleteObject(bitmap_);
            if (dc_) DeleteDC(dc_);
            dc_ = nullptr;
            before_ = nullptr;
            bitmap_ = nullptr;
            bits_ = nullptr;
            width_ = height_ = 0;
        }

    private:
        // The bitmap Windows takes the picture from, kept from one to the next.
        bool Room(int width, int height) {
            if (bits_ && width == width_ && height == height_) return true;
            Release();
            dc_ = CreateCompatibleDC(nullptr);
            if (!dc_) return false;
            BITMAPINFO info = {};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = width;
            info.bmiHeader.biHeight = -height;   // from the top
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;
            void* bits = nullptr;
            bitmap_ = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (!bitmap_ || !bits) {
                Release();
                return false;
            }
            before_ = SelectObject(dc_, bitmap_);
            bits_ = static_cast<uint32_t*>(bits);
            width_ = width;
            height_ = height;
            return true;
        }

        std::vector<RECT> pointerParts_;
        bool pointerPartsGiven_ = false;
        HDC dc_ = nullptr;
        HGDIOBJ before_ = nullptr;
        HBITMAP bitmap_ = nullptr;
        uint32_t* bits_ = nullptr;
        int width_ = 0, height_ = 0;
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_WINDOWS_LAYERED_PIXELS_H
