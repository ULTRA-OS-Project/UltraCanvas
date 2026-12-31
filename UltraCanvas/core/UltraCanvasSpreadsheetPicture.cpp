// core/UltraCanvasSpreadsheetPicture.cpp
// Pictures on a spreadsheet (include/UltraCanvasSpreadsheetPicture.h): the
// model - a picture file's bytes and its anchor, its type and own size, a
// place at a cell - its drawing (decoded once, kept by its bytes), and the
// grid's side of it (UltraCanvasSpreadsheet's picture members): drawn over
// the cells and under the charts, selected, moved and resized with handles
// (a corner keeps the proportions), deleted, copied and pasted, each change
// an undo step. The .xlsx and .ods parts are in
// UltraCanvasSpreadsheetChartIO.cpp, beside the charts' they share a drawing
// with.
//
// Version: 1.1.0 - the selection's frame and handles in the grid's own style (SpreadsheetStyle)
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "UltraCanvasSpreadsheetPicture.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetSheet.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasOfficeClipboard.h"            // GetClipboardPictures
#include "UltraCanvasRichDocument.h"               // UCRichDocument::SniffImagePixelSize
#include "UltraCanvasSlideDeckEditor.h"            // SlideHandle and its reach, as the charts' handles
#include "UltraCanvasVectorPreview.h"              // a metafile read by the vector readers
#include "DataFormats/UltraCanvasVectorRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace UltraCanvas {

