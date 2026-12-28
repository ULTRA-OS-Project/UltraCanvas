// Apps/UltraToDo/ui/ClipboardFiles.h
// What a paste (Ctrl+V, Shift+Insert, the task dialog's Paste button) or a
// drop has for a task: files, to be attached as if they had been chosen in
// the file dialog.
//
//   files copied in a file manager     those files
//   a picture - a screenshot, a copy   written into a file of its own,
//   from a browser or a paint program  "Pasted image 2026-12-23 14-05-12.png"
//   a folder                           not attached; counted, for the message
//
// A picture is kept as it was copied when it is a PNG, a JPEG, a GIF or a
// WebP, and written as PNG otherwise.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>
#include <vector>

namespace UltraCanvas { struct UCEvent; }

namespace UltraToDo {

struct AttachableFiles {
    std::vector<std::string> files;   // UTF-8 paths
    int folders = 0;                  // what was left out for being a folder
    bool unreadablePicture = false;   // a picture that could not be read or written
    bool isText = false;              // text, which the field with the focus is to have (`textFirst`)

    // Why nothing - or not everything - could be attached, for the user; ""
    // when there is nothing to say.
    std::string Problem() const;
};

// Ctrl+V (Cmd+V on a Mac) or Shift+Insert.
bool IsPasteKey(const UltraCanvas::UCEvent& event);

// What the clipboard holds. A picture is written into `pasteFolder` (UTF-8,
// created if it has to be; ToDoStore::PastedFolder). With `textFirst` - a
// text field has the focus - text on the clipboard wins over a picture beside
// it: cells copied in a spreadsheet come with a picture of themselves.
AttachableFiles FilesOnClipboard(const std::string& pasteFolder, bool textFirst);

// The files among `paths`, as they were dropped.
AttachableFiles FilesAmong(const std::vector<std::string>& paths);

} // namespace UltraToDo
