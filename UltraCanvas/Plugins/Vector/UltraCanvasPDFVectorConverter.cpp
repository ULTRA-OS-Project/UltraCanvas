// UltraCanvas/Plugins/Vector/UltraCanvasPDFVectorConverter.cpp
// PDF (vector) writer for the Vector plugin: implements the
// PDFVectorConverter declared in UltraCanvasVectorConverter.h (which
// previously had no implementation).
//
// Writes a self-contained PDF 1.4 by hand: catalog/pages/page objects, an
// uncompressed content stream of path and text operators, base-14 Type1
// fonts, and ExtGState entries for opacity. The document tree walks exactly
// like the EPS writer's - styles resolve by inheritance, transforms
// accumulate and bake into the emitted coordinates through the shared
// PathOps normalisation, and the Y axis flips to PDF's Y-up page space.
//
// Reading is the MuPDF-based PDF plugin's job: Import hands the file to
// ImportPDFAsVectorDocument (UltraCanvasPDF.h), and a build without MuPDF
// reads no PDF (CanImport() is false, Import warns). Gradients fall
// back to the blend of their end stops (no shading dictionaries yet), and
// centre/right text anchoring is approximated from an average glyph width
// (exact metrics would need embedded font programs) - each warned.
//
// Pictures are image XObjects: a JPEG as it is (DCTDecode), anything else
// as Flate-compressed RGB with its transparency as a soft mask (SMask). A
// ClipView (a crop) clips its contents to the union of its keyholes (W n),
// as the renderer shows it.
// Author: UltraCanvas Framework

#include "UltraCanvasVectorConverter.h"
#include "DataFormats/UltraCanvasVectorStorage.h"
#include "DataFormats/UltraCanvasVectorPathOps.h"
#include "UltraCanvasVectorFillRule.h"   // NonZeroAsEvenOdd
#include "UltraCanvasTextUtils.h"   // FormatFixedClassic - dot-decimal, fixed point
#include "UltraCanvasVectorPictures.h"   // PictureBytes, DecodePicture, JpegSize, OutlineSegs
#ifdef ULTRACANVAS_PDF_MUPDF
#include "Plugins/Documents/UltraCanvasPDF.h"   // ImportPDFAsVectorDocument
#endif

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <functional>
#include <locale>
#include <map>
#include <sstream>
#include <variant>
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasFileError.h"   // WriteFileAtomically, FileWriteFailureReason
#include <cerrno>
#include <zlib.h>

namespace UltraCanvas {
namespace VectorConverter {

using namespace VectorStorage;

namespace {

using namespace PathOps;

// Three decimals is PDF's working resolution, and the point goes when nothing
// is behind it. snprintf used to do this, through LC_NUMERIC - which the Linux
// backend sets from the environment at start-up for XIM - so on a
// comma-decimal desktop the page itself came out as
// `/MediaBox [0 0 420,5 297,25]`: not a rounded number but a five-element
// array where a reader counts four.
std::string Num(double v) { return FormatFixedClassic(v, 3); }

class PdfEmitter {
public:
    // Each document a page of its own, in order, on its own page format; the
    // fonts, graphic states and pictures are one set of resources all the
    // pages share.
    PdfEmitter(std::vector<const VectorDocument*> documents,
               std::function<void(const std::string&)> warnFn)
            : pages(std::move(documents)), warn(std::move(warnFn)) {
        content.imbue(std::locale::classic());   // the content stream itself
    }

