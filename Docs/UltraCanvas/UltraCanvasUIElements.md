# UltraCanvas UI elements — the catalogue

Every other document here describes **one** component. This one answers the
question that comes first: *does an element for this already exist?* Read it
before you draw anything.

The framework ships around sixty UI elements in `UltraCanvas/include/`, and
about seventy more under `UltraCanvas/include/Plugins/` — charts, diagrams,
gauges, codes and document views, all built into the same library. **Both are
listed here.** New UI is assembled from them; it is not painted from scratch.

> **If it takes input, shows a picture, or presents a value, it is an element.**
> Never build one out of `ctx->DrawText` / `FillRoundedRectangle` plus a private
> buffer, caret, `hovered`/`focused` flag or key handler. Take one from the
> tables below, or add a new element so the next caller finds it too.

A hand-painted control looks right in a screenshot and then fails everywhere the
framework already solved the problem: no caret or selection, no clipboard, no
undo, no IME or multi-byte input, no keyboard-focus semantics, no theming, no
DPI scaling, no tooltip. A real case from this repository: the Filer's compress
dialog painted its own name field, so the name could only be appended to and
backspaced at the end, and it stopped answering the keyboard entirely as soon as
another element took the focus. It is an `UltraCanvasTextInput` child now.

To see every element, chart and diagram the DemoApp shows by name, with the
variants of each, see the showcase catalogue,
[`UltraCanvasShowcaseCatalogue.md`](../UltraCanvasShowcaseCatalogue.md).

The **header** column is authoritative — it is checked by the compiler, unlike a
doc file name. For the prose on a given element, use
`grep -l <Class> Docs/UltraCanvas/*.md` or search `llms.txt`.

## Text entry

| You need | Element | Header |
|---|---|---|
| Single-line text | `UltraCanvasTextInput` | `UltraCanvasTextInput.h` |
| Multi-line text or code | `UltraCanvasTextArea` | `UltraCanvasTextArea.h` |
| A **formatted document** edited as it looks — fonts, sizes, colours, headings, lists, tables, images ([doc](UltraCanvasRichTextEdit.md)) | `UltraCanvasRichTextEdit` | `UltraCanvasRichTextEdit.h` |
| A **document navigator** beside an `UltraCanvasRichTextEdit` — the headings as a tree that follows the caret (promote, demote, move or drag a chapter), tables, pictures, charts, comments with their authors, bookmarks, notes and tracked changes, a search box that filters them and lists the finds ([doc](UltraCanvasDocumentNavigator.md)) | `UltraCanvasDocumentNavigator` | `UltraCanvasDocumentNavigator.h` |
| The **text formatting bar** over text the user sets — Font (every installed family, each shown in itself), Size, Bold, Italic, Underline, Strikethrough, alignment, line and letter spacing; reports each change, helpers for an `UltraCanvasRichTextEdit` typed on a canvas ([doc](UltraCanvasTextFormatBar.md)) | `UltraCanvasTextFormatBar` | `UltraCanvasTextFormatBar.h` |
| Text with a suggestion list | `UltraCanvasAutoComplete` | `UltraCanvasAutoComplete.h` |
| Tokens / tags typed into a field | `UltraCanvasTagInput` | `UltraCanvasChip.h` |
| A number with up/down steppers | `UltraCanvasSpinner` | `UltraCanvasSpinner.h` |
| Password quality feedback | `UltraCanvasPasswordStrengthMeter`, `UltraCanvasPasswordRuleLegend` | matching `*.h` |

Which of the two multi-line surfaces you want depends on what the document
*is*. `UltraCanvasTextArea` edits **text** — plain, syntax-highlighted, or
Markdown rendered live with the caret line showing its source; formatting is a
function of the characters in the buffer, so what Markdown cannot spell cannot
be typed. `UltraCanvasRichTextEdit` edits a **`UCRichDocument`** — the model the
ODT/DOCX/DOC readers and writers already produce — so bold is a state of the
selection, and fonts, sizes, colours and alignment survive a round trip through
`.odt` or `.docx`. Source files, logs and Markdown belong in the TextArea; word
-processing documents belong in the RichTextEdit.

`UltraCanvasTextInput` covers what a text field is expected to do: caret,
click-to-position, drag selection, Home/End/arrows, Delete, cut/copy/paste,
undo/redo, placeholder, max length, validation state, horizontal scrolling and
multi-byte text. Reproducing even half of that by hand is a week of bugs.

Password fields also get a reveal control: an eye button inside the field, on
by default (`SetShowPasswordToggle(false)` removes it), and `SetPasswordRevealed()` drives the same state
from an external "Show password" checkbox. See
[UltraCanvasTextInputExamples.md](UltraCanvasTextInputExamples.md).

## Buttons and choices

| You need | Element | Header |
|---|---|---|
| Push, split or icon button | `UltraCanvasButton` | `UltraCanvasButton.h` |
| Checkbox | `UltraCanvasCheckbox` | `UltraCanvasCheckbox.h` |
| Radio button / group | `UltraCanvasRadio`, `UltraCanvasRadioGroup` | `UltraCanvasRadio.h` |
| On-off switch | `UltraCanvasSwitch` | `UltraCanvasSwitch.h` |
| Pick one of a list (a row can be drawn in a font of its own: `DropdownItem::fontFamily`; for a font list use the font picker below) | `UltraCanvasDropdown` | `UltraCanvasDropdown.h` |
| **Pick a font**: a word processor's font list - the box in the current font, every installed family drawn in itself with its format icon (OpenType, TrueType, Type 1, bitmap), the document's and the recent fonts on top, a family's styles (Light, SemiBold, Condensed ...) beside it, type-ahead ([doc](UltraCanvasFontPicker.md)); the fonts themselves are `GetInstalledFontCatalogue` (`UltraCanvasInstalledFonts.h`) | `UltraCanvasFontPicker` | `UltraCanvasFontPicker.h` |
| Pick one of a few, shown side by side | `UltraCanvasSegmentedControl` | `UltraCanvasSegmentedControl.h` |
| Pick one of many choices shown as live pictures in titled sections - a chart gallery, styles, templates: a click or the arrow keys pick a tile, Enter takes it; tall content scrolls in its container | `UltraCanvasGalleryPicker` | `UltraCanvasGalleryPicker.h` |
| Pick one (or several) of a row of chips - categories, filters, tags ([doc](UltraCanvasChipGroup.md)) | `UltraCanvasChipGroup` | `UltraCanvasChipGroup.h` |
| A value on a range | `UltraCanvasSlider` | `UltraCanvasSlider.h` |
| Which point of a box stays put - a 3 x 3 grid of corners, edge midpoints and centre, for a transform bar's scale / rotate / move ([doc](UltraCanvasReferencePointPicker.md)) | `UltraCanvasReferencePointPicker` | `UltraCanvasReferencePointPicker.h` |
| A document table's designs, header row, cell borders and background in one box, for the table the caret is in - in a panel, or a popup under a button ([doc](UltraCanvasTableFormatBox.md)) | `UltraCanvasTableFormatBox` | `UltraCanvasTableFormatBox.h` |
| The size of a new table - a grid of squares lit from the top-left to the pointer, "3 × 4 table" under it, a click picks; grows at its edge; a popup under its button (`AttachTo`) ([doc](UltraCanvasTableSizePicker.md)) | `UltraCanvasTableSizePicker` | `UltraCanvasTableSizePicker.h` |
| **A keyboard shortcut** - a field that takes the next key combination pressed, for a page of shortcuts; the value is a `KeyShortcut` (`UltraCanvasKeyShortcut.h`) ([doc](UltraCanvasShortcutInput.md)) | `UltraCanvasShortcutInput` | `UltraCanvasShortcutInput.h` |
| A tone / mapping curve (Curves) | `UltraCanvasCurveEditor` | `UltraCanvasCurveEditor.h` |
| The stops of a gradient (a colour ramp) | `UltraCanvasGradientEditor` | `UltraCanvasGradientEditor.h` |
| A score out of N | `UltraCanvasRating` | `UltraCanvasRating.h` |
| Step through a sequence | `UltraCanvasStepper` | `UltraCanvasStepper.h` |

