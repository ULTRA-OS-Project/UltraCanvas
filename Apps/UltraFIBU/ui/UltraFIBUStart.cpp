// Apps/UltraFIBU/ui/UltraFIBUStart.cpp
// The start window. See the header for why it asks so little.
//
// Version: 0.4.1 - the window takes the page's height again when it changes (a larger text size while it
//                  is open, a message of more lines); the reason under the form has the room it needs
// Version: 0.4.0 - the title and the hint in a column at the left; the files opened last as tiles, the name
//                  under each (its folder's under it where two have the same name); the title "UltraFIBU"
// Version: 0.3.2 - the form's rows laid out by the page (AddField, AddNote, AddButton)
// Version: 0.3.1 - SeiteBauen builds the page without a window
// Version: 0.3.0 - on the framework's UltraCanvasStartPage
// Version: 0.2.0 - the bookkeepings opened last, offered first
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraFIBUStart.h"

#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasModalDialog.h"   // FileFilter

#include "UltraFIBUStore.h"   // DateiExistiert
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8

#include "UltraCanvasConfig.h"   // GetResourcesDir: UltraFIBU's sign on a file's tile
#include "UltraCanvasUtils.h"    // NormalizePath

#include <algorithm>
#include <filesystem>

// ULTRAFIBU_VERSION comes from the build alone: CMake reads the first line of
// Docs/UltraFIBU/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) and passes it as a
// compile definition. No fallback, so a build that lost it fails instead of
// showing a wrong number in the window title.
#ifndef ULTRAFIBU_VERSION
#error "ULTRAFIBU_VERSION is not defined: build through CMake, which reads it from Docs/UltraFIBU/CHANGELOG.md"
#endif

using namespace UltraCanvas;