    std::string Build() {
        struct PageOut { double w = 0, h = 0; std::string content; };
        std::vector<PageOut> written;
        for (const VectorDocument* page : pages) {
            if (!page) continue;
            const VectorDocument& doc = *page;
            pageW = doc.Size.width;
            pageH = doc.Size.height;
            if (pageW <= 0 || pageH <= 0) {
                Rect2Dd bbox = doc.GetBoundingBox();
                pageW = bbox.x + bbox.width;
                pageH = bbox.y + bbox.height;
                if (pageW <= 0) pageW = 595;   // A4 fallback
                if (pageH <= 0) pageH = 842;
            }
            content.str(std::string());
            content.clear();
            for (const auto& layer : doc.Layers) {
                if (!layer || !layer->Visible) continue;
                for (const auto& child : layer->Children) {
                    if (child) EmitElement(*child, layer->Style, Matrix3x3::Identity());
                }
            }
            written.push_back(PageOut{pageW, pageH, content.str()});
        }
        if (written.empty()) return std::string();
        const int pageCount = static_cast<int>(written.size());

        // Objects: 1 catalog, 2 pages, then a page and its contents for each
        // page (3 and 4, 5 and 6 ...), then fonts, then graphic states.
        // Object numbers are assigned here, in emission order (registration
        // order interleaves fonts and states).
        int next = 3 + 2 * pageCount;
        for (auto& [name, info] : fonts) info.object = next++;
        for (auto& [alpha, info] : gstates) info.object = next++;
        for (auto& im : images) {
            im.object = next++;
            if (!im.mask.empty()) im.maskObject = next++;
        }

        std::vector<std::string> objects;
        objects.push_back("<< /Type /Catalog /Pages 2 0 R >>");
        {
            std::ostringstream kids;
            kids.imbue(std::locale::classic());
            kids << "<< /Type /Pages /Kids [";
            for (int i = 0; i < pageCount; ++i) kids << (i ? " " : "") << (3 + 2 * i) << " 0 R";
            kids << "] /Count " << pageCount << " >>";
            objects.push_back(kids.str());
        }

        // Object numbers, byte offsets and stream lengths all go out through
        // these, and a PDF of any size has more than a thousand of them: under
        // a locale that groups digits, `/Length 1.234` and an xref count of
        // `1.234` are as fatal as a comma in a coordinate. The streams are
        // this emitter's own, so they are imbued rather than guarded.
        std::ostringstream res;
        res.imbue(std::locale::classic());
        res << "<<";
        if (!fonts.empty()) {
            res << " /Font <<";
            for (const auto& [name, info] : fonts) {
                res << " /" << info.resource << " " << info.object << " 0 R";
            }
            res << " >>";
        }
        if (!gstates.empty()) {
            res << " /ExtGState <<";
            for (const auto& [alpha, info] : gstates) {
                res << " /" << info.resource << " " << info.object << " 0 R";
            }
            res << " >>";
        }
        if (!images.empty()) {
            res << " /XObject <<";
            for (const auto& im : images) res << " /" << im.resource << " " << im.object << " 0 R";
            res << " >>";
        }
        res << " >>";

        for (int i = 0; i < pageCount; ++i) {
            const PageOut& p = written[static_cast<size_t>(i)];
            std::ostringstream page;
            page.imbue(std::locale::classic());
            page << "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " << Num(p.w)
                 << " " << Num(p.h) << "] /Contents " << (4 + 2 * i) << " 0 R /Resources "
                 << res.str() << " >>";
            objects.push_back(page.str());

            std::ostringstream stream;
            stream.imbue(std::locale::classic());
            stream << "<< /Length " << p.content.size() << " >>\nstream\n" << p.content << "endstream";
            objects.push_back(stream.str());
        }

        for (const auto& [name, info] : fonts) {
            objects.push_back("<< /Type /Font /Subtype /Type1 /BaseFont /" + name +
                              " /Encoding /WinAnsiEncoding >>");
        }
        for (const auto& [alpha, info] : gstates) {
            objects.push_back("<< /Type /ExtGState /ca " + Num(alpha) +
                              " /CA " + Num(alpha) + " >>");
        }
        for (const auto& im : images) {
            std::ostringstream head;
            head.imbue(std::locale::classic());
            head << "<< /Type /XObject /Subtype /Image /Width " << im.width << " /Height " << im.height
                 << " /ColorSpace /" << im.colorSpace << " /BitsPerComponent 8 /Filter /" << im.filter;
            if (!im.mask.empty()) head << " /SMask " << im.maskObject << " 0 R";
            head << " /Length " << im.data.size() << " >>\nstream\n";
            objects.push_back(head.str() + im.data + "\nendstream");
            if (!im.mask.empty()) {
                std::ostringstream mask;
                mask.imbue(std::locale::classic());
                mask << "<< /Type /XObject /Subtype /Image /Width " << im.width << " /Height " << im.height
                     << " /ColorSpace /DeviceGray /BitsPerComponent 8 /Filter /FlateDecode /Length "
                     << im.mask.size() << " >>\nstream\n";
                objects.push_back(mask.str() + im.mask + "\nendstream");
            }
        }

        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
        std::vector<size_t> offsets;
        for (size_t i = 0; i < objects.size(); ++i) {
            offsets.push_back(static_cast<size_t>(out.tellp()));
            out << (i + 1) << " 0 obj\n" << objects[i] << "\nendobj\n";
        }
        size_t xrefPos = static_cast<size_t>(out.tellp());
        out << "xref\n0 " << (objects.size() + 1) << "\n";
        out << "0000000000 65535 f \n";
        for (size_t off : offsets) {
            char line[24];
            std::snprintf(line, sizeof(line), "%010zu 00000 n \n", off);
            out << line;
        }
        std::string title = pages.empty() || !pages.front() ? std::string() : pages.front()->Title;
        out << "trailer\n<< /Size " << (objects.size() + 1) << " /Root 1 0 R";
        if (!title.empty()) out << " /Info << /Title (" << EscapeString(title) << ") >>";
        out << " >>\nstartxref\n" << xrefPos << "\n%%EOF\n";
        return out.str();
    }

private:
    std::vector<const VectorDocument*> pages;
    std::function<void(const std::string&)> warn;
    std::ostringstream content;
    double pageW = 0, pageH = 0;
    bool warnedGradient = false, warnedAnchor = false, warnedNonLatin = false;

    struct Resource { std::string resource; int object; };
    std::map<std::string, Resource> fonts;   // BaseFont name -> resource
    std::map<double, Resource> gstates;      // alpha -> resource

    // A picture as an image XObject (and its soft mask, when it has
    // transparency): the stream bytes, already encoded.
    struct ImageObject {
        std::string resource;
        int width = 0, height = 0;
        std::string colorSpace = "DeviceRGB", filter = "FlateDecode";
        std::string data, mask;
        int object = 0, maskObject = 0;
    };
    std::vector<ImageObject> images;
    std::map<std::string, size_t> imageIndex;   // a picture's bytes (or source) -> its object, once each

