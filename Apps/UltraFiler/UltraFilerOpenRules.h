// Apps/UltraFiler/UltraFilerOpenRules.h
// What a double-click (or Enter) on a media file starts: UltraViewer, or the
// program this system has registered for the file.
//
// Settings > Handling > Opening files sends "pictures, audio and video" to
// UltraViewer ahead of everything else. That is right for a file that is made
// to be looked at or played - a photo, an SVG, a song, a film. It is wrong
// for a file that is a program's own document: a Xara, CorelDRAW or
// Illustrator drawing, a CAD drawing, a layered image. Such a file is worked
// on, in the program it belongs to, and that program is what the system has
// registered for it. Explorer and the Finder start it; a double-click in
// UltraFiler used to start the viewer instead, because the file display
// files drawings and pictures in neighbouring categories and the rule took
// both.
//
// The two questions are kept apart here, with no window and no disk behind
// them, so the rule can be read - and tested - in one place:
//   MediaUseOf          looked at, or worked on?
//   UltraViewerTakes    does UltraViewer come first for it?
// Version: 1.0.0
// Last Modified: 2026-12-18
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasFilerWidget.h"   // FilerFileCategory

#include <string>

namespace UltraCanvas {

// ===== LOOKED AT, OR WORKED ON =====
enum class FilerMediaUse {
    NotMedia,    // not a picture, a drawing, an audio file or a video
    Shown,       // made to be looked at or played
    WorkedOn     // a program's own document, edited in that program
};

// `category` and `extension` (lowercase, no dot) as a FilerEntry carries
// them.
//   Audio, video      shown.
//   A picture         shown - unless it is a layered image, which is the
//                     working file of a paint program (UltraPaint's .ucd,
//                     Photoshop's .psd, GIMP's .xcf, ...).
//   A drawing         worked on - unless it is one of the vector formats
//                     that are pictures: SVG, the Windows metafiles and
//                     PostScript, which any program shows and none owns.
//                     A vector format this list does not know (one a plugin
//                     registered) is a drawing program's, like the rest.
inline FilerMediaUse MediaUseOf(FilerFileCategory category, const std::string& extension) {
    switch (category) {
        case FilerFileCategory::Audio:
        case FilerFileCategory::Video:
            return FilerMediaUse::Shown;
        case FilerFileCategory::Image: {
            static const char* const kLayeredImages[] = {
                "ucd", "ucraster", "psd", "psb", "xcf", "kra", "ora"};
            for (const char* layered : kLayeredImages)
                if (extension == layered) return FilerMediaUse::WorkedOn;
            return FilerMediaUse::Shown;
        }
        case FilerFileCategory::Vector: {
            static const char* const kVectorPictures[] = {
                "svg", "svgz", "emf", "wmf", "eps", "epsf", "ps"};
            for (const char* picture : kVectorPictures)
                if (extension == picture) return FilerMediaUse::Shown;
            return FilerMediaUse::WorkedOn;
        }
        default:
            return FilerMediaUse::NotMedia;
    }
}

// ===== WHO COMES FIRST =====
// Whether UltraViewer takes the file ahead of the registered program and of
// the preview pane.
//   viewerChosen             "Open pictures, audio and video in UltraViewer"
//   registeredProgramChosen  "Start the registered program" (rather than
//                            "Show it in the preview")
//   hasRegisteredProgram     this system names a default program for the file
// A file that is shown goes to UltraViewer whenever the viewer is chosen. A
// document that is worked on goes to its program when the person asked for
// registered programs and there is one; with no program registered, or with
// the preview chosen for everything else, the viewer still shows it - so a
// double-click on a drawing never opens less than it did.
inline bool UltraViewerTakes(FilerMediaUse use, bool viewerChosen,
                             bool registeredProgramChosen, bool hasRegisteredProgram) {
    if (!viewerChosen || use == FilerMediaUse::NotMedia) return false;
    if (use == FilerMediaUse::WorkedOn && registeredProgramChosen && hasRegisteredProgram)
        return false;
    return true;
}

} // namespace UltraCanvas
