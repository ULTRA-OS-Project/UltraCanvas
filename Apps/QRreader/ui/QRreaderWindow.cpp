// Apps/QRreader/ui/QRreaderWindow.cpp
// See QRreaderWindow.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "QRreaderWindow.h"

#include "QRPictureView.h"
#include "QRViewfinder.h"

#include "Plugins/QRCode/UltraCanvasQRCode.h"
#include "UltraCanvasBadge.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <utility>

#ifndef QRREADER_VERSION
#error "QRREADER_VERSION must come from Docs/QRreader/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace QRreader {

namespace {

constexpr float kControlHeight = 32.0f;
constexpr float kMainButtonHeight = 40.0f;
constexpr float kFrame = 236.0f;         // the scanner's frame on the start page
constexpr float kTile = 172.0f;          // the white tile in it
constexpr float kTilePadding = 16.0f;    // the white edge a code needs around it
constexpr float kPanelWidth = 320.0f;
constexpr float kGap = 14.0f;
constexpr int kEnlargedBelow = 800;      // a picture smaller than this is shown pixel by pixel

// What the start page's code says. Capitals make it the smallest there is
// (21 by 21), whose large squares read as "QR code" at a glance; and it is
// a real one.
const char* const kStartCode = "HTTPS://ULTRAOS.EU";

const ThemeRoles& Roles() { return UltraCanvasTheme::Current().roles; }
float FontSizeOf(ThemeTextRole role) { return static_cast<float>(UltraCanvasTheme::Current().FontSize(role)); }

std::shared_ptr<UltraCanvasContainer> Column(const std::string& id, float gap,
                                             CSSLayout::AlignItems align = CSSLayout::AlignItems::Stretch) {
    auto column = CreateContainer(id, 0, 0, 0, 0);
    column->size.width = CSSLayout::Dimension::Auto();
    column->size.height = CSSLayout::Dimension::Auto();
    column->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(align);
    column->layoutItem.SetFlexShrink(0);
    return column;
}

std::shared_ptr<UltraCanvasContainer> Row(const std::string& id, float height, float gap) {
    auto row = CreateContainer(id, 0, 0, 0, height);
    row->size.width = CSSLayout::Dimension::Auto();
    row->layout.SetFlexRow().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0);
    return row;
}

// Text in one of the theme's inks, following it, as many lines as it needs.
std::shared_ptr<UltraCanvasLabel> Words(const std::string& id, const std::string& text,
                                        ThemeTextRole role = ThemeTextRole::Body,
                                        LabelVariant variant = LabelVariant::Body) {
    auto label = CreateLabel(id, 0, 0, 0, 0, text);
    label->SetFontSize(FontSizeOf(role));
    label->SetThemeVariant(variant);
    label->SetFollowTheme(true);
    label->SetWrap(TextWrap::WrapWordChar);
    label->size.width = CSSLayout::Dimension::Auto();
    label->size.height = CSSLayout::Dimension::Auto();
    label->layoutItem.SetFlexShrink(0);
    return label;
}

std::shared_ptr<UltraCanvasButton> Button(const std::string& id, const std::string& text, bool primary, float height,
                                          const std::string& icon = {}) {
    auto button = CreateButton(id, 0, 0, 96, height, text);
    button->size.width = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints limits = button->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    if (icon.empty()) limits.minWidth = CSSLayout::Dimension::Px(96);
    button->boxConstraints = limits;
    button->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    button->SetThemeVariant(primary ? ButtonVariant::Primary : ButtonVariant::Standard);
    button->SetFollowTheme(true);
    if (!icon.empty()) {
        button->SetIcon(NormalizePath(GetResourcesDir() + icon));
        button->SetIconSize(18, 18);
        button->SetUseIconAsMask(true);
        button->SetIconSpacing(8);
        button->SetPadding(0, 16, 0, 14);
    }
    return button;
}

std::string FileName(const std::string& path) { return PathToUtf8(PathFromUtf8(path).filename()); }