    static std::string Deflate(const uint8_t* data, size_t size) {
        uLongf length = compressBound(static_cast<uLong>(size));
        std::string out(length, '\0');
        if (compress2(reinterpret_cast<Bytef*>(out.data()), &length, data, static_cast<uLong>(size), 6) != Z_OK) return {};
        out.resize(length);
        return out;
    }

    // The picture's XObject, made the first time it is drawn; -1 when its
    // bytes are missing or do not decode.
    int ImageResource(const VectorImage& image) {
        // Keyed by content, so a copied picture (the same data URI) is stored once.
        const std::string key = image.EmbeddedData.empty()
            ? "s" + image.Source
            : "b" + std::string(image.EmbeddedData.begin(), image.EmbeddedData.end());
        auto it = imageIndex.find(key);
        if (it != imageIndex.end()) return static_cast<int>(it->second);
        std::vector<uint8_t> bytes;
        std::string mime;
        PicturePixels pixels;
        if (!PictureBytes(image, bytes, mime)) return -1;
        int jw = 0, jh = 0, components = 0;
        const bool jpeg = IsJpeg(bytes, mime) && JpegSize(bytes, jw, jh, components) &&
                          (components == 1 || components == 3);
        // Where nothing decodes (a build without the core, see
        // UltraCanvasVectorPictures.h) a JPEG still goes in as it is.
        if (!DecodePicture(bytes, pixels)) {
            if (!jpeg) return -1;
            pixels.width = jw;
            pixels.height = jh;
        }
        ImageObject im;
        im.resource = "Im" + std::to_string(images.size() + 1);
        im.width = pixels.width;
        im.height = pixels.height;
        // A JPEG goes in as it is - unless it is CMYK (Adobe's inverted
        // CMYK reads wrongly without a Decode array) or its pixels are not
        // the frame's (turned by its EXIF orientation when decoded).
        if (jpeg && jw == pixels.width && jh == pixels.height) {
            im.colorSpace = components == 1 ? "DeviceGray" : "DeviceRGB";
            im.filter = "DCTDecode";
            im.data.assign(bytes.begin(), bytes.end());
        } else {
            const size_t count = static_cast<size_t>(pixels.width) * pixels.height;
            std::vector<uint8_t> rgb(count * 3), alpha;
            if (!pixels.opaque) alpha.resize(count);
            for (size_t i = 0; i < count; ++i) {
                rgb[i * 3] = pixels.rgba[i * 4];
                rgb[i * 3 + 1] = pixels.rgba[i * 4 + 1];
                rgb[i * 3 + 2] = pixels.rgba[i * 4 + 2];
                if (!alpha.empty()) alpha[i] = pixels.rgba[i * 4 + 3];
            }
            im.data = Deflate(rgb.data(), rgb.size());
            if (!alpha.empty()) im.mask = Deflate(alpha.data(), alpha.size());
            if (im.data.empty()) return -1;
        }
        images.push_back(std::move(im));
        imageIndex[key] = images.size() - 1;
        return static_cast<int>(images.size() - 1);
    }

    std::string FontResource(const VectorTextStyle& s, const VectorTextStyle& base) {
        std::string family = s.FontFamily.empty() ? base.FontFamily : s.FontFamily;
        std::string lower;
        for (char ch : family) lower.push_back(static_cast<char>(std::tolower(ch)));
        bool bold = s.Weight == FontWeight::Bold || s.Weight == FontWeight::ExtraBold;
        bool italic = s.Slant != FontSlant::Normal;

        std::string baseName;
        if (lower.find("times") != std::string::npos ||
            lower.find("serif") != std::string::npos) {
            baseName = "Times";
            if (bold && italic) baseName += "-BoldItalic";
            else if (bold) baseName += "-Bold";
            else if (italic) baseName += "-Italic";
            else baseName += "-Roman";
        } else if (lower.find("courier") != std::string::npos ||
                   lower.find("mono") != std::string::npos) {
            baseName = "Courier";
            if (bold && italic) baseName += "-BoldOblique";
            else if (bold) baseName += "-Bold";
            else if (italic) baseName += "-Oblique";
        } else {
            baseName = "Helvetica";
            if (bold && italic) baseName += "-BoldOblique";
            else if (bold) baseName += "-Bold";
            else if (italic) baseName += "-Oblique";
        }

        auto it = fonts.find(baseName);
        if (it != fonts.end()) return it->second.resource;
        Resource r{"F" + std::to_string(fonts.size() + 1), 0};
        fonts[baseName] = r;
        return r.resource;
    }

    std::string GStateResource(double alpha) {
        alpha = std::round(alpha * 1000.0) / 1000.0;
        auto it = gstates.find(alpha);
        if (it != gstates.end()) return it->second.resource;
        Resource r{"GS" + std::to_string(gstates.size() + 1), 0};
        gstates[alpha] = r;
        return r.resource;
    }

    // Document space (points, Y down) -> PDF page space (Y up).
    std::string Pt(const Point2Dd& p) const {
        return Num(p.x) + " " + Num(pageH - p.y);
    }
    static double AvgScale(const Matrix3x3& m) {
        double det = std::fabs(static_cast<double>(m.m[0][0]) * m.m[1][1] -
                               static_cast<double>(m.m[0][1]) * m.m[1][0]);
        return det > 0 ? std::sqrt(det) : 1.0;
    }
    static bool AxisAligned(const Matrix3x3& m) {
        return std::fabs(m.m[0][1]) < 1e-6 && std::fabs(m.m[1][0]) < 1e-6;
    }

