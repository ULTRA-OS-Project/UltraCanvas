// Apps/DemoApp/UltraCanvasTranslationExamples.cpp
// Tools > Translation: a text translated on this computer while it is typed,
// with UltraAI's offline translator (its "marian" adapter: small models, no
// chat model, no server), and the languages it needs, each downloaded when its
// button is pressed and never before. Only in a build that has the adapter
// (ULTRACANVAS_DEMO_HAS_TRANSLATION); the entry shows its documentation else.
// Version: 1.1.0 - Japanese and Chinese
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraCanvasDemo.h"
#include "UltraCanvasDemoPageKit.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasTextArea.h"
#include "UltraAIMarianModels.h"
#include "UltraAIMarianTranslator.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace UltraCanvas {

namespace {

    // The figures of a download, not more often than an eye follows.
    constexpr std::chrono::milliseconds kProgressEvery(250);

    // Does one thing after another on a thread of its own. What is left when
    // it goes is dropped.
    class Worker {
    public:
        Worker() : thread([this]() { Run(); }) {}
        ~Worker() {
            {
                std::lock_guard<std::mutex> lock(mutex);
                stopping = true;
            }
            wake.notify_all();
            thread.join();
        }
        void Post(std::function<void()> job) {
            {
                std::lock_guard<std::mutex> lock(mutex);
                jobs.push_back(std::move(job));
            }
            wake.notify_one();
        }

    private:
        void Run() {
            std::unique_lock<std::mutex> lock(mutex);
            for (;;) {
                wake.wait(lock, [this]() { return stopping || !jobs.empty(); });
                if (stopping) return;
                const std::function<void()> job = std::move(jobs.front());
                jobs.pop_front();
                lock.unlock();
                job();
                lock.lock();
            }
        }

