// Apps/QRreader/ui/QRreaderWindow.cpp
// See QRreaderWindow.h.
// Version: 0.3.0 - the camera's light and zoom
// Version: 0.2.0 - the phone's form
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
#include "UltraCanvasDebug.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasVideoDevices.h"
#include "UltraCanvasVideoRecorderElement.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#ifndef QRREADER_VERSION
#error "QRREADER_VERSION must come from Docs/QRreader/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace QRreader {

namespace {

constexpr float kControlHeight = 32.0f;
constexpr float kPhoneControlHeight = 44.0f;     // what a finger hits
constexpr float kMainButtonHeight = 40.0f;
constexpr float kScanButtonHeight = 54.0f;
constexpr float kFrame = 236.0f;         // the scanner's frame on the start page
constexpr float kTile = 172.0f;          // the white tile in it
constexpr float kTilePadding = 16.0f;    // the white edge a code needs around it
constexpr float kPanelWidth = 320.0f;
constexpr float kGap = 14.0f;
constexpr float kPhoneGap = 24.0f;       // between the symbol and the words
constexpr float kHeadline = 1.2f;        // of the theme's title size
constexpr float kLargeWords = 336.0f;    // from this width on the words have large letters: a 360 point phone
constexpr float kPhoneWords = 360.0f;    // the words and buttons are no wider than this
constexpr int kPhoneMargin = 12;
constexpr float kFrameRadius = 18.0f;
constexpr unsigned int kLookEveryMs = 120;
constexpr float kCameraSideWidth = 232.0f;   // what stands beside the camera's picture, held sideways
constexpr float kZoomStepWidth = 56.0f;
constexpr std::array<double, 3> kZoomSteps = {1.0, 2.0, 4.0};
constexpr double kMostZoom = 8.0;        // with two fingers; beyond it a phone only enlarges its pixels
constexpr int kEnlargedBelow = 800;      // a picture smaller than this is shown pixel by pixel

// Whether there is a settings page to send a person to, who refused the camera
#if defined(__ANDROID__) || defined(ULTRACANVAS_IOS)
constexpr bool kHasAppSettings = true;
#else
constexpr bool kHasAppSettings = false;
#endif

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

// The way back to the start page. A phone's row has no room to spare for the
// word, and its arrow alone is what every app there has.
std::shared_ptr<UltraCanvasButton> BackButton(const std::string& id, float height, bool phone) {
    auto back = Button(id, phone ? std::string() : Tr("Back"), false, height, "media/icons/angle-left.svg");
    if (phone) {
        back->SetPadding(0);
        back->size.width = CSSLayout::Dimension::Px(height);
        back->SetAccessibleName(Tr("Back"));
    }
    return back;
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

// A camera's frame as a picture of its own.
std::shared_ptr<UCImage> PictureOf(const UCVideoFrame& frame) {
    const int width = frame.GetWidth(), height = frame.GetHeight();
    if (frame.GetInfo().pixelFormat != VideoPixelFormat::RGBA32)
        return UCImage::FromBgra(frame.GetData(), width, height, frame.GetStride(), /*opaque=*/true);
    const std::size_t row = static_cast<std::size_t>(width) * 4;
    if (static_cast<std::size_t>(frame.GetStride()) == row) return UCImage::FromRgba(frame.GetData(), width, height);
    std::vector<std::uint8_t> packed(row * static_cast<std::size_t>(height));
    for (int y = 0; y < height; ++y)
        std::copy_n(frame.GetData() + static_cast<std::size_t>(y) * frame.GetStride(), row, packed.data() + y * row);
    return UCImage::FromRgba(packed.data(), width, height);
}

// The step a zoom is at, or has gone beyond.
int ZoomStepOf(double zoom) {
    int step = 0;
    while (step + 1 < static_cast<int>(kZoomSteps.size()) && zoom > kZoomSteps[static_cast<std::size_t>(step) + 1] - 0.05) ++step;
    return step;
}

// "2×", "2.6×"
std::string ZoomText(double zoom) {
    return UltraLocalisation::FormatNumber(std::round(zoom * 10.0) / 10.0, -1, false) + "\u00D7";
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

QRreaderWindow::QRreaderWindow(UltraCanvasApplication& app, QRreaderForm form)
    : app_(app), phone_(form == QRreaderForm::Phone), controlHeight_(phone_ ? kPhoneControlHeight : kControlHeight) {}

QRreaderWindow::~QRreaderWindow() {
    *alive_ = false;
    app_.SetOpenFilesHandler(nullptr);
    if (camera_) CloseCamera();
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
}

// ===========================================================================
// The pages
// ===========================================================================

bool QRreaderWindow::Create() {
    WindowConfig config;
    config.title = std::string("QRreader ") + QRREADER_VERSION;
    // A phone gives its own size; the numbers are for `--phone`
    config.width = phone_ ? 400 : 880;
    config.height = phone_ ? 800 : 640;
    config.minWidth = phone_ ? 320 : 620;
    config.minHeight = phone_ ? 320 : 540;
    config.backgroundColor = Roles().ground;
    window_ = CreateWindow(config);
    if (!window_) return false;

    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    if (phone_) window->SetPadding(kPhoneMargin);
    else window->SetPadding(16, 18, 14, 18);
    startPage_ = phone_ ? BuildPhoneStartPage() : BuildStartPage();
    window->AddChild(startPage_);
    if (phone_) {
        cameraPage_ = BuildCameraPage();
        window->AddChild(cameraPage_);
    }
    readPage_ = BuildReadPage();
    window->AddChild(readPage_);
    ShowPage(Page::Start);

    ApplyLook();
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });

    // Before the element under the pointer or in focus: a picture can be
    // dropped anywhere, and the keys work wherever the focus is.
    window->InstallEventFilter("QRreader.window", [this](const UCEvent& event) { return OnWindowEvent(event); },
                               {UCEventType::DragEnter, UCEventType::DragOver, UCEventType::DragLeave,
                                UCEventType::Drop, UCEventType::KeyDown});
    window->onWindowClosing = [this]() {
        // Android's back key: from the other pages to the start page
        if (phone_ && page_ != Page::Start) {
            ShowPage(Page::Start);
            return false;
        }
        app_.RequestExit();
        return true;
    };
    if (phone_) {
        window->onWindowResize = [this](int width, int height) { ArrangeForSize(width, height); };
        ArrangeForSize(window->GetWidth(), window->GetHeight());
        // The camera is another app's as soon as this one is not in front,
        // and its own again after. It never asks here: a person who has just
        // refused would be asked again at once.
        window->onWindowBlur = [this]() { CloseCamera(); };
        window->onWindowFocus = [this]() {
            if (page_ == Page::Camera && UltraCanvasVideoDevices::GetCameraPermission() == CameraPermission::Granted)
                OpenCamera();
        };
    }
    app_.SetOpenFilesHandler([this](const std::vector<std::string>& paths) { OpenFiles(paths); });
    return true;
}

void QRreaderWindow::ArrangeForSize(int width, int height) {
    // Upright, one below the other; held sideways, side by side
    const bool wide = width > height;
    const float room = static_cast<float>(width) - 2 * kPhoneMargin;
    if (wide) dropZone_->layout.SetFlexRow();
    else dropZone_->layout.SetFlexColumn();
    // The symbol is as large as the words and buttons leave it
    const float frame = std::clamp(wide ? static_cast<float>(height) - 90.0f : static_cast<float>(height) * 0.36f, 132.0f,
                                   kFrame);
    const float tile = std::round(frame * kTile / kFrame);
    const float padding = std::round(frame * kTilePadding / kFrame);
    codeFrame_->SetElementSize(CSSLayout::Dimension::Px(frame), CSSLayout::Dimension::Px(frame));
    codeTile_->SetElementSize(CSSLayout::Dimension::Px(tile), CSSLayout::Dimension::Px(tile));
    codeTile_->SetPadding(padding);
    code_->SetElementSize(CSSLayout::Dimension::Px(tile - 2 * padding), CSSLayout::Dimension::Px(tile - 2 * padding));
    const float words = std::min(kPhoneWords, wide ? room - frame - kPhoneGap : room);
    startWords_->size.width = CSSLayout::Dimension::Px(words);
    // The longest languages do not fit a small phone in the large letters
    const bool large = words >= kLargeWords;
    headline_->SetFontSize(FontSizeOf(ThemeTextRole::Title) * (large ? kHeadline : 1.0f));
    scanButton_->SetFontSize(FontSizeOf(large ? ThemeTextRole::Heading : ThemeTextRole::Body));

    if (wide) {
        readBody_->layout.SetFlexRow();
        panel_->size.width = CSSLayout::Dimension::Px(std::min(kPanelWidth, room / 2));
        panel_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetFlexBasis(CSSLayout::Dimension::Auto());
        cameraBody_->layout.SetFlexRow();
        cameraSide_->size.width = CSSLayout::Dimension::Px(kCameraSideWidth);
    } else {
        readBody_->layout.SetFlexColumn();
        panel_->size.width = CSSLayout::Dimension::Auto();
        panel_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        cameraBody_->layout.SetFlexColumn();
        cameraSide_->size.width = CSSLayout::Dimension::Auto();
    }
    window_->InvalidateLayout();
    window_->RequestRedraw();
}

void QRreaderWindow::Show() {
    if (!window_) return;
    window_->Show();
    // Once, to say what the page is for
    codeFrame_->SweepOnce();
}

// The QR code in the scanner's frame: what the app is for, before any word is
// read.
std::shared_ptr<QRViewfinder> QRreaderWindow::BuildSymbol() {
    auto frame = std::make_shared<QRViewfinder>("qr.frame");
    frame->SetElementSize(CSSLayout::Dimension::Px(kFrame), CSSLayout::Dimension::Px(kFrame));
    frame->layoutItem.SetFlexShrink(0);
    frame->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Center)
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    // White whatever the theme: a code is dark on light, and this one can be
    // read with a phone.
    codeTile_ = CreateContainer("qr.tile", 0, 0, kTile, kTile);
    codeTile_->layoutItem.SetFlexShrink(0);
    codeTile_->SetBackgroundColor(Colors::White);
    codeTile_->SetBorderRadius(16);
    codeTile_->SetPadding(kTilePadding);
    code_ = std::make_shared<UltraCanvasQRCode>("qr.symbol", 0, 0, static_cast<int>(kTile - 2 * kTilePadding),
                                                static_cast<int>(kTile - 2 * kTilePadding));
    code_->SetErrorCorrection(QRErrorCorrection::Low);
    code_->SetQuietZoneModules(0);
    code_->SetFinderStyle(QRFinderStyle::Rounded);
    code_->SetForegroundColor(Color(24, 26, 34));
    code_->SetContent(kStartCode);
    codeTile_->AddChild(code_);
    frame->AddChild(codeTile_);
    return frame;
}

