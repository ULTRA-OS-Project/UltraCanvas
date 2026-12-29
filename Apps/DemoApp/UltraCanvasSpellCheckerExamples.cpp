// Apps/DemoApp/UltraCanvasSpellCheckerExamples.cpp
// Tools > Spell checker and auto-correction: the switches and the dictionary,
// a one-line field an example mistake is typed into key by key, so the word is
// seen being corrected, and a text area and a formatted text to try it in. All
// three are the framework's own elements with SetSpellCheckEnabled(true); the
// checking and the correcting is UltraCanvasSpellChecker's.
// Version: 1.1.0 - examples of how it chooses between two similar words: "fliter", "wierd"
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraCanvasDemo.h"
#include "UltraCanvasDemoPageKit.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasSpellCheckDialogs.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

namespace {

    constexpr unsigned int kKeyPressMilliseconds = 110;   // a person's typing speed, so every key is seen
    constexpr size_t kExampleCount = 7;
    constexpr size_t kReplacementExample = 6;             // the last one is the replacement list's

    struct Mistake {
        const char* typed;
        const char* meant;
        const char* similar = "";   // the word it could have become as well, named beside it
    };

    // What the page shows in a language. Not for Tr: the mistakes belong to the
    // dictionary that finds them, not to the language of the interface.
    struct SpellingSamples {
        const char* language;
        std::array<Mistake, kExampleCount> mistakes;   // in the order of MistakeNames
        const char* plainText;
        const char* markdown;
    };

    const std::array<SpellingSamples, 4>& AllSamples() {
        static const std::array<SpellingSamples, 4> samples = {{
            { "en",
              {{ { "teh", "the" }, { "fliter", "filter", "flitter" }, { "wierd", "weird", "wired" },
                 { "mor eintelligent", "more intelligent" }, { "t he", "the" },
                 { "ofthe", "of the" }, { "asap", "as soon as possible" } }},
              "Every element that holds text can chekc its spelling. Right-click a marked word, or press F7, "
              "and pick what was meant. The space in \"mor eintelligent\" is found as well.",
              "**Formatted text** is checked the same way, wherever a word is *importent* or not." },
            { "de",
              {{ { "udn", "und" }, { "Schritf", "Schrift", "Schritt" }, { "sciher", "sicher", "schier" },
                 { "di eneue", "die neue" }, { "u nd", "und" },
                 { "mitdem", "mit dem" }, { "mfg", "Mit freundlichen Grüßen" } }},
              "Jedes Element mit Text kann seine Rechtschreibung prüfne. Ein Rechtsklick auf ein markiertes "
              "Wort oder F7 zeigt, was gemeint war. Auch das Leerzeichen in „di eneue“ wird gefunden.",
              "**Formatierter Text** wird genauso geprüft, ob ein Wort nun *wichitg* ist oder nicht." },
            { "fr",
              {{ { "dnas", "dans" }, { "contart", "contrat", "contact" }, { "piont", "point", "pinot" },
                 { "bie nsûr", "bien sûr" }, { "da ns", "dans" },
                 { "avecle", "avec le" }, { "cad", "c'est-à-dire" } }},
              "Chaque élément de texte peut vérifier son orthographe. Un clic droit sur un mot soulinné, ou F7, "
              "montre ce qui était voulu. L'espace de « plu simportant » est trouvé aussi.",
              "**Le texte mis en forme** est vérifié de la même façon, qu'un mot soit *improtant* ou non." },
            { "es",
              {{ { "qeu", "que" }, { "camnio", "camino", "cambio" }, { "meido", "medio", "miedo" },
                 { "má simportante", "más importante" }, { "pa ra", "para" },
                 { "conel", "con el" }, { "pq", "porque" } }},
              "Cada elemento con texto puede revisar su ortografía. Un clic derecho en una palabra subryada, o F7, "
              "muestra lo que se quería escribir. También se encuentra el espacio de «má simportante».",
              "**El texto con formato** se revisa igual, sea una palabra *improtante* o no." },
        }};
        return samples;
    }

    // Of a dictionary, "de_AT" or "de-AT"; null where the page has none.
    const SpellingSamples* SamplesFor(const std::string& dictionary) {
        const std::string language = dictionary.substr(0, dictionary.find_first_of("_-"));
        for (const SpellingSamples& samples : AllSamples())
            if (language == samples.language) return &samples;
        return nullptr;
    }