        std::mutex mutex;
        std::condition_variable wake;
        std::deque<std::function<void()>> jobs;
        bool stopping = false;
        std::thread thread;   // the last: it runs as soon as it is there
    };

} // namespace

    // ===== TRANSLATING AND DOWNLOADING =====
    // Kept by the demo application while it runs, so a download goes on when
    // another page is opened, and a page built again (a theme switch) shows
    // the same text. Both take their time, so each has a thread; everything
    // here is called on the UI thread, and every callback comes on it.
    class DemoTranslation : public std::enable_shared_from_this<DemoTranslation> {
    public:
        enum class Stage { Missing, Waiting, Downloading, Here };
        struct Language {
            Stage stage = Stage::Missing;
            double done = 0.0;      // Downloading: how far, 0 to 1
            std::string error;      // Missing: why the last try did not work
        };
        struct Translated {
            std::string text;       // "" with an error
            std::string error;
            int milliseconds = 0;
        };

        // What the page shows. `from` "": found out from the text.
        std::string text, from, to;

        std::function<void()> onLanguagesChanged;
        std::function<void(const Translated&)> onTranslated;

        ~DemoTranslation() {
            for (auto& [language, download] : downloads) *download.stop = true;
        }

        Language StateOf(const std::string& language) const {
            Language state;
            const auto download = downloads.find(language);
            if (download != downloads.end()) {
                state.stage = download->second.started ? Stage::Downloading : Stage::Waiting;
                state.done = download->second.done;
            } else if (UltraAI::HasMarianLanguage(folder, language)) {
                state.stage = Stage::Here;
            } else if (const auto error = errors.find(language); error != errors.end()) {
                state.error = error->second;
            }
            return state;
        }

        // One after another. What had come of one that was stopped is kept:
        // the next Download goes on from there.
        void Download(const std::string& language) {
            if (StateOf(language).stage != Stage::Missing) return;
            errors.erase(language);
            const std::shared_ptr<std::atomic<bool>> stop = downloads[language].stop;
            downloading.Post([this, language, stop]() {
                if (*stop) return;
                OnUI([language, stop](DemoTranslation& self) {
                    if (ActiveDownload* download = self.Find(language, stop)) download->started = true;
                });
                auto told = std::chrono::steady_clock::now();
                const UltraAI::Error error = UltraAI::InstallMarianLanguage(folder, language,
                        [&](uint64_t now, uint64_t total) {
                    const auto time = std::chrono::steady_clock::now();
                    if (total > 0 && time - told >= kProgressEvery) {
                        told = time;
                        const double done = static_cast<double>(now) / static_cast<double>(total);
                        OnUI([language, stop, done](DemoTranslation& self) {
                            if (ActiveDownload* download = self.Find(language, stop)) download->done = done;
                        });
                    }
                    return !stop->load();
                });
                OnUI([language, stop, error](DemoTranslation& self) {
                    if (!self.Find(language, stop)) return;
                    self.downloads.erase(language);
                    if (!error.IsOk() && error.code != UltraAI::ErrorCode::Cancelled) self.errors[language] = Reason(error);
                });
            });
            LanguagesChanged();
        }

        void StopDownload(const std::string& language) {
            const auto download = downloads.find(language);
            if (download == downloads.end()) return;
            *download->second.stop = true;
            downloads.erase(download);
            LanguagesChanged();
        }

        void Remove(const std::string& language) {
            errors.erase(language);
            // On this thread, so after a download has let go of its files.
            downloading.Post([this, language]() {
                const bool gone = UltraAI::RemoveMarianLanguage(folder, language);
                OnUI([language, gone](DemoTranslation& self) {
                    self.Rest();
                    if (!gone) self.errors[language] = Tr("its files could not be deleted");
                });
            });
        }

        // Answers with onTranslated, unless something newer was asked first:
        // typing asks at every key.
        void Translate(const std::string& source) {
            UltraAI::TranslateRequest request;
            request.texts = {text};
            request.sourceLanguage = source;
            request.targetLanguage = to;
            const unsigned long asked = ++latest;
            translating.Post([this, request, asked]() {
                if (asked != latest) return;
                const auto begun = std::chrono::steady_clock::now();
                if (!translator) {
                    UltraAI::TranslatorConfig config;
                    config.providerOptions["modelRoot"] = folder;
                    translator = UltraAI::CreateMarianTranslator(config);
                }
                UltraAI::TranslateResponse response;
                if (translator) response = translator->Translate(request);
                Translated translated;
                translated.milliseconds = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - begun).count());
                if (response.error.IsOk() && !response.results.empty()) translated.text = response.results.front().text;
                else translated.error = response.error.message;
                OnUI([asked, translated](DemoTranslation& self) {
                    if (asked == self.latest && self.onTranslated) self.onTranslated(translated);
                }, false);
            });
        }
        // What is on its way is not wanted any more.
        void Forget() { ++latest; }

        // Lets the models in memory go, up to 124 MB of them.
        void Rest() {
            translating.Post([this]() { translator.reset(); });
        }

    private:
        struct ActiveDownload {
            std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
            bool started = false;
            double done = 0.0;
        };

        // The download `stop` belongs to; null when it was stopped, whether or
        // not another of the same language has begun since.
        ActiveDownload* Find(const std::string& language, const std::shared_ptr<std::atomic<bool>>& stop) {
            const auto download = downloads.find(language);
            return download != downloads.end() && download->second.stop == stop ? &download->second : nullptr;
        }

        static std::string Reason(const UltraAI::Error& error) {
            const std::string host = error.providerCode.empty() ? UltraAI::MarianDownloadHost() : error.providerCode;
            if (error.code == UltraAI::ErrorCode::NetworkError) return TrF("{0} could not be reached", host);
            if (error.code == UltraAI::ErrorCode::RateLimited) return TrF("{0} asks to wait a few minutes", host);
            return error.message;
        }

        void LanguagesChanged() {
            if (onLanguagesChanged) onLanguagesChanged();
        }

        // From either thread: `work` on the UI thread, if this is still there.
        void OnUI(std::function<void(DemoTranslation&)> work, bool languagesChange = true) {
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app) return;
            app->PostToUIThread([weak = weak_from_this(), work = std::move(work), languagesChange]() {
                const auto self = weak.lock();
                if (!self) return;
                work(*self);
                if (languagesChange) self->LanguagesChanged();
            });
        }

        const std::string folder = UltraAI::MarianModelFolder();
        std::map<std::string, ActiveDownload> downloads;
        std::map<std::string, std::string> errors;
        std::atomic<unsigned long> latest{0};
        std::unique_ptr<UltraAI::ITranslator> translator;   // on the translating thread alone
        // The last to come and the first to go: they use what is above.
        Worker translating;
        Worker downloading;
    };

namespace {

    using Stage = DemoTranslation::Stage;

