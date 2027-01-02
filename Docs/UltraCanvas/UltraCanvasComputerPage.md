# UltraCanvasComputerPage and UltraCanvasDriveCard Documentation

## Overview

**UltraCanvasComputerPage** shows what is on this computer on one page, as
UltraFiler's Computer page does: under *Folders* the home folder and the
cloud-storage folders as tiles, under *Drives* a card for every mounted volume
with its used and free space. The file dialog
([UltraCanvasFileDialog](UltraCanvasFileDialog.md)) shows it behind its
**Computer** button.

**UltraCanvasDriveCard** is one of those cards: a ring with the percentage
used, the drive's name as a button that opens it, and its free and total size.
UltraFiler builds its own Computer page - which adds phones, servers, cloud
accounts and RAM discs - from the same card.

**File Location**: `include/UltraCanvasComputerPage.h`, `include/UltraCanvasDriveCard.h`
**Author**: UltraCanvas Framework

## Features

- ✅ **Never waits for a drive**: the sizes and the cloud folders are read on a
  worker thread; a network share that is gone takes the system many seconds to
  say so. What was read before is on the cards at once
- ✅ **Every mounted volume**: `ListMountedVolumes()`
  ([UltraCanvasVolumeMonitor](UltraCanvasVolumeMonitor.md)), under the name the
  volume has
- ✅ **Folders as everywhere**: the tiles are a file display
  ([UltraCanvasFilerWidget](UltraCanvasFilerWidget.md)), with its double-click
  and keyboard
- ✅ **Nearly full is seen at once**: the ring is green, amber from 75% used and
  red from 90%
- ✅ **Follows the theme**: the texts, the button and the free part of the ring
  change with a light or dark switch
- ✅ **Translated**: its texts are in the standard set of every language

## The page

<!-- doc-check: std::shared_ptr<UltraCanvasContainer> panel; void GoTo(const std::string& folder); -->
```cpp
auto page = std::make_shared<UltraCanvasComputerPage>("Computer");
page->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
page->onFolderOpened = [](const std::string& folder) { GoTo(folder); };
panel->AddChild(page);
page->Refresh();
```

`Refresh()` lists the folders and drives and starts the reading. Call it each
time the page is shown, so a stick plugged in since is on it - and once the page
is held by a `shared_ptr`, not in a constructor. The page scrolls when it is
longer than the room it has; the cards wrap into as many rows as they need.

| | |
|---|---|
| `Refresh()` | Lists the folders and the drives again and reads the sizes |
| `SetFontSize(size)` | The page's type size; the two headings are 2 points larger |
| `GetSelectedFolder()`, `ClearSelection()` | The folder tile that is selected; empty when none is |
| `GetFolderTiles()` | The file display with the folder tiles, for icons or menus of the host's own |
| `GetDriveCards()` | The cards, one per mounted volume |
| `onFolderOpened(folder)` | A folder tile was double-clicked, or a drive's card clicked: the folder, or the drive's root |
| `onSelectionChanged(folder)` | A folder tile was selected, or the selection cleared (`""`) |

## The drive card

<!-- doc-check: std::shared_ptr<UltraCanvasContainer> row; void GoTo(const std::string& folder); -->
```cpp
auto card = std::make_shared<UltraCanvasDriveCard>("Backup");
card->SetDrive("/media/me/Backup", "Backup");
card->SetSpace(QueryVolumeSpace("/media/me/Backup"));
card->onOpen = []() { GoTo("/media/me/Backup"); };
row->AddChild(card);
```

`QueryVolumeSpace` (`UltraCanvasVolumeSpace.h`) asks the system for the sizes.
Call it on a worker thread for a drive that may not answer, as the page does,
and show `ShowPending()` until then.

| | |
|---|---|
| `SetDrive(path, name)` | The mount point, also the card's last line, and the name on its button |
| `SetFootnote(text)` | Another last line than the mount point |
| `SetDriveIcon(file)` | The icon on the button: a file in `media/icons`, `drive.png` by default |
| `SetSpace(space)` | The sizes as read; `known == false` is the same as `ShowPending()` |
| `ShowPending()` | Nothing read yet: a neutral ring and "Size not available" |
| `ShowNoSize(usage, note)` | There is no size: a symbol instead of the ring, and up to two lines saying why |
| `SetSymbol(file, halfSize)` | That symbol; `halfSize` for a drawing that fills its box |
| `GetUsageText()`, `GetSpaceText()` | "62% used", "232.9 GB free of 476.2 GB", in the language shown |
| `onOpen()` | The name's button, or a click on the ring or the symbol |
| `onContextMenu(event)` | A right press anywhere on the card; unset, the press is not the card's |

A card is 216 × 228 pixels (`kCardWidth`, `kCardHeight`).

## See also

- [UltraCanvasFileDialog](UltraCanvasFileDialog.md) - the dialog that shows the page
- [UltraCanvasVolumeMonitor](UltraCanvasVolumeMonitor.md) - the mounted volumes, and a call when they change
