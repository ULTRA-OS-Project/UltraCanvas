// Apps/UltraAdminSupport/ui/DeskLetter.cpp
// What the portal shows once and never again: blocks in a dialog, and
// UltraVerify's letter with its code, as it is printed. Nothing of either is
// written to a file here.
// Author: UltraCanvas Framework / ULTRA OS
#include "DeskPage.h"

#include "IODeviceManager/UltraCanvasIODevicePrintDialog.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasRichDocument.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasRichTextPrint.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <memory>

using namespace UltraCanvas;

namespace UltraAdminSupport {

namespace {

constexpr float kMm = 72.0f / 25.4f;
constexpr const char* kFont = "Arial";

RichTextRun Run(const std::string& text, float size, bool bold = false) {
    RichTextRun run;
    run.text = text;
    run.fontSizePt = size;
    run.fontFamily = kFont;
    run.bold = bold;
    return run;
}

// A text of several lines: a run each.
std::vector<RichTextRun> Lines(const std::string& text, float size) {
    std::vector<RichTextRun> runs;
    for (size_t from = 0; from <= text.size();) {
        const size_t to = std::min(text.find('\n', from), text.size());
        RichTextRun run = Run(text.substr(from, to - from), size);
        run.lineBreakBefore = !runs.empty();
        runs.push_back(std::move(run));
        from = to + 1;
    }
    return runs;
}

RichDocBlock Paragraph(std::vector<RichTextRun> runs, float after, float before = 0.0f) {
    RichDocBlock block;
    block.runs = std::move(runs);
    block.spaceBeforePt = before;
    block.spaceAfterPt = after;
    return block;
}

RichTableCell Cell(std::vector<RichTextRun> runs, RichTextAlign align = RichTextAlign::Left) {
    RichTableCell cell;
    cell.runs = std::move(runs);
    cell.align = align;
    cell.paddingTopPt = cell.paddingBottomPt = cell.paddingLeftPt = cell.paddingRightPt = 0.0f;
    return cell;
}

// The QR code as a drawing: a path of its dark squares.
std::vector<uint8_t> Drawing(const std::vector<std::string>& modules) {
    const std::string side = std::to_string(modules.size());
    std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"600\" height=\"600\" viewBox=\"0 0 " + side + " " + side +
                      "\" shape-rendering=\"crispEdges\"><path d=\"";
    for (size_t y = 0; y < modules.size(); ++y)
        for (size_t x = 0; x < modules[y].size(); ++x)
            if (modules[y][x] == '1') svg += "M" + std::to_string(x) + " " + std::to_string(y) + "h1v1h-1z";
    svg += "\"/></svg>";
    return std::vector<uint8_t>(svg.begin(), svg.end());
}

// The letter as the store's own page prints it (static/portal/letter.css
// there): A4, the address where a window envelope shows it (DIN 5008, form B).
std::shared_ptr<UCRichDocument> Compose(const DeskLetter& letter) {
    auto document = std::make_shared<UCRichDocument>();
    document->metadata.title = letter.title;
    document->page.widthPt = 210 * kMm;
    document->page.heightPt = 297 * kMm;
    document->page.marginTopPt = 45 * kMm;
    document->page.marginBottomPt = 15 * kMm;
    document->page.marginLeftPt = 25 * kMm;
    document->page.marginRightPt = 20 * kMm;

    // Sender, address and date stand where they stand however long they are.
    RichDocBlock head;
    head.type = RichBlockType::Table;
    head.tableBordersFromDocument = true;
    head.tableColumnWidths = {85 * kMm, 80 * kMm};
    const auto row = [&head](float millimetres, RichTableCell left, RichTableCell right) {
        RichTableRow made;
        made.heightPt = millimetres * kMm;
        made.heightExact = true;
        made.cells = {std::move(left), std::move(right)};
        head.tableRows.push_back(std::move(made));
    };
    row(10, Cell({Run(letter.sender + (letter.senderAddress.empty() ? "" : " - " + letter.senderAddress), 7)}), Cell({}));
    row(35, Cell(Lines(letter.address, 11)), Cell({}));
    row(15, Cell({}), Cell({Run(letter.date, 11)}, RichTextAlign::Right));
    document->blocks.push_back(std::move(head));

    document->blocks.push_back(Paragraph({Run(letter.title, 13, true)}, 5 * kMm));
    for (const std::string& text : letter.before) document->blocks.push_back(Paragraph({Run(text, 11)}, 3.5f * kMm));
    RichTextRun code = Run(letter.code, 22, true);
    code.fontFamily = "Courier New";
    code.letterSpacingPt = 0.75f;
    document->blocks.push_back(Paragraph({std::move(code)}, 6 * kMm, 2.5f * kMm));
    for (const auto& part : letter.after) document->blocks.push_back(Paragraph({Run(part.first + " ", 11, true), Run(part.second, 11)}, 3.5f * kMm));
    if (!letter.small.second.empty()) {
        RichDocBlock small = Paragraph({Run(letter.small.first + " ", 9, true), Run(letter.small.second, 9)}, 3.5f * kMm, 2 * kMm);
        small.paragraphBorderTop.widthPt = 0.75f;
        small.paragraphBorderTop.color = "#999999";
        document->blocks.push_back(std::move(small));
    }
    if (!letter.modules.empty()) {
        document->media.push_back({"code.svg", "image/svg+xml", Drawing(letter.modules)});
        RichTextRun picture;
        picture.text = "\xEF\xBF\xBC";
        picture.mediaIndex = 0;
        picture.imageWidthPt = picture.imageHeightPt = 26 * kMm;
        picture.imageAltText = letter.url;
        RichDocBlock where;
        where.type = RichBlockType::Table;
        where.tableBordersFromDocument = true;
        where.tableColumnWidths = {31 * kMm, 134 * kMm};
        RichTableCell address = Cell({Run(letter.url, 9)});
        address.verticalAlign = RichVerticalAlign::Middle;
        RichTableRow both;
        both.cells = {Cell({std::move(picture)}), std::move(address)};
        where.tableRows.push_back(std::move(both));
        document->blocks.push_back(std::move(where));
    }
    RichTextRun signature = Run(letter.signature, 11);
    signature.lineBreakBefore = true;
    document->blocks.push_back(Paragraph({Run(letter.sender, 11), std::move(signature)}, 0, 3.5f * kMm));
    return document;
}

} // namespace

void ShowOnce(UltraCanvasWindowBase* window, const std::string& title, const std::string& said, const std::vector<DeskBlock>& blocks, const DeskView& view) {
    auto dialog = UltraAdmin::MakeDialog(title, 620, 420);
    dialog->AddChild(Ui::MakeWrapped("suOnceSaid", said, Ui::SizeBody(), LabelVariant::Muted));
    auto pane = Ui::MakeScrollColumn("suOncePane", Ui::kGap);
    AddBlocks(pane, "suOnce", blocks, view);
    dialog->AddChild(pane);
    auto foot = Ui::MakeRow("suOnceFoot", Ui::kControlHeight + 4);
    foot->AddStretchSpacer(1);
    auto close = Ui::MakePill("suOnceClose", Tr("Close"), 90, ButtonVariant::Primary);
    close->onClick = [dlg = dialog.get()]() { dlg->CloseDialog(DialogResult::OK); };
    foot->AddChild(close);
    dialog->AddChild(foot);
    UltraCanvasDialogManager::ShowDialog(dialog, [](DialogResult) {}, window);
    dialog->SetFocusedElement(close.get());
}

void ShowLetter(UltraCanvasWindowBase* window, const std::string& said, const DeskLetter& letter) {
    auto dialog = UltraAdmin::MakeDialog(letter.title, 820, 780);
    auto line = Ui::MakeWrapped("suLetterSaid", said, Ui::SizeBody());
    dialog->AddChild(line);
    auto paper = std::make_shared<UltraCanvasRichTextEdit>("suLetterPaper", 0, 0, 0, 0);
    paper->SetShowFontNotice(false);
    paper->SetReadOnly(true);
    paper->SetPageView(true);
    paper->SetZoomFit(UltraCanvasRichTextEdit::ZoomFit::PageWidth);
    paper->SetDocument(Compose(letter));
    paper->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    dialog->AddChild(paper);

    // What is closed without having been printed is gone: that takes a second time.
    struct State {
        bool printed = false, warned = false;
    };
    auto state = std::make_shared<State>();
    auto foot = Ui::MakeRow("suLetterFoot", Ui::kControlHeight + 4);
    foot->AddStretchSpacer(1);
    auto close = Ui::MakePill("suLetterClose", Tr("Close"), 90);
    close->onClick = [dlg = dialog.get()]() { dlg->CloseDialog(DialogResult::OK); };
    foot->AddChild(close);
    auto print = Ui::MakePill("suLetterPrint", Tr("Print..."), 110, ButtonVariant::Primary);
    print->onClick = [state, sheet = paper.get(), says = line.get(), dlg = dialog.get(), title = letter.title]() {
        std::vector<uint8_t> pdf;
        std::string error;
        if (!sheet->ExportToPdf(pdf, error)) {
            says->SetText(TrF("The letter could not be printed: {0}", error));
            return;
        }
        const IODeviceResult sent = PrintDocumentWithDialog(title, pdf, "application/pdf", dlg, CreateRichDocumentPrintPages(*sheet));
        if (sent) {
            state->printed = true;
            says->SetText(Tr("The letter is on its way to the printer. Look at the paper before you close this: the code is not shown again."));
        } else if (sent.code != IODeviceResultCode::Cancelled) {
            says->SetText(TrF("The letter could not be printed: {0}", sent.message));
        }
    };
    foot->AddChild(print);
    dialog->AddChild(foot);
    dialog->onWindowClosing = [state, says = line.get()]() {
        if (state->printed || std::exchange(state->warned, true)) return true;
        says->SetText(Tr("The letter was not printed, and its code is shown nowhere else. Close again if it is not needed: another letter can be made later."));
        return false;
    };
    UltraCanvasDialogManager::ShowDialog(dialog, [](DialogResult) {}, window);
    dialog->SetFocusedElement(print.get());
}

} // namespace UltraAdminSupport