    static std::string Rgb(const Color& c, const char* op) {
        return Num(c.r / 255.0) + " " + Num(c.g / 255.0) + " " + Num(c.b / 255.0) +
               " " + op;
    }

    // WinAnsiEncoding is CP1252, which agrees with Latin-1 from 0xA0 up but
    // fills 0x80..0x9F - Latin-1's unused C1 control block - with 27 printable
    // characters that live far away in Unicode. The euro sign is one of them,
    // at 0x80, and an invoice that prints "1.234,56 ?" because of it is not an
    // invoice. Anything not in this table and above 0xFF is genuinely outside
    // the encoding and still becomes '?'.
    static bool WinAnsiHighByte(uint32_t cp, unsigned char& out) {
        switch (cp) {
            case 0x20AC: out = 0x80; return true;   // EURO SIGN
            case 0x201A: out = 0x82; return true;   // single low-9 quotation
            case 0x0192: out = 0x83; return true;   // florin
            case 0x201E: out = 0x84; return true;   // double low-9 quotation
            case 0x2026: out = 0x85; return true;   // ellipsis
            case 0x2020: out = 0x86; return true;   // dagger
            case 0x2021: out = 0x87; return true;   // double dagger
            case 0x02C6: out = 0x88; return true;   // modifier circumflex
            case 0x2030: out = 0x89; return true;   // per mille
            case 0x0160: out = 0x8A; return true;   // S with caron
            case 0x2039: out = 0x8B; return true;   // single left angle quote
            case 0x0152: out = 0x8C; return true;   // OE ligature
            case 0x017D: out = 0x8E; return true;   // Z with caron
            case 0x2018: out = 0x91; return true;   // left single quote
            case 0x2019: out = 0x92; return true;   // right single quote
            case 0x201C: out = 0x93; return true;   // left double quote
            case 0x201D: out = 0x94; return true;   // right double quote
            case 0x2022: out = 0x95; return true;   // bullet
            case 0x2013: out = 0x96; return true;   // en dash
            case 0x2014: out = 0x97; return true;   // em dash
            case 0x02DC: out = 0x98; return true;   // small tilde
            case 0x2122: out = 0x99; return true;   // trade mark
            case 0x0161: out = 0x9A; return true;   // s with caron
            case 0x203A: out = 0x9B; return true;   // single right angle quote
            case 0x0153: out = 0x9C; return true;   // oe ligature
            case 0x017E: out = 0x9E; return true;   // z with caron
            case 0x0178: out = 0x9F; return true;   // Y with diaeresis
            default: return false;
        }
    }

    std::string EscapeString(const std::string& utf8) {
        // WinAnsi agrees with Latin-1 from 0xA0 up; 0x80..0x9F is CP1252's own
        // block (see WinAnsiHighByte) and anything else beyond becomes '?'.
        std::string out;
        size_t i = 0, n = utf8.size();
        while (i < n) {
            uint32_t cp = static_cast<uint8_t>(utf8[i]);
            size_t extra = 0;
            if (cp >= 0xF0) { cp &= 0x07; extra = 3; }
            else if (cp >= 0xE0) { cp &= 0x0F; extra = 2; }
            else if (cp >= 0xC0) { cp &= 0x1F; extra = 1; }
            if (i + extra >= n && extra > 0) break;
            for (size_t k = 0; k < extra; ++k) {
                cp = (cp << 6) | (static_cast<uint8_t>(utf8[i + 1 + k]) & 0x3F);
            }
            i += 1 + extra;
            unsigned char winAnsi = 0;
            if (WinAnsiHighByte(cp, winAnsi)) {
                cp = winAnsi;
            } else if (cp > 0xFF || (cp >= 0x80 && cp <= 0x9F)) {
                // Above Latin-1, or one of the C1 control positions that
                // WinAnsi leaves undefined - neither has a glyph in a base-14
                // font.
                if (!warnedNonLatin) {
                    warnedNonLatin = true;
                    warn("PDF export: characters outside WinAnsi are replaced "
                         "with '?' (the base-14 fonts are WinAnsi encoded)");
                }
                cp = '?';
            }
            char ch = static_cast<char>(cp);
            if (ch == '(' || ch == ')' || ch == '\\') {
                out.push_back('\\');
                out.push_back(ch);
            } else if (ch == '\n') out += "\\n";
            else if (ch == '\r') out += "\\r";
            else out.push_back(ch);
        }
        return out;
    }

    static bool HasVisibleFill(const VectorStyle& s) {
        return s.Fill.has_value() && !std::holds_alternative<std::monostate>(*s.Fill);
    }
    static bool HasVisibleStroke(const VectorStyle& s) {
        return s.Stroke.has_value() && s.Stroke->Width > 0 &&
               !std::holds_alternative<std::monostate>(s.Stroke->Fill);
    }