    std::array<std::string, kExampleCount> MistakeNames(const SpellingSamples& samples) {
        return { Tr("Letters swapped"), TrF("The same letters, so not \"{0}\"", samples.mistakes[1].similar),
                 TrF("More common than \"{0}\"", samples.mistakes[2].similar), Tr("Space too early"),
                 Tr("Space inside a word"), Tr("Space missing"), Tr("Your own replacement list") };
    }

    std::vector<SpellLanguageInfo> Dictionaries() {
        std::vector<SpellLanguageInfo> usable;
        for (const SpellLanguageInfo& language : UltraCanvasSpellChecker::Instance().GetAvailableLanguages())
            if (language.isAvailable) usable.push_back(language);
        return usable;
    }

    // Kept while the demo runs: the page is built again on a theme switch. The
    // dictionary and the correcting are the checker's to remember.
    bool& ChecksSpelling() {
        static bool checks = true;
        return checks;
    }

    // Starts the checker for this program. False without a dictionary.
    bool PrepareSpellChecker() {
        UltraCanvasSpellChecker& checker = UltraCanvasSpellChecker::Instance();
        checker.SetStyle(SpellCheckStyle::FromTheme(UltraCanvasTheme::Current(), checker.GetStyle()));
        static bool prepared = false;
        if (prepared) return true;
        // The words and pairs added here stay in the demo, out of the lists the
        // user's other programs read.
        checker.SetUserDictionaryPath("");
        checker.SetReplacementListPath("");
        if (!checker.MakeReady() || Dictionaries().empty()) return false;
        prepared = true;

        checker.SetAutoCorrectEnabled(true);
        for (const SpellingSamples& samples : AllSamples())
            checker.SetReplacement(samples.mistakes[kReplacementExample].typed, samples.mistakes[kReplacementExample].meant);
        // The user's own language where the page has samples in it, else English.
        if (!SamplesFor(checker.GetLanguage())) {
            for (const SpellLanguageInfo& language : Dictionaries()) {
                if (!SamplesFor(language.code)) continue;
                checker.SetLanguage(language.code);
                if (SamplesFor(language.code) == &AllSamples().front()) break;
            }
        }
        return true;
    }

    // ===== TYPING BY ITSELF =====
    // The keys of `text` sent to the field one by one, as a keyboard does it.
    // Ends when the text is typed, the field is gone or the keyboard has moved
    // to another element.
    class SelfTyping : public std::enable_shared_from_this<SelfTyping> {
    public:
        void Start(const std::shared_ptr<UltraCanvasTextInput>& target, const std::string& typed) {
            Stop();
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app || !target) return;
            field = target;
            text = typed;
            next = 0;
            target->SetText("");
            target->SetFocus(true);
            timer = app->StartTimer(kKeyPressMilliseconds, true, [self = shared_from_this()](TimerId) { self->PressNextKey(); });
        }
        void Stop() {
            if (timer == InvalidTimerId) return;
            const TimerId running = timer;
            timer = InvalidTimerId;
            if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(running);
        }

    private:
        void PressNextKey() {
            const auto target = field.lock();
            if (!target || !target->IsFocused() || next >= text.size()) {
                Stop();
                return;
            }
            size_t end = next + 1;   // of the character: its UTF-8 bytes go together
            while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) ++end;

