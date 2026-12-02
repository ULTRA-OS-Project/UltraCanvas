// Apps/DemoApp/UltraCanvasPresentationExamples.cpp
// Presentations: one deck in the three formats UltraCanvas reads -
// PowerPoint (.pptx), PowerPoint 97-2003 (.ppt) and OpenDocument (.odp) -
// opened by UltraCanvasFileLoader::LoadPresentation into the deck model
// (UltraCanvasPresentationPptx.h), shown and edited in UltraCanvasSlideEdit
// (the slide strip and the slide, or the slide sorter), played by
// UltraCanvasSlideShowPlayer in the page or full screen (StartSlideShow, with
// the presenter view on a second monitor), and saved through
// SavePresentation as .pptx or .odp. The samples are media/docs/
// presentation.pptx / .ppt / .odp: one deck, each file read by its own reader.
// A shape's text is not edited here: that is the host's in-place editor
// (UltraOffice's presentation tab).
// Version: 1.0.1 - the note: the .ppt's chart is drawn; its damaged shapes said as they are
// Version: 1.0.0
// Author: UltraCanvas Framework

#include "UltraCanvasDemo.h"
#include "UltraCanvasDemoPageKit.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasConfig.h"          // GetResourcesDir
#include "UltraCanvasContainer.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasPresentationPptx.h"
#include "UltraCanvasSlideEdit.h"
#include "UltraCanvasSlideShowPlayer.h"
#include "UltraCanvasUtils.h"           // NormalizePath

#include <memory>
#include <string>

namespace UltraCanvas {

    namespace {

        // What the page's buttons share. The elements are also owned by the
        // page, so the callbacks holding this hold no cycle.
        struct PresentationPage {
            std::shared_ptr<UltraCanvasSlideEdit> edit;
            std::shared_ptr<UltraCanvasSlideShowPlayer> player;
            std::shared_ptr<UltraCanvasLabel> status;
            std::shared_ptr<UltraCanvasButton> sorterButton;
            std::shared_ptr<SlideShowWindows> show;     // the full-screen show while it plays
            std::string fileName;                       // what was opened, for Save As

            void SetStatus(const std::string& text) {
                status->SetText(text);
                status->RequestRedraw();
            }

            // Reads a deck of any of the three kinds - the reader is chosen
            // by the file's content - with its pictures, for drawing.
            bool Load(const std::string& path) {
                auto deck = std::make_shared<PptxPresentation>();
                std::string error;
                if (!UltraCanvasFileLoader::LoadPresentation(path, *deck, error, std::string(), true)) {
                    SetStatus(TrF("Could not open presentation: {0}", error));
                    return false;
                }
                StopPlayingHere();
                edit->SetDeck(deck);            // from its first slide, the strip at the top
                edit->RequestRedraw();
                fileName = PathToUtf8(PathFromUtf8(path).filename());
                SetStatus(TrF("Loaded: {0} ({1})", fileName,
                              TrN("{n} slide", "{n} slides", static_cast<long long>(deck->slides.size()))));
                return true;
            }

            // The show in the page, where the editor was; Escape (or on from
            // the end screen) brings the editor back.
            void PlayHere() {
                const auto& deck = edit->Editor().GetDeck();
                if (!deck || deck->slides.empty()) return;
                player->SetDeck(deck);
                edit->SetVisible(false);
                player->SetVisible(true);
                player->Start(edit->Editor().GetCurrentSlide());
                player->SetFocus(true);
                SetStatus(Tr("Playing: click or Space for the next slide, Escape to stop."));
            }

            void StopPlayingHere() {
                if (!player->IsVisible()) return;
                if (player->IsPlaying()) player->Stop();
                player->SetVisible(false);
                edit->SetVisible(true);
                edit->SetFocus(true);
            }
        };