    struct Sample {
        const char* language;
        const char* text;
    };
    // Not for Tr: each is in the language it is an example of.
    constexpr std::array<Sample, 12> kSamples = {{
        { "de", "Kannst du auf dem Rückweg noch Milch und Brot mitbringen? Wir essen um halb acht." },
        { "en", "The meeting has been moved to Thursday. Please bring the signed papers with you." },
        { "es", "¿Dónde está la estación más cercana? El tren sale a las siete y media." },
        { "fr", "Le musée est fermé le lundi, mais le jardin reste ouvert toute la semaine." },
        { "pt", "Amanhã vamos visitar os meus avós, que moram numa pequena aldeia perto do mar." },
        { "ru", "Спасибо за помощь! Документы уже пришли, завтра я их подпишу." },
        { "ar", "وصلت الطلبية اليوم. هل يمكنك أن تفتح الباب للسائق؟" },
        { "it", "Il treno è in ritardo, arrivo alle otto meno un quarto. Mi aspettate?" },
        { "ja", "電車が遅れているので、8時15分に着きます。先に始めてください。" },
        { "ko", "내일 비가 온대요. 우산 꼭 챙기세요!" },
        { "pl", "Spotkajmy się w sobotę o wpół do ósmej przed kinem. Kupiłam już bilety." },
        { "zh-Hans", "明天可能会下雨，别忘了带伞。我们七点三刻在车站见。" },
    }};

    std::string NameOf(const std::string& language) { return UltraLocalisation::LanguageName(language); }

    // The languages there are, in the order of their names.
    std::vector<std::string> Languages() {
        std::vector<std::string> languages = UltraAI::MarianLanguages();
        std::sort(languages.begin(), languages.end(), [](const std::string& a, const std::string& b) {
            return UltraLocalisation::CompareText(NameOf(a), NameOf(b)) < 0;
        });
        return languages;
    }

    bool IsOffered(const std::string& language) {
        const std::vector<std::string> languages = UltraAI::MarianLanguages();
        return std::find(languages.begin(), languages.end(), language) != languages.end();
    }

    // Megabytes of 1000 * 1000 bytes, as ChatCube and the documentation say it.
    std::string SizeOf(const std::string& language) {
        std::string size = TrF("{0} MB", (UltraAI::MarianLanguageBytes(language) + 500000) / 1000000);
        if (const auto space = size.find(' '); space != std::string::npos)
            size.replace(space, 1, "\u00A0");   // the number and its unit stay on one line
        return size;
    }

    // The elements, and what happens between them. The callbacks of the
    // elements own this; so it owns none of them.
    class TranslationPage : public std::enable_shared_from_this<TranslationPage> {
    public:
        explicit TranslationPage(std::shared_ptr<DemoTranslation> kept) : session(std::move(kept)) {}
        ~TranslationPage() { session->Rest(); }

        std::shared_ptr<UltraCanvasUIElement> Build() {
            auto page = DemoKit::CreatePage("TranslationExamples", Tr("Translation"),
                    Tr("Texts translated on this computer: no server, no account, and no text leaves it."));
            AddChoice(page);
            AddTexts(page);
            AddLanguages(page);
            DemoKit::AddNotes(page, "TranslationNotes", Tr("Implementation notes"), {
                Tr("CreateMarianTranslator gives a translator that runs small models made for nothing but "
                   "translation. Translate takes a moment, so the page calls it on a thread of its own."),
                Tr("GuessMarianLanguage finds out which language a text is in, from its letters and words."),
                Tr("InstallMarianLanguage downloads a language, tells how far it is and can be stopped; the next "
                   "call goes on from there."),
            });

            const std::weak_ptr<TranslationPage> weak = weak_from_this();
            session->onLanguagesChanged = [weak]() {
                if (const auto self = weak.lock()) self->LanguagesChanged();
            };
            session->onTranslated = [weak](const DemoTranslation::Translated& translated) {
                if (const auto self = weak.lock()) self->ShowTranslation(translated);
            };
            ShowChoice();
            LanguagesChanged();
            return page;
        }

    private:
        struct LanguageRow {
            std::string language;
            std::weak_ptr<UltraCanvasLabel> state;
            std::weak_ptr<UltraCanvasButton> button;
        };

        // ===== THE PAGE'S PARTS =====

        std::shared_ptr<UltraCanvasDropdown> AddLanguageChoice(const std::shared_ptr<UltraCanvasContainer>& row,
                                                               const std::string& id, const std::string& label) {
            DemoKit::AddText(row, id + "Label", label);
            auto choice = std::make_shared<UltraCanvasDropdown>(id, 0, 0, 180, 28);
            DemoKit::AddFixed(row, choice);
            return choice;
        }