namespace {

constexpr int kMinimumPictureSide = 8;
constexpr double kHandleSize = 8.0;

bool StartsWith(const std::vector<uint8_t>& d, const char* text, size_t at = 0) {
    const size_t n = std::strlen(text);
    return d.size() >= at + n && std::memcmp(d.data() + at, text, n) == 0;
}

// "emf" or "wmf" when the bytes are a Windows metafile (as the slides read
// them), else "".
std::string MetafileKindOf(const std::vector<uint8_t>& d) {
    if (d.size() > 44 && d[0] == 1 && d[1] == 0 && d[2] == 0 && d[3] == 0 && d[40] == ' ' && d[41] == 'E' &&
        d[42] == 'M' && d[43] == 'F')
        return "emf";
    if (d.size() > 22 && d[0] == 0xD7 && d[1] == 0xCD && d[2] == 0xC6 && d[3] == 0x9A) return "wmf";
    if (d.size() > 18 && (d[0] == 1 || d[0] == 2) && d[1] == 0 && d[2] == 9 && d[3] == 0) return "wmf";
    return "";
}

// A picture as it is drawn: pixels, or a metafile's drawing.
struct DecodedPicture {
    std::shared_ptr<UCImage> image;
    std::shared_ptr<VectorStorage::VectorDocument> drawing;
    explicit operator bool() const { return image || drawing; }
};

// Decoded once and drawn on every repaint: kept by the bytes they were
// decoded from (the shared bytes' own identity, so bytes freed and others
// made at the same address are not mistaken for them), the most recent few.
DecodedPicture Decode(const std::shared_ptr<const std::vector<uint8_t>>& bytes) {
    struct Entry {
        std::weak_ptr<const std::vector<uint8_t>> bytes;
        DecodedPicture picture;
    };
    static std::mutex guard;
    static std::vector<Entry> recent;   // most recent last
    constexpr size_t kKept = 48;
    if (!bytes || bytes->empty()) return DecodedPicture();
    {
        std::lock_guard<std::mutex> lock(guard);
        for (size_t i = 0; i < recent.size(); ++i) {
            const auto& kept = recent[i].bytes;
            if (!kept.owner_before(bytes) && !bytes.owner_before(kept)) {
                Entry hit = recent[i];
                recent.erase(recent.begin() + static_cast<std::ptrdiff_t>(i));
                recent.push_back(hit);
                return hit.picture;
            }
        }
    }
    DecodedPicture picture;
    const std::string metafile = MetafileKindOf(*bytes);
    if (metafile.empty()) {
        picture.image = UCImage::LoadFromMemory(*bytes);
        if (picture.image && picture.image->GetWidth() <= 0) picture.image.reset();
    } else {
        picture.drawing = LoadVectorPreviewDocumentFromMemory(metafile, bytes->data(), bytes->size());
    }
    if (!picture) return picture;
    std::lock_guard<std::mutex> lock(guard);
    recent.erase(std::remove_if(recent.begin(), recent.end(), [](const Entry& e) { return e.bytes.expired(); }),
                 recent.end());
    if (recent.size() >= kKept) recent.erase(recent.begin());
    recent.push_back(Entry{bytes, picture});
    return picture;
}

// A drawing's size: what it states, else what it covers.
bool DrawingSize(const VectorStorage::VectorDocument& drawing, double& width, double& height) {
    width = drawing.Size.width;
    height = drawing.Size.height;
    if (!(width > 0.0) || !(height > 0.0)) {
        const Rect2Dd bounds = drawing.GetBoundingBox();
        width = bounds.width;
        height = bounds.height;
    }
    return width > 0.0 && height > 0.0;
}

int VisibleColumnWidth(const SpreadsheetSheet& sheet, int col) {
    return sheet.IsColumnHidden(col) ? 0 : sheet.GetColumnWidth(col);
}

int VisibleRowHeight(const SpreadsheetSheet& sheet, int row) {
    return sheet.IsRowHidden(row) ? 0 : sheet.GetRowHeight(row);
}

// The handle of `box` under `x`, `y`, within the slide editor's reach (as
// the charts' handles).
SlideHandle HandleOf(const Rect2Di& box, int x, int y) {
    const double reach = UCSlideDeckEditor::kHandleReach;
    auto onHandle = [&](double hx, double hy) { return std::fabs(x - hx) <= reach && std::fabs(y - hy) <= reach; };
    const double l = box.x, r = box.x + box.width, t = box.y, b = box.y + box.height;
    const double cx = (l + r) / 2.0, cy = (t + b) / 2.0;
    if (onHandle(l, t)) return SlideHandle::TopLeft;
    if (onHandle(r, t)) return SlideHandle::TopRight;
    if (onHandle(r, b)) return SlideHandle::BottomRight;
    if (onHandle(l, b)) return SlideHandle::BottomLeft;
    if (onHandle(cx, t)) return SlideHandle::Top;
    if (onHandle(r, cy)) return SlideHandle::Right;
    if (onHandle(cx, b)) return SlideHandle::Bottom;
    if (onHandle(l, cy)) return SlideHandle::Left;
    return SlideHandle::NoHandle;
}

UCMouseCursor CursorOf(SlideHandle handle) {
    switch (handle) {
        case SlideHandle::TopLeft: case SlideHandle::BottomRight: return UCMouseCursor::SizeNWSE;
        case SlideHandle::TopRight: case SlideHandle::BottomLeft: return UCMouseCursor::SizeNESW;
        case SlideHandle::Top: case SlideHandle::Bottom: return UCMouseCursor::SizeNS;
        case SlideHandle::Left: case SlideHandle::Right: return UCMouseCursor::SizeWE;
        default: return UCMouseCursor::SizeAll;
    }
}

bool SameAnchor(const SpreadsheetChartAnchor& a, const SpreadsheetChartAnchor& b) {
    return a.from == b.from && a.to == b.to && a.fromOffsetX == b.fromOffsetX && a.fromOffsetY == b.fromOffsetY &&
           a.toOffsetX == b.toOffsetX && a.toOffsetY == b.toOffsetY;
}

// "Picture N" names: one past the highest in use.
int HighestPictureNumber(const std::vector<SpreadsheetPicture>& pictures) {
    int highest = 0;
    for (const SpreadsheetPicture& other : pictures) {
        if (other.name.rfind("Picture ", 0) == 0) highest = std::max(highest, std::atoi(other.name.c_str() + 8));
    }
    return highest;
}

// `box` dragged by `handle` for `dx`, `dy`, as a picture is resized: a
// corner keeps the proportions the box had (the larger of the two moves
// leads); a side stretches it.
Rect2Di ResizedSpreadsheetPictureBox(const Rect2Di& box, SlideHandle handle, int dx, int dy) {
    int left = box.x, top = box.y, right = box.x + box.width, bottom = box.y + box.height;
    const bool west = handle == SlideHandle::Left || handle == SlideHandle::TopLeft || handle == SlideHandle::BottomLeft;
    const bool east = handle == SlideHandle::Right || handle == SlideHandle::TopRight || handle == SlideHandle::BottomRight;
    const bool north = handle == SlideHandle::Top || handle == SlideHandle::TopLeft || handle == SlideHandle::TopRight;
    const bool south = handle == SlideHandle::Bottom || handle == SlideHandle::BottomLeft || handle == SlideHandle::BottomRight;
    const bool corner = (west || east) && (north || south);
    if (corner && box.width > 0 && box.height > 0) {
        const double ratio = static_cast<double>(box.width) / box.height;
        const int wider = west ? -dx : dx;
        const int taller = north ? -dy : dy;
        int width = box.width + wider, height = box.height + taller;
        if (static_cast<long>(std::abs(wider)) * box.height >= static_cast<long>(std::abs(taller)) * box.width) {
            width = std::max(kMinimumPictureSide, width);
            height = std::max(kMinimumPictureSide, static_cast<int>(std::lround(width / ratio)));
        } else {
            height = std::max(kMinimumPictureSide, height);
            width = std::max(kMinimumPictureSide, static_cast<int>(std::lround(height * ratio)));
        }
        if (west) left = std::max(0, right - width);
        else right = left + width;
        if (north) top = std::max(0, bottom - height);
        else bottom = top + height;
        return Rect2Di(left, top, right - left, bottom - top);
    }
    if (west) left = std::clamp(left + dx, 0, right - kMinimumPictureSide);
    if (east) right = std::max(left + kMinimumPictureSide, right + dx);
    if (north) top = std::clamp(top + dy, 0, bottom - kMinimumPictureSide);
    if (south) bottom = std::max(top + kMinimumPictureSide, bottom + dy);
    return Rect2Di(left, top, right - left, bottom - top);
}

} // namespace

