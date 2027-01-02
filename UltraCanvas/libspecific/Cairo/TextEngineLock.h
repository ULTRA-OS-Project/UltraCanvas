// libspecific/Cairo/TextEngineLock.h
// One thread at a time in the text engine: Pango, and cairo's fonts under it.
// Author: UltraCanvas Framework
#pragma once

namespace UltraCanvas {

    // Held around everything that measures, draws or frees text - Pango
    // layouts, contexts and font maps, cairo's glyphs, librsvg drawing a
    // <text>. Each thread has Pango objects of its own, and that is not
    // enough: the font files under them belong to cairo, one set for the
    // process. Cairo keeps at most ten of them open, and to open the eleventh
    // it closes another one after reading, without its lock, that no thread
    // uses it (_cairo_ft_unscaled_font_lock_face, up to cairo 1.18.6 at
    // least); it also opens files on one FreeType library from several
    // threads at once. So a thumbnail worker that met a new font could close
    // the font the UI thread was measuring a label in: an access violation
    // inside FreeType, at any place that reads the font. Cairo offers nothing
    // to prevent it from outside but to keep the other threads out.
    //
    // Recursive: a thread that holds it may take it again. Short: one layout's
    // measuring or drawing, not a page's. The UI thread goes before the others
    // (ThisThreadGoesFirst), so workers that draw documents do not hold up the
    // windows. Take it before any other mutex the same code needs (a cache's,
    // a list's), never after.
    class TextEngineLock {
    public:
        TextEngineLock();
        ~TextEngineLock();
        TextEngineLock(const TextEngineLock&) = delete;
        TextEngineLock& operator=(const TextEngineLock&) = delete;

        // The calling thread is the next to get the lock whenever it waits for
        // it. An application calls this once, on its UI thread.
        static void ThisThreadGoesFirst();

        // Called where the calling thread's default Pango font map comes into
        // use. GLib frees that map when the thread ends, outside this lock,
        // and with it its fonts and their open files. A reference kept here
        // leaves the map to the next call, on any thread, which frees under
        // the lock the maps whose thread has ended.
        void KeepThreadFontMap();
    };

} // namespace UltraCanvas