// Whether the file is a drawing, which stays sharp at any size as it is.
bool IsDrawing(const std::string& path) {
    std::string extension = PathToUtf8(PathFromUtf8(path).extension());
    for (char& c : extension)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return extension == ".svg" || extension == ".svgz";
}

bool IsPasteKey(const UCEvent& event) {
    if (event.virtualKey == UCKeys::V) return (event.ctrl || event.meta) && !event.shift && !event.alt;
    return event.virtualKey == UCKeys::Insert && event.shift && !event.ctrl && !event.meta && !event.alt;
}

Point2Df MiddleOf(const QRScanResult& code) {
    Point2Df middle(0, 0);
    for (const Point2Df& corner : code.polygon) {
        middle.x += corner.x / static_cast<float>(code.polygon.size());
        middle.y += corner.y / static_cast<float>(code.polygon.size());
    }
    return middle;
}

// From the top down and, side by side, from left to right: the order the
// cards are in, and the one a person looks at the picture in.
PictureReader::Codes InReadingOrder(PictureReader::Codes codes) {
    std::sort(codes.begin(), codes.end(),
              [](const QRScanResult& a, const QRScanResult& b) { return MiddleOf(a).y < MiddleOf(b).y; });
    for (auto row = codes.begin(); row != codes.end();) {
        const float middle = MiddleOf(*row).y;
        float half = 0;
        for (const Point2Df& corner : row->polygon) half = std::max(half, std::abs(corner.y - middle));
        const auto next = std::find_if(row, codes.end(),
                                       [&](const QRScanResult& code) { return MiddleOf(code).y > middle + half; });
        std::sort(row, next, [](const QRScanResult& a, const QRScanResult& b) { return MiddleOf(a).x < MiddleOf(b).x; });
        row = next == row ? next + 1 : next;
    }
    return codes;
}

std::string KindName(QRContentKind kind) {
    switch (kind) {
        case QRContentKind::Link:         return Tr("Web address");
        case QRContentKind::EmailAddress: return Tr("Email");
        case QRContentKind::PhoneNumber:  return Tr("Phone number");
        case QRContentKind::PlainText:    break;
    }
    return Tr("Text");
}

} // namespace

QRreaderWindow::QRreaderWindow(UltraCanvasApplication& app) : app_(app) {}

QRreaderWindow::~QRreaderWindow() {
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
}

// ===========================================================================
// The pages
// ===========================================================================

bool QRreaderWindow::Create() {
    WindowConfig config;
    config.title = std::string("QRreader ") + QRREADER_VERSION;
    config.width = 880;
    config.height = 640;
    config.minWidth = 620;
    config.minHeight = 540;
    config.backgroundColor = Roles().ground;
    window_ = CreateWindow(config);
    if (!window_) return false;

    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(16, 18, 14, 18);
    startPage_ = BuildStartPage();
    window->AddChild(startPage_);
    readPage_ = BuildReadPage();
    window->AddChild(readPage_);
    ShowPage(false);

    ApplyLook();
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });

    // Before the element under the pointer or in focus: a picture can be
    // dropped anywhere, and the keys work wherever the focus is.
    window->InstallEventFilter("QRreader.window", [this](const UCEvent& event) { return OnWindowEvent(event); },
                               {UCEventType::DragEnter, UCEventType::DragOver, UCEventType::DragLeave,
                                UCEventType::Drop, UCEventType::KeyDown});
    window->onWindowClosing = [this]() {
        app_.RequestExit();
        return true;
    };
    return true;
}

void QRreaderWindow::Show() {
    if (!window_) return;
    window_->Show();
    // Once, to say what the page is for
    codeFrame_->SweepOnce();
}