## Text, images and media

| You need | Element | Header |
|---|---|---|
| Static text - selectable and copyable with `SetSelectable`, or across many labels with one `UltraCanvasTextSelection` | `UltraCanvasLabel` | `UltraCanvasLabel.h`, `UltraCanvasTextSelection.h` |
| Count or status pill | `UltraCanvasBadge`, `UltraCanvasChip` | `UltraCanvasBadge.h`, `UltraCanvasChip.h` |
| Text that scrolls past by itself (a marquee, a news crawl, a stock ticker, an LED sign) | `UltraCanvasTickerBoard` - see *Diagrams* below | `Plugins/Diagrams/UltraCanvasTickerBoard.h` |
| Show an image (file, memory, SVG, animation) | `UltraCanvasImageElement` | `UltraCanvasImageElement.h` |
| Zoomable / pannable image | `UltraCanvasZoomPanImage` | `UltraCanvasImageViewer.h` |
| **Edit** a bitmap: layers, selection, brushes, zoom / pan with pixel grid (the model is `UCRasterDocument`, the brushes `UltraCanvasBrushEngine.h`) | `UltraCanvasPaintSurface` | `UltraCanvasPaintSurface.h` |
| Show a vector drawing (`VectorStorage::VectorDocument` — SVG, XAR, DXF, DWG (also `.dwt` / `.dws` / `.sv$`), EMF, WMF, AI via the Vector plugin) with zoom / pan | `UltraCanvasVectorElement` | `UltraCanvasVectorElement.h` |
| **Edit** a vector drawing: page, rulers, guides, grid, snapping, selection handles, tool hooks in document coordinates (the model is `VectorStorage::VectorDocument`, the editing layer `DataFormats/UltraCanvasVectorEdit.h`, the node model `UltraCanvasBezierPath.h`) | `UltraCanvasVectorCanvas` | `UltraCanvasVectorCanvas.h` |
| **Edit** a presentation: the slide strip, shapes to select, move, resize, turn and order with snapping, new slides from layouts, text and tables in place, undo (the show is `UltraCanvasSlideShowPlayer`; the model is `PptxPresentation`, the core `UCSlideDeckEditor`) | `UltraCanvasSlideEdit` | `UltraCanvasSlideEdit.h` |
| **Play** a presentation as a slide show: letterboxed on black, hidden slides left out, each slide's transition (fade, push, wipe, split, cover, zoom) and timing, a slide by number, black / white screen, an end screen ([doc](UltraCanvasSlideShowPlayer.md)) | `UltraCanvasSlideShowPlayer` | `UltraCanvasSlideShowPlayer.h` |
| The **presenter's screen** beside a show: the slide shown and the next, the speaker notes, the time with pause and reset, "Slide N of M", buttons that drive the player; `StartSlideShow` opens both on two monitors | `UltraCanvasPresenterView` | `UltraCanvasSlideShowPlayer.h` |
| Any media file — image, video, audio, PDF, text, spreadsheet, eBook, font | `UltraCanvasMediaViewer` | `UltraCanvasMediaViewer.h` |
| Video / audio playback | `UltraCanvasVideoPlayerElement`, `UltraCanvasAudioPlayerElement` | matching `*.h` |
| Video / audio capture | `UltraCanvasVideoRecorderElement`, `UltraCanvasAudioRecorderElement` | matching `*.h` |
| Live pictures pushed frame by frame from any thread - a call's video, a self view (mirrored), a decoded stream; the newest frame shown, fitted (contain / cover), a caption without one | `UltraCanvasVideoTile` | `UltraCanvasVideoTile.h` |
| Audio waveform, input level | `UltraCanvasWaveformElement`, `UltraCanvasLevelMeter` | `UltraCanvasWaveformElement.h`, `UltraCanvasAudioRecorderElement.h` |
| A media timeline to edit: clips on tracks under a time ruler, trim, reorder, split, transitions, markers, beat marks, a playhead; every edit reported to the app, never applied | `UltraCanvasVideoTimeline` | `UltraCanvasVideoTimeline.h` (model and operations: `UltraCanvasVideoTimelineModel.h`) |
| A timecode `HH:MM:SS:FF` to enter or show: segments stepped by the arrow keys, digits filling from the right, `+`/`-` offsets, a large read-only readout for a transport bar | `UltraCanvasTimecodeField` | `UltraCanvasTimecodeField.h` |
| A gallery or a timed slideshow | `UltraCanvasAlbum`, `UltraCanvasSlideshow` | matching `*.h` |
| eBooks | `UltraCanvasEBookViewer` | `UltraCanvasEBookViewer.h` |
| A web page from a URL (http(s) or a file): fetched, laid out as native elements by the HTML reader, scrolled, with links, `#fragments`, back / forward, forms the reader fills in and sends, and an error page; no JavaScript. The host gives it the network (`HTML::PageLoaderServices`). For HTML you already have in memory, build it with `HTML::ElementBuilder` | `UltraCanvasWebView` | `UltraCanvasWebView.h` (loading alone: `HTMLReader/HTMLPageLoader.h`) |
| A LaTeX formula (equation, matrix, ...) as an element | `UltraCanvasLaTeXView` via `CreateLaTeXView()` | `Plugins/LaTeX/UltraCanvasLaTeXView.h` |
| A LaTeX document (`article`: sections, lists, tables, figures, formulas) as a rich document | `UltraCanvasLaTeXDocumentReader` → `UCRichDocument` → `ToMarkdown()` into a `UltraCanvasTextArea` in Markdown mode; `UCWordDocumentIO::Load` and `UltraCanvasFileLoader::LoadTextDocument` dispatch to it for `.tex` | `Plugins/Documents/LaTeX/UltraCanvasLaTeXDocumentReader.h` |
| A formula inside a line of text you lay out yourself | `UltraCanvasInlineMath` (typeset, measure, draw at a baseline); `UltraCanvasTextArea`'s Markdown mode already does this for `$...$` | `UltraCanvasInlineMath.h` |
| Every glyph in a font file, scrolling, without installing it | `UltraCanvasFontViewer` | `UltraCanvasFontViewer.h` |
| Raw OpenGL | `UltraCanvasGLSurface` | `UltraCanvasGLSurface.h` |
| A 3D mesh from an `.stl` file — shaded, orbited with the mouse (with or without GL) | `UltraCanvasSTLElement` | `Models/STL/UltraCanvasSTLElement.h` |

