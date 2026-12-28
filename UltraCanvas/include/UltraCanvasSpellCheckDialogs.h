// include/UltraCanvasSpellCheckDialogs.h
// The windows of the spell checker (UltraCanvasSpellChecker.h) that every
// application shares: the user's replacement list, and the message that this
// system has no dictionary.
//
//   What you type:  [ mfg                       ]
//   Replaced by:    [ Mit freundlichen Grüßen   ]
//                                  [ Add ] [ Remove ]
//   | What you type | Replaced by               |
//   | mfg           | Mit freundlichen Grüßen   |
//                                         [ Close ]
//
// A pair is saved as soon as it is added, and applies at once in every open
// document. The spelling menus of the framework open the list by themselves
// (UltraCanvasSpellChecker::BuildSpellCheckMenuItems, BuildSuggestionMenuItems,
// BuildSpellingMenuItems); an application with a menu of its own calls
// ShowSpellReplacementsDialog.
//
// doc-check: UltraCanvas::UltraCanvasWindowBase* window;
// doc-check: example
//   UltraCanvas::ShowSpellReplacementsDialog(window);
//
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include <memory>
#include <string>

namespace UltraCanvas {

    class UltraCanvasModalDialog;
    class UltraCanvasWindowBase;

    // The list over `parent` (the active window when null). `typed` and
    // `replacement` fill the fields for a pair to be added, with the caret in
    // the first one that is still empty.
    std::shared_ptr<UltraCanvasModalDialog> ShowSpellReplacementsDialog(
        UltraCanvasWindowBase* parent = nullptr,
        const std::string& typed = std::string(),
        const std::string& replacement = std::string());

    // Says that no dictionary was found, for a user who has just asked for the
    // spelling to be checked.
    void ShowSpellCheckUnavailable(UltraCanvasWindowBase* parent = nullptr);

} // namespace UltraCanvas