std::shared_ptr<UltraCanvasContainer> QRreaderWindow::BuildStartPage() {
    auto page = Column("qr.start", kGap);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    dropZone_ = CreateContainer("qr.drop", 0, 0, 0, 0);
    dropZone_->size.width = CSSLayout::Dimension::Auto();
    dropZone_->size.height = CSSLayout::Dimension::Auto();
    dropZone_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center)
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    dropZone_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    dropZone_->SetPadding(20, 32, 20, 32);

    codeFrame_ = std::make_shared<QRViewfinder>("qr.frame");
    codeFrame_->SetElementSize(CSSLayout::Dimension::Px(kFrame), CSSLayout::Dimension::Px(kFrame));
    codeFrame_->layoutItem.SetFlexShrink(0);
    codeFrame_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Center)
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    // White whatever the theme: a code is dark on light, and this one can be
    // read with a phone.
    auto tile = CreateContainer("qr.tile", 0, 0, kTile, kTile);
    tile->layoutItem.SetFlexShrink(0);
    tile->SetBackgroundColor(Colors::White);
    tile->SetBorderRadius(16);
    tile->SetPadding(kTilePadding);
    auto code = std::make_shared<UltraCanvasQRCode>("qr.symbol", 0, 0, static_cast<int>(kTile - 2 * kTilePadding),
                                                    static_cast<int>(kTile - 2 * kTilePadding));
    code->SetErrorCorrection(QRErrorCorrection::Low);
    code->SetQuietZoneModules(0);
    code->SetFinderStyle(QRFinderStyle::Rounded);
    code->SetForegroundColor(Color(24, 26, 34));
    code->SetContent(kStartCode);
    tile->AddChild(code);
    codeFrame_->AddChild(tile);
    dropZone_->AddChild(codeFrame_);

    headline_ = Words("qr.headline", Tr("Drop a picture of a QR code here"), ThemeTextRole::Title, LabelVariant::Heading);
    headline_->SetFontSize(FontSizeOf(ThemeTextRole::Title) * 1.2f);
    headline_->SetFontWeight(FontWeight::Bold);
    headline_->SetAlignment(TextAlignment::Center);
    headline_->SetMargin(18, 0, 0, 0);
    dropZone_->AddChild(headline_);

    auto more = Words("qr.more", Tr("or open a file, or paste a picture you copied"), ThemeTextRole::Body,
                      LabelVariant::Muted);
    more->SetAlignment(TextAlignment::Center);
    dropZone_->AddChild(more);

    auto buttons = Row("qr.start.buttons", kMainButtonHeight, 10);
    buttons->SetMargin(16, 0, 0, 0);
    openButton_ = Button("qr.start.open", Tr("Open picture"), true, kMainButtonHeight, "media/icons/folder-open.svg");
    openButton_->onClick = [this]() { ChooseFile(); };
    buttons->AddChild(openButton_);
    auto paste = Button("qr.start.paste", Tr("Paste"), false, kMainButtonHeight, "media/icons/paste.svg");
    paste->onClick = [this]() { Paste(); };
    buttons->AddChild(paste);
    dropZone_->AddChild(buttons);

    startNote_ = Words("qr.start.note", "", ThemeTextRole::Body);
    startNote_->SetAlignment(TextAlignment::Center);
    startNote_->SetMargin(8, 0, 0, 0);
    // It keeps its line while it says nothing, so nothing moves when it does
    CSSLayout::BoxConstraints line = startNote_->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    line.minHeight = CSSLayout::Dimension::Px(FontSizeOf(ThemeTextRole::Body) * 1.6f);
    startNote_->boxConstraints = line;
    dropZone_->AddChild(startNote_);
    page->AddChild(dropZone_);

    auto promise = Words("qr.promise", Tr("You see the link before it opens in your browser. Your pictures stay on this computer."),
                         ThemeTextRole::Caption, LabelVariant::Muted);
    promise->SetAlignment(TextAlignment::Center);
    page->AddChild(promise);
    return page;
}