`UltraCanvasImageElement` is the answer to "I just need to draw a picture" — it
goes through the shared `UCImage` cache, handles scaling modes, SVG and animated
formats, and does not re-decode on every frame the way an ad-hoc
`DrawImage(path, …)` in a `Render()` does.

## Layout and structure

| You need | Element | Header |
|---|---|---|
| A card: header with icon, title, subtitle and a trailing badge, a content area, a row of real buttons at the foot, a clickable surface ([doc](UltraCanvasCard.md)) | `UltraCanvasCard` | `UltraCanvasCard.h` |
| A panel that folds to its header - a download queue, a log, a problems list docked at the bottom, with a chevron, a detail text, header buttons and a resizable top edge ([doc](UltraCanvasCollapsiblePanel.md)) | `UltraCanvasCollapsiblePanel` | `UltraCanvasCollapsiblePanel.h` |
| Group children, scroll them | `UltraCanvasContainer` (scrolling is built in) | `UltraCanvasContainer.h` |
| A standalone scrollbar | `UltraCanvasScrollbar` | `UltraCanvasScrollbar.h` |
| Resizable panes | `UltraCanvasSplitPane`, `UltraCanvasSplitter` | `UltraCanvasSplitPane.h` |
| Tabs | `UltraCanvasTabbedContainer` | `UltraCanvasTabbedContainer.h` |
| A titled frame - also a tool panel's header: a "…" for the topic's dialog, a count or context chip, the header as a focus stop and a drag handle ([doc](UltraCanvasGroupBoxExamples.md)) | `UltraCanvasGroupBox` | `UltraCanvasGroupBox.h` |
| A column of **tool panels** beside a document instead of command tabs and toolbars - one collapsible panel per topic (Clipboard, Font, Paragraph ...), context panels that come in at the top with the selection (Table, Picture) without moving the panel under the pointer, an order the user drags or moves with Ctrl+Up / Ctrl+Down, saved with the open panels as one string, an icon rail with flyouts for a narrow window, F6 / arrow-key navigation ([doc](UltraCanvasToolPanelStack.md)) | `UltraCanvasToolPanelStack` | `UltraCanvasToolPanelStack.h` |
| What a tool panel holds: a wrapping row of 28 × 28 icon tools and toggles with "Bold (Ctrl+B)" tooltips; labelled values (spinner, dropdown, colour swatches) on a form grid, full-width lists and the font picker - each with a getter and a setter, and `Sync()` to show the document's state again ([doc](UltraCanvasToolPanelStack.md#tool-rows)) | `UltraCanvasToolButtonRow`, `UltraCanvasToolValueRows` | `UltraCanvasToolRows.h` |
| A toolbar | `UltraCanvasToolbar` — the height (width, when vertical) you construct it with is a *minimum*: it grows to fit its items rather than clipping them. Items carry badges (`SetItemBadge` / `SetItemBadgeCount` / `SetItemBadgeDot`), can be dragged into a new order (`EnableItemReordering`), `ToolbarOverflowMode::Scroll` scrolls a full bar with the wheel, a chevron over the edge the items continue past (click: a page), and `ToolbarOverflowMode::Menu` moves what does not fit into a chevron button's menu. A separator divides the bar into groups, `groupSpacing` apart. Built from groups of commands the user can show, hide and reorder, kept in the settings: `MaterializeToolbar` ([doc](UltraCanvasToolbarLayout.md)) | `UltraCanvasToolbar.h`, `UltraCanvasToolbarLayout.h` |
| Several tools sharing one slot of a palette or toolbar - the slot shows one, a bar of the whole group folds out while the pointer rests on it, the slot then shows the tool last picked (or always the main one) ([doc](UltraCanvasToolGroupButton.md)) | `UltraCanvasToolGroupButton` (`UltraCanvasToolbar::AddToolGroup`) | `UltraCanvasToolGroupButton.h` |
| A rule or a gap | `UltraCanvasSeparator`, `UltraCanvasSpacer` | matching `*.h` |
| The S-curve between two groups on one bar (a taskbar's system group flowing into its running apps) — one group's colour up to the curve, the next group's after it ([doc](UltraCanvasWaveSeparator.md)) | `UltraCanvasWaveSeparator` | `UltraCanvasWaveSeparator.h` |
| What a picture will look like in the file it is saved as: a square part enlarged 1 to 5 times, a small map of the whole to choose the part on, and the file's size ([doc](UltraCanvasExportPreview.md)) | `UltraCanvasExportPreview` | `UltraCanvasExportPreview.h` |
| A sample of a line at a width in screen pixels, beside a line width field: the width at the view's zoom, in the line's colour ([doc](UltraCanvasStrokePreview.md)) | `UltraCanvasStrokePreview` | `UltraCanvasStrokePreview.h` |

Positioning inside a container is the CSS layout engine's job (`layout` /
`layoutItem` — see [CSSLayout.md](../CSSLayout.md)), not manual arithmetic on
`SetBounds`.

## Navigation and data views

