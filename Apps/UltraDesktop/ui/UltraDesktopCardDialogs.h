// Apps/UltraDesktop/ui/UltraDesktopCardDialogs.h
// The Sticker board's two dialogs, over the board's window:
//
//   ShowCategoryPicker  what a paste on the board opens: a small preview of
//                       the clipboard's content, and the board's categories
//                       as buttons that look like their headers on the board
//   ShowCardDialog      "+ Add card" and Edit: a title, a text, the files -
//                       chosen, dropped onto the dialog or pasted into it -
//                       and priority, due date, person and tags
//
// Neither knows the board: they are given what to show and call back with
// what was chosen, and the board makes the cards.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopCardContent.h"

#include "UltraCanvasButton.h"
#include "Plugins/Charts/UltraCanvasKanbanBoard.h"   // KanbanPriority, GanttDate

#include <functional>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasWindowBase;
}

namespace UltraDesktop {

// ===== THE CATEGORY PICKER =====

// A category as the board shows it: UltraCanvasKanbanBoardElement's
// GetColumnCaption and GetColumnButtonStyle.
struct CategoryChoice {
    int columnId = -1;
    std::string caption;
    UltraCanvas::ButtonStyle look;
};

// The answer of "+ Add category": the content goes into a new one.
constexpr int kNewCategory = -1;

// Asks where `content` goes. `preferred` is the category that has the
// keyboard's focus, so Return takes it (none of that id: the first).
// `icons` is the framework's media/icons/ folder (see MakeFilePicture).
// Nothing is called when the dialog is cancelled.
void ShowCategoryPicker(UltraCanvas::UltraCanvasWindowBase* parent, const CardContent& content,
                        const std::vector<CategoryChoice>& categories, int preferred,
                        const std::string& icons, std::function<void(int columnId)> onChosen);

// ===== THE CARD DIALOG =====

struct CardDraft {
    std::string title;
    std::string text;
    std::vector<std::string> files;
    std::string assignee;
    std::vector<std::string> tags;
    UltraCanvas::KanbanPriority priority = UltraCanvas::KanbanPriority::NoPriority;
    bool hasDueDate = false;
    UltraCanvas::GanttDate dueDate;

    // Nothing that makes a card: no title, no text, no file.
    bool Empty() const;
};

// `category` names where a new card goes, "" for editing one there is.
// `onSave` gets the draft; a picture pasted into the dialog is a file in
// BoardFolder() by then. Cancelled, those files are gone again and nothing
// is called.
void ShowCardDialog(UltraCanvas::UltraCanvasWindowBase* parent, const std::string& category,
                    const CardDraft& draft, const std::string& icons,
                    std::function<void(const CardDraft&)> onSave);

} // namespace UltraDesktop