// ============================================================================
// THE MODEL
// ============================================================================

std::string SpreadsheetPictureMimeType(const std::vector<uint8_t>& d) {
    if (d.size() >= 8 && d[0] == 0x89 && StartsWith(d, "PNG", 1)) return "image/png";
    if (d.size() >= 3 && d[0] == 0xFF && d[1] == 0xD8 && d[2] == 0xFF) return "image/jpeg";
    if (StartsWith(d, "GIF8")) return "image/gif";
    if (StartsWith(d, "BM")) return "image/bmp";
    if (d.size() >= 4 && ((d[0] == 'I' && d[1] == 'I' && d[2] == 42 && d[3] == 0) ||
                          (d[0] == 'M' && d[1] == 'M' && d[2] == 0 && d[3] == 42)))
        return "image/tiff";
    if (StartsWith(d, "RIFF") && StartsWith(d, "WEBP", 8)) return "image/webp";
    const std::string metafile = MetafileKindOf(d);
    if (metafile == "emf") return "image/x-emf";
    if (metafile == "wmf") return "image/x-wmf";
    // An SVG: text whose first kilobyte opens an <svg element.
    const std::string start(d.begin(), d.begin() + static_cast<std::ptrdiff_t>(std::min<size_t>(d.size(), 1024)));
    if (start.find("<svg") != std::string::npos && start.find('\0') == std::string::npos) return "image/svg+xml";
    return "";
}

std::string SpreadsheetPictureExtension(const std::string& mimeType) {
    static const std::pair<const char*, const char*> kTypes[] = {
        {"image/png", "png"},   {"image/jpeg", "jpeg"}, {"image/jpg", "jpeg"},  {"image/gif", "gif"},
        {"image/bmp", "bmp"},   {"image/tiff", "tiff"}, {"image/webp", "webp"}, {"image/svg+xml", "svg"},
        {"image/x-emf", "emf"}, {"image/emf", "emf"},   {"image/x-wmf", "wmf"}, {"image/wmf", "wmf"},
    };
    for (const auto& [type, extension] : kTypes) {
        if (mimeType == type) return extension;
    }
    return "png";
}

