# UltraCanvas API — YouTube Info Text: Complex UI Elements

Title, description, chapters and tags for the YouTube upload of the episode
"Complex UI Elements" (narration:
[`Docs/VideoScripts/UltraCanvas-ComplexUIElements-VideoScript.md`](../VideoScripts/UltraCanvas-ComplexUIElements-VideoScript.md)).
Everything between the `---` lines of "Description" is pasted into the
YouTube description box as it is (about 3,800 characters; YouTube allows
5,000).

The chapter times are **estimates** from the narration (about 140 words a
minute, 9:20 in all). Replace them with the real times from the finished
edit before publishing: YouTube needs the first chapter at `0:00`, at least
three chapters, and each at least 10 seconds long.

---

## Title (pick one, at most 100 characters)

1. UltraCanvas C++ GUI: Code Editor, Tree View, Spreadsheet & List View | Complex UI Elements
2. Cross-Platform C++20 GUI — Complex UI Elements in UltraCanvas
3. Build a Code Editor, Spreadsheet and File Tree in C++ with UltraCanvas

---

## Description

---

A code editor with syntax highlighting, a file-explorer tree, a complete
spreadsheet and a model-view list — four complex UI components of
UltraCanvas, the cross-platform C++20 GUI framework, shown live in the
UltraCanvas Demo application.

🔹 ABOUT ULTRACANVAS

UltraCanvas is a modern, modular UI and rendering framework for C++20 and
the graphical foundation of ULTRA OS. Its idea is simple: one codebase, one
API — running natively on Windows, Linux, macOS, BSD, WebAssembly and
ULTRA OS.

• One unified API for windows, rendering and events. The platform code —
X11 and Cairo on Linux, Direct2D on Windows, Core Graphics on macOS — is
kept apart behind it, so your application never touches it.
• A complete UI toolkit: from buttons, labels and text fields to layout
containers, charts, diagrams, document viewers and full editing engines.
• Plain C++ all the way: every element is created in code, arranged with
layout containers and wired up with simple callbacks — no separate markup
language, no code generator.
• Many file formats built in: bitmap and vector images, office documents,
PDF and more, loaded and saved through one file loader.
• Open source under the MIT licence.

The best way to explore it is the UltraCanvas Demo application: every
component in a tree on the left — and that tree is itself an UltraCanvas
element. Each page links straight to its source code and its documentation,
so everything you see, you can read as code.

🔹 IN THIS EPISODE

▶ Advanced Text Area
A full multi-line code editor with built-in syntax highlighting: C++, Python
and Pascal in three editors, a dark code style in one call, a completely
custom theme down to every token class, line numbers, current-line
highlight, undo and redo — plus live API controls for font size, the line
number gutter and highlighting.

▶ Tree View
Hierarchical data with icons and expandable nodes: a file-explorer tree,
multi-selection with Ctrl-click, and a debugger-style "Variables" panel with
Name / Type / Value columns, group headers and live switching between the
classic and the column layout.

▶ Spreadsheet Engine
An editable spreadsheet grid that opens a real OpenDocument file: column
widths, number formats (currency, percent), live SUM formulas with the
formula range highlighted. Open ODS, Excel and CSV; a CSV import dialog with
live preview (charset, separators, start row); save as ODS, Excel, CSV or
TSV.

▶ List View
The model-view-delegate architecture of UltraCanvas: a simple list with
tooltips and click callbacks, a multi-column detail view with a header and
multi-selection, a styled list with alternating rows and hover, and a list
with icons.

⏱ CHAPTERS
0:00 Introduction — what is UltraCanvas?
1:20 The "Complex UI Elements" section
2:06 Advanced Text Area — code editor with syntax highlighting
3:39 Tree View — file explorer, multi-selection, debugger variables
5:07 Spreadsheet Engine — formulas, ODS / Excel / CSV import and export
6:41 List View — model, delegate, selection
8:12 Summary & next episode

🔗 LINKS
UltraCanvas on GitHub: https://github.com/ULTRA-OS-Project/UltraCanvas
ULTRA OS: https://ultraos.eu

📖 Documentation with buildable C++ examples (in the repository):
• Text Area — Docs/UltraCanvas/UltraCanvasTextAreaExamples.md
• Tree View — Docs/UltraCanvas/UltraCanvasTreeViewExamples.md
• Spreadsheet — Docs/UltraCanvas/UltraCanvasSpreadsheetExamples.md
• List View — Docs/UltraCanvas/UltraCanvasListViewExamples.md

Try it yourself: build the UltraCanvas Demo application (Apps/DemoApp) and
open "Complex UI Elements" in the tree on the left. Every page links to its
source code and its documentation.

📺 Previous episode: Basic UI Elements
📺 Next episode: bitmap and vector graphics, charts and diagrams

#UltraCanvas #CPlusPlus #GUI #CrossPlatform #OpenSource #ULTRAOS #Programming

---

## Tags (YouTube "Tags" field, at most 500 characters)

UltraCanvas, ULTRA OS, C++, C++20, GUI framework, cross-platform GUI, C++ GUI,
UI framework, code editor, syntax highlighting, tree view, spreadsheet,
list view, model view delegate, open source, Linux GUI, Windows GUI,
macOS GUI, WebAssembly, desktop application, C++ tutorial

---

## Notes for the uploader

- **Playlist links:** when the "Basic UI Elements" episode and the next one
  are online, replace the two "📺" lines with their YouTube links.
- **Newer than the video:** the demo's Complex UI pages have since gained
  tree views with connecting lines (none / dotted / solid) and checkable
  nodes, and a list view "Domain Dashboard" with a custom delegate. The
  video does not show them, so the description above leaves them out. Name
  them only if the episode is re-recorded.
- **Thumbnail text** (suggestion): "Code Editor + Spreadsheet in C++" over a
  screenshot of the Advanced Text Area and the spreadsheet side by side.
