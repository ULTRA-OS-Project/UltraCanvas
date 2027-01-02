// libspecific/Cairo/TextEngineLock.cpp
// See TextEngineLock.h.
// Author: UltraCanvas Framework

#include "TextEngineLock.h"

#include <pango/pangocairo.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

namespace UltraCanvas {

    namespace {
        struct TextEngine {
            std::timed_mutex engine;
            // Held by the one thread that is next; `nextWaits` keeps the
            // others from taking the engine before it.
            std::mutex turn;
            std::atomic<bool> nextWaits{false};
            std::vector<PangoFontMap*> fontMaps;   // one reference each; under `engine`
        };

        // Measuring a label takes a microsecond, putting a thread to sleep and
        // waking it several: a thread looks again for this long before it sleeps.
        constexpr std::chrono::microseconds spinTime{50};
        // How long a thread may be passed by others before it is next.
        constexpr std::chrono::milliseconds patience{10};

        // Never destroyed: layouts in caches go with the process's last statics.
        TextEngine& Engine() {
            static TextEngine* const textEngine = new TextEngine;
            return *textEngine;
        }

        thread_local int heldByThisThread = 0;
        thread_local bool thisThreadGoesFirst = false;

        // Takes the engine if it comes free within spinTime.
        template <typename MayTake>
        bool TakeWithoutSleeping(std::timed_mutex& engine, MayTake mayTake) {
            const auto until = std::chrono::steady_clock::now() + spinTime;
            do {
                if (mayTake() && engine.try_lock()) return true;
                std::this_thread::yield();
            } while (std::chrono::steady_clock::now() < until);
            return false;
        }

        void Take(TextEngine& textEngine) {
            const auto nobodyIsNext = [&textEngine] { return !textEngine.nextWaits.load(); };
            if (nobodyIsNext() && textEngine.engine.try_lock()) return;
            if (!thisThreadGoesFirst &&
                (TakeWithoutSleeping(textEngine.engine, nobodyIsNext) || textEngine.engine.try_lock_for(patience))) {
                return;
            }
            std::lock_guard<std::mutex> myTurn(textEngine.turn);
            textEngine.nextWaits = true;
            if (!TakeWithoutSleeping(textEngine.engine, [] { return true; })) textEngine.engine.lock();
            textEngine.nextWaits = false;
        }
    }

    TextEngineLock::TextEngineLock() {
        if (heldByThisThread == 0) Take(Engine());
        ++heldByThisThread;
    }

    TextEngineLock::~TextEngineLock() {
        if (--heldByThisThread == 0) Engine().engine.unlock();
    }

    void TextEngineLock::ThisThreadGoesFirst() {
        thisThreadGoesFirst = true;
    }

    void TextEngineLock::KeepThreadFontMap() {
        std::vector<PangoFontMap*>& maps = Engine().fontMaps;
        PangoFontMap* const own = pango_cairo_font_map_get_default();
        if (own && std::find(maps.begin(), maps.end(), own) == maps.end()) {
            maps.push_back(PANGO_FONT_MAP(g_object_ref(own)));
        }
        // Only the reference taken above is left: the map's thread has ended
        // (or has another map now), and no context or layout uses it.
        std::vector<PangoFontMap*> unused;
        std::erase_if(maps, [&unused](PangoFontMap* map) {
            if (g_atomic_int_get(&G_OBJECT(map)->ref_count) != 1) return false;
            unused.push_back(map);
            return true;
        });
        for (PangoFontMap* map : unused) g_object_unref(map);
    }

} // namespace UltraCanvas