SpreadsheetPicture MakeSpreadsheetPicture(std::vector<uint8_t> bytes, const std::string& mimeType) {
    SpreadsheetPicture picture;
    picture.mimeType = mimeType.empty() ? SpreadsheetPictureMimeType(bytes) : mimeType;
    if (picture.mimeType.empty()) picture.mimeType = "image/png";
    picture.data = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
    return picture;
}

bool SpreadsheetPictureOwnSize(const SpreadsheetPicture& picture, int& width, int& height) {
    width = height = 0;
    if (!picture.HasData()) return false;
    if (UCRichDocument::SniffImagePixelSize(*picture.data, width, height) && width > 0 && height > 0) return true;
    const DecodedPicture decoded = Decode(picture.data);
    if (decoded.image && decoded.image->GetWidth() > 0 && decoded.image->GetHeight() > 0) {
        width = decoded.image->GetWidth();
        height = decoded.image->GetHeight();
        return true;
    }
    double w = 0.0, h = 0.0;
    if (decoded.drawing && DrawingSize(*decoded.drawing, w, h)) {
        // The vector readers give a drawing's size in points.
        width = std::max(1, static_cast<int>(std::lround(w * 96.0 / 72.0)));
        height = std::max(1, static_cast<int>(std::lround(h * 96.0 / 72.0)));
        return true;
    }
    width = height = 0;
    return false;
}

void PlaceSpreadsheetPicture(const SpreadsheetSheet& sheet, SpreadsheetPicture& picture, int row, int col, int maxWidth,
                             int maxHeight) {
    int width = 0, height = 0;
    if (!SpreadsheetPictureOwnSize(picture, width, height)) {
        width = 320;
        height = 240;
    }
    const double fit = std::min({1.0, static_cast<double>(std::max(1, maxWidth)) / width,
                                 static_cast<double>(std::max(1, maxHeight)) / height});
    width = std::max(kMinimumPictureSide, static_cast<int>(std::lround(width * fit)));
    height = std::max(kMinimumPictureSide, static_cast<int>(std::lround(height * fit)));
    SpreadsheetChartAnchor corner;
    corner.from = corner.to = CellAddress(std::clamp(row, 0, SpreadsheetLimits::MaxRows - 1),
                                          std::clamp(col, 0, SpreadsheetLimits::MaxColumns - 1));
    const Rect2Di cell = SpreadsheetChartBox(sheet, corner);
    picture.anchor = SpreadsheetChartAnchorForBox(sheet, Rect2Di(cell.x, cell.y, width, height));
}

bool DrawSpreadsheetPicture(IRenderContext* ctx, const SpreadsheetPicture& picture, const Rect2Dd& target) {
    if (!ctx || target.width <= 0.0 || target.height <= 0.0) return false;
    const DecodedPicture decoded = Decode(picture.data);
    if (decoded.image) {
        ctx->DrawImage(*decoded.image, target, ImageFitMode::Fill);
        return true;
    }
    double width = 0.0, height = 0.0;
    if (decoded.drawing && DrawingSize(*decoded.drawing, width, height)) {
        // The drawing stretched over the box, as a picture fills it.
        ctx->PushState();
        ctx->Translate(target.x, target.y);
        ctx->Scale(target.width / width, target.height / height);
        VectorRenderer renderer;
        VectorRenderOptions options;
        options.ViewportBounds = Rect2Dd(0, 0, width, height);
        renderer.SetOptions(options);
        renderer.RenderDocument(ctx, *decoded.drawing);
        ctx->PopState();
        return true;
    }
    // Nothing reads it: a light frame with a cross holds its place.
    ctx->PushState();
    ctx->SetFillPaint(Color(245, 245, 245));
    ctx->FillRectangle(target);
    ctx->SetStrokePaint(Color(180, 180, 180));
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawRectangle(target);
    ctx->DrawLine(Point2Dd(target.x, target.y), Point2Dd(target.x + target.width, target.y + target.height));
    ctx->DrawLine(Point2Dd(target.x + target.width, target.y), Point2Dd(target.x, target.y + target.height));
    ctx->PopState();
    return false;
}