std::shared_ptr<UltraCanvasContainer> QRreaderWindow::BuildReadPage() {
    auto page = Column("qr.read", kGap);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    auto bar = Row("qr.read.bar", kControlHeight, 10);
    auto back = Button("qr.back", Tr("Back"), false, kControlHeight, "media/icons/angle-left.svg");
    back->onClick = [this]() { ShowPage(false); };
    bar->AddChild(back);
    pictureName_ = CreateLabel("qr.name", 0, 0, 0, kControlHeight, "");
    pictureName_->SetFontSize(FontSizeOf(ThemeTextRole::Body));
    pictureName_->SetFollowTheme(true);
    pictureName_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    bar->AddChild(pictureName_);
    auto paste = Button("qr.read.paste", Tr("Paste"), false, kControlHeight, "media/icons/paste.svg");
    paste->onClick = [this]() { Paste(); };
    bar->AddChild(paste);
    auto open = Button("qr.read.open", Tr("Open picture"), false, kControlHeight, "media/icons/folder-open.svg");
    open->onClick = [this]() { ChooseFile(); };
    bar->AddChild(open);
    page->AddChild(bar);

    auto body = CreateContainer("qr.read.body", 0, 0, 0, 0);
    body->size.width = CSSLayout::Dimension::Auto();
    body->layout.SetFlexRow().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    pictureFrame_ = std::make_shared<QRViewfinder>("qr.picture.frame");
    pictureFrame_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pictureFrame_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    pictureFrame_->SetPadding(24);
    pictureView_ = std::make_shared<QRPictureView>("qr.picture");
    pictureView_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    pictureFrame_->AddChild(pictureView_);
    body->AddChild(pictureFrame_);

    auto panel = CreateContainer("qr.panel", 0, 0, kPanelWidth, 0);
    panel->size.height = CSSLayout::Dimension::Auto();
    panel->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    panel->layoutItem.SetFlexShrink(0);
    found_ = Words("qr.found", "", ThemeTextRole::Heading, LabelVariant::Heading);
    found_->SetFontWeight(FontWeight::Bold);
    panel->AddChild(found_);
    advice_ = Words("qr.advice", Tr("Try a sharper picture, or one that shows the whole code with the white edge around it."),
                    ThemeTextRole::Body, LabelVariant::Muted);
    panel->AddChild(advice_);
    cards_ = CreateScrollableContainer("qr.cards", 0, 0, 0, 0);
    cards_->size.width = CSSLayout::Dimension::Auto();
    cards_->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    cards_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    panel->AddChild(cards_);
    readNote_ = Words("qr.read.note", "", ThemeTextRole::Body, LabelVariant::Muted);
    panel->AddChild(readNote_);
    body->AddChild(panel);
    page->AddChild(body);
    return page;
}

std::shared_ptr<UltraCanvasCard> QRreaderWindow::BuildCard(const QRContent& content, int number) {
    const std::string id = "qr.card" + std::to_string(number);
    const std::string kind = KindName(content.kind);
    auto card = std::make_shared<UltraCanvasCard>(id, content.title.empty() ? kind : content.title,
                                                  content.title.empty() ? std::string() : kind);
    card->SetFollowTheme(true);
    card->layoutItem.SetFlexShrink(0);
    // The site is what to look at before opening a link, so all of it shows
    if (auto title = card->GetTitleLabel()) {
        title->SetWrap(TextWrap::WrapWordChar);
        title->SetInsertHyphens(false);
        title->size.height = CSSLayout::Dimension::Auto();
    }
    if (number > 0) {
        auto badge = CreateBadge(id + ".number", 0, 0, std::to_string(number), BadgeVariant::Primary);
        badge->SetFollowTheme(true);
        card->SetTrailing(badge);
    }
    auto text = Words(id + ".text", content.text);
    text->SetInsertHyphens(false);   // an address, to be read as it is
    text->SetSelectable(true);
    card->AddContent(text);

    auto copy = card->AddActionButton(id + ".copy", Tr("Copy"), [this, content]() { CopyContent(content); });
    copy->SetFollowTheme(true);
    if (content.CanOpen()) {
        auto open = card->AddActionButton(id + ".open",
                                          content.kind == QRContentKind::Link ? Tr("Open link") : Tr("Open"),
                                          [this, content]() { OpenContent(content); });
        open->SetThemeVariant(ButtonVariant::Primary);
        open->SetFollowTheme(true);
    }
    return card;
}