        void AddChoice(const std::shared_ptr<UltraCanvasContainer>& page) {
            const auto self = shared_from_this();
            auto card = DemoKit::AddCard(page, "TranslationChoice", Tr("Languages of the text"),
                    Tr("Type or paste a text below, or start with an example. It is translated while you type."));
            auto row = DemoKit::AddRow(card, "TranslationChoiceRow", 10.0f);
            row->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);

            auto from = AddLanguageChoice(row, "TranslationFrom", TrC("translation", "From"));
            from->AddItem(Tr("Detect language"), "");
            auto swap = std::make_shared<UltraCanvasButton>("TranslationSwap", 0, 0, 0, 28, TrC("translation", "Swap"));
            DemoKit::Add(row, swap);
            auto to = AddLanguageChoice(row, "TranslationTo", TrC("translation", "To"));
            for (const std::string& language : Languages()) {
                from->AddItem(NameOf(language), language);
                to->AddItem(NameOf(language), language);
            }
            fromChoice = from;
            toChoice = to;
            from->onSelectionChanged = [self](int, const DropdownItem& item) {
                self->session->from = item.value;
                self->Refresh();
            };
            to->onSelectionChanged = [self](int, const DropdownItem& item) {
                self->session->to = item.value;
                self->Refresh();
            };
            swap->SetOnClick([self]() { self->Swap(); });

            auto examples = DemoKit::AddRow(card, "TranslationExampleRow", 8.0f);
            examples->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
            DemoKit::AddText(examples, "TranslationExampleLabel", Tr("Examples"));
            for (const Sample& sample : kSamples) {
                auto button = std::make_shared<UltraCanvasButton>(std::string("TranslationExample_") + sample.language,
                                                                  0, 0, 0, 28, NameOf(sample.language));
                button->SetOnClick([self, &sample]() { self->UseSample(sample); });
                DemoKit::Add(examples, button);
            }
        }

        std::shared_ptr<UltraCanvasTextArea> AddEditor(const std::shared_ptr<UltraCanvasContainer>& card,
                                                       const std::string& id) {
            auto editor = std::make_shared<UltraCanvasTextArea>(id, 0, 0, 300, 130);
            editor->SetBorders(1.0f, DemoKit::Themed(Color(200, 200, 200, 255)), 4.0f);
            editor->SetWordWrap(true);
            DemoKit::AddStretched(card, editor);
            return editor;
        }

        void AddTexts(const std::shared_ptr<UltraCanvasContainer>& page) {
            const auto self = shared_from_this();
            auto cards = DemoKit::AddRow(page, "TranslationTexts");

            auto textCard = DemoKit::AddCard(cards, "TranslationTextCard", Tr("Text"));
            auto text = AddEditor(textCard, "TranslationText");
            text->SetText(session->text, false);
            text->SetOnTextChanged([self](const std::string& now) {
                self->session->text = now;
                self->Refresh();
            });
            original = text;

            auto resultCard = DemoKit::AddCard(cards, "TranslationResultCard", Tr("Translation"));
            auto result = AddEditor(resultCard, "TranslationResult");
            result->SetReadOnly(true);
            translation = result;
            status = DemoKit::AddCaption(resultCard, "TranslationStatus", "");

            // Where a language is missing: which, how large, and the button.
            auto offer = DemoKit::CreateRow("TranslationOffer", 10.0f, false);
            offer->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
            DemoKit::Add(resultCard, offer);
            offerRow = offer;
            auto words = DemoKit::AddText(offer, "TranslationOfferText", "");
            words->layoutItem.SetFlexShrink(1);   // two lines rather than out of the card
            offerText = words;
            auto button = std::make_shared<UltraCanvasButton>("TranslationOfferButton", 0, 0, 0, 28, Tr("Download"));
            button->SetOnClick([self]() { self->PressOffer(); });
            DemoKit::Add(offer, button);
            offerButton = button;

            DemoKit::AddCaption(page, "TranslationHint",
                    Tr("Good for understanding what a text says. A machine makes mistakes, most of all with slang, "
                       "so keep the original beside its translation."));
        }