// ============================================================================
// THE GRID'S PICTURES
// ============================================================================

int UltraCanvasSpreadsheet::GetPictureCount() const {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    return sheet ? static_cast<int>(sheet->GetPictures().size()) : 0;
}

const SpreadsheetPicture* UltraCanvasSpreadsheet::GetPicture(int index) const {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet || index < 0 || index >= static_cast<int>(sheet->GetPictures().size())) return nullptr;
    return &sheet->GetPictures()[static_cast<size_t>(index)];
}

int UltraCanvasSpreadsheet::GetSelectedPicture() const {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet || selectedPicture_ < 0 || selectedPictureSheet_ != sheet->GetId() ||
        selectedPicture_ >= static_cast<int>(sheet->GetPictures().size())) {
        return -1;
    }
    return selectedPicture_;
}

void UltraCanvasSpreadsheet::SelectPicture(int index) {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet || index < 0 || index >= static_cast<int>(sheet->GetPictures().size())) index = -1;
    const int was = GetSelectedPicture();
    selectedPicture_ = index;
    selectedPictureSheet_ = sheet ? sheet->GetId() : 0;
    if (index >= 0) SelectChart(-1);   // one object selected at a time
    if (was == index) return;
    Invalidate();
    if (onPictureSelectionChange) onPictureSelectionChange(index);
}

void UltraCanvasSpreadsheet::RecordPictureStep(SpreadsheetSheet& sheet, std::vector<SpreadsheetPicture> before,
                                               const std::string& description) {
    if (recordingUndo_) {
        SpreadsheetUndoAction action;
        action.type = UndoActionType::PictureChange;
        action.description = description;
        action.sheetName = sheet.GetName();
        action.sheetId = sheet.GetId();
        action.pictureData = std::move(before);
        PushUndo(action);
    }
    Invalidate();
    if (onPicturesChange) onPicturesChange();
}

void UltraCanvasSpreadsheet::ApplyPictureStep(SpreadsheetUndoAction& action) {
    SpreadsheetSheet* sheet = FindUndoSheet(action);
    if (!sheet) return;
    std::swap(sheet->GetPictures(), action.pictureData);
    if (GetSelectedPicture() < 0) SelectPicture(-1);
    Invalidate();
    if (onPicturesChange) onPicturesChange();
}

int UltraCanvasSpreadsheet::InsertPicture(const SpreadsheetPicture& picture) {
    SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet || !picture.HasData()) return -1;
    if (IsEditing()) StopEditing(true);
    std::vector<SpreadsheetPicture> before = sheet->GetPictures();
    SpreadsheetPicture added = picture;
    if (added.name.empty()) added.name = "Picture " + std::to_string(HighestPictureNumber(before) + 1);
    sheet->GetPictures().push_back(std::move(added));
    RecordPictureStep(*sheet, std::move(before), "Insert picture");
    const int index = static_cast<int>(sheet->GetPictures().size()) - 1;
    SelectPicture(index);
    return index;
}

int UltraCanvasSpreadsheet::InsertPictureFromData(std::vector<uint8_t> bytes, const std::string& mimeType,
                                                  const std::string& description) {
    SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet || bytes.empty()) return -1;
    SpreadsheetPicture picture = MakeSpreadsheetPicture(std::move(bytes), mimeType);
    if (!Decode(picture.data)) return -1;   // no picture this build reads
    picture.description = description;
    const CellAddress at = GetActiveCell();
    PlaceSpreadsheetPicture(*sheet, picture, at.row, at.col);
    return InsertPicture(picture);
}

bool UltraCanvasSpreadsheet::SetPicture(int index, const SpreadsheetPicture& picture) {
    SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet || index < 0 || index >= static_cast<int>(sheet->GetPictures().size()) || !picture.HasData()) return false;
    std::vector<SpreadsheetPicture> before = sheet->GetPictures();
    sheet->GetPictures()[static_cast<size_t>(index)] = picture;
    RecordPictureStep(*sheet, std::move(before), "Change picture");
    return true;
}

