// Apps/DemoApp/UltraCanvasWYSIWYGExamples.cpp
// The WYSIWYG editing element, UltraCanvasRichTextEdit: the caret sits in
// rendered text and bold is a state of the selection rather than two asterisks
// in a buffer.
//
// The page is a small word processor. Its toolbars are built from real
// UltraCanvas elements (UltraCanvasToolbar / UltraCanvasButton /
// UltraCanvasDropdown) because the element deliberately draws no chrome of its
// own, and they are driven from GetFormatState(), which reports every
// character attribute as on, off or *mixed* across the selection.
//
// The sample document is assembled as a UCRichDocument rather than from
// Markdown on purpose: the 14 pt Georgia run in red, the centred heading and
// the table are exactly the formatting Markdown cannot spell, and they are the
// reason this element exists next to UltraCanvasTextArea.
//
// Version: 1.5.1 - the Known limits note follows the documentation (right-to-left indents are mirrored now)
// Version: 1.5.0 - the Font list shows each font in itself (DropdownItem::fontFamily)
// Version: 1.4.0 - the shared page look (UltraCanvasDemoPageKit): both pages fill the
//                  page area with the toolbars and the editor in one card, the
//                  editor takes the height left, status and notes wrap
// Version: 1.3.0 - Open, Save as and Insert image offer FileLoader's types; saves through SaveTextDocument
// Version: 1.2.2
// Last Modified: 2026-11-04
// Author: UltraCanvas Framework

#include "UltraCanvasDemo.h"
#include "UltraCanvasDemoPageKit.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasToolbar.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasConfig.h"   // GetResourcesDir
#include "UltraCanvasUtils.h"    // NormalizePath, OpenURL

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#include "UltraCanvasPathUtf8.h"

namespace UltraCanvas {

    namespace {

        // ===== PAGE STATE =====
        // Everything here is owned by the page container (the editor, the
        // toolbars and through them their widgets). This struct therefore holds
        // RAW back-pointers: the toolbar callbacks capture it, and the editor's
        // callbacks capture it too, so owning the widgets here as well would
        // close a shared_ptr cycle that never frees the page. The pointers stay
        // valid for exactly as long as callbacks can fire — the lifetime of the
        // container that owns every one of them.
        struct WysiwygPage {
            UltraCanvasRichTextEdit* edit = nullptr;

            UltraCanvasButton* bold = nullptr;
            UltraCanvasButton* italic = nullptr;
            UltraCanvasButton* underline = nullptr;
            UltraCanvasButton* strikethrough = nullptr;
            UltraCanvasButton* inlineCode = nullptr;
            UltraCanvasButton* subscript = nullptr;
            UltraCanvasButton* superscript = nullptr;

            UltraCanvasDropdown* fontBox = nullptr;
            UltraCanvasDropdown* sizeBox = nullptr;
            UltraCanvasDropdown* colorBox = nullptr;
            UltraCanvasDropdown* styleBox = nullptr;
            UltraCanvasDropdown* alignBox = nullptr;

            UltraCanvasLabel* status = nullptr;

            // The font sizes and colours the two dropdowns offer, in item order.
            // Index 0 of each is "inherit", which is what a run with no font
            // size / colour of its own means.
            std::vector<float> sizes;
            std::vector<std::string> colors;
            std::vector<std::string> fonts;

            void Sync();
            void SetStatus(const std::string& text);
        };

        void WysiwygPage::SetStatus(const std::string& text) {
            if (!status) return;
            status->SetText(text);
            status->RequestRedraw();
        }

        // Reflects the caret's formatting back into the toolbars. Called after
        // every selection change, every document change and every toolbar
        // action — arming a format at a collapsed caret mutates nothing, so it
        // raises no change notification of its own.
        void WysiwygPage::Sync() {
            if (!edit) return;
            const RichCharFormatState state = edit->GetFormatState();

            auto setToggle = [](UltraCanvasButton* button, RichCharFormatState::Tri value) {
                if (button) button->SetPressed(RichCharFormatState::IsOn(value));
            };
            setToggle(bold, state.bold);
            setToggle(italic, state.italic);
            setToggle(underline, state.underline);
            setToggle(strikethrough, state.strikethrough);
            setToggle(inlineCode, state.code);
            setToggle(subscript, state.subscript);
            setToggle(superscript, state.superscript);

            // A mixed selection selects nothing rather than picking a side.
            if (fontBox) {
                int index = state.fontFamilyMixed ? -1 : 0;
                if (!state.fontFamilyMixed) {
                    for (size_t i = 1; i < fonts.size(); i++) {
                        if (fonts[i] == state.fontFamily) { index = static_cast<int>(i); break; }
                    }
                }
                fontBox->SetSelectedIndex(index, false);
            }
            if (sizeBox) {
                int index = state.fontSizeMixed ? -1 : 0;
                if (!state.fontSizeMixed) {
                    for (size_t i = 1; i < sizes.size(); i++) {
                        if (sizes[i] == state.fontSizePt) { index = static_cast<int>(i); break; }
                    }
                }
                sizeBox->SetSelectedIndex(index, false);
            }
            if (colorBox) {
                int index = state.colorMixed ? -1 : 0;
                if (!state.colorMixed) {
                    for (size_t i = 1; i < colors.size(); i++) {
                        if (colors[i] == state.color) { index = static_cast<int>(i); break; }
                    }
                }
                colorBox->SetSelectedIndex(index, false);
            }

            if (styleBox) {
                // 0 = body text, 1..4 = Heading 1..4, 5 = code block, 6 = quote.
                int index = 0;
                switch (edit->GetCurrentBlockType()) {
                    case RichBlockType::Heading: {
                        int level = edit->GetCurrentHeadingLevel();
                        index = (level >= 1 && level <= 4) ? level : 0;
                        break;
                    }
                    case RichBlockType::CodeBlock:  index = 5; break;
                    case RichBlockType::BlockQuote: index = 6; break;
                    default: break;
                }
                styleBox->SetSelectedIndex(index, false);
            }

            if (alignBox) {
                const UCRichDocumentEditor& core = edit->GetEditor();
                int block = core.GetCaret().blockIndex;
                RichTextAlign align = RichTextAlign::Default;
                if (block >= 0 && block < core.GetBlockCount()) align = core.GetBlock(block).align;
                int index = 0;
                switch (align) {
                    case RichTextAlign::Center:  index = 1; break;
                    case RichTextAlign::Right:   index = 2; break;
                    case RichTextAlign::Justify: index = 3; break;
                    default:                     index = 0; break;   // Default reads as Left
                }
                alignBox->SetSelectedIndex(index, false);
            }

            const UCRichDocumentEditor& core = edit->GetEditor();
            std::string summary = TrN("{n} block", "{n} blocks", core.GetBlockCount());
            if (edit->HasSelection()) {
                summary += ", " + TrN("selection: {n} byte", "selection: {n} bytes",
                        static_cast<long long>(core.RangeToPlainText(core.GetSelectionRange()).size()));
            } else {
                summary += ", " + TrF("caret in block {0}", core.GetCaret().blockIndex + 1);
            }
            if (state.bold == RichCharFormatState::Tri::Mixed
                || state.italic == RichCharFormatState::Tri::Mixed
                || state.fontSizeMixed || state.colorMixed || state.fontFamilyMixed) {
                summary += " — " + Tr("mixed formatting");
            }
            summary += " • " + (edit->IsModified() ? Tr("modified") : Tr("unmodified"));
            SetStatus(summary);
        }

