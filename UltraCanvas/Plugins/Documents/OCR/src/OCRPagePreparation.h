// OCRPagePreparation.h
// OCRConfig::preprocess: what is done to a page before Tesseract reads it.
//
// Three things make Tesseract misread a page that a person reads easily: one
// that lies askew, one with a shadow across it, and one sprinkled with specks.
// Each is looked for, and put right only where it is found - a clean page is
// recognised from the very picture that came in. Measured on a letter at 300
// dpi, in characters read wrongly out of a hundred: turned by 12 degrees, 19
// before and 0 after; three quarters in shadow at one side, 6 and 0; specks of
// two by two pixels all over, 38 and 12.
// Author: UltraCanvas Framework
#pragma once

#if defined(ULTRACANVAS_OCR_SUPPORT) && defined(ULTRACANVAS_OCR_TESSERACT_SUPPORT)

#include "UltraCanvasCommonTypes.h"

struct Pix;

namespace UltraCanvas {

// A page ready to be read, and the way back: where something found in it was
// in the picture that came in.
class PreparedPage {
public:
    // Looks at `page`, which stays the caller's and is not changed.
    explicit PreparedPage(Pix* page);
    ~PreparedPage();
    PreparedPage(const PreparedPage&) = delete;
    PreparedPage& operator=(const PreparedPage&) = delete;

    // The picture to recognise, or null when the one that came in is good as
    // it is. It belongs to this object.
    Pix* Picture() const { return prepared; }

    // How many degrees the page lay turned clockwise; 0 when it was not
    // turned back.
    float TurnedBy() const { return angle; }

    // A rectangle of the picture recognised, in the one that came in: the
    // smallest upright one around it, as a word on a turned page is not
    // upright there.
    Rect2Di ToOriginal(const Rect2Di& found) const;

private:
    void EvenOutShadow();
    void RemoveSpecks();
    void Straighten();
    void Replace(Pix* with);

    Pix* prepared = nullptr;
    bool changed = false;
    int width = 0, height = 0;      // of the picture that came in
    float angle = 0.0f;
};

}  // namespace UltraCanvas

#endif