    Color FlattenFill(const FillData& fill) {
        if (const Color* c = std::get_if<Color>(&fill)) return *c;
        if (const GradientData* g = std::get_if<GradientData>(&fill)) {
            if (!warnedGradient) {
                warnedGradient = true;
                warn("PDF export: gradients are not written yet (no shading "
                     "dictionaries); filling with the blend of the end stops");
            }
            const std::vector<GradientStop>* stops = nullptr;
            if (const auto* lg = std::get_if<LinearGradientData>(g)) stops = &lg->Stops;
            else if (const auto* rg = std::get_if<RadialGradientData>(g)) stops = &rg->Stops;
            else if (const auto* cg = std::get_if<ConicalGradientData>(g)) stops = &cg->Stops;
            if (stops && !stops->empty()) {
                const Color& c0 = stops->front().color;
                const Color& c1 = stops->back().color;
                return Color(static_cast<uint8_t>((c0.r + c1.r) / 2),
                             static_cast<uint8_t>((c0.g + c1.g) / 2),
                             static_cast<uint8_t>((c0.b + c1.b) / 2),
                             static_cast<uint8_t>((c0.a + c1.a) / 2));
            }
            return Color(128, 128, 128, 255);
        }
        warn("PDF export: pattern/reference fills are not supported, "
             "filling flat black");
        return Color(0, 0, 0, 255);
    }

    // ===== TREE =====

    void EmitElement(const VectorElement& e, const VectorStyle& inherited,
                     const Matrix3x3& parentCtm) {
        if (!e.Style.Visible || !e.Style.Display) return;

        VectorStyle eff = e.Style;
        eff.Inherit(inherited);
        Matrix3x3 ctm = e.Transform ? parentCtm * (*e.Transform) : parentCtm;

        switch (e.Type) {
            case VectorElementType::Group:
            case VectorElementType::Symbol:
            case VectorElementType::Layer: {
                const auto& g = static_cast<const VectorGroup&>(e);
                for (const auto& child : g.Children) {
                    if (child) EmitElement(*child, eff, ctm);
                }
                break;
            }
            case VectorElementType::Rectangle:
            case VectorElementType::RoundedRectangle: {
                const auto& r = static_cast<const VectorRect&>(e);
                double rx = std::min<double>(r.RadiusX, r.Bounds.width / 2);
                double ry = std::min<double>(r.RadiusY, r.Bounds.height / 2);
                if (rx <= 0 && ry > 0) rx = ry;
                if (ry <= 0 && rx > 0) ry = rx;
                auto segs = (rx > 0) ? RoundedRectSegs(r.Bounds, rx, ry)
                                     : RectSegs(r.Bounds);
                EmitPath(segs, eff, ctm, true);
                break;
            }
            case VectorElementType::Circle: {
                const auto& c = static_cast<const VectorCircle&>(e);
                EmitPath(EllipseSegs(c.Center, c.Radius, c.Radius), eff, ctm, true);
                break;
            }
            case VectorElementType::Ellipse: {
                const auto& el = static_cast<const VectorEllipse&>(e);
                EmitPath(EllipseSegs(el.Center, el.RadiusX, el.RadiusY), eff, ctm, true);
                break;
            }
            case VectorElementType::Line: {
                const auto& ln = static_cast<const VectorLine&>(e);
                std::vector<FlatSeg> segs;
                segs.push_back({FlatSeg::Move, {ln.Start}, false});
                segs.push_back({FlatSeg::Line, {ln.End}, false});
                EmitPath(segs, eff, ctm, false);
                break;
            }
            case VectorElementType::Polyline: {
                const auto& pl = static_cast<const VectorPolyline&>(e);
                EmitPoly(pl.Points, false, eff, ctm);
                break;
            }
            case VectorElementType::Polygon: {
                const auto& pg = static_cast<const VectorPolygon&>(e);
                EmitPoly(pg.Points, true, eff, ctm);
                break;
            }
            case VectorElementType::Path: {
                const auto& p = static_cast<const VectorPath&>(e);
                EmitPath(NormalizePath(p.Path), eff, ctm, true);
                break;
            }
            case VectorElementType::Text:
                EmitText(static_cast<const VectorText&>(e), eff, ctm);
                break;
            case VectorElementType::Image:
                EmitImage(static_cast<const VectorImage&>(e), eff, ctm);
                break;
            case VectorElementType::ClipView:
                EmitClipView(static_cast<const VectorClipView&>(e), eff, ctm);
                break;
            default:
                warn("PDF export: element type not supported, skipped (type " +
                     std::to_string(static_cast<int>(e.Type)) + ")");
                break;
        }
    }

    // A picture: its image drawn onto the unit square that `cm` maps onto
    // its bounds (the first row at the top), turned with its transform.
    void EmitImage(const VectorImage& image, const VectorStyle& style, const Matrix3x3& ctm) {
        const Rect2Dd& r = image.Bounds;
        if (r.width <= 0 || r.height <= 0) return;
        const int index = ImageResource(image);
        if (index < 0) {
            warn("PDF export: a picture that could not be read or decoded, skipped");
            return;
        }
        auto page = [&](double x, double y) {
            const Point2Dd p = ctm.Transform(Point2Dd(x, y));
            return Point2Dd(p.x, pageH - p.y);
        };
        const Point2Dd origin = page(r.x, r.y + r.height);      // the image's bottom left
        const Point2Dd across = page(r.x + r.width, r.y + r.height);
        const Point2Dd up = page(r.x, r.y);
        content << "q\n";
        if (style.Opacity < 0.999) content << "/" << GStateResource(std::max(0.0, static_cast<double>(style.Opacity))) << " gs\n";
        content << Num(across.x - origin.x) << " " << Num(across.y - origin.y) << " "
                << Num(up.x - origin.x) << " " << Num(up.y - origin.y) << " "
                << Num(origin.x) << " " << Num(origin.y) << " cm\n";
        content << "/" << images[static_cast<size_t>(index)].resource << " Do\nQ\n";
    }