std::shared_ptr<UltraCanvasLabel> QRreaderWindow::BuildHeadline(const std::string& text) {
    auto headline = Words("qr.headline", text, ThemeTextRole::Title, LabelVariant::Heading);
    headline->SetFontSize(FontSizeOf(ThemeTextRole::Title) * kHeadline);
    headline->SetFontWeight(FontWeight::Bold);
    headline->SetAlignment(TextAlignment::Center);
    return headline;
}

std::shared_ptr<UltraCanvasLabel> QRreaderWindow::BuildStartNote() {
    auto note = Words("qr.start.note", "", ThemeTextRole::Body);
    note->SetAlignment(TextAlignment::Center);
    note->SetMargin(8, 0, 0, 0);
    // It keeps its line while it says nothing, so nothing moves when it does
    CSSLayout::BoxConstraints line = note->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    line.minHeight = CSSLayout::Dimension::Px(FontSizeOf(ThemeTextRole::Body) * 1.6f);
    note->boxConstraints = line;
    return note;
}

std::shared_ptr<UltraCanvasLabel> QRreaderWindow::BuildPromise() {
    auto promise = Words("qr.promise", Tr("You see the link before it opens in your browser. Your pictures stay on this device."),
                         ThemeTextRole::Caption, LabelVariant::Muted);
    promise->SetAlignment(TextAlignment::Center);
    return promise;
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

    codeFrame_ = BuildSymbol();
    dropZone_->AddChild(codeFrame_);

    headline_ = BuildHeadline(Tr("Drop a picture of a QR code here"));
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

    startNote_ = BuildStartNote();
    dropZone_->AddChild(startNote_);
    page->AddChild(dropZone_);
    page->AddChild(BuildPromise());
    return page;
}