bool UltraCanvasSpreadsheet::RemovePicture(int index) {
    SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet || index < 0 || index >= static_cast<int>(sheet->GetPictures().size())) return false;
    std::vector<SpreadsheetPicture> before = sheet->GetPictures();
    sheet->GetPictures().erase(sheet->GetPictures().begin() + index);
    SelectPicture(-1);
    RecordPictureStep(*sheet, std::move(before), "Delete picture");
    return true;
}

Rect2Di UltraCanvasSpreadsheet::PictureScreenRect(const SpreadsheetPicture& picture) const {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet) return Rect2Di(0, 0, 0, 0);
    const SpreadsheetChartAnchor& anchor = picture.anchor;
    const Point2Di from = CellToScreen(anchor.from.row, anchor.from.col);
    const Point2Di to = CellToScreen(anchor.to.row, anchor.to.col);
    const int x0 = from.x + std::clamp(anchor.fromOffsetX, 0, VisibleColumnWidth(*sheet, anchor.from.col));
    const int y0 = from.y + std::clamp(anchor.fromOffsetY, 0, VisibleRowHeight(*sheet, anchor.from.row));
    const int x1 = to.x + std::clamp(anchor.toOffsetX, 0, VisibleColumnWidth(*sheet, anchor.to.col));
    const int y1 = to.y + std::clamp(anchor.toOffsetY, 0, VisibleRowHeight(*sheet, anchor.to.row));
    return Rect2Di(x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0));
}

Rect2Di UltraCanvasSpreadsheet::GetPictureBounds(int index) const {
    const SpreadsheetPicture* picture = GetPicture(index);
    return picture ? PictureScreenRect(*picture) : Rect2Di(0, 0, 0, 0);
}

int UltraCanvasSpreadsheet::PictureAt(int x, int y) const {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet || !CellAreaRect().Contains(static_cast<float>(x), static_cast<float>(y))) return -1;
    const auto& pictures = sheet->GetPictures();
    for (int i = static_cast<int>(pictures.size()) - 1; i >= 0; --i) {   // the topmost first
        const Rect2Di box = PictureScreenRect(pictures[static_cast<size_t>(i)]);
        if (x >= box.x && x < box.x + box.width && y >= box.y && y < box.y + box.height) return i;
    }
    return -1;
}

void UltraCanvasSpreadsheet::RenderPictures(IRenderContext* ctx) {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    if (!ctx || !sheet || sheet->GetPictures().empty()) return;
    const Rect2Df area = CellAreaRect();
    ctx->PushState();
    ctx->ClipRect(area);
    const auto& pictures = sheet->GetPictures();
    for (const SpreadsheetPicture& picture : pictures) {
        const Rect2Di box = PictureScreenRect(picture);
        if (box.width < 1 || box.height < 1) continue;
        if (box.x > area.x + area.width || box.y > area.y + area.height || box.x + box.width < area.x ||
            box.y + box.height < area.y) {
            continue;
        }
        DrawSpreadsheetPicture(ctx, picture, Rect2Dd(box.x, box.y, box.width, box.height));
    }
    ctx->PopState();
}

void UltraCanvasSpreadsheet::RenderPictureSelection(IRenderContext* ctx) {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    const int selected = GetSelectedPicture();
    if (!ctx || !sheet || selected < 0) return;
    // The selected picture's frame and its eight handles, as a chart's.
    ctx->PushState();
    ctx->ClipRect(CellAreaRect());
    {
        const Rect2Di box = PictureScreenRect(sheet->GetPictures()[static_cast<size_t>(selected)]);
        ctx->SetStrokePaint(UltraCanvasTheme::Accented(style_.selectionBorderColor));
        ctx->SetStrokeWidth(1.5f);
        ctx->DrawRectangle(Rect2Dd(box.x, box.y, box.width, box.height));
        const double l = box.x, r = box.x + box.width, t = box.y, b = box.y + box.height;
        const double cx = (l + r) / 2.0, cy = (t + b) / 2.0;
        ctx->SetStrokeWidth(1.0f);
        for (const Point2Dd& p : {Point2Dd(l, t), Point2Dd(r, t), Point2Dd(r, b), Point2Dd(l, b), Point2Dd(cx, t),
                                  Point2Dd(r, cy), Point2Dd(cx, b), Point2Dd(l, cy)}) {
            const Rect2Dd handle(p.x - kHandleSize / 2, p.y - kHandleSize / 2, kHandleSize, kHandleSize);
            ctx->SetFillPaint(Colors::White);
            ctx->FillRectangle(handle);
            ctx->SetStrokePaint(UltraCanvasTheme::Accented(style_.selectionBorderColor));
            ctx->DrawRectangle(handle);
        }
    }
    ctx->PopState();
}

