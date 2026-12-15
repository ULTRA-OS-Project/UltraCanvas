// include/UltraCanvasScreenWindowStack.h
// The windows of a platform that has one screen-sized surface for all of
// them (a phone: Android's activity surface, iOS's root view), kept as a
// stack. Every window fills the surface, so exactly one can be seen: the
// topmost visible one "has the screen". It alone is presented, and it is
// the window input goes to. A window shown or raised goes to the top; one
// hidden or destroyed uncovers the one beneath.
//
// Before this the first window made was the one a backend sent every touch
// and key to, whatever was shown over it: a modal window on top was drawn
// and could not be used (UltraCanvas Demo's About window on Android).
//
// The platform's application owns one of these and its windows report to it
// (OS/Android/UltraCanvasAndroidApplication, OS/iOS/UltraCanvasiOSApplication).
// A template over the window type, which needs only IsWindowVisible(), so
// the order of windows is tested without a device
// (Tests/ScreenWindowStackTest.cpp). Not thread-safe: the UI thread's.
// Version: 1.0.0
// Last Modified: 2026-12-06
// Author: UltraCanvas Framework

#pragma once

#ifndef ULTRACANVAS_SCREEN_WINDOW_STACK_H
#define ULTRACANVAS_SCREEN_WINDOW_STACK_H

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

namespace UltraCanvas {

    template <class Window>
    class UltraCanvasScreenWindowStack {
    public:
        // Another window has the screen now (never nullptr): repaint it in
        // full and give it the focus. Not called while ForEach() runs; once
        // after it, if the screen's window is another by then.
        std::function<void(Window*)> onScreenChanged;

        // A window was created: on top of the rest, where it takes the
        // screen once it is shown.
        void Add(Window* window) {
            if (!window || Contains(window)) return;
            windows.push_back(window);
            Refresh();
        }

        // A window is being destroyed: the one beneath has the screen.
        void Remove(Window* window) {
            auto it = std::find(windows.begin(), windows.end(), window);
            if (it == windows.end()) return;
            windows.erase(it);
            if (screen == window) screen = nullptr;
            Refresh();
        }

        // To the top, the others keeping their order.
        void Raise(Window* window) {
            auto it = std::find(windows.begin(), windows.end(), window);
            if (it == windows.end()) return;
            std::rotate(it, it + 1, windows.end());
            Refresh();
        }

        // A window was shown or hidden: the topmost visible one may be
        // another now.
        void Refresh() {
            if (hold > 0) return;
            Window* top = TopVisible();
            if (top == screen) return;
            screen = top;
            if (top && onScreenChanged) onScreenChanged(top);
        }

        // The window that has the screen: the topmost visible one, nullptr
        // when none is visible.
        Window* TopVisible() const {
            for (auto it = windows.rbegin(); it != windows.rend(); ++it) {
                if ((*it)->IsWindowVisible()) return *it;
            }
            return nullptr;
        }

        bool HasScreen(const Window* window) const {
            return window && TopVisible() == window;
        }

        // The window input goes to: the one that has the screen; with none
        // visible, the topmost one `waits` is true for (hidden by the
        // platform while the surface or the application is away, and shown
        // again by it), else the last one made.
        template <class Waits>
        Window* InputWindow(Waits&& waits) const {
            if (Window* top = TopVisible()) return top;
            for (auto it = windows.rbegin(); it != windows.rend(); ++it) {
                if (waits(*it)) return *it;
            }
            return windows.empty() ? nullptr : windows.back();
        }

        // Every window, bottom first - for what reaches all of them: the
        // surface created, destroyed or resized, the application sent to the
        // background or back. Over a copy: a window shown again goes to the
        // top (so the ones shown keep their order), and a callback may
        // destroy one, which is then skipped.
        template <class Visit>
        void ForEach(Visit&& visit) {
            const std::vector<Window*> copy = windows;
            ++hold;
            for (Window* window : copy) {
                if (Contains(window)) visit(window);
            }
            --hold;
            Refresh();
        }

        bool Contains(const Window* window) const {
            return std::find(windows.begin(), windows.end(), window) != windows.end();
        }
        bool Empty() const { return windows.empty(); }
        // Bottom first.
        const std::vector<Window*>& Windows() const { return windows; }

    private:
        std::vector<Window*> windows;
        Window* screen = nullptr;   // the last one onScreenChanged was called for
        int hold = 0;               // ForEach() in progress
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_SCREEN_WINDOW_STACK_H