namespace UltraFIBU {

namespace {

// The title and the hint in a column at the left, the files opened last as
// tiles beside them (five to a row) and the setup form under them.
constexpr int   kBreite = 980;
constexpr int   kSeite  = 220;   // the title's column: room for five tiles a folder name fits under
constexpr int   kZuletzt = 5;
// Tall enough that the calendar under the date field opens downward and
// leaves the rest of the form visible.
constexpr int   kHoehe  = 640;
constexpr int   kZeile  = 28;    // a date picker's and a dropdown's own height
constexpr int   kLabelB = 210;   // the captions' width: "Geschäftsjahr beginnt am" fits

std::vector<FileFilter> BuchhaltungsFilter() {
    // The type spelled out: FileFilter also takes a single pattern string, and
    // a braced {"db"} matches both constructors.
    return { FileFilter("UltraFIBU-Buchhaltung", std::vector<std::string>{ "db" }),
             FileFilter("Alle Dateien", "*") };
}

// The name under a file's tile: the file's name without ".db", and its
// folder's on a second line where another file in the list has the same
// name - "buch", then "Kunden 2026".
std::string KachelName(const std::string& pfad, const std::vector<std::string>& alle) {
    const std::filesystem::path p = PathFromUtf8(pfad);
    const std::string name = PathToUtf8(p.stem());
    int gleich = 0;
    for (const std::string& andere : alle)
        if (PathToUtf8(PathFromUtf8(andere).stem()) == name) ++gleich;
    if (gleich <= 1) return name;
    const std::string ordner = PathToUtf8(p.parent_path().filename());
    return ordner.empty() ? name : name + "\n" + ordner;
}

} // namespace

std::shared_ptr<UltraCanvasWindow> StartFenster::Bauen(const std::string& hinweis,
                                                       const std::string& vorschlag,
                                                       const std::vector<std::string>& zuletzt) {
    SeiteBauen(hinweis, vorschlag, zuletzt);

    WindowConfig config;
    config.title  = "UltraFIBU " ULTRAFIBU_VERSION;
    config.width  = seite_->Width();
    // At least kHoehe: the calendar under the date field opens downward and
    // needs the room under the form.
    config.height = std::max(seite_->PreferredHeight(), kHoehe);
    fenster_ = CreateWindow(config);
    fenster_->AddChild(seite_);
    // A larger text size while the window is open, a message of more lines:
    // the page says its height changed, and the window takes it.
    seite_->onHeightChanged = [this]() {
        if (fenster_ && seite_) fenster_->SetWindowSize(seite_->Width(), std::max(seite_->PreferredHeight(), kHoehe));
    };
    return fenster_;
}

std::shared_ptr<UltraCanvasStartPage> StartFenster::SeiteBauen(const std::string& hinweis,
                                                               const std::string& vorschlag,
                                                               const std::vector<std::string>& zuletzt) {
    vorschlag_ = vorschlag;

    // The framework's start page, with UltraFIBU's words: the title, why
    // this window, the files opened last, the open button, then the setup
    // form in a section of its own.
    seite_ = std::make_shared<UltraCanvasStartPage>("start", kBreite, kSeite);
    // The program's name alone fits the title's column; the hint says what
    // it is for.
    seite_->SetTitle("UltraFIBU");
    seite_->SetHint(hinweis);
    // The files opened last as tiles: UltraFIBU's sign (a bookkeeping has no
    // picture of its own), the name under it, the whole path as the tooltip.
    StartPageRecentTiles kacheln;
    kacheln.shown = kZuletzt;
    kacheln.perRow = kZuletzt;
    kacheln.iconFor = [](const std::string&) { return NormalizePath(GetResourcesDir() + "media/appicon/UltraFIBU.svg"); };
    kacheln.nameFor = [zuletzt](const std::string& pfad) { return KachelName(pfad, zuletzt); };
    seite_->SetRecentTiles("Zuletzt geöffnet", zuletzt, [this](const std::string& pfad) {
        if (DateiExistiert(pfad) && EnthaeltBuchhaltung(pfad)) {
            Uebergeben(pfad);
            return;
        }
        // Gone since, or emptied: said here, and dropped from the list.
        Melden("\"" + pfad + "\" gibt es nicht mehr, oder es ist keine Buchhaltung mehr darin.", true);
        if (onDateiVergessen) onDateiVergessen(pfad);
    }, kacheln);
    seite_->AddAction("Bestehende Buchhaltung öffnen ...", [this]() { Oeffnen(); });

    // ---- set up a new one: the page lays the rows out ----
    seite_->AddSection("Neue Buchhaltung anlegen");
    firma_ = CreateTextInput("startFirma", 0, 0, 0, 0);
    firma_->SetPlaceholder("Name, wie er auf Rechnungen steht");
    firma_->onTextChanged = [this](const std::string&) { Pruefen(); };
    seite_->AddField("Firma", firma_, kLabelB);

    beginn_ = CreateDatePicker("startBeginn", 0, 0, 160, kZeile);
    beginn_->SetDateFormat("dd.MM.yyyy");
    beginn_->SetPlaceholder("TT.MM.JJJJ");
    beginn_->SetFirstDayOfWeek(1);   // the German week begins on Monday
    // Only firsts of a month are selectable: that is the rule, shown where the
    // choice is made instead of reported after it.
    beginn_->SetDateEnabledPredicate([](const UCDate& d) { return d.day == 1; });
    // Deliberately empty. A plausible date filled in here is the one a user
    // clicks past - and a wrong start of the fiscal year puts every period in
    // the wrong place, which cannot be put right once documents are booked.
    // The form says the date is missing until one is chosen.
    beginn_->onDateChanged = [this](const UCDate&) { Pruefen(); };
    seite_->AddField("Geschäftsjahr beginnt am", beginn_, kLabelB);

    skr_ = CreateDropdown("startSkr", 0, 0, 260, kZeile);
    skr_->AddItem("SKR03 - Prozessgliederung", "SKR03");
    skr_->AddItem("SKR04 - Abschlussgliederung", "SKR04");
    skr_->SetSelectedIndex(0, false);
    skr_->onSelectionChanged = [this](int, const DropdownItem&) { Pruefen(); };
    seite_->AddField("Kontenrahmen", skr_, kLabelB);

    seite_->AddNote("Anschrift, Steuernummer und Bankverbindung lassen sich später ergänzen - "
                    "sie werden erst für die erste gedruckte Rechnung gebraucht.", 52);   // three lines
    // The reason the button is greyed, next to it - never a greyed button with
    // no explanation.
    grund_ = seite_->AddNote("", 22);
    anlegenKnopf_ = seite_->AddButton("Anlegen und speichern unter ...", [this]() { Anlegen(); }, 300);
    seite_->AddStatusLine();

    Pruefen();
    return seite_;
}

void StartFenster::Schliessen() {
    if (fenster_) fenster_->PerformClose();
}

EinrichtungsDaten StartFenster::Daten() const {
    EinrichtungsDaten daten;
    if (firma_) daten.firma = firma_->GetText();
    if (beginn_) {
        const UCDate d = beginn_->GetSelectedDate();
        if (d.IsValid()) daten.gjBeginn = Date(d.year, d.month, d.day);
    }
    if (skr_) {
        const DropdownItem* gewaehlt = skr_->GetSelectedItem();
        if (gewaehlt != nullptr) daten.skr = gewaehlt->value;
    }
    return daten;
}

std::string StartFenster::Grund() const {
    // The same check the setup runs, so the form can never allow what the
    // engine then refuses - and never refuse what it would allow.
    return PruefeEinrichtung(Daten());
}

void StartFenster::Pruefen() {
    if (!anlegenKnopf_ || !grund_) return;
    const std::string grund = Grund();
    anlegenKnopf_->SetDisabled(!grund.empty());
    grund_->SetText(grund);
    // The reason may be of more lines than the last one: the page fits it.
    if (seite_) seite_->Refit();
}

void StartFenster::Melden(const std::string& text, bool fehler) {
    if (seite_) seite_->Say(text, fehler);
}

void StartFenster::Anlegen() {
    const EinrichtungsDaten daten = Daten();
    const std::string grund = PruefeEinrichtung(daten);
    if (!grund.empty()) { Melden(grund, true); return; }

    // A path, not bytes: SQLite writes to a file on disk, which is why this
    // uses SaveFile rather than SaveContent. (SaveContent exists for Android,
    // where the chooser yields no filesystem path - UltraFIBU does not run
    // there.)
    const std::string pfad = UltraCanvasNativeDialogs::SaveFile(
        "Neue Buchhaltung speichern unter", BuchhaltungsFilter(), "",
        vorschlag_.empty() ? std::string("buch.db") : vorschlag_, fenster_.get());
    if (pfad.empty()) return;   // cancelled - nothing to say

    Melden("Die Buchhaltung wird angelegt ...", false);
    const EinrichtungsBericht bericht = RichteBuchhaltungEin(pfad, daten);
    if (!bericht.ok) { Melden(bericht.fehler, true); return; }

    Uebergeben(pfad);
}

void StartFenster::Oeffnen() {
    const std::string pfad = UltraCanvasNativeDialogs::OpenFile(
        "Buchhaltung öffnen", BuchhaltungsFilter(), "", fenster_.get());
    if (pfad.empty()) return;

    // Said here rather than by the main window failing to start: an empty file
    // is the leftover of an earlier version opening a mistyped path, and the
    // answer to it is the form directly below.
    if (!EnthaeltBuchhaltung(pfad)) {
        Melden("In \"" + pfad + "\" ist keine Buchhaltung angelegt. Mit dem "
               "Formular oben lässt sie sich dort einrichten.", true);
        vorschlag_ = pfad;
        return;
    }
    Uebergeben(pfad);
}

void StartFenster::Uebergeben(const std::string& pfad) {
    const std::string fehler = onDateiGewaehlt
        ? onDateiGewaehlt(pfad)
        : std::string("Es ist niemand da, der die Buchhaltung öffnet.");
    if (!fehler.empty()) { Melden(fehler, true); return; }
    // Only now: the main window is open, so closing this one does not leave
    // the application without a window.
    Schliessen();
}

} // namespace UltraFIBU