| You need | Element | Header |
|---|---|---|
| The navigation column of a window: sections of items with icon, label and badge, one selected, keyboard and wheel, a compact icons-only mode ([doc](UltraCanvasSidebarNavigation.md)) | `UltraCanvasSidebarNavigation` | `UltraCanvasSidebarNavigation.h` |
| Menu bar, popup and context menus | `UltraCanvasMenu` (+ `MenuBuilder`, `MenuItemData`) | `UltraCanvasMenu.h` |
| Editable menus and toolbars - one editor for a program's menus and its toolbars' groups, from one command catalogue ([doc](UltraCanvasCommandConfigWidget.md)); `ShowCommandConfigDialog` opens it in a window | `UltraCanvasCommandConfigWidget` (was `UltraCanvasMenuConfigWidget`, an alias) | `UltraCanvasCommandConfigWidget.h` |
| Translations - every set an application's texts come from (its own, the base sets it takes, Standard) in one grid with a column per set; edit, take / promote / demote / merge the sets, Undo, save into the source tree or the settings folder, export, draft ([doc](UltraCanvasLocalisationEditor.md)); `ShowLocalisationEditorDialog` opens it on the running application | `UltraCanvasLocalisationEditor` (+ `LocalisationWorkspace`, the model without UI) | `UltraCanvasLocalisationEditor.h` |
| Path bar | `UltraCanvasBreadcrumb` | `UltraCanvasBreadcrumb.h` |
| Page selector | `UltraCanvasPagination` | `UltraCanvasPagination.h` |
| List **or table** — `UltraCanvasListView` is the multi-column, virtualised, model-driven one (`IListModel` + `ListColumnDef` + delegates; `SetShowHeader(true)` gives resizable columns, header tooltips and a sort indicator; sort and filter it with [`UltraCanvasListSortFilterProxy`](UltraCanvasListSortFilterProxy.md)); tree; multi-column tree ([`UltraCanvasColumnsTreeView`](UltraCanvasTreeViewExamples.md#columnar-layout-ultracanvascolumnstreeview): aligned Name / Type / Value columns with a header band, resizable boundaries and section-header rows); sheet | `UltraCanvasListView`, `UltraCanvasTreeView`, `UltraCanvasColumnsTreeView`, `UltraCanvasSpreadsheet` | matching `*.h` |
| A spreadsheet pivot table's field list - the source's fields, its rows, columns, values and filters, each value's summary and show-as, each field's order, grouping, subtotals and items, the totals; in a dialog (`ShowSpreadsheetPivotDialog`) or beside the grid ([doc](UltraCanvasSpreadsheetExamples.md#pivot-tables)) | `UltraCanvasSpreadsheetPivotPanel` | `UltraCanvasSpreadsheetPivotPanel.h` |
| Folder contents / file browsing | `UltraCanvasFilerWidget` | `UltraCanvasFilerWidget.h` |
| System information (CPU, GPU, NPU, memory, drives, network, USB, Bluetooth) | `UltraCanvasHardwareInfoPanel` | `UltraCanvasHardwareInfoPanel.h` |
| The desktop message centre: every chat, mail and notification on the UltraMessage feed, with sources, filters, search and the notification's actions ([doc](UltraCanvasMessageCenter.md)) | `UltraCanvasMessageCenter` | `Plugins/UltraMessage/UltraCanvasMessageCenter.h` |

## Pickers, dialogs and feedback

| You need | Element | Header |
|---|---|---|
| Colour (wheel, SV area, hue × lightness field or colour + intensity sliders; optional design selector) | `UltraCanvasColorPicker` | `UltraCanvasColorPicker.h` |
| A colour out of a small palette (a strip of swatches, sized to the space it gets) | `UltraCanvasColorSwatchBar` | `UltraCanvasColorSwatchBar.h` |
| Palette rows under a colour picker - add schemes from the Palette manager (a draggable popup; up to 256-colour GIF palettes), make palettes of your own, remove rows, set an entry with a right click, flood the picker with a hovered swatch | `UltraCanvasColorPaletteManager` ([doc](UltraCanvasColorPaletteManager.md)) | `UltraCanvasColorPaletteManager.h` |
| A person's profile picture: a square picture in a circle or the initials on a colour their id picks; editable, it chooses a picture, places it in a crop dialog (drag, zoom) and writes the square; the profile page's row with Choose / Change and Remove; the cropper on its own | `UltraCanvasProfilePicture`, `UltraCanvasProfilePictureEditor`, `UltraCanvasProfilePictureCropper` ([doc](UltraCanvasProfilePicture.md)) | `UltraCanvasProfilePicture.h` |
| Date, date range, month grid | `UltraCanvasDatePicker`, `UltraCanvasDateRangePicker`, `UltraCanvasCalendarView` | `UltraCanvasDatePicker.h` |
| Time, clock face | `UltraCanvasTimePicker`, `UltraCanvasTimeClockView` | `UltraCanvasTimePicker.h` |
| Modal dialog — message + Markdown details, role-styled footer buttons, `AddDialogElement` / `AddFooterElement` for elements of your own; the window fits its height to the text and widens to a footer row (a checkbox and four labelled buttons) that needs more than the configured width; `ModalDialogStyle` carries the message, details and button font sizes so a host at one UI size gets dialogs at that size; `SetFollowTheme(true)` colours the dialog from the framework theme (`UltraCanvasTheme`) | `UltraCanvasModalDialog` | `UltraCanvasModalDialog.h` |
| The page an application shows with nothing open yet - title, why this page, the entries opened last as buttons, the open action, a section of the app's own fields for a new thing, a status line; `PreferredHeight()` sizes the window ([doc](UltraCanvasStartPage.md)) | `UltraCanvasStartPage` | `UltraCanvasStartPage.h` |
| A word processor's dialogs over an `UltraCanvasRichTextEdit` - page setup, paragraph, named styles, table properties, a picture's alt text and wrapping, table of contents, caption, cross-reference, footnote, a comment and the list of comments ([doc](UltraCanvasRichTextEdit.md#document-dialogs)) | `ShowPageSetupDialog`, `ShowParagraphDialog`, `ShowStylesDialog`, `ShowTablePropertiesDialog`, `ShowPictureDialog`, `ShowContentsDialog`, `ShowCaptionDialog`, `ShowCrossReferenceDialog`, `ShowNoteDialog`, `ShowCommentDialog`, `ShowCommentsDialog` | `UltraCanvasRichTextEditDialogs.h` |
| Pick a file type to create, from a filterable list | `UltraCanvasNewDocumentDialog` (`CreateNewDocumentDialog`; call `Initialize()` after constructing) | `UltraCanvasNewDocumentDialog.h` |
| The Script Editor of an application with UltraScript: a script to type, open, save, run and stop, its output, the reference, the three syntaxes - and the list of which application may control which ([doc](UltraCanvasScriptWindow.md)) | `UltraCanvasScriptWindow`, `UltraCanvasScriptPermissionsWindow` | `UltraCanvasScriptWindow.h` |
| Progress of a long operation (ring + percentage + Cancel) | `UltraCanvasProgressDialog` | `UltraCanvasProgressDialog.h` |
| A service needs an AI model that is not on this computer: offer the local runtime's models that fit, download the chosen one with its engine, progress, then carry on (the UltraAI module's dialog; link `UltraAI_UI`) | `UltraAI::UltraAILocalModelDialog` (`Show`, `NeedsInstall`) | `UltraAI/ui/include/UltraAILocalModelDialog.h` |
| "Working on it" with no percentage — a turning ring, two counter-turning rings, swelling dots, a sliding bar, a pulsing circle or a ring of circling dots (`BusyIndicatorKind`) for a status line, a row or a button (not a spin box: that is `UltraCanvasSpinner`) | `UltraCanvasBusyIndicator` (`CreateBusyIndicator`) | `UltraCanvasBusyIndicator.h` |
| A gauge: speedometer, ring, battery, thermometer, LED/segmented bar — and `GaugeMode::LinearBar`, the progress bar for a status line, a row or a panel footer; a small ring marker of 12-40 px in a row (`CircularRing` with `SetRingCompact`, `SetRingValueText(false)`); **a clock that keeps time**, in eleven designs (`GaugeMode::AnalogClock` with `SetClockDesign`) | `UltraCanvasGaugeDiagramElement` (`CreateGaugeDiagramElement`) | `Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h` |
| Open / save a file or pick a folder (filters as a dropdown or as toggle buttons), prompt for a value | `UltraCanvasFileDialog` ([doc](UltraCanvasFileDialog.md)), `UltraCanvasInputDialog` — the ULTRA OS system dialogs ([doc](UltraCanvasSystemDialogs.md)) | `UltraCanvasModalDialog.h` |
| Native OS file, message and print dialog | `UltraCanvasNativeDialogs` ([doc](UltraCanvasSystemDialogs.md)) | `UltraCanvasNativeDialogs.h` |
| The icon of a file about to be saved, dragged onto a folder of the window to choose where it goes (the RISC OS save box's icon; the Save dialog has a big one left of its name and type, "Drag to Folder" under it) | `UltraCanvasFileDragIcon` (`CreateFileDragIcon`; [doc](UltraCanvasFileDialog.md#the-file-icon)) | `UltraCanvasFileDragIcon.h` |
| The proxy every application connects through - the system's (the default), none, or HTTP / SOCKS with exceptions and a sign-in, Check connection; one setting (`Proxy.conf`) for every application ([doc](UltraCanvasProxySettings.md)); `MakeProxySettingsPage` is its page for a settings window | `ShowProxySettingsDialog`, `MakeProxySettingsPage` (`ProxySettings`, the setting without UI) | `UltraCanvasProxySettingsDialog.h` |
| The theme of one application - System (the desktop's), Light or Dark, whatever the desktop shows - applied at once and kept for the next start (`UltraCanvasApplication::SetAppLook`, `Appearance.<App>.conf`); as a dropdown, a segmented control, a "Theme" submenu, a settings page or a dialog ([doc](UltraCanvasAppLookChoice.md)) | `CreateAppLookDropdown`, `CreateAppLookSegments`, `AppLookMenuItem`, `MakeAppLookPage`, `MakeAppLookRow`, `ShowAppLookDialog` | `UltraCanvasAppLookChoice.h` |
| How a tab strip looks - filled or outlined capsules, boxes, a line below or above the open tab, rounded tabs, each in the theme's colours - and the gallery a settings page lets a person pick one from, every design shown by an example ([doc](UltraCanvasTabDesign.md)) | `ApplyTabDesign`, `CreateTabDesignPicker`, `MakeTabDesignPage`, `TabDesignId`, `TabDesignFromId` | `UltraCanvasTabDesign.h` |
| One file format's save settings (JPEG quality, PNG compression, TIFF codec ...), kept for every application - and, for a picture, the size to write it at this once | `UltraCanvasFileLoader::ShowSaveSettingsDialog` ([doc](UltraCanvasFileDialog.md#save-settings)) | `UltraCanvasFileLoader.h` |
| Edit an image's tone curves (per channel, over a histogram) | `UltraCanvasCurvesDialog` | `dialogs/UltraCanvasCurvesDialog.h` |
| Save a bitmap with per-format options - opened on the format's save settings (and the format the file name has), which Save stores back | `UltraCanvasImageExportDialog` ([save settings](UltraCanvasFileDialog.md#save-settings)) | `dialogs/UltraCanvasImageExportDialog.h` |
| Show a file's metadata (Markdown or plain text) | `UltraCanvasMetadataDialog`, `ShowMetadataDialog()` — entries from `PixelFX::Header::MetadataToText()` ([doc](UltraCanvasMetadataDialog.md)) | `dialogs/UltraCanvasMetadataDialog.h` |
| Turn a 3D model into a bitmap, letting the user frame the view first | `UltraCanvasModelViewDialog`, `ShowModelViewDialog()` ([doc](UltraCanvasModelViewDialog.md)) | `dialogs/UltraCanvasModelViewDialog.h` |
| A "caption: control" form whose captions line up and still fit a translation | `CreateFormGrid` / `AddFormRow` / `AddFormWideRow` ([doc](UltraCanvasFormLayout.md)) | `UltraCanvasFormLayout.h` |
| Let the person choose an area of the screen - a rectangle dragged or a window clicked over the frozen, dimmed screen - for a screenshot or a recording; `UltraCanvasScreenAreaSelection` is its marquee ([doc](UltraCanvasScreenAreaPicker.md)) | `UltraCanvasScreenAreaPicker`, `UltraCanvasScreenAreaSelection` | `UltraCanvasScreenAreaPicker.h` |
| A map of a place - OpenStreetMap's tiles, dragged, zoomed, a pin put by a click; `DrawMap` draws one into any rectangle (a card in a list's row) ([doc](UltraCanvasMapView.md)) | `UltraCanvasMapView`, `DrawMap` | `UltraCanvasMapView.h` |
| Hover help | `UltraCanvasTooltipManager` (+ `TooltipContent`) | `UltraCanvasTooltipManager.h` |
| Startup splash (logo, version, "GUI by" attribution, timeout) | `UltraCanvasSplashScreen` | `UltraCanvasSplashScreen.h` |
| A notification on screen (a toast: app, summary, body, action buttons, close) - and `UltraCanvasNotificationToastHost`, which draws the UltraMessage notifications nothing else draws, stacked in a screen corner. For the desktop shell only: an application posts a `system.notification` instead ([doc](UltraCanvasNotificationToast.md)) | `UltraCanvasNotificationToast` | `Plugins/UltraMessage/UltraCanvasNotificationToast.h` |

## Charts, diagrams and codes — the plugin elements

These live under `UltraCanvas/include/Plugins/` and are built into the same
library; an application includes the header and adds the element like any
other. They were missing from this page for a long time, which is exactly the
trap it exists to close: a progress bar was written from scratch in 2026-09
because `GaugeMode::LinearBar` was not listed here, and nothing else on this
page suggested that the answer was a *gauge*. **Search this section before
drawing a graph, a diagram, a gauge or a code by hand.**

Each takes its data through setters and renders itself; most have a
`Create<Name>(…)` factory beside the class. Several have a doc of their own —
`grep -l <Class> Docs/UltraCanvas/*.md`.

### Charts — `Plugins/Charts/`

| You need | Element | Header |
|---|---|---|
| Line, bar, scatter, area — the four basics | `UltraCanvasLineChartElement`, `UltraCanvasBarChartElement`, `UltraCanvasScatterPlotElement`, `UltraCanvasAreaChartElement` | `Plugins/Charts/UltraCanvasSpecificChartElements.h` |
| Parts of a whole: pie, donut, 3D pie | `UltraCanvasPieChartElement` | `Plugins/Charts/UltraCanvasPieChart.h` |
| Parts of a whole, nested: sunburst, treemap, layered proportional areas | `UltraCanvasSunburstChart`, `UltraCanvasTreeMapElement`, `UltraCanvasNestedAreaChart` | `Plugins/Charts/UltraCanvasSunburstChart.h`, `Plugins/Diagrams/UltraCanvasTreeMapElement.h`, `Plugins/Charts/UltraCanvasNestedAreaChart.h` |
| Three variables at once (x, y, size): XY bubbles, packed bubbles, bubble matrix | `UltraCanvasBubbleChartElement` | `Plugins/Charts/UltraCanvasBubbleChart.h` |
| A staged process that shrinks step by step | `UltraCanvasFunnelChart` | `Plugins/Charts/UltraCanvasFunnelChart.h` |
| A static hierarchy whose levels are parts of a whole | `UltraCanvasPyramidChart` | `Plugins/Charts/UltraCanvasPyramidChart.h` |
| A running total built from ups and downs | `UltraCanvasWaterfallChartElement` | `Plugins/Charts/UltraCanvasWaterfallChart.h` |
| Two paired values per category (before / after) | `UltraCanvasDumbbellChart` | `Plugins/Charts/UltraCanvasDumbbellChart.h` |
| Values either side of a centre: likert scales, demographics | `UltraCanvasDivergingBarChart`, `UltraCanvasPopulationChart` | `Plugins/Charts/UltraCanvasDivergingBarChart.h`, `Plugins/Charts/UltraCanvasPopulationChart.h` |
| 100% stacked columns of *different widths* (Marimekko / mosaic) | `UltraCanvasMekkoChartElement` | `Plugins/Charts/UltraCanvasMekkoChart.h` |
| Mixes of three parts that add up to 100 % - vote shares, soil texture, alloys - as points in a triangle (ternary plot) | `UltraCanvasTernaryChart` | `Plugins/Charts/Engine/Charts/UltraCanvasTernaryChart.h` |
| A picture's histogram: how many pixels have each level of red, green and blue (overlaid or one channel) or luminosity, beside a photo | `UltraCanvasHistogramChart` | `Plugins/Charts/Engine/Charts/UltraCanvasHistogramChart.h` |
| How a value is spread in each of many groups, as overlapping curves one row each - ratings per word, times of day per activity (a ridgeline chart or joyplot) | `UltraCanvasRidgelineChart` | `Plugins/Charts/Engine/Charts/UltraCanvasRidgelineChart.h` |
| A time series wound one period per turn, so a daily, weekly or yearly rhythm lines up (a spiral plot) | `UltraCanvasSpiralChart` | `Plugins/Charts/Engine/Charts/UltraCanvasSpiralChart.h` |
| Many measures per item: radar, or parallel coordinates | `UltraCanvasRadarChartElement`, `UltraCanvasParallelCoordinateChartElement` | `Plugins/Charts/UltraCanvasRadarChartElement.h`, `Plugins/Charts/UltraCanvasParallelCoordinateChart.h` |
| Angle / radius space: polar series, radial bars, activity rings, ringed infographic | `UltraCanvasPolarChart`, `UltraCanvasRadialBarChart`, `UltraCanvasCircularProgressChart`, `UltraCanvasCircularInfoGraphic` | matching `Plugins/Charts/*.h` |
| A matrix of values as colour: heatmap, hexbin, contribution calendar | `UltraCanvasHeatmapChartElement`, `UltraCanvasHexbinChartElement`, `UltraCanvasCalendarHeatmapElement` | `Plugins/Charts/UltraCanvasHeatmapChart.h`, `Plugins/Charts/UltraCanvasHexbinChart.h`, `Plugins/Charts/UltraCanvasCalendarHeatmap.h` |
| The spread of individual points (strip / jitter plot, with box or violin overlay) | `UltraCanvasJitterPlotElement` | `Plugins/Charts/UltraCanvasJitterPlotElement.h` |
| A scalar field: isolines and filled bands, or a shaded 3D height field | `UltraCanvasContourChartElement`, `UltraCanvasContourSurface3DElement` (`UltraCanvasContourSurfaceGLElement` for depth-tested GL) | `Plugins/Charts/UltraCanvasContourChart.h`, `Plugins/Charts/UltraCanvasContourSurface3D.h`, `Plugins/Charts/UltraCanvasContourSurfaceGL.h` |
| An (x, y, z) point cloud in an orbitable axes box | `UltraCanvasScatterPlot3DElement` | `Plugins/Charts/UltraCanvasScatterPlot3D.h` |
| Audio as time × frequency (STFT) | `UltraCanvasSpectrogramElement` | `Plugins/Charts/UltraCanvasSpectrogram.h` |
| OHLC candlesticks with volume | `UltraCanvasFinancialChartElement` | `Plugins/Charts/UltraCanvasFinancialChart.h` |
| A two-axis strategic grid: SWOT, BCG, Eisenhower, risk / priority | `UltraCanvasQuadrantChart` | `Plugins/Charts/UltraCanvasQuadrantChart.h` |
| Flows between categories arranged on a circle | `UltraCanvasChordChart` | `Plugins/Charts/UltraCanvasChordChart.h` |
| A project schedule: task table, dependencies, milestones, critical path | `UltraCanvasGanttChartElement` | `Plugins/Charts/UltraCanvasGanttChart.h` |
| A Kanban board, and the cumulative flow diagram over its history | `UltraCanvasKanbanBoardElement`, `UltraCanvasCumulativeFlowChartElement` | `Plugins/Charts/UltraCanvasKanbanBoard.h`, `Plugins/Charts/UltraCanvasCumulativeFlowChart.h` |
| Milestones and spans on a real date axis | `UltraCanvasTimelineChart` | `Plugins/Charts/UltraCanvasTimelineChart.h` |
| Any of the charts above **on the chart engine** — themes, measured layout, solved labels, tooltips, Vertical / Horizontal / Polar — compared with the legacy ones on the demo's *Chart Engine Comparison* page (`UltraCanvasEngineCharts.md`) | line / area / stacked area / cumulative flow `UltraCanvasEngineLineChart`; scatter and bubble `UltraCanvasEngineScatterChart`; columns and bars (side by side, stacked, per cent, lying down) `UltraCanvasEngineBarChart`; `UltraCanvasEngineWaterfallChart`; Likert / tornado / population pyramid `UltraCanvasEngineDivergingBarChart`; `UltraCanvasEngineDumbbellChart`; candlestick / OHLC / Heikin-Ashi `UltraCanvasEngineFinancialChart`; `UltraCanvasEngineHeatmapChart`; `UltraCanvasEngineMekkoChart`; `UltraCanvasEngineRadarChart`; `UltraCanvasEngineRadialBarChart`; pie / donut `UltraCanvasEnginePieChart`; `UltraCanvasEnginePolarChart` | `Plugins/Charts/Engine/Charts/UltraCanvasEngine<Name>Chart.h` |
| **A chart type that does not exist yet** — derive, do not paint | `UltraCanvasChartEngineElement` (three-phase engine; implement phase 2) or `UltraCanvasChartElementBase` | `Plugins/Charts/Engine/UltraCanvasChartEngineElement.h`, `Plugins/Charts/UltraCanvasChartElementBase.h` |

### Diagrams — `Plugins/Diagrams/`

| You need | Element | Header |
|---|---|---|
| Boxes and arrows: a flow chart (with a shape palette for editing) | `UltraCanvasFlowChart`, `UltraCanvasFlowChartPalette` | `Plugins/Diagrams/UltraCanvasFlowChart.h`, `Plugins/Diagrams/UltraCanvasFlowChartPalette.h` |
| Blocks in 3D isometric | `UltraCanvasBlockDiagram` | `Plugins/Diagrams/UltraCanvasBlockDiagram.h` |
| A graph / network, or a node editor whose nodes are panels with typed sockets | `UltraCanvasNodeDiagram`, `UltraCanvasCompositorDiagram` | `Plugins/Diagrams/UltraCanvasNodeDiagram.h`, `Plugins/Diagrams/UltraCanvasCompositorDiagram.h` |
| UML: classes, or a sequence | `UltraCanvasClassDiagram`, `UltraCanvasSequenceDiagram` | `Plugins/Diagrams/UltraCanvasClassDiagram.h`, `Plugins/Diagrams/UltraCanvasSequenceDiagram.h` |
| A database schema (Chen, Chen min-max/ISO, Crow's Foot) | `UltraCanvasERDiagram` | `Plugins/Diagrams/UltraCanvasERDiagram.h` |
| SysML requirements with traceability and coverage | `UltraCanvasRequirementDiagram` | `Plugins/Diagrams/UltraCanvasRequirementDiagram.h` |
| A PERT network | `UltraCanvasPertChart` | `Plugins/Diagrams/UltraCanvasPertChart.h` |
| A mind map | `UltraCanvasMindMap` | `Plugins/Diagrams/UltraCanvasMindMap.h` |
| A tree: clustering / phylogenetic, or a Gource-style radial filesystem | `UltraCanvasDendrogram`, `UltraCanvasGourceTree` | `Plugins/Diagrams/UltraCanvasDendrogram.h`, `Plugins/Diagrams/UltraCanvasGourceTree.h` |
| A repository history as lanes or git-flow swimlanes | `UltraCanvasGitGraph` | `Plugins/Diagrams/UltraCanvasGitGraph.h` |
| Flow volumes splitting and merging | `UltraCanvasSankeyDiagram` | `Plugins/Diagrams/UltraCanvasSankey.h` |
| Nodes on a baseline joined by arcs | `UltraCanvasArcDiagram` | `Plugins/Diagrams/UltraCanvasArcDiagram.h` |
| Area-proportional rooms and their adjacencies (space planning) | `UltraCanvasAdjacencyDiagram` | `Plugins/Diagrams/UltraCanvasAdjacencyDiagram.h` |
| Two to four item sets crossed in an L, T, X or Y, a QFD House of Quality, or three at once in a C (cube), cells marked from a scale | `UltraCanvasMatrixDiagram` | `Plugins/Diagrams/UltraCanvasMatrixDiagram.h` |
| Set overlap and containment (Venn / Euler) | `UltraCanvasVennDiagramElement` | `Plugins/Diagrams/UltraCanvasVennDiagram.h` |
| Words sized by frequency, optionally inside a shape or image mask | `UltraCanvasWordCloudElement` | `Plugins/Diagrams/UltraCanvasWordCloudDiagram.h` |
| Seats by party: hemicycle, circle, Westminster benches, grid | `UltraCanvasParliamentDiagram` | `Plugins/Diagrams/UltraCanvasParliamentDiagram.h` |
| The four-panel SWOT infographic | `UltraCanvasSWOTDiagram` | `Plugins/Diagrams/UltraCanvasSWOTDiagram.h` |
| A grid of named categories where two rated axes cross: a 9-box talent grid, performance vs potential, a performance management matrix, skill / will | `UltraCanvasPerformanceMatrix` | `Plugins/Diagrams/UltraCanvasPerformanceMatrix.h` |
| Cause and effect (Ishikawa / fishbone) | `UltraCanvasFishboneDiagram` | `Plugins/Diagrams/UltraCanvasFishboneDiagram.h` |
| A hub with a ring of labelled nodes and satellites | `UltraCanvasCircleDiagram` | `Plugins/Diagrams/UltraCanvasCircleDiagram.h` |
| A narrative timeline along a decorative path (**not** date-accurate — that is `UltraCanvasTimelineChart`) | `UltraCanvasTimelineDiagram` | `Plugins/Diagrams/UltraCanvasTimelineDiagram.h` |
| A bit-accurate map of a protocol data unit | `UltraCanvasPacketDiagram` | `Plugins/Diagrams/UltraCanvasPacketDiagram.h` |
| A ticker board: labels, values and changes crawling across a band without end, set in a font or lit on a 5x7 LED dot grid - a stock ticker, a headline crawl, an LED sign | `UltraCanvasTickerBoard` (`CreateTickerBoard`, `MakeTickerQuote`) | `Plugins/Diagrams/UltraCanvasTickerBoard.h` |
| A gauge, **and the framework's progress bar** | `UltraCanvasGaugeDiagramElement` — see *Pickers, dialogs and feedback* above | `Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h` |

### Codes and documents

| You need | Element | Header |
|---|---|---|
| A QR code | `UltraCanvasQRCode` | `Plugins/QRCode/UltraCanvasQRCode.h` |
| A 1D barcode (EAN, UPC, Code 39/128, ITF, Codabar …) with its human-readable line | `UltraCanvasBarcodeElement` ([doc](UltraCanvasBarcodeElement.md)) | `Plugins/Barcode/UltraCanvasBarcodeElement.h` |
| A PDF on its own, with thumbnail strip, zoom and search-hit overlay (`UltraCanvasMediaViewer` embeds this for `.pdf`) | `UltraCanvasPDFView` | `Plugins/Documents/UltraCanvasPDFView.h` |
| Markdown rendered as a standalone display (`UltraCanvasTextArea`'s Markdown mode is the editable route) | `UltraCanvasMarkdownDisplay` | `Plugins/Text/UltraCanvasMarkdown.h` |

The vector format plugins (`UltraCanvasCDRElement`, `UltraCanvasEPSElement`,
`UltraCanvasXARElement`) are **not** in these tables on purpose: they are
decoders behind `UltraCanvasVectorElement` and `UltraCanvasImageElement`, which
are what an application reaches for. An SVG has no element of its own either:
`UltraCanvasImageElement` shows it (through librsvg, or the Vector plugin's
reader where libvips has no SVG loader). Same for
the LaTeX and STL elements, listed under *Text, images and media* above.

## Module widgets — Smart Home

The Smart Home module's widgets (`SmartHome/ui`, library `SmartHomeUI`) are
not framework elements - they are built **out of** the elements above, and
are listed here so nobody writes a second light switch or thermostat panel.
Each drives its device through `SmartHomeAPI` and reports through its own
callback; each has getters for the elements inside it. More
in [the module's overview](../Modules/Smarthome/README.md).

| You need | Widget | Built from | Header |
|---|---|---|---|
| A dashboard of the home's devices: grid, rooms, list, scenes, automations, network | `SmartHomePanel` | segmented control, text input, button, the cards below, list view, `SmartHomeNetworkTopology` | `UltraCanvasSmartHomePanel.h` |
| One device or scene as a press target | `SmartHomeDeviceCard`, `SmartHomeSceneCard` | drawn tiles | `UltraCanvasSmartHomePanel.h` |
| A light's on/off, brightness, colour temperature, colour and presets | `SmartHomeLightControl` | switch, sliders, colour picker, colour swatch bar | `UltraCanvasSmartHomeDeviceControl.h` |
| A thermostat's target and mode | `SmartHomeThermostatControl` | ring gauge, spinner, segmented control | same |
| A lock with its battery and activity | `SmartHomeLockControl` | button, gauge bar, list view | same |
| A blind's position, tilt and presets | `SmartHomeBlindControl` | buttons, sliders, a drawn preview | same |
| A sensor's reading and its recent history | `SmartHomeSensorDisplay` | labels, line chart (`SensorHistoryMinimumSpan` floors its axis) | same |
| A device's details with its control | `SmartHomeDeviceDialog` | labels, buttons, the control above | same |
| Adding a device | `SmartHomePairingWizard` | buttons, gauge bar | same |
| Editing a scene or an automation | `SmartHomeSceneEditor`, `SmartHomeAutomationEditor` | text input, list views, dropdown, switch, buttons | `UltraCanvasSmartHomeAdvancedWidgets.h` |
| The radio network as a graph | `SmartHomeNetworkTopology` | `UltraCanvasNodeDiagram`, segmented control, dropdown | same |
| Power and energy use | `SmartHomeEnergyMonitor` | line chart, segmented control, labels | same |
| Timed events by day, week or as a list | `SmartHomeScheduler` | segmented controls, list view, buttons, a drawn week grid | same |
| A group of devices switched together | `SmartHomeGroupControl` | buttons, sliders, list view, dropdown | same |

## Creating them

Widgets are `std::shared_ptr`-managed. Use the `Create*` factory where one
exists:

```cpp
auto name   = CreateTextInput("archive-name", 0, 0, 240, 26);
auto shot   = CreateImageFromFile("preview", 0, 0, 320, 240, "poster.png");
auto accept = CreateButton("ok", 0, 0, 104, 30, "Compress");
```

An element that belongs to a self-rendered view is added as a child of it and
positioned each frame with `UltraCanvasContainer::PlaceChildAt(child, rect)` —
**not** `SetBounds()`, which writes only `finalBounds` and is undone by the next
layout pass. Getting that wrong is subtle rather than obvious: a text input
re-clamps its horizontal scroll when its width changes, so an editor placed with
`SetBounds()` renders scrolled to the tail of its own value. See
`UltraCanvasFilerWidget`'s rename editor and compress dialog, the pickers'
fields and the spreadsheet's cell editor for the pattern.

## The two legitimate exceptions

1. **Self-rendered views.** A widget that draws thousands of cells itself —
   `UltraCanvasFilerWidget`, `UltraCanvasAlbum`, `UltraCanvasListView`, the
   chart and diagram plugins — paints its *content* directly, because creating
   an element per cell would not scale. That licence covers the content only:
   as soon as such a view needs an editable field, a button or a picker, it adds
   a real element as a child rather than painting a fake one.
2. **The element itself.** `UltraCanvasTextInput` owns a buffer and a caret
   because it *is* the text input.

Anything else that reaches for raw drawing to make a control is a bug report
waiting to be filed.

## Enforcement

`scripts/check_ui_reuse.py` looks for the shapes that are almost always
wrong — a private edit buffer plus caret fed from a `KeyDown` handler, a
`Draw*Button(IRenderContext*, …, bool hovered)` painter, and what makes one
scrollbar differ from the others: a function that fills a scrollbar's thumb
itself instead of calling the painter (`UltraCanvasScrollbarPainter.h`), a
layout that reads `trackSize` where `ScrollbarStyle::Gutter()` is the room
beside the content, an application's own theme that takes the host's fonts
(`TakeHostFonts`) and not its scrollbars (`TakeHostShape`) — and CI runs it on
every pull request:

```bash
python3 scripts/check_ui_reuse.py            # report
python3 scripts/check_ui_reuse.py --strict   # what CI runs
```

`scripts/ui_reuse_baseline.txt` records controls that predate the check —
it is **empty**, because every control in the tree is now built from an
element, and the intent is that it stays empty. Do not add to it to silence a
finding. A genuine exception is declared in the source instead, with a reason:

```cpp
// ui-reuse-exempt: the treemap paints its own cells; there is no element per cell.
```

A reason that does not name the scrollbar does not free the file to draw one.

## When the element does not exist

Add it under `UltraCanvas/{include,core}` — or `UltraCanvas/include/Plugins/`
for a chart, diagram or document view — with a doc in `Docs/UltraCanvas/`, a
row in the tables above, and a changelog entry. A one-off painted into a single
dialog helps one screen; an element helps every caller and gets the keyboard,
focus and theming behaviour right once.

**Its destructor may run after its window's.** A window releases its elements
last, from the base classes' destructors, once its own has finished. It has
each of them forget it first (`ForgetDestroyedWindow`), so an element going
down with its window finds `GetWindow()` null and must take nothing off it: no
event filter, overlay or popup to unregister, since they all went with the
window. An element kept alive elsewhere, after its window is destroyed, names
no window either. An element whose `SetWindow` hands the window to a part that
is not among its children - a popup list, a calendar, its own scrollbars -
overrides `ForgetDestroyedWindow` to pass it on to the same parts, as
`UltraCanvasContainer`, `UltraCanvasDropdown` and `UltraCanvasDatePicker` do.

**Nor is its destructor the place to leave a window that stays open.** An
element taken out of its window (`RemoveChild`, `ClearChildren`) is given
`SetWindow(nullptr)` first, so its destructor finds `GetWindow()` null here
too. What it registered on the window with a callback that captures it - an
event filter above all - is taken off in an override of `SetWindow`, before the
base class's, as `UltraCanvasToolbar`, `UltraCanvasMediaViewer`,
`UltraCanvasFilerWidget` and `UltraCanvasColorPicker` do; left on, it is called
with the freed element on the next event. The keyboard focus and a drag overlay
(`SetDragOverlay`) name their element, so the base class gives those back.

**What it opens may outlive it.** The application keeps an open window on its
own, so a window or dialog opened by an object stays when the object goes. One
that owns its window closes it in its destructor, as `UltraCanvasImageViewer`,
`UltraCanvasMediaViewerWindow` and `SlideShowWindows` do. The answer to a dialog,
a timer or a posted task checks that the element is still there before it
touches it:

```cpp
class NoteBox : public UltraCanvasContainer {
public:
    using UltraCanvasContainer::UltraCanvasContainer;
    void WriteTo(const std::string& path);
    void SaveAs() {
        std::weak_ptr<UltraCanvasUIElement> here = weak_from_this();
        UltraCanvasFileLoader::SaveFileDialog(FileDialogOptions(),
            [this, here](DialogResult result, const std::string& path) {
                if (here.expired()) return;   // gone with its dialog open
                if (result == DialogResult::OK) WriteTo(path);
            });
    }
};
```

**The row is not optional.** `scripts/check_element_catalogue.py` fails when an
element in the tree is not named on this page, because a page with holes in it
is worse than no page: it is read as a complete answer to "does this already
exist?", and a hole reads as "no". A class that genuinely is not something a
caller reaches for — a base to derive from, a format decoder behind one of the
elements above — goes in `scripts/element_catalogue_exempt.txt` with its
reason.
