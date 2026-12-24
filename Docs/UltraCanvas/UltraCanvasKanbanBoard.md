# UltraCanvasKanbanBoard

A full Kanban board element: workflow columns with WIP limits, optional
swimlanes, rich cards (priority, due date, assignee, tags, blocked state),
drag & drop, a built-in interactive card editor, a move history that powers
flow metrics, loading from Mermaid `kanban` text definitions, JSON
persistence, and a preset-based design/palette system modeled on common
real-world board styles.

- Element: `include/Plugins/Charts/UltraCanvasKanbanBoard.h` / `Plugins/Charts/UltraCanvasKanbanBoard.cpp`
- Dates: reuses `GanttDate` (serial calendar date shared with the Gantt chart)
- Demo: `Apps/DemoApp/UltraCanvasKanbanBoardExamples.cpp`
- Research & roadmap: [`UltraCanvasKanbanBoardProposal.md`](UltraCanvasKanbanBoardProposal.md)

## Contents

- [Quick start](#quick-start)
- [Data model](#data-model)
  - [Columns](#columns)
  - [Swimlanes](#swimlanes)
  - [Cards](#cards)
  - [History & flow metrics](#history--flow-metrics)
- [Text definitions (Mermaid `kanban`)](#text-definitions-mermaid-kanban)
- [JSON persistence](#json-persistence)
- [Designs and palettes](#designs-and-palettes)
- [Style](#style)
- [Interaction](#interaction)
- [Factories](#factories)

## Quick start

```cpp
#include "Plugins/Charts/UltraCanvasKanbanBoard.h"
using namespace UltraCanvas;

auto data = std::make_shared<KanbanDataSource>();
data->SetCurrentDate(GanttDate(2026, 7, 30));   // Stamps the move history

int todo  = data->AddColumn("To Do", /*wipLimit=*/4);
int doing = data->AddColumn("In Progress", 3);
int done  = data->AddColumn("Done");

int card = data->AddCard(todo, "Shopping cart is missing size");
data->SetCardDescription(card, "Cart summary drops the size attribute");
data->SetCardPriority(card, KanbanPriority::High);
data->SetCardDueDate(card, GanttDate(2026, 8, 4));
data->SetCardAssignee(card, "Iris Chen");
data->AddCardTag(card, "bug");

auto board = CreateKanbanBoardWithData("board1", 10, 10, 1000, 600,
                                       data, KanbanDesign::Professional);
board->SetToday(GanttDate(2026, 7, 30));   // Enables overdue highlighting
board->SetEditable(true);                  // Drag & drop + built-in editor
container->AddChild(board);
```

## Data model

### Columns

`AddColumn(title, wipLimit = 0, color = Transparent)` returns a stable column
id; display order is independent (`MoveColumn`). A `wipLimit` of 0 means
unlimited; when the card count exceeds the limit the header badge turns red
and `onWipExceeded` fires on drops. Column setters: `RenameColumn`,
`SetColumnWipLimit`, `SetColumnColor` (Transparent = palette color),
`SetColumnFooterCaption` (the caption strip of the Timeline design),
`RemoveColumn` (removes its cards too).

### Swimlanes

Lanes are optional. `AddLane(title)` returns a lane id; cards join a lane via
`AddCard(column, title, laneId)` or `SetCardLane`. With lanes present the
board renders horizontal lane bands with left header tabs (see the Timeline
design), cards group by (column, lane), and drops target the lane under the
cursor. `RemoveLane` moves its cards to the default lane (-1).

### Cards

`AddCard(columnId, title, laneId = -1)` appends and records a creation
history entry. Per-card setters: `SetCardTitle`, `SetCardDescription`,
`SetCardLink`, `SetCardAssignee`, `SetCardPriority` (`NoPriority`..`Urgent`),
`SetCardDueDate` / `ClearCardDueDate`, `SetCardColor`, `SetCardBlocked`
(draws a red edge stripe; the reason joins the tooltip), `SetCardTags` /
`AddCardTag`.

`KanbanCard::link` is what a card stands for outside the board: a file's
path, a web address. It is kept and saved with the card and named in its
tooltip; opening it is the application's.

A card can carry a picture - a file's thumbnail, a photo - drawn above its
title in a band `style.cardImageHeight` high (0 turns pictures off). The
board does not load it: `cardImageProvider` hands over whatever is ready for
a card, and is asked while the board lays out and draws, so it must answer
at once; a caller that makes thumbnails on a worker thread returns nullptr
until one is done, then calls `InvalidateLayout()` so the card grows to show
it. Pill and Grid cards have no room for a picture.

`style.cardImagePlacement` puts the picture in a band above the title
(`KanbanCardImagePlacement::Top`, the default) or in a square
`cardImageHeight` wide at the card's left with the text beside it
(`KanbanCardImagePlacement::Left`; at most half the card, which is at least
as tall as the picture). `style.centerCardTitle` centres the title's lines.

<!-- doc-check: std::shared_ptr<UltraCanvasKanbanBoardElement> board; std::map<std::string, std::shared_ptr<UCPixmap>> thumbnails; -->
```cpp
board->EditStyle().cardImageHeight = 56.0f;
board->EditStyle().centerCardTitle = true;   // the name centred under the picture
board->StyleChanged();
board->cardImageProvider = [&thumbnails](const KanbanCard& card) -> std::shared_ptr<UCPixmap> {
    auto found = thumbnails.find(card.link);   // the card's file
    return found == thumbnails.end() ? nullptr : found->second;
};
```

`MoveCard(cardId, toColumnId, index = -1)` is the single mutation path for
workflow state: it reorders instantly, records a `KanbanMoveRecord` when the
column changes, and restamps `KanbanCard::enteredColumn`.

### History & flow metrics

Every add/move/remove appends to the history (dated with
`SetCurrentDate`). On top of it:

- `GetColumnCountsAt(date)` — cards per column at the end of `date`,
  replayed from history: the cumulative-flow-diagram input. The companion
  [`UltraCanvasCumulativeFlowChart`](UltraCanvasCumulativeFlowChart.md)
  element binds to the board through it via `LoadFromKanban`.
- `CardLeadTimeDays(id)` / `CardCycleTimeDays(id)` — days between passing
  the commitment/delivery boundaries (`SetCommitmentColumn` /
  `SetDeliveryColumn`; defaults are the second and last columns). Cycle time
  starts when the card first moves *beyond* the commitment column.

## Text definitions (Mermaid `kanban`)

`LoadFromText` replaces the whole board from the Mermaid kanban syntax;
`CreateKanbanBoardFromText` wraps it into a factory:

```
kanban
  %% comments are ignored
  todo[To Do]@{ wip: 3 }
    cart[Fix cart size bug]@{ ticket: 'UC-2038', assigned: 'Iris Chen', priority: 'Very High', due: '2026-08-04' }
    [Anonymous card text]
  done[Done]
```

Indentation decides the level: the first indent depth becomes the column
level, anything deeper is a card in the current column. Card metadata keys:
`assigned`/`assignee`, `priority` (`'Very High'`, `'High'`, `'Normal'`,
`'Low'`, `'Very Low'`), `due` (YYYY-MM-DD), `ticket`/`label`/`tag` (become
tags), `desc`/`description`, `color` (#rrggbb), `blocked`. Column metadata:
`wip`, `color`, `footer`/`caption`. Errors report the line number through
the optional `error` out-parameter.

## JSON persistence

`ToJSON(pretty)` / `LoadFromJSONText`, plus `SaveToJSONFile` /
`LoadFromJSONFile` (backed by `UltraCanvasJSON`). The document round-trips
columns (with per-column card order), lanes, cards, the move history and the
commitment/delivery configuration — so saved boards keep their metrics.
Schema marker: `"type": "kanban-board", "version": 1`.

## Designs and palettes

`ApplyDesign(design)` replaces the whole style (data untouched):

| `KanbanDesign` | Look |
|---|---|
| `Professional` | Project-tool look: neutral tracks, white cards with borders and shadows, WIP badges, priority chips, tag chips, avatars |
| `StickyNotes` | Light whiteboard: slim colored headers, pastel sticky notes staggered inside neutral tracks |
| `Poster` | Poster template: solid colored column panels, pill headers with connector dots, dog-ear cards with due dates, board title + priority legend |
| `Schematic` | Presentation schematic: gray rounded board panel, dashed column separators, compact color-block cards |
| `Timeline` | Portfolio kanban: one-line pill cards colored by column, swimlane header tabs, Q1..Q4 footer caption strips |
| `Dark` | Dark variant of Professional |

`SetPalette(KanbanPalette)` swaps only the column color cycle (`Vibrant`,
`Pastel`, `CorporateBlue`, `Ocean`, `Sunset`, `Slate`, `Mono`) — or pass any
color list to `SetCustomPalette`. Card face colors follow
`style.cardColorMode`: `ByCard` (custom color or the pastel card cycle),
`Fixed`, `ByColumn`, `ByPriority`, `ByLane`.

## Style

Every visual knob lives in `KanbanBoardStyle` (see the header): board/column/
card metrics, header shapes (`Bar`, `Pill`, `PillWithDot`, `TextRow`),
column backgrounds (`Panel`, `Track`, `Separators`, `Plain`), card shapes
(`Rounded`, `StickyNote`, `DogEar`, `Pill`), card layouts (`Stack`,
`Stagger`, `Grid`), content toggles (description lines, due date + label,
assignee avatar, tags, priority dot/chip), WIP badge colors, swimlane and
footer styling, editor colors, fonts and the date format. Two workflows:

```cpp
// Replace wholesale
KanbanBoardStyle s = KanbanBoardStyles::CreatePoster();
s.cardShadow = false;
board->SetStyle(s);

// Or tweak in place
board->EditStyle().showCardDescription = false;
board->StyleChanged();
```

The board title comes from the element's `SetChartTitle` and renders when
`style.showTitle` is set; the priority legend (`style.showPriorityLegend`)
lists Overdue plus every priority actually used on the board.

## Interaction

- **Hover** shows a tooltip with the full card details; clicking selects
  (`onCardClick`, `onSelectionChanged`).
- **Wheel** scrolls the hovered column (whole board when swimlanes are on),
  Shift+wheel scrolls the board horizontally.
- **Drag & drop** (editable boards): dragging a card ~4 px starts the drag;
  a ghost follows the cursor, the target column highlights and an insertion
  line shows the drop position. Esc cancels. Drops go through
  `KanbanDataSource::MoveCard`, so history and metrics stay correct;
  `canDropCard` can veto (e.g. strict WIP enforcement), `onCardMoved` and
  `onWipExceeded` report the result.
- **Editor** (editable boards): double-click a card for the editor overlay —
  title, description (multiline), assignee, due date, tags, priority chips,
  Save/Cancel/Delete; Tab cycles fields, Enter saves, Esc cancels. Each
  column shows a dashed "+ Add card" button; "+" past the last column adds a
  column; double-clicking a column header renames it inline; Del removes the
  selected card. The paste key (Ctrl+V, Cmd+V, Shift+Insert) puts the
  clipboard's text into the editor's field or the column title that is open
  for typing. Programmatic access: `OpenCardEditor(id)`,
  `CloseCardEditor(save)`, `SetEditable(bool)`; `IsTyping()` says whether the
  editor or a column title is open, so a window's own shortcuts can leave the
  keyboard to it.
- **A card dialog of your own** in place of the editor: `onAddCard(columnId)`
  runs when "+ Add card" is pressed, `onEditCard(cardId)` when a card is
  double-clicked. Return true and the board does nothing more - no empty
  card, no editor, no `onCardDoubleClick`; return false for the built-in way.
- **A column as a button**, for a dialog that asks which column something
  goes to: `GetColumnCaption(columnId)` is the title as the header writes it
  (capitals, the number of cards), `GetColumnButtonStyle(columnId)` a
  `ButtonStyle` (`UltraCanvasButton.h`) in the header's colour, ink, font and
  corners.
- **Files from outside** (any board, editable or not): set `onFilesDropped`
  and files dragged in from a file manager or the desktop land on the column
  under the pointer; the column is highlighted while they hover it. What the
  files become is the host's decision. Unset, file drops pass on to the
  parent elements.
- `ScrollToCard(id)` / `SelectCard(id)` from code; `ScrollToColumn(id)`
  scrolls the board sideways just far enough to show a column (works right
  after `AddColumn`; renaming a column scrolls to it too); `ColumnIdAt(point)` is the
  column under a point in the element's coordinates (-1 = none);
  `BeginColumnRename(columnId, startEmpty)` opens a column title's inline
  rename, for an "add column" button of the host's own.
- **Context menu**: `onContextMenu(cardId, columnId, windowPos)` runs on a
  right click - the card under the pointer (selected first; -1 = none), the
  column (-1 = none) and the point in window coordinates where the host opens
  its `UltraCanvasMenu`. Unset, the right click passes on.
- **Hover and preview**: `onCardHoverChanged(cardId)` names the card the
  pointer moves onto (-1 when it leaves one, the board, or a drag starts).
  `ShowCardPreview(cardId, picture, size)` draws a larger picture of a card -
  `size` pixels square at most, with its title under it - beside the card
  over the board; it goes with `HideCardPreview()`, and by itself when the
  pointer leaves the card, a button is pressed, the board scrolls or a drag
  starts. `onCardPointerMoved(cardId)` runs on every pointer move over a
  card (not during a drag), so a host can open the preview once the pointer
  comes to rest: the Sticker board restarts a short `UltraCanvasApplication`
  timer there. The host decides when it opens and makes the picture.
  `GetCardBounds(cardId)` is a card's rectangle as last laid out.

<!-- doc-check: std::shared_ptr<UltraCanvasKanbanBoardElement> board; std::shared_ptr<UltraCanvasContainer> choices; int chosen = -1; -->
```cpp
for (const KanbanColumn& column : board->GetKanbanDataSource()->GetColumns()) {
    auto button = CreateButton("Choose." + std::to_string(column.id), 0, 0, 160, 34,
                               board->GetColumnCaption(column.id));
    button->SetStyle(board->GetColumnButtonStyle(column.id));
    button->SetFollowTheme(false);   // the column's colours, not the theme's
    button->onClick = [&, id = column.id]() { chosen = id; };
    choices->AddChild(button);
}
```

Callbacks:

```cpp
board->onCardMoved = [](int id, int from, int to) { /* card moved */ };
board->onCardAdded = [](int id) { /* added */ };          // Via the editor UI
board->onCardRemoved = [](int id) { /* removed */ };
board->onCardClick = [](int id) { /* clicked */ };
board->onCardDoubleClick = [](int id) { /* double-clicked */ };
board->onAddCard = [](int columnId) { return false; };      // true = the application adds the card
board->onEditCard = [](int id) { return false; };           // true = the application edits it
board->onSelectionChanged = [](int id) { /* selected */ };   // -1 = cleared
board->onWipExceeded = [](int columnId) { /* over WIP limit */ };
board->onBoardChanged = []() { /* changed */ };             // Any editor mutation
board->canDropCard = [](int cardId, int toColumnId) { return true; };
board->onFilesDropped = [data](const std::vector<std::string>& files, int columnId, int laneId) {
    for (const std::string& path : files) data->AddCard(columnId, path, laneId);
};
board->onContextMenu = [](int cardId, int columnId, const Point2Di& windowPos) { /* open a menu */ };
board->onCardHoverChanged = [](int cardId) { /* -1 = none */ };
board->onCardPointerMoved = [](int cardId) { /* restart a rest timer */ };
```

## Factories

```cpp
CreateKanbanBoardElement(id, x, y, w, h);
CreateKanbanBoardWithData(id, x, y, w, h, data, design, title = "");
CreateKanbanBoardFromText(id, x, y, w, h, mermaidText, design, &error);
```