bool UltraCanvasSpreadsheet::PictureTakesEventFirst(const UCEvent& event) const {
    if (pictureDrag_ != 0) return true;
    const int selected = GetSelectedPicture();
    const SpreadsheetSheet* sheet = GetActiveSheet();
    if (event.type != UCEventType::MouseDown || event.button != UCMouseButton::Left || selected < 0 || !sheet ||
        IsEditing()) {
        return false;
    }
    const Rect2Di box = PictureScreenRect(sheet->GetPictures()[static_cast<size_t>(selected)]);
    return HandleOf(box, event.pointer.x, event.pointer.y) != SlideHandle::NoHandle;
}

bool UltraCanvasSpreadsheet::HandlePictureEvent(const UCEvent& event) {
    SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet) return false;
    auto& pictures = sheet->GetPictures();
    const int selected = GetSelectedPicture();
    const int x = event.pointer.x, y = event.pointer.y;
    switch (event.type) {
        case UCEventType::MouseDown: {
            if (IsEditing() || pictures.empty()) return false;
            SlideHandle handle = SlideHandle::NoHandle;
            if (selected >= 0 && event.button == UCMouseButton::Left)
                handle = HandleOf(PictureScreenRect(pictures[static_cast<size_t>(selected)]), x, y);
            const int hit = handle != SlideHandle::NoHandle ? selected : PictureAt(x, y);
            if (hit < 0) {
                if (selected >= 0) SelectPicture(-1);
                return false;
            }
            SetFocus(true);
            SelectPicture(hit);
            if (event.button != UCMouseButton::Left) return true;
            pictureDrag_ = handle != SlideHandle::NoHandle ? 2 : 1;
            pictureHandle_ = static_cast<int>(handle);
            pictureDragFrom_ = Point2Di(x, y);
            pictureDragBox_ = SpreadsheetChartBox(*sheet, pictures[static_cast<size_t>(hit)].anchor);
            picturesBeforeDrag_ = pictures;
            return true;
        }
        case UCEventType::MouseMove: {
            if (pictureDrag_ != 0 && selected >= 0) {
                const int dx = x - pictureDragFrom_.x, dy = y - pictureDragFrom_.y;
                Rect2Di box = pictureDragBox_;
                if (pictureDrag_ == 1) {
                    box.x = std::max(0, box.x + dx);
                    box.y = std::max(0, box.y + dy);
                } else {
                    box = ResizedSpreadsheetPictureBox(box, static_cast<SlideHandle>(pictureHandle_), dx, dy);
                }
                pictures[static_cast<size_t>(selected)].anchor = SpreadsheetChartAnchorForBox(*sheet, box);
                SetMouseCursor(pictureDrag_ == 1 ? UCMouseCursor::SizeAll : CursorOf(static_cast<SlideHandle>(pictureHandle_)));
                Invalidate();
                return true;
            }
            if (mouseDown_ || IsEditing()) return false;
            if (selected >= 0) {
                const SlideHandle handle = HandleOf(PictureScreenRect(pictures[static_cast<size_t>(selected)]), x, y);
                if (handle != SlideHandle::NoHandle) {
                    SetMouseCursor(CursorOf(handle));
                    return true;
                }
            }
            if (PictureAt(x, y) >= 0) {
                SetMouseCursor(UCMouseCursor::SizeAll);
                return true;
            }
            return false;
        }
        case UCEventType::MouseUp: {
            if (pictureDrag_ == 0) return false;
            const bool resized = pictureDrag_ == 2;
            pictureDrag_ = 0;
            std::vector<SpreadsheetPicture> before = std::move(picturesBeforeDrag_);
            picturesBeforeDrag_.clear();
            if (selected >= 0 && selected < static_cast<int>(before.size()) &&
                !SameAnchor(before[static_cast<size_t>(selected)].anchor, pictures[static_cast<size_t>(selected)].anchor)) {
                RecordPictureStep(*sheet, std::move(before), resized ? "Resize picture" : "Move picture");
            }
            return true;
        }
        case UCEventType::MouseDoubleClick: {
            // A double-click on a picture selects it, and opens no cell.
            if (IsEditing()) return false;
            const int hit = PictureAt(x, y);
            if (hit < 0) return false;
            SelectPicture(hit);
            return true;
        }
        case UCEventType::KeyDown: {
            if (selected < 0 || IsEditing()) return false;
            switch (event.virtualKey) {
                case UCKeys::Delete:
                case UCKeys::Backspace:
                    RemovePicture(selected);
                    return true;
                case UCKeys::Escape:
                    SelectPicture(-1);
                    return true;
                case UCKeys::Left: case UCKeys::Right: case UCKeys::Up: case UCKeys::Down: {
                    // A nudge: a pixel, ten with Shift.
                    const int step = event.shift ? 10 : 1;
                    Rect2Di box = SpreadsheetChartBox(*sheet, pictures[static_cast<size_t>(selected)].anchor);
                    if (event.virtualKey == UCKeys::Left) box.x = std::max(0, box.x - step);
                    if (event.virtualKey == UCKeys::Right) box.x += step;
                    if (event.virtualKey == UCKeys::Up) box.y = std::max(0, box.y - step);
                    if (event.virtualKey == UCKeys::Down) box.y += step;
                    std::vector<SpreadsheetPicture> before = pictures;
                    pictures[static_cast<size_t>(selected)].anchor = SpreadsheetChartAnchorForBox(*sheet, box);
                    RecordPictureStep(*sheet, std::move(before), "Move picture");
                    return true;
                }
                default:
                    // Anything else is the cells': the picture lets go
                    // (Ctrl+C and Ctrl+X reach Copy and Cut with it selected).
                    if (!event.ctrl && !event.alt && !event.meta) SelectPicture(-1);
                    return false;
            }
        }
        default:
            return false;
    }
}