    // A ClipView: its contents clipped to the union of its keyholes (each
    // in its own transform), the keyholes themselves not drawn.
    void EmitClipView(const VectorClipView& clip, const VectorStyle& style, const Matrix3x3& ctm) {
        std::ostringstream path;
        path.imbue(std::locale::classic());
        for (const auto& k : clip.KeyholeShapes()) {
            if (!k) continue;
            const Matrix3x3 kctm = k->Transform ? ctm * (*k->Transform) : ctm;
            for (const auto& s : OutlineSegs(*k)) {
                switch (s.kind) {
                    case FlatSeg::Move: path << Pt(kctm.Transform(s.p[0])) << " m\n"; break;
                    case FlatSeg::Line: path << Pt(kctm.Transform(s.p[0])) << " l\n"; break;
                    case FlatSeg::Cubic:
                        path << Pt(kctm.Transform(s.p[0])) << " " << Pt(kctm.Transform(s.p[1])) << " "
                             << Pt(kctm.Transform(s.p[2])) << " c\n";
                        break;
                }
                if (s.closeAfter) path << "h\n";
            }
        }
        if (path.tellp() <= 0) return;   // no keyhole: nothing shows
        content << "q\n" << path.str() << "W n\n";
        for (const auto& child : clip.Contents()) {
            if (child) EmitElement(*child, style, ctm);
        }
        content << "Q\n";
    }

    void EmitPoly(const std::vector<Point2Dd>& pts, bool closed,
                  const VectorStyle& style, const Matrix3x3& ctm) {
        if (pts.size() < 2) return;
        std::vector<FlatSeg> segs;
        segs.push_back({FlatSeg::Move, {pts[0]}, false});
        for (size_t i = 1; i < pts.size(); ++i) {
            segs.push_back({FlatSeg::Line, {pts[i]}, false});
        }
        if (closed) segs.back().closeAfter = true;
        EmitPath(segs, style, ctm, true);
    }

    // ===== PATH + PAINT =====

    void EmitPath(const std::vector<FlatSeg>& segs, const VectorStyle& style,
                  const Matrix3x3& ctm, bool fillable) {
        if (segs.empty()) return;
        bool filled = fillable && HasVisibleFill(style);
        bool stroked = HasVisibleStroke(style);
        if (!filled && !stroked) return;

        // A non-zero fill goes out as the subpaths that bound it
        // (UltraCanvasVectorFillRule.h). They fill the same area by either
        // rule, so every reader that honours `f` draws it as before, and so
        // does LibreOffice, whose PDF import fills every shape even-odd
        // (scripts/check_libreoffice_render.py). The outline keeps every
        // subpath. Subpaths that cross keep the path as it is: `f` is exact
        // there, the filter only close.
        if (filled && style.ShapeFillRule != VectorStorage::FillRule::EvenOdd) {
            bool exact = true;
            std::vector<FlatSeg> bounds = NonZeroAsEvenOdd(segs, &exact);
            if (exact && bounds.size() != segs.size()) {
                VectorStyle fillOnly = style;
                fillOnly.Stroke.reset();
                EmitPath(bounds, fillOnly, ctm, true);
                if (stroked) {
                    VectorStyle strokeOnly = style;
                    strokeOnly.Fill.reset();
                    EmitPath(segs, strokeOnly, ctm, false);
                }
                return;
            }
        }

        content << "q\n";

        Color fc(0, 0, 0, 255);
        double fillAlpha = 1.0;
        if (filled) {
            fc = FlattenFill(*style.Fill);
            fillAlpha = (fc.a / 255.0) * style.Opacity * style.FillOpacity;
            content << Rgb(fc, "rg") << "\n";
        }
        if (stroked) {
            const StrokeData& st = *style.Stroke;
            Color sc(0, 0, 0, 255);
            if (const Color* c = std::get_if<Color>(&st.Fill)) sc = *c;
            else warn("PDF export: non-solid stroke paint replaced with black");
            content << Rgb(sc, "RG") << "\n";
            double scale = AvgScale(ctm);
            content << Num(st.Width * scale) << " w ";
            content << (st.LineCap == StrokeLineCap::Round ? 1
                      : st.LineCap == StrokeLineCap::Square ? 2 : 0) << " J ";
            content << (st.LineJoin == StrokeLineJoin::Round ? 1
                      : st.LineJoin == StrokeLineJoin::Bevel ? 2 : 0) << " j ";
            content << Num(std::max(1.0f, st.MiterLimit)) << " M\n";
            if (!st.DashArray.empty()) {
                content << "[";
                for (size_t i = 0; i < st.DashArray.size(); ++i) {
                    if (i) content << " ";
                    content << Num(st.DashArray[i] * scale);
                }
                content << "] " << Num(st.DashOffset * scale) << " d\n";
            }
        }
        if (fillAlpha < 0.999 && filled) {
            content << "/" << GStateResource(std::max(0.0, fillAlpha)) << " gs\n";
        }

        for (const auto& s : segs) {
            switch (s.kind) {
                case FlatSeg::Move:
                    content << Pt(ctm.Transform(s.p[0])) << " m\n";
                    break;
                case FlatSeg::Line:
                    content << Pt(ctm.Transform(s.p[0])) << " l\n";
                    break;
                case FlatSeg::Cubic:
                    content << Pt(ctm.Transform(s.p[0])) << " "
                            << Pt(ctm.Transform(s.p[1])) << " "
                            << Pt(ctm.Transform(s.p[2])) << " c\n";
                    break;
            }
            if (s.closeAfter) content << "h\n";
        }

        // B* / f*: filled by the even-odd rule (VectorStyle::ShapeFillRule).
        const bool evenOdd = style.ShapeFillRule == VectorStorage::FillRule::EvenOdd;
        if (filled && stroked) content << (evenOdd ? "B*\n" : "B\n");
        else if (filled) content << (evenOdd ? "f*\n" : "f\n");
        else content << "S\n";
        content << "Q\n";
    }