std::shared_ptr<UltraCanvasContainer> QRreaderWindow::BuildPhoneStartPage() {
    auto page = Column("qr.start", kGap);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    dropZone_ = CreateContainer("qr.drop", 0, 0, 0, 0);
    dropZone_->size.width = CSSLayout::Dimension::Auto();
    dropZone_->size.height = CSSLayout::Dimension::Auto();
    dropZone_->layout.SetFlexColumn().SetFlexGap(kPhoneGap).SetFlexAlignItems(CSSLayout::AlignItems::Center)
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    dropZone_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    codeFrame_ = BuildSymbol();
    // It looks like something to tap, so it is
    codeFrame_->onTap = [this]() { Scan(); };
    dropZone_->AddChild(codeFrame_);

    startWords_ = Column("qr.start.words", 6);
    headline_ = BuildHeadline(Tr("Scan a QR code"));
    startWords_->AddChild(headline_);
    auto more = Words("qr.more", Tr("with the camera or from a picture"), ThemeTextRole::Body, LabelVariant::Muted);
    more->SetAlignment(TextAlignment::Center);
    startWords_->AddChild(more);

    scanButton_ = Button("qr.start.scan", Tr("Scan with the camera"), true, kScanButtonHeight, "media/icons/qr-scan.svg");
    scanButton_->SetIconSize(22, 22);
    scanButton_->SetMargin(16, 0, 4, 0);
    scanButton_->onClick = [this]() { Scan(); };
    startWords_->AddChild(scanButton_);
    auto others = Row("qr.start.buttons", controlHeight_, 10);
    // One below the other where a language's words are too long for the row
    others->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);
    others->size.height = CSSLayout::Dimension::Auto();
    openButton_ = Button("qr.start.open", Tr("Open picture"), false, controlHeight_, "media/icons/folder-open.svg");
    openButton_->onClick = [this]() { ChooseFile(); };
    auto paste = Button("qr.start.paste", Tr("Paste"), false, controlHeight_, "media/icons/paste.svg");
    paste->onClick = [this]() { Paste(); };
    // As wide as their words need, and the rest of the row shared out
    for (const auto& button : {openButton_, paste}) {
        button->layoutItem.SetFlexGrow(1);
        others->AddChild(button);
    }
    startWords_->AddChild(others);
    startNote_ = BuildStartNote();
    startWords_->AddChild(startNote_);
    dropZone_->AddChild(startWords_);
    page->AddChild(dropZone_);
    page->AddChild(BuildPromise());
    return page;
}