        void AddLanguages(const std::shared_ptr<UltraCanvasContainer>& page) {
            const auto self = shared_from_this();
            auto card = DemoKit::AddCard(page, "TranslationLanguages", Tr("Languages on this computer"),
                    TrF("A language is downloaded once, when you press its button and never before. It comes from {0}.",
                        UltraAI::MarianDownloadHost()));
            for (const std::string& language : Languages()) {
                if (language == "en") continue;   // in each of the others
                const std::string id = "TranslationLanguage_" + language;
                auto row = DemoKit::AddRow(card, id, 12.0f);
                row->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
                DemoKit::SetMinWidth(DemoKit::AddText(row, id + "_Name", NameOf(language)), 110);
                auto button = std::make_shared<UltraCanvasButton>(id + "_Button", 0, 0, 0, 28, Tr("Download"));
                DemoKit::SetMinWidth(button, 110);
                button->SetOnClick([self, language]() { self->PressLanguage(language); });
                DemoKit::Add(row, button);
                auto state = DemoKit::AddText(row, id + "_State", "");
                rows.push_back({ language, state, button });
            }
            DemoKit::AddCaption(card, "TranslationLanguagesNote",
                    Tr("English comes with every language, and two others are translated through it. The languages are "
                       "Mozilla's, as in Firefox (MPL 2.0). Your ULTRA OS programs share them, so one removed here "
                       "is gone from ChatCube too."));
        }

        // ===== WHAT THE CONTROLS DO =====

        void UseSample(const Sample& sample) {
            session->text = sample.text;
            session->from.clear();
            if (session->to == sample.language) session->to = session->to == "en" ? "de" : "en";
            ShowChoice();
            Refresh();
        }

        // The translation becomes the text, and is translated back.
        void Swap() {
            if (source.empty() || !IsOffered(source) || source == session->to) return;
            session->from = std::exchange(session->to, source);
            const auto result = translation.lock();
            if (result && !result->GetText().empty()) session->text = result->GetText();
            ShowChoice();
            Refresh();
        }

        void PressLanguage(const std::string& language) {
            switch (session->StateOf(language).stage) {
                case Stage::Here:        session->Remove(language); break;
                case Stage::Waiting:
                case Stage::Downloading: session->StopDownload(language); break;
                case Stage::Missing:     session->Download(language); break;
            }
        }

        void PressOffer() {
            const bool coming = IsComing();
            const std::vector<std::string> languages = missing;   // it changes meanwhile
            for (const std::string& language : languages) {
                if (coming) session->StopDownload(language);
                else session->Download(language);
            }
        }

        // ===== SHOWING =====

        // The text and the two languages, as the session has them.
        void ShowChoice() {
            const auto select = [](const std::weak_ptr<UltraCanvasDropdown>& weak, const std::string& language, int first) {
                const auto choice = weak.lock();
                if (!choice) return;
                const std::vector<std::string> languages = Languages();
                const auto at = std::find(languages.begin(), languages.end(), language);
                choice->SetSelectedIndex(at == languages.end() ? 0 : first + static_cast<int>(at - languages.begin()), false);
            };
            select(fromChoice, session->from, 1);   // behind "Detect language"
            select(toChoice, session->to, 0);
            if (const auto text = original.lock()) text->SetText(session->text, false);
        }

        // Translates the text as it is now, or says what is in the way.
        void Refresh() {
            missing.clear();
            source = session->from;
            std::string obstacle;
            const bool hasWords = UltraAI::HasWordsToTranslate(session->text);
            if (hasWords && source.empty()) source = UltraAI::GuessMarianLanguage(session->text);
            if (!hasWords) {
                // Nothing to translate, and nothing to say about it.
            } else if (source.empty()) {
                obstacle = Tr("It is not clear yet which language this is. Go on typing, or choose it above.");
            } else if (!IsOffered(source)) {
                obstacle = TrF("This looks like {0}, which cannot be translated here.", UltraLocalisation::NativeName(source));
            } else if (source == session->to) {
                obstacle = Tr("The text is in this language already. Choose another one to translate into.");
            } else {
                for (const std::string& language : {source, session->to}) {
                    const DemoTranslation::Language state = session->StateOf(language);
                    if (state.stage == Stage::Here) continue;
                    missing.push_back(language);
                    if (!state.error.empty())
                        obstacle = TrF("{0} could not be downloaded: {1}.", NameOf(language), state.error);
                }
                if (missing.empty()) {
                    ShowOffer();
                    // Also called when a language has come or gone, which is
                    // no news to a text that is translated already.
                    std::vector<std::string> request = { session->text, source, session->to };
                    if (request == asked) return;
                    asked = std::move(request);
                    session->Translate(source);
                    return;
                }
            }
            asked.clear();
            session->Forget();
            if (const auto e = translation.lock()) e->SetText("", false);
            ShowStatus(obstacle);
            ShowOffer();
        }