void QRreaderWindow::ShowPage(bool reading) {
    reading_ = reading;
    if (!reading) {
        // Any answer still to come is for a picture nobody looks at
        ++pictureSerial_;
        pictureFrame_->SetSweeping(false);
    }
    startPage_->SetVisible(!reading);
    readPage_->SetVisible(reading);
    Say("", false);
    if (reading) codeFrame_->SetSweeping(false);
    else openButton_->SetFocus(true);
    window_->InvalidateLayout();
    window_->RequestRedraw();
}

// ===========================================================================
// A picture
// ===========================================================================

void QRreaderWindow::ChooseFile() {
    FileDialogOptions options;
    options.title = Tr("Open picture");
    options.parentWindow = window_.get();
    UltraCanvasFileLoader::AddLoadTypes(options, Tr("Pictures"), {MediaFormatCategory::Bitmap, MediaFormatCategory::Vector});
    UltraCanvasFileLoader::OpenFileDialog(options, [this](DialogResult result, const std::string& path) {
        if (result == DialogResult::OK && !path.empty()) OpenFiles({path});
    });
}

void QRreaderWindow::OpenFiles(const std::vector<std::string>& paths) {
    if (paths.empty()) return;
    for (const std::string& path : paths) {
        PictureSource source;
        source.path = path;
        const auto picture = source.Load();
        if (!picture || !picture->IsValid()) continue;
        ShowPicture(source, picture, FileName(path));
        if (paths.size() > 1) Say(TrF("Showing 1 of {0} files.", paths.size()), false);
        return;
    }
    Say(TrF("{0} is not a picture this computer can read.", FileName(paths.front())), true);
}

void QRreaderWindow::Paste() {
    auto* clipboard = GetClipboard();
    // A copied file first: a file manager puts its icon beside it as a picture
    std::vector<std::string> files;
    if (clipboard && clipboard->GetFiles(files) && !files.empty()) {
        OpenFiles(files);
        return;
    }
    std::vector<uint8_t> bytes;
    std::string format;
    if (clipboard && clipboard->GetImage(bytes, format) && !bytes.empty()) {
        PictureSource source;
        source.bytes = std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes));
        const auto picture = source.Load();
        if (picture && picture->IsValid()) {
            ShowPicture(source, picture, Tr("Pasted picture"));
            return;
        }
    }
    Say(Tr("There is no picture to paste. Copy one first."), true);
}

void QRreaderWindow::ShowPicture(const PictureSource& source, const std::shared_ptr<UCImage>& picture,
                                 const std::string& name) {
    ShowPage(true);
    pictureName_->SetText(name);
    // White behind a picture one can see through, as the paper a code is
    // printed on
    onWhite_ = picture->HasTransparency();
    ApplyLook();
    const bool enlarged = std::max(picture->GetWidth(), picture->GetHeight()) < kEnlargedBelow;
    pictureView_->ShowPicture(picture, enlarged && !IsDrawing(source.path));

    found_->SetText(Tr("Looking for a QR code…"));
    advice_->SetVisible(false);
    cards_->ClearChildren();
    pictureFrame_->SetSweeping(true);
    const std::uint64_t serial = ++pictureSerial_;
    reader_.Read(source, [this, serial](PictureReader::Codes codes) {
        if (serial == pictureSerial_) ShowCodes(codes);
    });
}