std::shared_ptr<UltraCanvasContainer> QRreaderWindow::BuildCameraPage() {
    auto page = Column("qr.camera", kGap);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    auto bar = Row("qr.camera.bar", controlHeight_, 10);
    auto back = BackButton("qr.camera.back", controlHeight_, phone_);
    back->onClick = [this]() { ShowPage(Page::Start); };
    bar->AddChild(back);
    auto title = CreateLabel("qr.camera.title", 0, 0, 0, controlHeight_, Tr("Scan a QR code"));
    title->SetFontSize(FontSizeOf(ThemeTextRole::Body));
    title->SetFollowTheme(true);
    title->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    bar->AddChild(title);
    page->AddChild(bar);

    cameraBody_ = CreateContainer("qr.camera.body", 0, 0, 0, 0);
    cameraBody_->size.width = CSSLayout::Dimension::Auto();
    cameraBody_->layout.SetFlexColumn().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    cameraBody_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    cameraFrame_ = std::make_shared<QRViewfinder>("qr.camera.frame");
    cameraFrame_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    cameraFrame_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    camera_ = CreateVideoRecorder("qr.camera.view", 0, 0, 0, 0);
    camera_->size.width = CSSLayout::Dimension::Auto();
    camera_->size.height = CSSLayout::Dimension::Auto();
    camera_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    VideoCaptureConfig capture;
    capture.captureAudio = false;      // a code has no sound
    capture.width = 1280;
    capture.height = 720;
    camera_->SetConfig(capture);
    VideoRecorderStyle look = camera_->GetStyle();
    // What it sees and nothing else: no picture is kept
    look.showRecordButton = look.showElapsedTime = look.showCameraSelect = false;
    look.previewFit = ImageFitMode::Cover;
    look.cornerRadius = kFrameRadius;
    look.pinchZoomLimit = kMostZoom;
    camera_->SetStyle(look);
    // May come from the camera's own thread
    camera_->onError = [this, alive = std::weak_ptr<bool>(alive_)](const std::string& message) {
        debugOutput << "QRreader: camera: " << message << std::endl;
        app_.PostToUIThread([this, alive]() {
            if (alive.lock() && page_ == Page::Camera) ShowCameraProblem(Tr("The camera could not be opened."), false);
        });
    };
    camera_->onZoomChanged = [this](double factor) {
        zoom_ = factor;
        ShowZoom();
    };
    cameraFrame_->AddChild(camera_);
    cameraBody_->AddChild(cameraFrame_);

    cameraSide_ = Column("qr.camera.side", kGap);
    cameraSide_->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    cameraNote_ = Words("qr.camera.note", "", ThemeTextRole::Body, LabelVariant::Muted);
    cameraNote_->SetAlignment(TextAlignment::Center);
    cameraSide_->AddChild(cameraNote_);

    // Where the thumb is
    cameraTools_ = Row("qr.camera.tools", controlHeight_, kGap);
    cameraTools_->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    zoomSteps_ = CreateSegmentedControl("qr.camera.zoom", 0, 0, 0, controlHeight_);
    zoomSteps_->SetFollowTheme(true);
    zoomSteps_->SetAccessibleName(Tr("Zoom"));
    zoomSteps_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    // A tap on the step that is shown comes back to it from between two
    zoomSteps_->onSegmentClick = [this](int step) { SetZoom(kZoomSteps[static_cast<std::size_t>(step)]); };
    zoomSteps_->onSegmentSelected = [this](int step) {
        if (step != ZoomStepOf(zoom_)) SetZoom(kZoomSteps[static_cast<std::size_t>(step)]);
    };
    cameraTools_->AddChild(zoomSteps_);
    lightButton_ = Button("qr.camera.light", "", false, controlHeight_, "media/icons/flashlight.svg");
    lightButton_->SetPadding(0);
    lightButton_->size.width = CSSLayout::Dimension::Px(controlHeight_);
    lightButton_->SetIconSize(22, 22);
    lightButton_->SetAccessibleName(Tr("Flashlight"));
    lightButton_->SetCanToggled(true);
    lightButton_->SetToggleOnRelease(true);
    lightButton_->onToggle = [this](bool on) { SetLight(on); };
    cameraTools_->AddChild(lightButton_);
    cameraSide_->AddChild(cameraTools_);
    settingsButton_ = Button("qr.camera.settings", Tr("Open settings"), true, controlHeight_);
    settingsButton_->onClick = []() { OpenAppSettings(); };
    cameraSide_->AddChild(settingsButton_);
    cameraBody_->AddChild(cameraSide_);
    page->AddChild(cameraBody_);
    return page;
}