        void ShowTranslation(const DemoTranslation::Translated& translated) {
            if (const auto e = translation.lock()) e->SetText(translated.text, false);
            if (!translated.error.empty()) {
                ShowStatus(TrF("The text could not be translated: {0}", translated.error));
                return;
            }
            // "German → English → Russian, 64 ms": every model goes to or from English.
            std::string way = NameOf(source) + " → ";
            if (source != "en" && session->to != "en") way += NameOf("en") + " → ";
            ShowStatus(way + NameOf(session->to) + ", " +
                       UltraLocalisation::FormatInteger(translated.milliseconds) + " ms");
        }

        void ShowStatus(const std::string& words) {
            const auto label = status.lock();
            if (!label) return;
            label->SetText(words);
            label->SetVisible(!words.empty());
        }

        bool IsComing() const {
            return std::all_of(missing.begin(), missing.end(), [this](const std::string& language) {
                const Stage stage = session->StateOf(language).stage;
                return stage == Stage::Waiting || stage == Stage::Downloading;
            });
        }

        void ShowOffer() {
            const auto row = offerRow.lock();
            const auto text = offerText.lock();
            const auto button = offerButton.lock();
            if (!row || !text || !button) return;
            row->SetVisible(!missing.empty());
            if (missing.empty()) return;

            const bool coming = IsComing();
            std::string words;
            for (const std::string& language : missing) {
                const DemoTranslation::Language state = session->StateOf(language);
                if (coming) {
                    if (state.stage != Stage::Downloading && missing.size() > 1) continue;
                    words = TrF("Downloading a language: {0}, {1}", NameOf(language),
                                UltraLocalisation::FormatPercent(state.done, 0));
                } else if (state.stage == Stage::Missing) {
                    words += (words.empty() ? "" : ", ") + NameOf(language) + " (" + SizeOf(language) + ")";
                }
            }
            text->SetText(coming ? words : TrF("Not on this computer yet: {0}", words));
            button->SetText(coming ? Tr("Cancel") : Tr("Download"));
        }

        void LanguagesChanged() {
            for (const LanguageRow& row : rows) {
                const auto state = row.state.lock();
                const auto button = row.button.lock();
                if (!state || !button) continue;
                const DemoTranslation::Language now = session->StateOf(row.language);
                const std::string size = SizeOf(row.language);
                switch (now.stage) {
                    case Stage::Here:
                        state->SetText(TrF("On this computer, {0}", size));
                        button->SetText(Tr("Remove"));
                        break;
                    case Stage::Waiting:
                        state->SetText(Tr("Waiting for the other download"));
                        button->SetText(Tr("Cancel"));
                        break;
                    case Stage::Downloading:
                        state->SetText(TrF("Downloading: {0} of {1}", UltraLocalisation::FormatPercent(now.done, 0), size));
                        button->SetText(Tr("Cancel"));
                        break;
                    case Stage::Missing:
                        state->SetText(now.error.empty() ? size : TrF("{0} - the last try failed: {1}", size, now.error));
                        button->SetText(Tr("Download"));
                        break;
                }
            }
            Refresh();
        }

        std::shared_ptr<DemoTranslation> session;
        std::string source;                   // of the text now: chosen, or found out
        std::vector<std::string> missing;     // the languages its translation needs and that are not here
        std::vector<std::string> asked;       // the text and the two languages last translated

        std::weak_ptr<UltraCanvasDropdown> fromChoice, toChoice;
        std::weak_ptr<UltraCanvasTextArea> original, translation;
        std::weak_ptr<UltraCanvasLabel> status, offerText;
        std::weak_ptr<UltraCanvasContainer> offerRow;
        std::weak_ptr<UltraCanvasButton> offerButton;
        std::vector<LanguageRow> rows;
    };

    // Into the user's own language where there are models for it, from another.
    std::shared_ptr<DemoTranslation> CreateSession() {
        auto session = std::make_shared<DemoTranslation>();
        session->to = UltraAI::MarianLanguageOf(UltraLocalisation::CurrentLanguage());
        if (!IsOffered(session->to)) session->to = "en";
        session->text = kSamples[session->to == "de" ? 1 : 0].text;
        return session;
    }

} // namespace

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasDemoApplication::CreateTranslationExamples() {
        if (!translation) translation = CreateSession();
        return std::make_shared<TranslationPage>(translation)->Build();
    }

} // namespace UltraCanvas