        // ===== SAMPLE DOCUMENT =====

        RichTextRun MakeRun(const std::string& text) {
            RichTextRun run;
            run.text = text;
            return run;
        }

        RichDocBlock MakeParagraph(std::vector<RichTextRun> runs,
                                   RichTextAlign align = RichTextAlign::Default) {
            RichDocBlock block;
            block.type = RichBlockType::Paragraph;
            block.runs = std::move(runs);
            block.align = align;
            return block;
        }

        RichDocBlock MakeHeading(int level, const std::string& text,
                                 RichTextAlign align = RichTextAlign::Default) {
            RichDocBlock block;
            block.type = RichBlockType::Heading;
            block.headingLevel = level;
            block.runs.push_back(MakeRun(text));
            block.align = align;
            return block;
        }

        RichDocBlock MakeListItem(const std::string& text, bool ordered, int level = 0) {
            RichDocBlock block;
            block.type = RichBlockType::ListItem;
            block.orderedList = ordered;
            block.listLevel = level;
            block.runs.push_back(MakeRun(text));
            return block;
        }

        RichTableCell MakeCell(const std::string& text, bool bold = false) {
            RichTableCell cell;
            RichTextRun run = MakeRun(text);
            run.bold = bold;
            cell.runs.push_back(run);
            return cell;
        }

        // A document that exercises what the element can do — and, in its
        // second paragraph, exactly the attributes a Markdown buffer cannot
        // carry: a family, a point size and a colour on a single run.
        std::shared_ptr<UCRichDocument> BuildSampleDocument() {
            auto document = std::make_shared<UCRichDocument>();
            document->metadata.title = "UltraCanvas WYSIWYG sample";
            document->metadata.author = "UltraCanvas Framework";

            document->blocks.push_back(MakeHeading(1, "Quarterly Report", RichTextAlign::Center));

            {
                RichTextRun subtitle = MakeRun("Prepared with UltraCanvasRichTextEdit");
                subtitle.italic = true;
                subtitle.color = "#666666";
                document->blocks.push_back(MakeParagraph({subtitle}, RichTextAlign::Center));
            }

            {
                std::vector<RichTextRun> runs;
                runs.push_back(MakeRun("Type anywhere in this page. "));

                RichTextRun bold = MakeRun("Bold");
                bold.bold = true;
                runs.push_back(bold);
                runs.push_back(MakeRun(", "));

                RichTextRun italic = MakeRun("italic");
                italic.italic = true;
                runs.push_back(italic);
                runs.push_back(MakeRun(" and "));

                RichTextRun underlined = MakeRun("underlined");
                underlined.underline = true;
                runs.push_back(underlined);
                runs.push_back(MakeRun(" text are states of the runs they cover, not markup — and so are "));

                // The point of the element, in one run.
                RichTextRun styled = MakeRun("14 pt Georgia in red");
                styled.fontFamily = "Georgia";
                styled.fontSizePt = 14.0f;
                styled.color = "#CC0000";
                runs.push_back(styled);
                runs.push_back(MakeRun(", which no Markdown buffer can spell. Formatting survives a "
                                       "round trip through .odt and .docx because the document is a "
                                       "UCRichDocument, the same model the ODT, DOCX and LaTeX "
                                       "readers produce."));
                document->blocks.push_back(MakeParagraph(std::move(runs)));
            }

            document->blocks.push_back(MakeHeading(2, "What the toolbars drive"));

            document->blocks.push_back(MakeListItem("Character formatting applies to the selection, "
                                                    "or arms itself for the next typed character.", false));
            document->blocks.push_back(MakeListItem("Paragraph formatting applies to every block the "
                                                    "selection touches.", false));
            document->blocks.push_back(MakeListItem("A selection spanning bold and plain text reports "
                                                    "as mixed — try it and watch the status line.",
                                                    false, 1));

            {
                RichDocBlock quote;
                quote.type = RichBlockType::BlockQuote;
                quote.runs.push_back(MakeRun("Undo records the blocks an edit replaced rather than the "
                                             "whole document, so its cost is the edit — and the "
                                             "embedded pictures are never copied."));
                document->blocks.push_back(quote);
            }

            document->blocks.push_back(MakeHeading(2, "Ordered list"));
            document->blocks.push_back(MakeListItem("Press Enter to continue a list.", true));
            document->blocks.push_back(MakeListItem("Press Tab to nest, Shift+Tab to come back out.", true));
            document->blocks.push_back(MakeListItem("Press Enter on an empty item to leave the list.", true));

            document->blocks.push_back(MakeHeading(2, "Code block"));
            {
                RichDocBlock code;
                code.type = RichBlockType::CodeBlock;
                code.codeLanguage = "cpp";
                code.runs.push_back(MakeRun("auto editor = CreateRichTextEdit(\"editor\", 0, 0, 800, 600);"));
                RichTextRun second = MakeRun("editor->ToggleBold();");
                second.lineBreakBefore = true;
                code.runs.push_back(second);
                document->blocks.push_back(code);
            }

            document->blocks.push_back(MakeHeading(2, "Table"));
            {
                RichDocBlock table;
                table.type = RichBlockType::Table;

                RichTableRow header;
                header.header = true;
                header.cells.push_back(MakeCell("Editing", true));
                header.cells.push_back(MakeCell("Element", true));
                table.tableRows.push_back(header);

                RichTableRow first;
                first.cells.push_back(MakeCell("Source code, logs, plain text"));
                first.cells.push_back(MakeCell("UltraCanvasTextArea (PlainText)"));
                table.tableRows.push_back(first);

                RichTableRow second;
                second.cells.push_back(MakeCell("Markdown with a live preview"));
                second.cells.push_back(MakeCell("UltraCanvasTextArea (MarkdownHybrid)"));
                table.tableRows.push_back(second);

                RichTableRow third;
                third.cells.push_back(MakeCell("A word-processing document"));
                third.cells.push_back(MakeCell("UltraCanvasRichTextEdit"));
                table.tableRows.push_back(third);

                document->blocks.push_back(table);
            }

            {
                RichDocBlock rule;
                rule.type = RichBlockType::HorizontalRule;
                document->blocks.push_back(rule);
            }

            document->blocks.push_back(MakeHeading(2, "Pictures and links"));

            // The framework logo, embedded in the document's media store so the
            // document stays self-contained when it is saved.
            const std::string logoPath = NormalizePath(GetResourcesDir() + "media/images/UltraCanvas-logo.png");
            std::ifstream logoFile(UltraCanvas::PathFromUtf8(logoPath), std::ios::binary);
            if (logoFile) {
                std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(logoFile)),
                                           std::istreambuf_iterator<char>());
                if (!bytes.empty()) {
                    RichDocBlock image;
                    image.type = RichBlockType::Image;
                    image.mediaIndex = document->AddMedia("UltraCanvas-logo.png", "image/png",
                                                          std::move(bytes));
                    image.imageAltText = "UltraCanvas logo";
                    // Scaled down from 847 x 917; the element keeps the aspect
                    // ratio and never draws wider than the text column.
                    image.imageWidthPt = 120.0f;
                    image.imageHeightPt = 130.0f;
                    document->blocks.push_back(image);
                }
            }