std::shared_ptr<UltraCanvasContainer> QRreaderWindow::BuildReadPage() {
    auto page = Column("qr.read", kGap);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    auto bar = Row("qr.read.bar", controlHeight_, 10);
    auto back = BackButton("qr.back", controlHeight_, phone_);
    back->onClick = [this]() { ShowPage(Page::Start); };
    bar->AddChild(back);
    pictureName_ = CreateLabel("qr.name", 0, 0, 0, controlHeight_, "");
    pictureName_->SetFontSize(FontSizeOf(ThemeTextRole::Body));
    pictureName_->SetFollowTheme(true);
    pictureName_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    bar->AddChild(pictureName_);
    if (phone_) {
        // One button fits: the next code is most likely another one to scan
        auto scan = Button("qr.read.scan", Tr("Scan code"), false, controlHeight_, "media/icons/qr-scan.svg");
        scan->onClick = [this]() { Scan(); };
        bar->AddChild(scan);
    } else {
        auto paste = Button("qr.read.paste", Tr("Paste"), false, controlHeight_, "media/icons/paste.svg");
        paste->onClick = [this]() { Paste(); };
        bar->AddChild(paste);
        auto open = Button("qr.read.open", Tr("Open picture"), false, controlHeight_, "media/icons/folder-open.svg");
        open->onClick = [this]() { ChooseFile(); };
        bar->AddChild(open);
    }
    page->AddChild(bar);

    readBody_ = CreateContainer("qr.read.body", 0, 0, 0, 0);
    readBody_->size.width = CSSLayout::Dimension::Auto();
    readBody_->layout.SetFlexRow().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    readBody_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    pictureFrame_ = std::make_shared<QRViewfinder>("qr.picture.frame");
    pictureFrame_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pictureFrame_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    pictureFrame_->SetPadding(24);
    pictureView_ = std::make_shared<QRPictureView>("qr.picture");
    pictureView_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    pictureFrame_->AddChild(pictureView_);
    readBody_->AddChild(pictureFrame_);

    panel_ = CreateContainer("qr.panel", 0, 0, kPanelWidth, 0);
    panel_->size.height = CSSLayout::Dimension::Auto();
    panel_->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    panel_->layoutItem.SetFlexShrink(0);
    found_ = Words("qr.found", "", ThemeTextRole::Heading, LabelVariant::Heading);
    found_->SetFontWeight(FontWeight::Bold);
    panel_->AddChild(found_);
    advice_ = Words("qr.advice", Tr("Try a sharper picture, or one that shows the whole code with the white edge around it."),
                    ThemeTextRole::Body, LabelVariant::Muted);
    panel_->AddChild(advice_);
    cards_ = CreateScrollableContainer("qr.cards", 0, 0, 0, 0);
    cards_->size.width = CSSLayout::Dimension::Auto();
    cards_->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    cards_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    panel_->AddChild(cards_);
    readNote_ = Words("qr.read.note", "", ThemeTextRole::Body, LabelVariant::Muted);
    panel_->AddChild(readNote_);
    readBody_->AddChild(panel_);
    page->AddChild(readBody_);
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
    // A thumb finds them anywhere across the card; one below the other where
    // the words are too long for the row
    if (phone_) {
        card->GetActions()->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);
        card->GetActions()->size.height = CSSLayout::Dimension::Auto();
    }
    const auto forThumb = [this](UltraCanvasButton& button) {
        if (!phone_) return;
        button.size.height = CSSLayout::Dimension::Px(controlHeight_);
        button.layoutItem.SetFlexGrow(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    };
    forThumb(*copy);
    if (content.CanOpen()) {
        auto open = card->AddActionButton(id + ".open",
                                          content.kind == QRContentKind::Link ? Tr("Open link") : Tr("Open"),
                                          [this, content]() { OpenContent(content); });
        open->SetThemeVariant(ButtonVariant::Primary);
        open->SetFollowTheme(true);
        forThumb(*open);
    }
    return card;
}