void QRreaderWindow::ShowCodes(const PictureReader::Codes& codes) {
    pictureFrame_->SetSweeping(false);

    // The same code twice in a picture is one card
    std::vector<QRContent> contents;
    std::vector<QRPictureMark> marks;
    for (const QRScanResult& code : InReadingOrder(codes)) {
        QRContent content = ReadQRContent(code.data);
        if (content.text.empty()) continue;
        auto same = std::find_if(contents.begin(), contents.end(),
                                 [&](const QRContent& other) { return other.text == content.text; });
        if (same == contents.end()) same = contents.insert(contents.end(), std::move(content));
        marks.push_back({code.polygon, static_cast<int>(same - contents.begin()) + 1});
    }
    const bool several = contents.size() > 1;
    if (!several)
        for (QRPictureMark& mark : marks) mark.number = 0;
    pictureView_->SetMarks(std::move(marks));

    found_->SetText(contents.empty() ? Tr("No QR code found")
                                     : TrN("{n} QR code found", "{n} QR codes found",
                                           static_cast<long long>(contents.size())));
    advice_->SetVisible(contents.empty());
    for (std::size_t i = 0; i < contents.size(); ++i)
        cards_->AddChild(BuildCard(contents[i], several ? static_cast<int>(i) + 1 : 0));
    // One code: Return opens it - or copies it, when there is nothing to open
    if (contents.size() == 1) {
        if (auto* card = dynamic_cast<UltraCanvasCard*>(cards_->FindChildById("qr.card0"))) {
            const auto actions = card->GetActions();
            if (auto* open = actions->FindChildById("qr.card0.open")) open->SetFocus(true);
            else if (auto* copy = actions->FindChildById("qr.card0.copy")) copy->SetFocus(true);
        }
    }
    window_->InvalidateLayout();
    window_->RequestRedraw();
}

// ===========================================================================
// What the person does
// ===========================================================================

bool QRreaderWindow::OnWindowEvent(const UCEvent& event) {
    switch (event.type) {
        case UCEventType::DragEnter:
        case UCEventType::DragOver:
            SetTargeted(true);
            return true;
        case UCEventType::DragLeave:
            SetTargeted(false);
            return true;
        case UCEventType::Drop:
            SetTargeted(false);
            OpenFiles(event.droppedFiles);
            return true;
        case UCEventType::KeyDown:
            if (IsPasteKey(event)) {
                Paste();
                return true;
            }
            if (event.virtualKey == UCKeys::O && (event.ctrl || event.meta) && !event.shift && !event.alt) {
                ChooseFile();
                return true;
            }
            if (event.virtualKey == UCKeys::Escape && reading_) {
                ShowPage(false);
                return true;
            }
            return false;
        default:
            return false;
    }
}

void QRreaderWindow::SetTargeted(bool targeted) {
    if (targeted_ == targeted) return;
    targeted_ = targeted;
    codeFrame_->SetTargeted(targeted);
    codeFrame_->SetSweeping(targeted);
    pictureFrame_->SetTargeted(targeted);
    headline_->SetText(targeted ? Tr("Let go to read the code") : Tr("Drop a picture of a QR code here"));
    if (targeted) Say("", false);
    ApplyLook();
}

void QRreaderWindow::OpenContent(const QRContent& content) {
    OpenURL(content.address);
    Say(TrF("Opening {0}", content.title), false);
}

void QRreaderWindow::CopyContent(const QRContent& content) {
    if (SetClipboardText(content.text)) Say(Tr("Copied"), false);
}

void QRreaderWindow::Say(const std::string& text, bool problem) {
    noteIsProblem_ = problem;
    startNote_->SetText(text);
    readNote_->SetText(text);
    readNote_->SetVisible(!text.empty());
    ApplyLook();
}

void QRreaderWindow::ApplyLook() {
    if (!window_) return;
    const ThemeRoles& roles = Roles();
    window_->SetBackgroundColor(roles.ground);
    dropZone_->SetBackgroundColor(targeted_ ? roles.accentSoft : roles.panel);
    dropZone_->SetBorders(2.0f, targeted_ ? roles.accent : roles.lineStrong, 18.0f, UCDashPattern({7.0, 6.0}));
    codeFrame_->SetBackgroundColor(targeted_ ? roles.panel : roles.accentSoft);
    codeFrame_->SetBorderRadius(28);
    const Color frame = targeted_ ? roles.accentSoft : roles.panel;
    pictureFrame_->SetBackgroundColor(frame);
    pictureFrame_->SetBorderRadius(18);
    pictureView_->SetCanvasColor(onWhite_ ? Colors::White : frame);
    for (UltraCanvasLabel* note : {startNote_.get(), readNote_.get()})
        note->SetTextColor(noteIsProblem_ ? roles.danger : roles.inkMuted);
    window_->RequestRedraw();
}

} // namespace QRreader