            {
                std::vector<RichTextRun> runs;
                runs.push_back(MakeRun("Ctrl+click a link to follow it — a plain click only places the "
                                       "caret, so links stay editable: "));
                RichTextRun link = MakeRun("the element's documentation");
                link.linkTarget = "https://github.com/ULTRA-OS-Project/UltraCanvas/blob/main/"
                                  "Docs/UltraCanvas/UltraCanvasRichTextEdit.md";
                runs.push_back(link);
                runs.push_back(MakeRun("."));
                document->blocks.push_back(MakeParagraph(std::move(runs)));
            }

            return document;
        }

        // ===== TOOLBAR HELPERS =====

        std::string Icon(const std::string& name) {
            return NormalizePath(GetResourcesDir() + "media/icons/texter/" + name);
        }

        // Toolbar buttons must never take the keyboard focus away from the
        // editor: pressing Bold and carrying on typing is the whole point.
        void MakeToolbarButton(const std::shared_ptr<UltraCanvasButton>& button,
                               const std::string& tooltip) {
            if (!button) return;
            button->SetTooltip(tooltip);
            button->SetAcceptsFocus(false);
        }

        // Built 40 px tall; the page stretches it across the card.
        std::shared_ptr<UltraCanvasToolbar> MakeToolbar(const std::string& id) {
            auto toolbar = std::make_shared<UltraCanvasToolbar>(id, 0, 0, 960, 40);
            toolbar->SetAppearance(ToolbarAppearance::Default());
            return toolbar;
        }

        std::shared_ptr<UltraCanvasDropdown> AddBox(const std::shared_ptr<UltraCanvasToolbar>& toolbar,
                                                    const std::string& id,
                                                    const std::vector<std::string>& items,
                                                    const std::string& tooltip) {
            auto box = toolbar->AddDropdownButton(id, "", items, nullptr);
            if (box) {
                // AddDropdownButton installs a string-based handler; the pages
                // below want the index, so the caller replaces it.
                box->onSelectionChanged = nullptr;
                box->SetTooltip(tooltip);
                box->SetSelectedIndex(0, false);
            }
            return box;
        }

    } // namespace

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasDemoApplication::CreateWYSIWYGExamples() {
        // ===== HEADER =====
        auto root = DemoKit::CreatePage("WYSIWYGExamples", Tr("WYSIWYG Editor — UltraCanvasRichTextEdit"),
                Tr("The caret sits in rendered text and bold is a state of the selection. "
                "Edits a UCRichDocument, so .odt / .docx round-trip with their formatting intact."));
        // The editor scrolls itself: the page is the area's height and the
        // editor takes what the toolbars, status and notes leave.
        root->SetFillsArea(true);
        auto card = DemoKit::CreateCard("wysiwygCard");
        DemoKit::Add(root, card, 1);

        auto page = std::make_shared<WysiwygPage>();

        // ===== THE EDITOR =====
        // Added under the toolbars below; built first because they drive it.
        auto edit = CreateRichTextEdit("wysiwygEditor", 0, 0, 960, 460);
        edit->SetDocument(BuildSampleDocument());
        edit->SetModified(false);
        page->edit = edit.get();

        auto* raw = page.get();

        // ===== ROW 1: DOCUMENT AND STRUCTURE =====
        auto documentBar = MakeToolbar("wysiwygDocumentBar");

        MakeToolbarButton(documentBar->AddButton("wysiwygOpen", Tr("Open"), Icon("folder-open.svg"),
            [raw]() {
                FileDialogOptions options;
                options.SetTitle(Tr("Open Document"));
                UltraCanvasFileLoader::AddTextDocumentLoadTypes(options);
                options.AddFilter(Tr("All files"), "*");

                UltraCanvasFileLoader::OpenFileDialog(options,
                    [raw](DialogResult result, const std::string& path) {
                        if (result != DialogResult::OK || path.empty()) {
                            raw->SetStatus(Tr("Open cancelled."));
                            return;
                        }
                        std::string error;
                        auto document = UltraCanvasFileLoader::LoadTextDocument(path, error);
                        if (!document) {
                            raw->SetStatus(TrF("Could not open document: {0}", error));
                            return;
                        }
                        raw->edit->SetDocument(document);
                        raw->edit->SetModified(false);
                        raw->edit->ScrollToTop();
                        raw->Sync();
                        raw->SetStatus(TrF("Loaded {0} — {1}, {2}", PathToUtf8(PathFromUtf8(path).filename()),
                                           TrN("{n} block", "{n} blocks",
                                               static_cast<long long>(document->blocks.size())),
                                           TrN("{n} image", "{n} images",
                                               static_cast<long long>(document->media.size()))));
                    });
            }), Tr("Open a document: ODT, DOCX, DOC, LaTeX, Markdown or text"));

        MakeToolbarButton(documentBar->AddButton("wysiwygSave", Tr("Save as"), Icon("save.svg"),
            [raw]() {
                FileDialogOptions options;
                options.SetTitle(Tr("Save Document As")).SetDefaultFileName("document.odt");
                UltraCanvasFileLoader::AddTextDocumentSaveTypes(options);

                UltraCanvasFileLoader::SaveFileDialog(options,
                    [raw](DialogResult result, const std::string& path) {
                        if (result != DialogResult::OK || path.empty()) {
                            raw->SetStatus(Tr("Save cancelled."));
                            return;
                        }
                        // The element does no file I/O of its own: it hands
                        // back the document it has been editing and the writer
                        // takes it from there.
                        std::string error;
                        if (!UltraCanvasFileLoader::SaveTextDocument(*raw->edit->GetDocument(), path, error)) {
                            raw->SetStatus(TrF("Could not save: {0}", error));
                            return;
                        }
                        raw->edit->SetModified(false);
                        raw->SetStatus(TrF("Saved {0}", PathToUtf8(PathFromUtf8(path).filename())));
                        raw->Sync();
                    });
            }), Tr("Save the edited document as .odt or .docx"));

        documentBar->AddSeparator();

        MakeToolbarButton(documentBar->AddButton("wysiwygUndo", "", Icon("undo.svg"),
            [raw]() { raw->edit->Undo(); raw->Sync(); }), Tr("Undo (Ctrl+Z)"));
        MakeToolbarButton(documentBar->AddButton("wysiwygRedo", "", Icon("redo.svg"),
            [raw]() { raw->edit->Redo(); raw->Sync(); }), Tr("Redo (Ctrl+Y)"));

        documentBar->AddSeparator();

        MakeToolbarButton(documentBar->AddButton("wysiwygRule", Tr("Rule"), "",
            [raw]() { raw->edit->InsertHorizontalRule(); raw->Sync(); }), Tr("Insert a horizontal rule"));
        MakeToolbarButton(documentBar->AddButton("wysiwygPageBreak", Tr("Page break"), "",
            [raw]() { raw->edit->InsertPageBreak(); raw->Sync(); }), Tr("Insert a page break"));
        MakeToolbarButton(documentBar->AddButton("wysiwygImage", "", Icon("md-image.svg"),
            [raw]() {
                FileDialogOptions options;
                options.SetTitle(Tr("Insert Image"));
                UltraCanvasFileLoader::AddLoadTypes(options, Tr("Images"), {MediaFormatCategory::Bitmap});
                options.AddFilter(Tr("All files"), "*");
                UltraCanvasFileLoader::OpenFileDialog(options,
                    [raw](DialogResult result, const std::string& path) {
                        if (result != DialogResult::OK || path.empty()) return;
                        if (!raw->edit->InsertImageFromFile(path,
                                PathToUtf8(PathFromUtf8(path).filename()))) {
                            raw->SetStatus(TrF("Could not read the image: {0}", path));
                            return;
                        }
                        raw->Sync();
                    });
            }), Tr("Insert a picture (copied into the document)"));
        MakeToolbarButton(documentBar->AddButton("wysiwygLink", "", Icon("md-link.svg"),
            [raw]() {
                if (!raw->edit->HasSelection()) {
                    raw->SetStatus(Tr("Select the text the link should cover first."));
                    return;
                }
                raw->edit->SetLink("https://github.com/ULTRA-OS-Project/UltraCanvas");
                raw->Sync();
            }), Tr("Make the selection a hyperlink"));

        documentBar->AddSeparator();

        MakeToolbarButton(documentBar->AddButton("wysiwygClear", Tr("Clear formatting"), "",
            [raw]() { raw->edit->ClearFormatting(); raw->Sync(); }),
            Tr("Strip every character attribute from the selection"));

        DemoKit::AddStretched(card, documentBar);

        // ===== ROW 2: CHARACTER FORMATTING =====
        auto characterBar = MakeToolbar("wysiwygCharacterBar");

        auto addToggle = [&](const std::string& id, const std::string& text,
                             const std::string& icon, const std::string& tooltip,
                             std::function<void()> action) {
            auto button = characterBar->AddToggleButton(id, text, icon,
                [action](bool) { action(); });
            MakeToolbarButton(button, tooltip);
            return button;
        };

        auto boldButton = addToggle("wysiwygBold", "", Icon("md-bold.svg"), Tr("Bold (Ctrl+B)"),
                                    [raw]() { raw->edit->ToggleBold(); raw->Sync(); });
        auto italicButton = addToggle("wysiwygItalic", "", Icon("md-italic.svg"), Tr("Italic (Ctrl+I)"),
                                      [raw]() { raw->edit->ToggleItalic(); raw->Sync(); });
        auto underlineButton = addToggle("wysiwygUnderline", "U", "", Tr("Underline (Ctrl+U)"),
                                         [raw]() { raw->edit->ToggleUnderline(); raw->Sync(); });
        auto strikeButton = addToggle("wysiwygStrike", "S", "", Tr("Strikethrough"),
                                      [raw]() { raw->edit->ToggleStrikethrough(); raw->Sync(); });
        auto codeButton = addToggle("wysiwygCode", "", Icon("md-code.svg"), Tr("Inline code"),
                                    [raw]() { raw->edit->ToggleInlineCode(); raw->Sync(); });
        auto subButton = addToggle("wysiwygSub", "", Icon("md-subscript.svg"), Tr("Subscript"),
                                   [raw]() { raw->edit->ToggleSubscript(); raw->Sync(); });
        auto superButton = addToggle("wysiwygSuper", "", Icon("md-superscript.svg"), Tr("Superscript"),
                                     [raw]() { raw->edit->ToggleSuperscript(); raw->Sync(); });

        page->bold = boldButton.get();
        page->italic = italicButton.get();
        page->underline = underlineButton.get();
        page->strikethrough = strikeButton.get();
        page->inlineCode = codeButton.get();
        page->subscript = subButton.get();
        page->superscript = superButton.get();

        characterBar->AddSeparator();

        page->fonts = {"", "Sans", "Serif", "Monospace", "Georgia", "Verdana"};
        auto fontBox = AddBox(characterBar, "wysiwygFont",
                              {Tr("Document font"), "Sans", "Serif", "Monospace", "Georgia", "Verdana"},
                              Tr("Font family of the selection (\"Document font\" = inherit)"));
        if (fontBox) {
            // Each font shown in itself ("Document font" in the bar's own).
            fontBox->ClearItems();
            fontBox->AddItem(Tr("Document font"), "");
            for (size_t i = 1; i < page->fonts.size(); ++i) {
                DropdownItem item(page->fonts[i], page->fonts[i]);
                item.fontFamily = page->fonts[i];
                fontBox->AddItem(item);
            }
            fontBox->SetSelectedIndex(0, false);
            fontBox->onSelectionChanged = [raw](int index, const DropdownItem&) {
                if (index < 0 || index >= static_cast<int>(raw->fonts.size())) return;
                raw->edit->SetFontFamily(raw->fonts[static_cast<size_t>(index)]);
                raw->Sync();
            };
            page->fontBox = fontBox.get();
        }

        page->sizes = {0.0f, 9.0f, 10.0f, 11.0f, 12.0f, 14.0f, 16.0f, 18.0f, 24.0f, 32.0f};
        auto sizeBox = AddBox(characterBar, "wysiwygSize",
                              {Tr("Document size"), "9", "10", "11", "12", "14", "16", "18", "24", "32"},
                              Tr("Font size in points (\"Document size\" = inherit)"));
        if (sizeBox) {
            sizeBox->onSelectionChanged = [raw](int index, const DropdownItem&) {
                if (index < 0 || index >= static_cast<int>(raw->sizes.size())) return;
                raw->edit->SetFontSize(raw->sizes[static_cast<size_t>(index)]);
                raw->Sync();
            };
            page->sizeBox = sizeBox.get();
        }

        page->colors = {"", "#000000", "#CC0000", "#E07000", "#1E7A1E", "#0066CC", "#7A2E9D", "#808080"};
        auto colorBox = AddBox(characterBar, "wysiwygColor",
                               {Tr("Automatic"), Tr("Black"), Tr("Red"), Tr("Orange"), Tr("Green"), Tr("Blue"),
                                Tr("Purple"), Tr("Grey")},
                               Tr("Text colour of the selection"));
        if (colorBox) {
            colorBox->onSelectionChanged = [raw](int index, const DropdownItem&) {
                if (index < 0 || index >= static_cast<int>(raw->colors.size())) return;
                raw->edit->SetTextColor(raw->colors[static_cast<size_t>(index)]);
                raw->Sync();
            };
            page->colorBox = colorBox.get();
        }

        DemoKit::AddStretched(card, characterBar);

        // ===== ROW 3: PARAGRAPH FORMATTING =====
        auto paragraphBar = MakeToolbar("wysiwygParagraphBar");

        auto styleBox = AddBox(paragraphBar, "wysiwygStyle",
                               {Tr("Body text"), Tr("Heading 1"), Tr("Heading 2"), Tr("Heading 3"), Tr("Heading 4"),
                                Tr("Code block"), Tr("Block quote")},
                               Tr("Paragraph style of every block the selection touches"));
        if (styleBox) {
            styleBox->onSelectionChanged = [raw](int index, const DropdownItem&) {
                switch (index) {
                    case 5:
                        if (raw->edit->GetCurrentBlockType() != RichBlockType::CodeBlock) {
                            raw->edit->ToggleCodeBlock("");
                        }
                        break;
                    case 6:
                        if (raw->edit->GetCurrentBlockType() != RichBlockType::BlockQuote) {
                            raw->edit->ToggleBlockQuote();
                        }
                        break;
                    default:
                        raw->edit->SetHeadingLevel(index < 0 ? 0 : index);
                        break;
                }
                raw->Sync();
            };
            page->styleBox = styleBox.get();
        }

        auto alignBox = AddBox(paragraphBar, "wysiwygAlign",
                               {Tr("Align left"), Tr("Centre"), Tr("Align right"), Tr("Justify")},
                               Tr("Paragraph alignment"));
        if (alignBox) {
            alignBox->onSelectionChanged = [raw](int index, const DropdownItem&) {
                RichTextAlign align = RichTextAlign::Left;
                if (index == 1) align = RichTextAlign::Center;
                else if (index == 2) align = RichTextAlign::Right;
                else if (index == 3) align = RichTextAlign::Justify;
                raw->edit->SetAlignment(align);
                raw->Sync();
            };
            page->alignBox = alignBox.get();
        }

        paragraphBar->AddSeparator();

        MakeToolbarButton(paragraphBar->AddButton("wysiwygBullets", "", Icon("md-list-unordered.svg"),
            [raw]() { raw->edit->ToggleBulletList(); raw->Sync(); }), Tr("Bulleted list"));
        MakeToolbarButton(paragraphBar->AddButton("wysiwygNumbers", "", Icon("md-list-ordered.svg"),
            [raw]() { raw->edit->ToggleNumberedList(); raw->Sync(); }), Tr("Numbered list"));
        MakeToolbarButton(paragraphBar->AddButton("wysiwygOutdent", "", Icon("arrow_left.svg"),
            [raw]() { raw->edit->OutdentList(); raw->Sync(); }), Tr("Outdent (Shift+Tab, inside a list)"));
        MakeToolbarButton(paragraphBar->AddButton("wysiwygIndent", "", Icon("arrow_right.svg"),
            [raw]() { raw->edit->IndentList(); raw->Sync(); }), Tr("Indent (Tab, inside a list)"));

        paragraphBar->AddSeparator();

        MakeToolbarButton(paragraphBar->AddButton("wysiwygQuote", "", Icon("md-quote.svg"),
            [raw]() { raw->edit->ToggleBlockQuote(); raw->Sync(); }), Tr("Block quote"));
        MakeToolbarButton(paragraphBar->AddButton("wysiwygCodeBlock", "", Icon("code2.svg"),
            [raw]() { raw->edit->ToggleCodeBlock("cpp"); raw->Sync(); }), Tr("Code block"));

        paragraphBar->AddStretch(1.0f);

        MakeToolbarButton(paragraphBar->AddButton("wysiwygReadOnly", Tr("Read-only"), "",
            [raw]() {
                bool readOnly = !raw->edit->IsReadOnly();
                raw->edit->SetReadOnly(readOnly);
                raw->SetStatus(readOnly
                    ? Tr("Read-only: no caret and no keys, still selectable and scrollable — "
                      "the shortest path to an .odt / .docx preview pane.")
                    : Tr("Editing again."));
            }), Tr("Toggle the read-only rendering mode"));

        DemoKit::AddStretched(card, paragraphBar);

        edit->size.width = CSSLayout::Dimension::Auto();
        edit->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
        DemoKit::Add(card, edit, 1);

        // ===== STATUS AND NOTES =====
        auto status = DemoKit::AddText(card, "wysiwygStatus", "");
        status->SetTextColor(DemoKit::Themed(Color(70, 70, 70, 255)));
        page->status = status.get();

        auto notes = DemoKit::AddCaption(root, "wysiwygNotes",
                Tr("Known limits: the input method's candidate window is not placed at the caret on "
                "X11 and Windows, a text frame's text cannot be edited, and screen readers are tested "
                "on Linux only so far (the Windows and macOS bridges are untested). See "
                "UltraCanvasRichTextEdit.md."));
        notes->SetFontSize(11);

        // ===== KEEPING THE TOOLBARS IN STEP =====
        // The element owns these callbacks, so capturing `page` here is what
        // keeps the page state alive; `page` itself holds only raw pointers
        // back, so nothing forms a cycle.
        edit->onSelectionChanged = [page]() { page->Sync(); };
        edit->onDocumentChanged = [page]() { page->Sync(); };
        edit->onLinkClicked = [page](const std::string& target) {
            page->SetStatus(TrF("Opening {0}", target));
            OpenURL(target);
            return true;
        };

        page->Sync();
        return root;
    }

    // ===== CHINESE, ARABIC AND MYANMAR =====
    // The same editor on three scripts the Latin sample does not exercise.
    // Chinese has no spaces: a line may break between any two characters.
    // Arabic runs right to left and joins its letters; a right-to-left
    // paragraph starts at the right, and a Latin word or a number inside it
    // keeps its own direction (the Unicode bidi rules). Myanmar (Burmese,
    // Unicode encoding) stacks consonants, medials and vowel signs into one
    // syllable that the shaper reorders, and leaves no spaces between words.
    // The text is plain UTF-8 in the document. Chinese and Arabic come from
    // the system's fonts (every desktop ships one for each); Myanmar often
    // has none on Linux, so the demo carries Noto Sans Myanmar
    // (media/textsamples/fonts, SIL OFL) and registers it for this process.

    namespace {

        RichDocBlock RightToLeft(RichDocBlock block) {
            block.rightToLeft = true;
            return block;
        }

        const char* const kMyanmarFont = "Noto Sans Myanmar";

        // Registers the Noto Sans Myanmar files the demo ships. They are kept
        // out of media/fonts on purpose: that folder is loaded into every
        // application, and only this page needs the script. Registering twice
        // is a no-op, so reopening the page costs nothing.
        void RegisterMyanmarFont() {
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app) return;
            const std::string dir = NormalizePath(GetResourcesDir() + "media/textsamples/fonts/");
            for (const char* file : {"NotoSansMyanmar-Regular.ttf", "NotoSansMyanmar-Bold.ttf"}) {
                app->RegisterFontFile(dir + file);
            }
        }

        // Names the Myanmar font on every run, so the text does not depend on
        // which font fontconfig's fallback happens to rank first (on a bare
        // Linux system that is often the bitmap Unifont). The family is saved
        // with the document, as a word processor would.
        RichDocBlock InMyanmarFont(RichDocBlock block) {
            for (auto& run : block.runs) run.fontFamily = kMyanmarFont;
            return block;
        }

        RichTableCell InMyanmarFont(RichTableCell cell) {
            for (auto& run : cell.runs) run.fontFamily = kMyanmarFont;
            return cell;
        }

        std::shared_ptr<UCRichDocument> BuildInternationalDocument() {
            auto document = std::make_shared<UCRichDocument>();
            document->metadata.title = "Chinese, Arabic and Myanmar";

            // ----- Chinese -----
            document->blocks.push_back(MakeHeading(1, "多语言文档示例"));
            {
                std::vector<RichTextRun> runs;
                runs.push_back(MakeRun("这是一个用 UltraCanvasRichTextEdit 编辑的中文段落。中文在任意两个汉字之间都可以换行，"
                                       "不需要空格。"));
                RichTextRun bold = MakeRun("粗体");
                bold.bold = true;
                runs.push_back(bold);
                runs.push_back(MakeRun("、"));
                RichTextRun italic = MakeRun("斜体");
                italic.italic = true;
                runs.push_back(italic);
                runs.push_back(MakeRun("和"));
                RichTextRun red = MakeRun("红色文字");
                red.color = "#CC0000";
                runs.push_back(red);
                runs.push_back(MakeRun("都是文字本身的属性。使用输入法（例如拼音）输入时，正在组合的文字会带下划线显示在光标处，"
                                       "确认后才写入文档"));
                // A footnote, written in Chinese too.
                RichTextRun reference = MakeRun("1");
                reference.noteIndex = 0;
                reference.superscript = true;
                runs.push_back(reference);
                runs.push_back(MakeRun("。"));
                document->blocks.push_back(MakeParagraph(std::move(runs)));

                RichNote note;
                note.blocks.push_back(MakeParagraph({MakeRun("脚注也可以用中文书写；在页面视图中它显示在页面底部。")}));
                document->notes.push_back(std::move(note));
            }
            document->blocks.push_back(MakeListItem("表格与列表", false));
            document->blocks.push_back(MakeListItem("脚注、批注和修订", false));
            document->blocks.push_back(MakeListItem("导出为 .odt、.docx 和 PDF", false));

            // ----- Arabic -----
            document->blocks.push_back(RightToLeft(MakeHeading(1, "مثال على النص العربي")));
            {
                std::vector<RichTextRun> runs;
                runs.push_back(MakeRun("هذه فقرة باللغة العربية. يبدأ النص من اليمين، وتتحرك مفاتيح الأسهم في الاتجاه "
                                       "الذي تشير إليه. "));
                RichTextRun bold = MakeRun("الخط العريض");
                bold.bold = true;
                runs.push_back(bold);
                runs.push_back(MakeRun(" و"));
                RichTextRun italic = MakeRun("المائل");
                italic.italic = true;
                runs.push_back(italic);
                runs.push_back(MakeRun(" من خصائص النص نفسه. يمكن خلط الأرقام مثل 2026 والكلمات الإنجليزية مثل "
                                       "UltraCanvas في السطر نفسه."));
                document->blocks.push_back(RightToLeft(MakeParagraph(std::move(runs))));
            }
            {
                RichDocBlock first = MakeListItem("الجداول والقوائم", true);
                RichDocBlock second = MakeListItem("الحواشي والتعليقات", true);
                RichDocBlock third = MakeListItem("التصدير إلى PDF", true);
                document->blocks.push_back(RightToLeft(first));
                document->blocks.push_back(RightToLeft(second));
                document->blocks.push_back(RightToLeft(third));
            }

            // ----- Myanmar -----
            document->blocks.push_back(InMyanmarFont(MakeHeading(1, "မြန်မာဘာသာ နမူနာ")));
            {
                std::vector<RichTextRun> runs;
                runs.push_back(MakeRun("ဤစာပိုဒ်ကို မြန်မာဘာသာဖြင့် ရေးသားထားပါသည်။ မြန်မာစာတွင် စကားလုံးများကြားတွင် "
                                       "နေရာလွတ် မထားလေ့ရှိဘဲ စကားစုများကြားတွင်သာ ခြားထားပါသည်။ "));
                RichTextRun bold = MakeRun("စာလုံးမည်း");
                bold.bold = true;
                runs.push_back(bold);
                runs.push_back(MakeRun("နှင့် "));
                RichTextRun italic = MakeRun("စာလုံးစောင်း");
                italic.italic = true;
                runs.push_back(italic);
                runs.push_back(MakeRun("ကိုလည်း သုံးနိုင်ပါသည်။ ခုနှစ် ၂၀၂၆ ကဲ့သို့ မြန်မာဂဏန်းများလည်း ပါဝင်နိုင်ပါသည်။"));
                document->blocks.push_back(InMyanmarFont(MakeParagraph(std::move(runs))));
            }
            document->blocks.push_back(InMyanmarFont(MakeListItem("ဇယားများနှင့် စာရင်းများ", false)));
            document->blocks.push_back(InMyanmarFont(MakeListItem("အောက်ခြေမှတ်စုများနှင့် မှတ်ချက်များ", false)));
            document->blocks.push_back(InMyanmarFont(MakeListItem("PDF အဖြစ် ထုတ်ယူခြင်း", false)));

            // ----- All of them, and a table -----
            document->blocks.push_back(MakeHeading(2, "Mixed directions in one line"));
            document->blocks.push_back(MakeParagraph({MakeRun(
                "An English sentence can hold an Arabic phrase, مرحبا بالعالم, and a Chinese one, 你好，世界, "
                "and each keeps its own direction while the line reads left to right.")}));
            {
                RichDocBlock table;
                table.type = RichBlockType::Table;
                auto row = [&](const char* english, const char* chinese, const char* arabic, const char* myanmar,
                               bool header) {
                    RichTableRow r;
                    r.header = header;
                    r.cells.push_back(MakeCell(english, header));
                    r.cells.push_back(MakeCell(chinese, header));
                    r.cells.push_back(MakeCell(arabic, header));
                    r.cells.push_back(InMyanmarFont(MakeCell(myanmar, header)));
                    table.tableRows.push_back(r);
                };
                row("English", "中文", "العربية", "မြန်မာ", true);
                row("Hello", "你好", "مرحبا", "မင်္ဂလာပါ", false);
                row("Thank you", "谢谢", "شكرا", "ကျေးဇူးတင်ပါတယ်", false);
                row("Book", "书", "كتاب", "စာအုပ်", false);
                row("Document", "文档", "مستند", "စာရွက်စာတမ်း", false);
                document->blocks.push_back(table);
            }
            document->UpdateNoteMarks();
            return document;
        }

    } // namespace

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasDemoApplication::CreateWYSIWYGInternationalExamples() {
        auto root = DemoKit::CreatePage("WYSIWYGIntlExamples", Tr("WYSIWYG Editor — Chinese, Arabic & Myanmar"),
                Tr("Chinese lines break between any two characters; Arabic paragraphs start at the right; "
                "Myanmar syllables are shaped from stacked letters. Click in and type, or use the arrow keys."));
        // The editor scrolls itself and takes the height the rest leaves.
        root->SetFillsArea(true);
        auto card = DemoKit::CreateCard("wysiwygIntlCard");
        DemoKit::Add(root, card, 1);

        RegisterMyanmarFont();
        // Added under the toolbar below.
        auto edit = CreateRichTextEdit("wysiwygIntlEditor", 0, 0, 960, 560);
        edit->SetDocument(BuildInternationalDocument());
        edit->SetModified(false);

        auto status = DemoKit::CreateText("wysiwygIntlStatus", "");
        status->SetTextColor(DemoKit::Themed(Color(70, 70, 70, 255)));

        // Raw pointers only: the root owns both, and the callbacks below live
        // exactly as long as it does.
        UltraCanvasRichTextEdit* editor = edit.get();
        UltraCanvasLabel* statusLabel = status.get();
        auto describe = [editor, statusLabel]() {
            const RichDocPosition caret = editor->GetEditor().GetCaret();
            std::string text = TrF("Paragraph {0}: {1}", caret.blockIndex + 1,
                                   editor->IsRightToLeft() ? Tr("right to left") : Tr("left to right"));
            if (!editor->GetCompositionText().empty()) {
                text += " — " + TrF("composing \"{0}\"", editor->GetCompositionText());
            }
            statusLabel->SetText(text);
        };

        auto bar = MakeToolbar("wysiwygIntlBar");
        MakeToolbarButton(bar->AddButton("wysiwygIntlDirection", Tr("Right-to-left"), "",
            [editor, describe]() {
                editor->SetRightToLeft(!editor->IsRightToLeft());
                describe();
            }), Tr("Toggle the caret paragraph's direction"));
        MakeToolbarButton(bar->AddButton("wysiwygIntlPageView", Tr("Page view"), "",
            [editor]() { editor->SetPageView(!editor->IsPageView()); }),
            Tr("Show the pages (the footnote goes to the foot of its page)"));
        bar->AddSeparator();
        MakeToolbarButton(bar->AddButton("wysiwygIntlBold", "", Icon("md-bold.svg"),
            [editor]() { editor->ToggleBold(); }), Tr("Bold (Ctrl+B)"));
        MakeToolbarButton(bar->AddButton("wysiwygIntlItalic", "", Icon("md-italic.svg"),
            [editor]() { editor->ToggleItalic(); }), Tr("Italic (Ctrl+I)"));
        MakeToolbarButton(bar->AddButton("wysiwygIntlUndo", "", Icon("undo.svg"),
            [editor]() { editor->Undo(); }), Tr("Undo (Ctrl+Z)"));
        MakeToolbarButton(bar->AddButton("wysiwygIntlRedo", "", Icon("redo.svg"),
            [editor]() { editor->Redo(); }), Tr("Redo (Ctrl+Y)"));
        bar->AddSeparator();
        MakeToolbarButton(bar->AddButton("wysiwygIntlSave", Tr("Save as"), Icon("save.svg"),
            [editor, statusLabel]() {
                FileDialogOptions options;
                options.SetTitle(Tr("Save Document As")).SetDefaultFileName("multilingual.odt");
                UltraCanvasFileLoader::AddTextDocumentSaveTypes(options);
                UltraCanvasFileLoader::SaveFileDialog(options,
                    [editor, statusLabel](DialogResult result, const std::string& path) {
                        if (result != DialogResult::OK || path.empty()) return;
                        std::string error;
                        if (!UltraCanvasFileLoader::SaveTextDocument(*editor->GetDocument(), path, error)) {
                            statusLabel->SetText(TrF("Could not save: {0}", error));
                            return;
                        }
                        editor->SetModified(false);
                        statusLabel->SetText(TrF("Saved {0} — the paragraph directions go with it",
                                                 PathToUtf8(PathFromUtf8(path).filename())));
                    });
            }), Tr("Save as .odt or .docx"));
        DemoKit::AddStretched(card, bar);

        edit->size.width = CSSLayout::Dimension::Auto();
        edit->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
        DemoKit::Add(card, edit, 1);
        DemoKit::Add(card, status);

        auto notes = DemoKit::AddCaption(root, "wysiwygIntlNotes",
                Tr("Text is shaped and ordered by the Unicode bidirectional rules, so an English word or a "
                "number inside Arabic keeps its own direction. A paragraph whose first letter is Arabic "
                "starts at the right by itself; Right-to-left makes any paragraph start there. Myanmar is set in Noto Sans "
                "Myanmar, which the demo ships and registers; the text uses the Unicode encoding, not Zawgyi."));
        notes->SetFontSize(11);

        edit->onSelectionChanged = describe;
        describe();
        return root;
    }

} // namespace UltraCanvas