void QRreaderWindow::ShowPage(Page page) {
    page_ = page;
    if (page != Page::Picture) {
        // Any answer still to come is for a picture nobody looks at
        ++pictureSerial_;
        pictureFrame_->SetSweeping(false);
    }
    startPage_->SetVisible(page == Page::Start);
    if (cameraPage_) {
        cameraPage_->SetVisible(page == Page::Camera);
        if (page != Page::Camera) CloseCamera();
    }
    readPage_->SetVisible(page == Page::Picture);
    Say("", false);
    if (page != Page::Start) codeFrame_->SetSweeping(false);
    else if (!phone_) openButton_->SetFocus(true);   // Return opens; a phone has no keys, and would show the ring
    window_->InvalidateLayout();
    window_->RequestRedraw();
    if (phone_) LogTestPlaces();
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
    if (page_ == Page::Camera) ShowPage(Page::Start);   // another app's file, which came while scanning
    Say(TrF("{0} is not a picture this device can read.", FileName(paths.front())), true);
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
    const bool enlarged = std::max(picture->GetWidth(), picture->GetHeight()) < kEnlargedBelow;
    PutOnReadPage(picture, name, enlarged && !IsDrawing(source.path));

    found_->SetText(Tr("Looking for a QR code…"));
    pictureFrame_->SetSweeping(true);
    const std::uint64_t serial = pictureSerial_;
    reader_.Read(source, [this, serial](PictureReader::Codes codes) {
        if (serial == pictureSerial_) ShowCodes(codes);
    });
}

void QRreaderWindow::PutOnReadPage(const std::shared_ptr<UCImage>& picture, const std::string& name, bool sharpPixels) {
    ShowPage(Page::Picture);
    ++pictureSerial_;
    pictureName_->SetText(name);
    // White behind a picture one can see through, as the paper a code is
    // printed on
    onWhite_ = picture->HasTransparency();
    ApplyLook();
    pictureView_->ShowPicture(picture, sharpPixels);
    advice_->SetVisible(false);
    cards_->ClearChildren();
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
    if (contents.size() == 1 && !phone_) {
        if (auto* card = dynamic_cast<UltraCanvasCard*>(cards_->FindChildById("qr.card0"))) {
            const auto actions = card->GetActions();
            if (auto* open = actions->FindChildById("qr.card0.open")) open->SetFocus(true);
            else if (auto* copy = actions->FindChildById("qr.card0.copy")) copy->SetFocus(true);
        }
    }
    window_->InvalidateLayout();
    window_->RequestRedraw();
    if (phone_) {
        for (const QRContent& content : contents) debugOutput << "QRreader: read " << content.text << std::endl;
        if (contents.empty()) debugOutput << "QRreader: read nothing" << std::endl;
        LogTestPlaces();
    }
}

// ===========================================================================
// The camera
// ===========================================================================