        std::shared_ptr<UltraCanvasButton> AddButton(const std::shared_ptr<UltraCanvasContainer>& row,
                                                     const std::string& id, const std::string& text) {
            auto button = std::make_shared<UltraCanvasButton>(id, text);
            CSSLayout::BoxConstraints limits;
            limits.minHeight = CSSLayout::Dimension::Px(30);
            button->boxConstraints = limits;
            DemoKit::Add(row, button);
            return button;
        }

    } // namespace

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasDemoApplication::CreatePresentationExamples() {
        auto page = DemoKit::CreatePage("PresentationExamples", Tr("Presentations (.pptx, .ppt, .odp)"),
                Tr("PowerPoint and OpenDocument decks read by UltraCanvasFileLoader::LoadPresentation, "
                "edited in UltraCanvasSlideEdit, played by UltraCanvasSlideShowPlayer and saved as "
                ".pptx or .odp"));
        // The editor scrolls and zooms itself: the page is the area's height.
        page->SetFillsArea(true);

        auto card = DemoKit::CreateCard("presentationCard");
        card->SetPadding(4);
        DemoKit::Add(page, card, 1);

        auto state = std::make_shared<PresentationPage>();

        // ===== TOOLBAR =====
        auto toolbar = DemoKit::AddRow(card, "presentationToolbar");
        toolbar->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
        toolbar->SetPadding(6);
        auto samplePptx = AddButton(toolbar, "presentationSamplePptx", Tr("Sample .pptx"));
        auto samplePpt = AddButton(toolbar, "presentationSamplePpt", Tr("Sample .ppt"));
        auto sampleOdp = AddButton(toolbar, "presentationSampleOdp", Tr("Sample .odp"));
        auto openButton = AddButton(toolbar, "presentationOpen", Tr("Open Presentation..."));
        auto saveButton = AddButton(toolbar, "presentationSaveAs", Tr("Save As..."));
        state->sorterButton = AddButton(toolbar, "presentationSorter", Tr("Slide Sorter"));
        auto playButton = AddButton(toolbar, "presentationPlay", Tr("Play Here"));
        // A full-screen window of its own (and the presenter view on a
        // second monitor): not in the browser or on Android, where the
        // application is one window.
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
        auto fullScreenButton = AddButton(toolbar, "presentationFullScreen", Tr("Play Full Screen"));
#endif

        state->status = DemoKit::CreateText("presentationStatus", "");
        state->status->SetTextColor(DemoKit::Themed(Color(90, 90, 90, 255)));
        DemoKit::Add(card, state->status);

        // ===== THE DECK =====
        // The slide strip and the slide: click a slide to show it, drag it to
        // move it; select a shape to move, resize or turn it; Ctrl+Z undoes.
        state->edit = CreateSlideEdit("presentationEdit", 0, 0, 0, 0);
        state->edit->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
        DemoKit::Add(card, state->edit, 1);

        // The show in the page, in the editor's place while it plays.
        state->player = CreateSlideShowPlayer("presentationPlayer", 0, 0, 0, 0);
        state->player->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
        state->player->SetVisible(false);
        DemoKit::Add(card, state->player, 1);

        DemoKit::AddCaption(card, "presentationNotes",
                Tr("The three samples are one deck saved as .pptx, .ppt and .odp, each read by its own "
                "reader. The .ppt keeps its chart as a Windows metafile picture. LibreOffice, which wrote "
                "it, damaged the formulas of the last slide's rounded rectangle, arrow and hexagon (it "
                "cannot draw them back itself): the corners come out too round, the arrow and the hexagon "
                "as rectangles. Shape text is edited in UltraOffice's presentation tab; here slides and "
                "shapes are moved, resized, turned, reordered and saved."));

        // ===== SAMPLES =====
        const std::string samples = NormalizePath(GetResourcesDir() + "media/docs/");
        // The timers below may fire after the page is gone: they hold it weakly.
        std::weak_ptr<PresentationPage> weak = state;
        auto loadSample = [state, samples](const char* name) {
            const std::string path = samples + name;
            if (!state->Load(path)) state->SetStatus(TrF("No sample presentation found. Expected: {0}", path));
        };
        samplePptx->onClick = [loadSample]() { loadSample("presentation.pptx"); };
        samplePpt->onClick = [loadSample]() { loadSample("presentation.ppt"); };
        sampleOdp->onClick = [loadSample]() { loadSample("presentation.odp"); };
        loadSample("presentation.pptx");

        // ===== OPEN / SAVE AS =====
        openButton->onClick = [state]() {
            FileDialogOptions opts;
            opts.SetTitle(Tr("Open Presentation"));
            UltraCanvasFileLoader::AddPresentationLoadTypes(opts);
            opts.AddFilter(Tr("All files"), "*");
            UltraCanvasFileLoader::OpenFileDialog(opts, [state](DialogResult result, const std::string& path) {
                if (result != DialogResult::OK || path.empty()) {
                    state->SetStatus(Tr("Open cancelled."));
                    return;
                }
                state->Load(path);
            });
        };

        saveButton->onClick = [state]() {
            const auto& deck = state->edit->Editor().GetDeck();
            if (!deck) return;
            FileDialogOptions opts;
            opts.SetTitle(Tr("Save Presentation As"));
            const std::string stem = state->fileName.empty()
                ? std::string("presentation") : PathToUtf8(PathFromUtf8(state->fileName).stem());
            opts.defaultFileName = stem + ".pptx";
            UltraCanvasFileLoader::AddPresentationSaveTypes(opts);
            UltraCanvasFileLoader::SaveFileDialog(opts, [state, deck](DialogResult result, const std::string& path) {
                if (result != DialogResult::OK || path.empty()) {
                    state->SetStatus(Tr("Save cancelled."));
                    return;
                }
                std::string error;
                if (UltraCanvasFileLoader::SavePresentation(*deck, path, error))
                    state->SetStatus(TrF("Saved: {0}", PathToUtf8(PathFromUtf8(path).filename())));
                else
                    state->SetStatus(TrF("Could not save presentation: {0}", error));
            });
        };

        // ===== VIEW =====
        state->sorterButton->onClick = [state]() {
            const bool sorter = state->edit->GetView() != SlideEditView::Sorter;
            state->edit->SetView(sorter ? SlideEditView::Sorter : SlideEditView::Normal);
            state->sorterButton->SetText(sorter ? Tr("Normal View") : Tr("Slide Sorter"));
            state->edit->RequestRedraw();
        };
        // A double-click in the sorter opens that slide in the normal view.
        state->edit->onModeChange = [state]() {
            state->sorterButton->SetText(state->edit->GetView() == SlideEditView::Sorter
                                         ? Tr("Normal View") : Tr("Slide Sorter"));
        };

        // ===== THE SHOW =====
        playButton->onClick = [state]() { state->PlayHere(); };
        // The player ends the show from inside its own event: the editor
        // comes back once that event is over.
        state->player->onShowEnd = [weak]() {
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app) return;
            app->StartTimer(1, false, [weak](TimerId) {
                if (auto page = weak.lock()) {
                    page->StopPlayingHere();
                    page->SetStatus(Tr("The show ended."));
                }
            });
        };

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
        fullScreenButton->onClick = [state, weak]() {
            const auto& deck = state->edit->Editor().GetDeck();
            if (state->show || !deck || deck->slides.empty()) return;
            state->show = StartSlideShow(deck, state->edit->Editor().GetCurrentSlide());
            if (!state->show) {
                state->SetStatus(Tr("The slide show window could not be opened."));
                return;
            }
            SlideShowWindows* windows = state->show.get();
            state->show->onEnd = [weak, windows]() {
                // Let go of the windows once the event that ended the show is over.
                if (auto* app = UltraCanvasApplication::GetInstance())
                    app->StartTimer(1, false, [weak, windows](TimerId) {
                        auto page = weak.lock();
                        if (!page) return;
                        if (page->show.get() == windows) page->show.reset();
                        page->edit->SetFocus(true);
                    });
            };
        };
#endif

        return page;
    }

} // namespace UltraCanvas
