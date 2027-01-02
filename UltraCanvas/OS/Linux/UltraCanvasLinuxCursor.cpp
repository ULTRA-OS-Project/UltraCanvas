// OS/Linux/UltraCanvasLinuxCursor.cpp
// Linux X11/XCursor implementation for custom cursor support
// Author: UltraCanvas Framework

#include "UltraCanvasWindow.h"
#include "UltraCanvasApplication.h"

#include <X11/Xlib.h>
#include <X11/Xcursor/Xcursor.h>
#include <X11/cursorfont.h>
#include <cairo/cairo.h>
#ifdef HAS_LIBVIPS
#include <vips/vips8>
#endif

#include <initializer_list>
#include <iostream>
#include <vector>
#include <cstring>
#include "UltraCanvasDebug.h"

namespace UltraCanvas {

#ifdef HAS_LIBVIPS
// ===== IMAGE LOADING WITH LIBVIPS =====
    static vips::VImage LoadImageForCursor(const std::string & filename) {
        // Load image with libvips (supports PNG, JPEG, WebP, TIFF, etc.)
        vips::VImage image = vips::VImage::new_from_file(filename.c_str());

        // Convert to sRGB if needed
        if (image.interpretation() != VIPS_INTERPRETATION_sRGB) {
            image = image.colourspace(VIPS_INTERPRETATION_sRGB);
        }

        // Ensure we have 4 channels (RGBA)
        if (image.bands() == 1) {
            // Grayscale to RGB
            image = image.bandjoin({image, image});
        }
        if (image.bands() == 3) {
            // Add alpha channel (fully opaque)
            vips::VImage alpha = vips::VImage::black(image.width(), image.height()).invert();
            image = image.bandjoin(alpha);
        }

        // Ensure 8-bit per channel
        if (image.format() != VIPS_FORMAT_UCHAR) {
            image = image.cast(VIPS_FORMAT_UCHAR);
        }
        return image;
    }

// ===== CREATE X CURSOR FROM RGBA =====
    static Cursor CreateXCursorFromImage(Display* display,
                                        const vips::VImage& sourceImage,
                                        int hotspotX, int hotspotY,
                                        float scale = 1.0f) {
        // X11 does not scale custom cursors for HiDPI, so upsize the image and
        // hotspot ourselves. System/theme cursors handle their own scaling.
        vips::VImage image = sourceImage;
        if (scale > 1.0f) {
            image = sourceImage.resize(scale);
            hotspotX = static_cast<int>(hotspotX * scale + 0.5f);
            hotspotY = static_cast<int>(hotspotY * scale + 0.5f);
        }

        int width = image.width();
        int height = image.height();

        XcursorImage* img = XcursorImageCreate(width, height);
        if (!img) return None;

        img->xhot = hotspotX;
        img->yhot = hotspotY;

        auto pixels = static_cast<const unsigned char*>(image.data());

        // Convert RGBA to XCursor ARGB with premultiplied alpha
        for (int i = 0; i < width * height; i++) {
            unsigned char r = pixels[i * 4 + 0];
            unsigned char g = pixels[i * 4 + 1];
            unsigned char b = pixels[i * 4 + 2];
            unsigned char a = pixels[i * 4 + 3];

            // Premultiply alpha
            r = (r * a) / 255;
            g = (g * a) / 255;
            b = (b * a) / 255;

            img->pixels[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }

        Cursor cursor = XcursorImageLoadCursor(display, img);
        XcursorImageDestroy(img);

        return cursor;
    }

    Cursor UltraCanvasLinuxApplication::LoadCursorFromImage(const std::string& filename, int hotspotX, int hotspotY, float scale) {
        if (filename.empty() || !display) return 0;
        try {
            vips::VImage img = LoadImageForCursor(filename);
            // Create new cursor (scaled for HiDPI when scale > 1)
            return CreateXCursorFromImage(display, img, hotspotX, hotspotY, scale);
        } catch (const vips::VError& e) {
            debugOutput << "UltraCanvas Linux: libvips error loading " << filename << ": " << e.what() << std::endl;
        }
        return 0;
    }
#else
    // Without libvips there is no image decoder for cursor files; callers fall
    // back to the standard X cursor (SelectMouseCursorNative keeps the default
    // shape when this returns 0).
    Cursor UltraCanvasLinuxApplication::LoadCursorFromImage(const std::string& filename, int, int, float) {
        if (!filename.empty()) {
            debugOutput << "UltraCanvas Linux: custom image cursors need libvips; keeping standard cursor instead of " << filename << std::endl;
        }
        return 0;
    }
#endif // HAS_LIBVIPS


// ===== PUBLIC API =====
    bool UltraCanvasLinuxApplication::SelectMouseCursorNative(UltraCanvasWindowBase *win, UCMouseCursor cur) {
        auto xWindow = static_cast<Window>(win->GetNativeHandle());

        // A cursor drawn from a picture, at the scaling of this window's
        // screen (one is drawn for each scaling it is asked for).
        const float scale = win ? win->GetDeviceScale() : 1.0f;
        if (imageCursors.HasSource(cur)) {
            if (Cursor image = imageCursors.Get(cur, scale)) {
                XDefineCursor(display, xWindow, image);
                XFlush(display);
                return true;
            }
        }

        auto foundCursor = cursors.find(cur);
        if (foundCursor != cursors.end()) {
            XDefineCursor(display, xWindow, foundCursor->second);
            XFlush(display);
            return true;
        }

        // The first time a picture cursor is asked for: register its file.
        // When it cannot be drawn (missing, or no libvips), the case falls
        // back to a standard shape, cached like any other.
        auto useImage = [&](const char* file, int hotspotX = 0, int hotspotY = 0) {
            if (!imageCursors.SetSource(cur, NormalizePath(GetResourcesDir() + file), hotspotX, hotspotY, scale)) {
                return false;
            }
            XDefineCursor(display, xWindow, imageCursors.Get(cur, scale));
            XFlush(display);
            return true;
        };

        // A shape by the names cursor themes give it, the first one there is.
        auto themed = [this](std::initializer_list<const char*> names, unsigned int fontShape) {
            for (const char* name : names) {
                if (Cursor shape = XcursorLibraryLoadCursor(display, name)) return shape;
            }
            return XCreateFontCursor(display, fontShape);
        };

        Cursor newCursor = None;

        // Map MousePointer enum to X11 cursor font shapes
        switch (cur) {
            case UCMouseCursor::Default:
                newCursor = XCreateFontCursor(display, XC_left_ptr);
                break;

            case UCMouseCursor::NoCursor:
                // Create invisible cursor using blank pixmap
            {
                Pixmap cursorPixmap = XCreatePixmap(display, xWindow, 1, 1, 1);
                XColor black;
                black.red = black.green = black.blue = 0;
                black.pixel = BlackPixel(display, GetScreen());
                newCursor = XCreatePixmapCursor(display, cursorPixmap, cursorPixmap,
                                                &black, &black, 0, 0);
                XFreePixmap(display, cursorPixmap);
            }
                break;

            case UCMouseCursor::Hand:
                newCursor = XCreateFontCursor(display, XC_hand2);
                break;

            case UCMouseCursor::Text:
                newCursor = XCreateFontCursor(display, XC_xterm);
                break;

            case UCMouseCursor::Wait:
                newCursor = XCreateFontCursor(display, XC_watch);
                break;

            case UCMouseCursor::AppStarting:
                // "Working in the background": the arrow keeps pointing while a
                // busy sign says a launch is under way. Cursor themes name it
                // left_ptr_watch (or progress); the X core cursor font has no
                // such shape, so a theme-less display falls back to the watch.
                newCursor = XcursorLibraryLoadCursor(display, "left_ptr_watch");
                if (!newCursor) newCursor = XcursorLibraryLoadCursor(display, "progress");
                if (!newCursor) newCursor = XCreateFontCursor(display, XC_watch);
                break;

            case UCMouseCursor::Cross:
                newCursor = XCreateFontCursor(display, XC_crosshair);
                break;

            case UCMouseCursor::Help:
                newCursor = XCreateFontCursor(display, XC_question_arrow);
                break;

            case UCMouseCursor::NotAllowed:
                newCursor = XCreateFontCursor(display, XC_X_cursor);
                break;

            case UCMouseCursor::SizeAll:
                newCursor = XCreateFontCursor(display, XC_fleur);
                break;

            case UCMouseCursor::SizeNS:
                newCursor = XCreateFontCursor(display, XC_sb_v_double_arrow);
                break;

            case UCMouseCursor::SizeWE:
                newCursor = XCreateFontCursor(display, XC_sb_h_double_arrow);
                break;

            // The X core cursor font has no diagonal double arrow; cursor
            // themes do. Without a theme, the arrow into that corner.
            case UCMouseCursor::SizeNWSE:
                newCursor = themed({"nwse-resize", "bd_double_arrow", "size_fdiag"}, XC_bottom_right_corner);
                break;

            case UCMouseCursor::SizeNESW:
                newCursor = themed({"nesw-resize", "fd_double_arrow", "size_bdiag"}, XC_bottom_left_corner);
                break;

            case UCMouseCursor::LookingGlass:
                if (useImage("media/lib/cursor/looking-glass.png")) return true;
                newCursor = XCreateFontCursor(display, XC_crosshair);
                break;
            case UCMouseCursor::Eyedropper:
                if (useImage(kEyedropperCursorPng, kEyedropperCursorHotspotX, kEyedropperCursorHotspotY)) return true;
                newCursor = XCreateFontCursor(display, XC_crosshair);
                break;
            case UCMouseCursor::ContextMenu:
                if (useImage("media/lib/cursor/context-menu.png")) return true;
                newCursor = XCreateFontCursor(display, XC_left_ptr);
                break;
            default:
                newCursor = XCreateFontCursor(display, XC_left_ptr);
                break;
        }

        // Apply the cursor to the window
        if (newCursor != 0) {
            cursors[cur] = newCursor;
            XDefineCursor(display, xWindow, newCursor);
            XFlush(display);

//            if (currentXCursor != 0) {
//                XFreeCursor(display, currentXCursor);
//            }
        }
        return true;
    }

    bool UltraCanvasLinuxApplication::SelectMouseCursorNative(UltraCanvasWindowBase *win, UCMouseCursor cur, const char* filename, int hotspotX, int hotspotY) {
        if (!filename || filename[0] == '\0') {
            return SelectMouseCursorNative(win, cur);
        }

        // Registered with its file, so a window on a screen with other
        // scaling draws it again at the size that screen needs.
        const float scale = win ? win->GetDeviceScale() : 1.0f;
        if (!imageCursors.SetSource(cur, filename, hotspotX, hotspotY, scale)) {
            return false;
        }

        Window xWin = static_cast<Window>(win->GetNativeHandle());
        XDefineCursor(display, xWin, imageCursors.Get(cur, scale));
        XFlush(display);


        debugOutput << "UltraCanvas Linux: Custom cursor loaded from " << filename
                  << " (hotspot: " << hotspotX << "," << hotspotY << ")" << std::endl;
        return true;
    }
} // namespace UltraCanvas