void QRreaderWindow::Scan() {
    cameraNote_->SetText("");
    settingsButton_->SetVisible(false);
    zoom_ = 1.0;
    light_ = false;
    ShowPage(Page::Camera);
    if (UltraCanvasVideoDevices::GetCameraPermission() == CameraPermission::Granted) {
        OpenCamera();
        return;
    }
    UltraCanvasVideoDevices::RequestCameraPermission([this, alive = std::weak_ptr<bool>(alive_)](bool granted) {
        if (!alive.lock() || page_ != Page::Camera) return;
        if (granted) OpenCamera();
        else ShowCameraProblem(Tr("QRreader may not use the camera. You can allow it in the settings."), kHasAppSettings);
    });
}

void QRreaderWindow::OpenCamera() {
    if (scanTimer_ != InvalidTimerId) return;
    cameraProblem_ = false;
    cameraNote_->SetText(Tr("Hold the camera over a QR code"));
    settingsButton_->SetVisible(false);
    lookedAt_.reset();
    looking_ = false;
    if (!camera_->OpenCamera()) {
        ShowCameraProblem(Tr("The camera could not be opened."), false);
        return;
    }
    cameraFrame_->SetSweeping(true);
    scanTimer_ = app_.StartTimer(kLookEveryMs, /*periodic=*/true, [this](TimerId) { LookAtFrame(); });
    OfferCameraTools();
    ApplyLook();
    LogTestPlaces();
}

void QRreaderWindow::OfferCameraTools() {
    const auto recorder = camera_->GetRecorder();
    const double most = std::min(recorder->GetMaxZoom(), kMostZoom);
    const bool light = recorder->HasTorch();
    debugOutput << "QRreader: zoom to " << most << (light ? ", a light" : ", no light") << std::endl;
    zoomSteps_->ClearSegments();
    const int steps = most > 1.0 ? ZoomStepOf(most) + 1 : 0;
    for (int step = 0; step < steps; ++step) zoomSteps_->AddSegment(ZoomText(kZoomSteps[static_cast<std::size_t>(step)]));
    zoomSteps_->size.width = CSSLayout::Dimension::Px(kZoomStepWidth * static_cast<float>(steps));
    zoomSteps_->SetVisible(steps > 1);
    lightButton_->SetVisible(light);
    cameraTools_->SetVisible(steps > 1 || light);
    if (zoom_ > 1.0) recorder->SetZoom(zoom_);
    ShowZoom();
    if (light_) recorder->SetTorch(true);
    SetLight(recorder->IsTorchOn());
    window_->InvalidateLayout();
}

void QRreaderWindow::SetZoom(double factor) {
    const auto recorder = camera_->GetRecorder();
    recorder->SetZoom(factor);
    zoom_ = recorder->GetZoom();
    debugOutput << "QRreader: zoom " << zoom_ << std::endl;
    ShowZoom();
}

void QRreaderWindow::ShowZoom() {
    // The step at hand says how far beyond it two fingers went: 1x, 2.6x, 4x
    const int at = ZoomStepOf(zoom_);
    for (int step = 0; step < zoomSteps_->GetSegmentCount(); ++step)
        zoomSteps_->SetSegmentText(step, ZoomText(step == at ? zoom_ : kZoomSteps[static_cast<std::size_t>(step)]));
    zoomSteps_->SetSelectedIndex(at);
}

void QRreaderWindow::SetLight(bool on) {
    const auto recorder = camera_->GetRecorder();
    if (on != recorder->IsTorchOn()) {
        recorder->SetTorch(on);
        debugOutput << "QRreader: light " << (recorder->IsTorchOn() ? "on" : "off") << std::endl;
    }
    light_ = recorder->IsTorchOn();
    lightButton_->SetPressed(light_);
    lightButton_->SetThemeVariant(light_ ? ButtonVariant::Primary : ButtonVariant::Standard);
}

void QRreaderWindow::CloseCamera() {
    if (scanTimer_ != InvalidTimerId) {
        app_.StopTimer(scanTimer_);
        scanTimer_ = InvalidTimerId;
    }
    lookedAt_.reset();
    cameraFrame_->SetSweeping(false);
    camera_->CloseCamera();
    cameraTools_->SetVisible(false);
}