bool UltraCanvasSpreadsheet::PastePictures() {
    SpreadsheetSheet* sheet = GetActiveSheet();
    std::vector<OfficePicture> found;
    if (!sheet || !GetClipboardPictures(OfficePictureUse::Slide, found) || found.empty()) return false;
    if (IsEditing()) StopEditing(true);
    // Every picture at the active cell, each a little below and right of
    // the one before; one undo step.
    std::vector<SpreadsheetPicture> before = sheet->GetPictures();
    const CellAddress at = GetActiveCell();
    int highest = HighestPictureNumber(before);
    int added = 0;
    for (OfficePicture& one : found) {
        SpreadsheetPicture picture = MakeSpreadsheetPicture(std::move(one.bytes), one.mimeType);
        if (!Decode(picture.data)) continue;
        picture.name = "Picture " + std::to_string(++highest);
        picture.description = one.title;
        PlaceSpreadsheetPicture(*sheet, picture, at.row, at.col);
        if (added > 0) {
            Rect2Di box = SpreadsheetChartBox(*sheet, picture.anchor);
            box.x += 16 * added;
            box.y += 16 * added;
            picture.anchor = SpreadsheetChartAnchorForBox(*sheet, box);
        }
        sheet->GetPictures().push_back(std::move(picture));
        ++added;
    }
    if (added == 0) return false;
    RecordPictureStep(*sheet, std::move(before), "Paste picture");
    SelectPicture(static_cast<int>(sheet->GetPictures().size()) - 1);
    return true;
}

} // namespace UltraCanvas