    // ===== TEXT =====

    void EmitText(const VectorText& text, const VectorStyle& style,
                  const Matrix3x3& ctm) {
        if (!AxisAligned(ctm)) {
            warn("PDF export: rotated/skewed text is exported without its rotation");
        }
        Color tc(0, 0, 0, 255);
        if (style.Fill.has_value() &&
            !std::holds_alternative<std::monostate>(*style.Fill)) {
            tc = FlattenFill(*style.Fill);
        }
        float scale = static_cast<float>(AvgScale(ctm));
        float baseSize = (text.BaseStyle.FontSize > 0 ? text.BaseStyle.FontSize : 12.0f);
        float leading = baseSize * (text.BaseStyle.LineHeight > 0
                                            ? text.BaseStyle.LineHeight : 1.2f);

        // Flatten spans into lines on '\n'.
        struct Chunk { std::string text; const VectorTextStyle* style; };
        std::vector<std::vector<Chunk>> lines(1);
        for (const auto& span : text.Spans) {
            std::string piece;
            for (char ch : span.Text) {
                if (ch == '\n') {
                    if (!piece.empty()) lines.back().push_back({piece, &span.Style});
                    piece.clear();
                    lines.emplace_back();
                } else {
                    piece.push_back(ch);
                }
            }
            if (!piece.empty()) lines.back().push_back({piece, &span.Style});
        }

        content << "q\n" << Rgb(tc, "rg") << "\nBT\n";
        double alpha = (tc.a / 255.0) * style.Opacity * style.FillOpacity;
        if (alpha < 0.999) content << "/" << GStateResource(alpha) << " gs\n";

        for (size_t li = 0; li < lines.size(); ++li) {
            const auto& line = lines[li];
            if (line.empty()) continue;
            Point2Dd anchor = ctm.Transform(
                    Point2Dd(text.Position.x, text.Position.y + li * leading));

            double shift = 0;
            if (text.BaseStyle.Anchor != TextAnchor::Start) {
                if (!warnedAnchor) {
                    warnedAnchor = true;
                    warn("PDF export: centre/right text anchoring is approximated "
                         "from an average glyph width");
                }
                size_t chars = 0;
                double est = 0;
                for (const auto& chunk : line) {
                    chars = chunk.text.size();
                    float size = (chunk.style->FontSize > 0 ? chunk.style->FontSize
                                                            : baseSize) * scale;
                    est += 0.5 * size * chars;
                }
                shift = text.BaseStyle.Anchor == TextAnchor::Middle ? -est / 2 : -est;
            }

            content << "1 0 0 1 " << Num(anchor.x + shift) << " "
                    << Num(pageH - anchor.y) << " Tm\n";
            for (const auto& chunk : line) {
                float size = (chunk.style->FontSize > 0 ? chunk.style->FontSize
                                                        : baseSize) * scale;
                content << "/" << FontResource(*chunk.style, text.BaseStyle)
                        << " " << Num(size) << " Tf ";
                content << "(" << EscapeString(chunk.text) << ") Tj\n";
            }
        }
        content << "ET\nQ\n";
    }
};

}   // anonymous namespace

// ===== PUBLIC INTERFACE =====

FormatCapabilities PDFVectorConverter::GetCapabilities() const {
    FormatCapabilities caps;
    caps.SupportsRectangle = true;
    caps.SupportsCircle = true;
    caps.SupportsEllipse = true;
    caps.SupportsLine = true;
    caps.SupportsPolyline = true;
    caps.SupportsPolygon = true;
    caps.SupportsPath = true;
    caps.SupportsCubicBezier = true;
    caps.SupportsQuadraticBezier = true;   // converted to cubics
    caps.SupportsArc = true;               // converted to cubics
    caps.SupportsCompoundPaths = true;
    caps.SupportsText = true;
    caps.SupportsSolidFill = true;
    caps.SupportsOpacity = true;
    caps.SupportsDashing = true;
    caps.SupportsGroups = true;            // flattened
    caps.SupportsLayers = true;            // flattened
    caps.SupportsPages = true;             // a document a page (ExportPages)
    return caps;
}

namespace {
#ifdef ULTRACANVAS_PDF_MUPDF
std::shared_ptr<VectorStorage::VectorDocument> ImportPdfBytes(const std::string& data,
                                                               const ConversionOptions& options) {
    const std::vector<uint8_t> bytes(data.begin(), data.end());
    auto doc = ImportPDFAsVectorDocument(bytes, options.WarningCallback);
    if (doc && options.ProgressCallback) options.ProgressCallback(1.0f);
    return doc;
}
#endif
}   // namespace

std::shared_ptr<VectorStorage::VectorDocument> PDFVectorConverter::Import(
        const std::string& filename, const ConversionOptions& options) {
#ifdef ULTRACANVAS_PDF_MUPDF
    std::ifstream file(UltraCanvas::PathFromUtf8(filename), std::ios::binary);
    if (!file) {
        if (options.WarningCallback) options.WarningCallback("The file could not be opened.");
        return nullptr;
    }
    const std::string data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return ImportPdfBytes(data, options);
#else
    (void)filename;
    if (options.WarningCallback)
        options.WarningCallback("This build reads no PDF (it was built without MuPDF).");
    return nullptr;
#endif
}

std::vector<std::shared_ptr<VectorStorage::VectorDocument>> PDFVectorConverter::ImportPages(
        const std::string& filename, const ConversionOptions& options) {
#ifdef ULTRACANVAS_PDF_MUPDF
    std::ifstream file(UltraCanvas::PathFromUtf8(filename), std::ios::binary);
    if (!file) {
        if (options.WarningCallback) options.WarningCallback("The file could not be opened.");
        return {};
    }
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    auto pages = ImportPDFAsVectorPages(bytes, options.WarningCallback);
    if (!pages.empty() && options.ProgressCallback) options.ProgressCallback(1.0f);
    return pages;
#else
    std::vector<std::shared_ptr<VectorStorage::VectorDocument>> none;
    if (auto doc = Import(filename, options)) none.push_back(doc);
    return none;
#endif
}

std::shared_ptr<VectorStorage::VectorDocument> PDFVectorConverter::ImportFromString(
        const std::string& data, const ConversionOptions& options) {
#ifdef ULTRACANVAS_PDF_MUPDF
    return ImportPdfBytes(data, options);
#else
    (void)data;
    return Import("", options);
#endif
}

std::shared_ptr<VectorStorage::VectorDocument> PDFVectorConverter::ImportFromStream(
        std::istream& stream, const ConversionOptions& options) {
#ifdef ULTRACANVAS_PDF_MUPDF
    const std::string data((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    return ImportPdfBytes(data, options);
#else
    (void)stream;
    return Import("", options);
#endif
}

bool PDFVectorConverter::Export(
        const VectorStorage::VectorDocument& document,
        const std::string& filename,
        const ConversionOptions& options) {
    return ExportPages({&document}, filename, options);
}

bool PDFVectorConverter::ExportPages(
        const std::vector<const VectorStorage::VectorDocument*>& pages,
        const std::string& filename,
        const ConversionOptions& options) {
    std::string data = ExportPagesToString(pages, options);
    if (data.empty()) return false;
    // Staged: the drawing goes to a temporary file beside the target and
    // replaces it only once complete, so a write that fails partway (a
    // full disk, a dropped network share) leaves the file that was there.
    const std::string failure = UltraCanvas::WriteFileAtomically(
            filename, [&data](const std::string& staged) -> std::string {
        errno = 0;
        std::ofstream file(UltraCanvas::PathFromUtf8(staged), std::ios::binary);
        if (!file.is_open())
            return "Failed to create PDF file: " + UltraCanvas::FileWriteFailureReason(staged, errno);
        file.write(data.data(), static_cast<std::streamsize>(data.size()));
        file.close();
        if (!file)
            return "Failed to write PDF file: " + UltraCanvas::FileWriteFailureReason(staged, errno);
        return std::string();
    });
    if (!failure.empty()) {
        if (options.WarningCallback) options.WarningCallback(failure);
        return false;
    }
    return true;
}

std::string PDFVectorConverter::ExportToString(
        const VectorStorage::VectorDocument& document,
        const ConversionOptions& options) {
    return ExportPagesToString({&document}, options);
}

std::string PDFVectorConverter::ExportPagesToString(
        const std::vector<const VectorStorage::VectorDocument*>& pages,
        const ConversionOptions& options) {
    PdfEmitter emitter(pages, [&options](const std::string& msg) {
        if (options.WarningCallback) options.WarningCallback(msg);
    });
    std::string data = emitter.Build();
    if (options.ProgressCallback) options.ProgressCallback(1.0f);
    return data;
}

bool PDFVectorConverter::ExportToStream(
        const VectorStorage::VectorDocument& document,
        std::ostream& stream,
        const ConversionOptions& options) {
    std::string data = ExportToString(document, options);
    stream.write(data.data(), static_cast<std::streamsize>(data.size()));
    return stream.good();
}

bool PDFVectorConverter::ValidateFile(const std::string& filename) const {
    std::ifstream file(UltraCanvas::PathFromUtf8(filename), std::ios::binary);
    if (!file.is_open()) return false;
    char head[5] = {0};
    file.read(head, 5);
    if (file.gcount() < 5) return false;
    return ValidateData(std::string(head, 5));
}

bool PDFVectorConverter::ValidateData(const std::string& data) const {
    return data.size() >= 5 && data.compare(0, 5, "%PDF-") == 0;
}

} // namespace VectorConverter
} // namespace UltraCanvas