void QRreaderWindow::LookAtFrame() {
    if (looking_) return;
    const UCVideoFramePtr frame = camera_->GetRecorder()->GetPreviewFrame();
    if (!frame || !frame->IsValid() || frame == lookedAt_) return;
    if (!lookedAt_) debugOutput << "QRreader: camera " << frame->GetWidth() << "x" << frame->GetHeight() << std::endl;
    lookedAt_ = frame;
    looking_ = true;
    const std::uint64_t serial = pictureSerial_;
    reader_.Read(frame, [this, frame, serial](PictureReader::Codes codes) {
        looking_ = false;
        // The page was left, or the camera closed, while the frame was read
        if (serial != pictureSerial_ || scanTimer_ == InvalidTimerId) return;
        const bool says = std::any_of(codes.begin(), codes.end(),
                                      [](const QRScanResult& code) { return !ReadQRContent(code.data).text.empty(); });
        if (says) ShowFrame(*frame, codes);
    });
}

void QRreaderWindow::ShowFrame(const UCVideoFrame& frame, const PictureReader::Codes& codes) {
    const auto picture = PictureOf(frame);
    if (!picture) return;
    PutOnReadPage(picture, Tr("From the camera"), false);
    ShowCodes(codes);
}

void QRreaderWindow::ShowCameraProblem(const std::string& text, bool settingsHelp) {
    CloseCamera();
    cameraProblem_ = true;
    cameraNote_->SetText(text);
    settingsButton_->SetVisible(settingsHelp);
    ApplyLook();
    window_->InvalidateLayout();
    debugOutput << "QRreader: no camera" << std::endl;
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
            if (event.virtualKey == UCKeys::Escape && page_ != Page::Start) {
                ShowPage(Page::Start);
                return true;
            }
            return false;
        default:
            return false;
    }
}

void QRreaderWindow::SetTargeted(bool targeted) {
    if (targeted_ == targeted || phone_) return;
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
    if (phone_) {
        cameraNote_->SetTextColor(cameraProblem_ ? roles.danger : roles.inkMuted);
    } else {
        // A dashed edge says "drop it here", which a phone has no use for
        dropZone_->SetBackgroundColor(targeted_ ? roles.accentSoft : roles.panel);
        dropZone_->SetBorders(2.0f, targeted_ ? roles.accent : roles.lineStrong, 18.0f, UCDashPattern({7.0, 6.0}));
    }
    codeFrame_->SetBackgroundColor(targeted_ ? roles.panel : roles.accentSoft);
    codeFrame_->SetBorderRadius(28);
    const Color frame = targeted_ ? roles.accentSoft : roles.panel;
    pictureFrame_->SetBackgroundColor(frame);
    pictureFrame_->SetBorderRadius(kFrameRadius);
    pictureView_->SetCanvasColor(onWhite_ ? Colors::White : frame);
    for (UltraCanvasLabel* note : {startNote_.get(), readNote_.get()})
        note->SetTextColor(noteIsProblem_ ? roles.danger : roles.inkMuted);
    window_->RequestRedraw();
}

void QRreaderWindow::LogTestPlaces() const {
#if defined(__ANDROID__)
    // Once the page is laid out
    app_.StartTimer(500, false, [this, alive = std::weak_ptr<bool>(alive_)](TimerId) {
        if (!alive.lock()) return;
        static const char* const kPages[] = {"start", "camera", "picture"};
        debugOutput << "QRreader: page " << kPages[static_cast<int>(page_)] << std::endl;
        const auto place = [](const std::string& id, UltraCanvasUIElement* element, int part = 0, int parts = 1) {
            if (!element || !element->IsVisible()) return;
            const Rect2Df b = element->GetBoundsInWindow();
            const float width = b.width / static_cast<float>(parts);
            debugOutput << "QRreader: " << id << " at " << static_cast<int>(b.x + width * static_cast<float>(part)) << ","
                        << static_cast<int>(b.y) << " " << static_cast<int>(width) << "x" << static_cast<int>(b.height)
                        << std::endl;
        };
        if (page_ == Page::Start) place("qr-scan", scanButton_.get());
        if (page_ == Page::Camera) {
            place("qr-camera", camera_.get());
            if (cameraTools_->IsVisible()) {
                const int steps = zoomSteps_->GetSegmentCount();
                for (int step = 0; step < steps; ++step)
                    place("qr-zoom" + std::to_string(step), zoomSteps_.get(), step, steps);
                place("qr-light", lightButton_.get());
            }
        }
        if (page_ == Page::Picture) {
            if (auto* card = dynamic_cast<UltraCanvasCard*>(cards_->FindChildById("qr.card0")))
                place("qr-open", card->GetActions()->FindChildById("qr.card0.open"));
        }
    });
#endif
}

} // namespace QRreader