            UCEvent key;
            key.type = UCEventType::KeyDown;
            key.targetElement = target.get();
            key.virtualKey = text[next] == ' ' ? UCKeys::Space : UCKeys::Unknown;
            key.text = text.substr(next, end - next);
            next = end;
            target->OnEvent(key);
        }

        std::weak_ptr<UltraCanvasTextInput> field;
        std::string text;
        size_t next = 0;
        TimerId timer = InvalidTimerId;
    };

    // The elements whose content follows the dictionary. Owned by the page,
    // whose callbacks hold this: so no owning pointers here.
    struct SampleViews {
        std::weak_ptr<UltraCanvasTextInput> field;
        std::weak_ptr<UltraCanvasTextArea> plain;
        std::weak_ptr<UltraCanvasRichTextEdit> formatted;
        std::array<std::weak_ptr<UltraCanvasButton>, kExampleCount> examples;
        std::array<std::weak_ptr<UltraCanvasLabel>, kExampleCount> meant;
        std::array<std::weak_ptr<UltraCanvasLabel>, kExampleCount> names;
        std::weak_ptr<UltraCanvasContainer> exampleRows;
        std::weak_ptr<UltraCanvasLabel> noExamples;

        void Show(const SpellingSamples* samples) const {
            if (const auto e = field.lock()) e->SetText("");
            if (const auto e = plain.lock()) e->SetText(samples ? samples->plainText : "");
            if (const auto e = formatted.lock()) e->SetMarkdown(samples ? samples->markdown : "");
            if (const auto e = exampleRows.lock()) e->SetVisible(samples != nullptr);
            if (const auto e = noExamples.lock()) e->SetVisible(samples == nullptr);
            if (!samples) return;
            const auto mistakeNames = MistakeNames(*samples);
            for (size_t i = 0; i < kExampleCount; ++i) {
                if (const auto e = examples[i].lock()) e->SetText(samples->mistakes[i].typed);
                if (const auto e = meant[i].lock()) e->SetText(std::string("→  ") + samples->mistakes[i].meant);
                if (const auto e = names[i].lock()) e->SetText(mistakeNames[i]);
            }
        }
        void CheckSpelling(bool check) const {
            if (const auto e = field.lock()) e->SetSpellCheckEnabled(check);
            if (const auto e = plain.lock()) e->SetSpellCheckEnabled(check);
            if (const auto e = formatted.lock()) e->SetSpellCheckEnabled(check);
        }
    };

    // The switches, the dictionary and the replacement list.
    void AddSettings(const std::shared_ptr<UltraCanvasContainer>& page, const std::shared_ptr<SampleViews>& views) {
        UltraCanvasSpellChecker& checker = UltraCanvasSpellChecker::Instance();
        auto card = DemoKit::AddCard(page, "SpellCheckerSettings", Tr("Settings"));
        auto row = DemoKit::AddRow(card, "SpellCheckerSettingsRow", 16.0f);
        row->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);

        auto check = std::make_shared<UltraCanvasCheckbox>("SpellCheckerCheck", Tr("Check spelling"));
        check->SetChecked(ChecksSpelling());
        DemoKit::Add(row, check);
        auto correct = std::make_shared<UltraCanvasCheckbox>("SpellCheckerCorrect", Tr("Correct Spelling as You Type"));
        correct->SetChecked(checker.IsAutoCorrectEnabled());
        correct->SetDisabled(!ChecksSpelling());   // what is not checked is not corrected
        DemoKit::Add(row, correct);

        DemoKit::AddText(row, "SpellCheckerDictionaryLabel", Tr("Dictionary"));
        auto dictionary = std::make_shared<UltraCanvasDropdown>("SpellCheckerDictionary", 0, 0, 240, 26);
        int selected = -1;
        for (const SpellLanguageInfo& language : Dictionaries()) {
            if (language.code == checker.GetLanguage()) selected = static_cast<int>(dictionary->GetItemCount());
            dictionary->AddItem(language.nativeName, language.code);
        }
        dictionary->SetSelectedIndex(selected, false);
        DemoKit::AddFixed(row, dictionary);

        auto replacements = std::make_shared<UltraCanvasButton>("SpellCheckerReplacements", 0, 0, 0, 28, Tr("Replacement List..."));
        DemoKit::Add(row, replacements);
        DemoKit::AddCaption(card, "SpellCheckerSettingsNote",
                            Tr("Words and replacements you add here are forgotten when the demo closes."));

        check->onStateChanged = [views, box = std::weak_ptr<UltraCanvasCheckbox>(correct)](CheckedState, CheckedState now) {
            ChecksSpelling() = now == CheckedState::Checked;
            views->CheckSpelling(ChecksSpelling());
            if (const auto correcting = box.lock()) correcting->SetDisabled(!ChecksSpelling());
        };
        correct->onStateChanged = [](CheckedState, CheckedState now) {
            UltraCanvasSpellChecker::Instance().SetAutoCorrectEnabled(now == CheckedState::Checked);
        };
        dictionary->onSelectionChanged = [views](int, const DropdownItem& item) {
            UltraCanvasSpellChecker::Instance().SetLanguage(item.value);
            views->Show(SamplesFor(item.value));
        };
        replacements->SetOnClick([button = replacements.get()]() { ShowSpellReplacementsDialog(button->GetWindow()); });
    }

    // The field that types by itself, and the examples it types.
    void AddCorrectionExamples(const std::shared_ptr<UltraCanvasContainer>& page, const std::shared_ptr<SampleViews>& views) {
        auto card = DemoKit::AddCard(page, "SpellCheckerExamples", Tr("Corrected as you type"),
                Tr("Click an example: it is typed into the field key by key, and corrected at the space after it. "
                   "Or type a mistake of your own."));

        auto field = std::make_shared<UltraCanvasTextInput>("SpellCheckerField", 0, 0, 300, 32);
        field->SetFontSize(15.0f);
        DemoKit::AddStretched(card, field);
        views->field = field;

        auto typing = std::make_shared<SelfTyping>();
        auto rows = DemoKit::CreateColumn("SpellCheckerExampleRows");
        for (size_t i = 0; i < kExampleCount; ++i) {
            const std::string id = "SpellCheckerExample" + std::to_string(i);
            auto row = DemoKit::AddRow(rows, id + "Row", 12.0f);
            row->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
            auto example = std::make_shared<UltraCanvasButton>(id, 0, 0, 0, 28, "");
            DemoKit::SetMinWidth(example, 150);
            DemoKit::Add(row, example);
            auto meant = DemoKit::AddText(row, id + "Meant", "");
            DemoKit::SetMinWidth(meant, 190);
            views->names[i] = DemoKit::AddCaption(row, id + "Name", "");
            example->SetOnClick([typing, views, i]() {
                UltraCanvasSpellChecker& checker = UltraCanvasSpellChecker::Instance();
                const SpellingSamples* samples = SamplesFor(checker.GetLanguage());
                if (!samples) return;
                checker.ClearRejectedAutoCorrections();   // one taken back earlier is shown again
                typing->Start(views->field.lock(), std::string(samples->mistakes[i].typed) + " ");
            });
            views->examples[i] = example;
            views->meant[i] = meant;
        }
        DemoKit::Add(card, rows);
        views->exampleRows = rows;
        views->noExamples = DemoKit::AddText(card, "SpellCheckerNoExamples",
                Tr("There are no examples in this language: type your own."));
        DemoKit::AddCaption(card, "SpellCheckerHint",
                Tr("Undo takes a correction back. F7, or a right-click on a marked word, offers what was meant."));
    }

    // The two editors of longer texts.
    void AddEditors(const std::shared_ptr<UltraCanvasContainer>& page, const std::shared_ptr<SampleViews>& views) {
        const Color frame = DemoKit::Themed(Color(200, 200, 200, 255));
        auto cards = DemoKit::AddRow(page, "SpellCheckerEditors");

        auto plainCard = DemoKit::AddCard(cards, "SpellCheckerPlainCard", Tr("Plain text"));
        auto plain = std::make_shared<UltraCanvasTextArea>("SpellCheckerPlain", 0, 0, 300, 130);
        plain->SetBorders(1.0f, frame, 4.0f);
        plain->SetWordWrap(true);
        DemoKit::AddStretched(plainCard, plain);
        views->plain = plain;

        auto formattedCard = DemoKit::AddCard(cards, "SpellCheckerFormattedCard", Tr("Formatted text"));
        auto formatted = CreateRichTextEdit("SpellCheckerFormatted", 0, 0, 300, 130);
        formatted->SetBorders(1.0f, frame, 4.0f);
        DemoKit::AddStretched(formattedCard, formatted);
        views->formatted = formatted;
    }

} // namespace

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasDemoApplication::CreateSpellCheckerExamples() {
        auto page = DemoKit::CreatePage("SpellCheckerExamples", Tr("Spell checker and auto-correction"),
                Tr("Misspelled words are marked, and corrected as you type. A space in the wrong place is put right too."));

        if (PrepareSpellChecker()) {
            auto views = std::make_shared<SampleViews>();
            AddSettings(page, views);
            AddCorrectionExamples(page, views);
            AddEditors(page, views);
            views->Show(SamplesFor(UltraCanvasSpellChecker::Instance().GetLanguage()));
            views->CheckSpelling(ChecksSpelling());
        } else {
            auto card = DemoKit::AddCard(page, "SpellCheckerUnavailable", Tr("Spell Check Unavailable"));
            DemoKit::AddText(card, "SpellCheckerUnavailableText",
                Tr("No spell check dictionaries were found on this system.\n\n"
                   "Install a dictionary for your language (for example the "
                   "hunspell or myspell package for it) and try again."));
        }

        DemoKit::AddNotes(page, "SpellCheckerNotes", Tr("Implementation notes"), {
            Tr("SetSpellCheckEnabled(true) on a text field, a text area, a formatted text or a spreadsheet "
               "is all a program has to do."),
            Tr("UltraCanvasSpellChecker::Instance().SetAutoCorrectEnabled(true) switches the correcting on "
               "for the whole program; SetAutoCorrectEnabled(false) on an element leaves that one out."),
            Tr("Passwords, email addresses, web addresses and numbers are never checked."),
        });
        return page;
    }

} // namespace UltraCanvas
