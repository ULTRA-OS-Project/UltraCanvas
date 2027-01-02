// Apps/UltraCharMap/ui/CharMapWindow.h
// UltraCharMap's window: every character of any font, to insert into a text
// or to copy.
//
//   +----------------------------------------------------------------------+
//   | [ Font picker        v ] [ Open font file ]   [ Find: €, U+20AC ] [Go]|
//   +---------------------------------------------------+------------------+
//   | Range [Basic Latin v]   Size --o--                |   +----------+   |
//   | +---+---+---+---+---+---+---+---+---+---+---+     |   |    €     |   |
//   | | A | B | C | D | E | F | G | H | I | J | K |     |   +----------+   |
//   | +---+---+---+---+---+---+---+---+---+---+---+     |   U+20AC         |
//   | ...  the font's glyphs (UltraCanvasFontViewer)    |   Euro           |
//   |                                                   |   Currency Symb. |
//   |                                                   |   UTF-8  E2 82 AC|
//   |                                                   |   HTML &#x20AC;  |
//   |                                                   | [Insert] [Copy]  |
//   +---------------------------------------------------+------------------+
//   | Your text, set in the font                                           |
//   | [ UltraCanvasTextArea ...                                          ] |
//   | [Copy text] [Clear]                          Copied "€"              |
//   +----------------------------------------------------------------------+
//
// A font comes from the installed ones (UltraCanvasFontPicker, with each
// family's styles) or from a font file opened through FileLoader, which is
// registered with the text engine for this run so the text can be set in it
// too. A click on a glyph describes it on the right; a double-click, Insert
// or Return puts it into the text at the caret; Copy puts the character on
// the clipboard, Copy text the whole text.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasApplication.h"
#include "UltraCanvasFontFile.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasContainer;
    class UltraCanvasFontPicker;
    class UltraCanvasFontViewer;
    class UltraCanvasImageElement;
    class UltraCanvasLabel;
    class UltraCanvasTextArea;
    class UltraCanvasTextInput;
    struct FontPickerChoice;
}

namespace CharMap {

class CharMapWindow {
public:
    explicit CharMapWindow(UltraCanvas::UltraCanvasApplication& app);
    ~CharMapWindow();

    bool Create();
    void Show();

    // Show this font file at start (the command line's), instead of the
    // last font used.
    void SetStartFontFile(const std::string& path) { startFontFile_ = path; }

private:
    // ----- The parts -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildToolbar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildDetails();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildTextPanel();

    // ----- The font -----
    // An installed family, in one of its styles ("" for its regular one).
    void ShowInstalledFont(const std::string& family, const std::string& style);
    void OnFontChosen(const UltraCanvas::FontPickerChoice& choice);
    void ChooseFontFile();
    // A font file the person chose: shown, or the status says it cannot be.
    void OpenFontFile(const std::string& path);
    // A font file from disk: registered for this run, then shown.
    bool ShowFontFile(const std::string& path);
    // Shows `path`'s face `faceIndex` in the grid and sets the text in
    // `textFamily`; false when the file cannot be read.
    bool ShowFace(const std::string& path, int faceIndex, const std::string& textFamily);

    // ----- The character -----
    void OnGlyphSelected(size_t entry);
    void UpdateDetails();
    // The selected glyph's character, or 0 when none is selected or the
    // glyph has no character of its own (reached only by substitution).
    uint32_t SelectedCodePoint() const;
    void InsertSelected();
    void CopySelected();
    void CopyText();
    void Find();

    void SetStatus(const std::string& text);
    void ApplyLook();
    void LoadSettings();
    void SaveSettings();

    UltraCanvas::UltraCanvasApplication& app_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;

    std::shared_ptr<UltraCanvas::UltraCanvasFontPicker> fontPicker_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> openButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> findInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> findButton_;

    std::shared_ptr<UltraCanvas::UltraCanvasFontViewer> viewer_;

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> details_;
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> bigGlyph_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> codePointLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> glyphNameLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> blockLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> utf8Label_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> utf16Label_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> htmlLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> insertButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> copyButton_;

    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> text_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> status_;

    // The big glyph is drawn from a face of its own: the viewer's is
    // read-only to its host, and rasterizing moves a face's state.
    UltraCanvas::UltraCanvasFontFace previewFace_;

    // What is shown, for the settings and the details.
    std::string family_;           // the installed family, or the file's family
    std::string style_;            // the installed style; "" for the regular one
    std::string fontFile_;         // set when the font came from a file
    std::string startFontFile_;
    std::vector<std::string> recentFonts_;
    float textSize_ = 28.0f;

    std::string settingsFolder_;
    int themeHandler_ = 0;
};

} // namespace CharMap
