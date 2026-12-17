// UltraCanvas/Plugins/Vector/UltraCanvasXARConverter.cpp
// XAR (Xara) Vector Format Converter - Specification-Compliant Implementation
// Version: 2.5.0 - pages: ImportPages reads every spread as a page of its own (on its own page
//                  format), ExportPages writes each page as a spread; Import still reads the first
// Version: 2.4.5 - line spacing both ways: written as the story's TAG_TEXT_LINESPACE_RATIO and
//                  each line's TAG_TEXT_LINE_INFO baseline step, read back as the text's
//                  LineHeight, so a text's lines come back as far apart as they were
// Version: 2.4.4 - text broken into lines in ArtCreator keeps its lines: a span placed on a
//                  lower baseline starts a new TAG_TEXT_LINE, as a '\n' does, instead of
//                  running on the line before
// Version: 2.4.3 - a picture's bytes and pixels through UltraCanvasVectorPictures (shared with the
//                  PDF, EPS, EMF and WMF writers)
// Version: 2.4.2 - a numbered or bulleted list set on its tab ruler: the number ends on its
//                 right tab and the item's text starts on the next stop, instead of
//                 following the number with no gap ("1.short"), by the layout the XAR
//                 plugin's renderer uses (XARLayoutTabbedLine); ordinary text with tabs set on
//                 its tab stops too
// Version: 2.4.1 - a mould maps its source by the order of its shape's corners, as Xara does
//                 (VectorMould::ShapeStartingAt), not by which corner lies nearest the
//                 top-left: a mould on a cube's top drew its dollar sign mirrored
//                 Turned text reads as a text with its Transform and is written as a
//                 complex story (TAG_TEXT_STORY_COMPLEX) with its matrix. Diamond fills read
//                 and written as such (MakeDiamondFill); a non-repeating bitmap fill drawn once
// Version: 2.4.0 - rounded QuickShapes read as rounded (XARPolygonNode::GenerateOutline), not
//                 as their sharp polygon; Xara Designer's 3D extrude read as its shape turned
//                 and shaded (a group whose Transform is the turn), not the flat source
// Version: 2.3.0 - fractal fills (TAG_FRACTALFILL) and fractal, noise and bitmap transparencies both ways:
//                 fractal clouds (VectorFractal) and Picture transparencies
// Version: 2.2.0 - pictures and bitmap fills written (TAG_DEFINEBITMAP_JPEG / _PNG, TAG_NODE_BITMAP,
//                 TAG_BITMAPFILL) instead of dropped or filled black;
//                 bitmap and contone fills read as bitmap fills (a pattern of the picture on the
//                 fill's parallelogram), not flat grey; turned or skewed bitmaps keep their
//                 turn as a Transform; contone bitmaps tinted, PNG transparency the right way round
// Version: 2.1.0 - the winding rule both ways: read into ShapeFillRule; a non-zero shape
//                  written by the subpaths that bound its fill (Xara fills even-odd)
// Version: 2.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "UltraCanvasXARConverter.h"
#include "UltraCanvasTextUtils.h"   // TryParseFloat / FormatFloatClassic
#include "DataFormats/UltraCanvasVectorStorage.h"
#include "DataFormats/UltraCanvasVectorPathOps.h"
#include "DataFormats/UltraCanvasVectorFractal.h"
#include "UltraCanvasVectorFillRule.h"
#include "UltraCanvasVectorPictures.h"   // PictureBytes, DecodePicture
#include "UltraCanvasImage.h"   // UCImage: a bitmap fill's picture size, pictures written as PNG
#ifdef ULTRACANVAS_HAS_XAR_PLUGIN
#include "XAR/UltraCanvasXARPlugin.h"
#endif
#include <fstream>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <sstream>
#include <cstring>
#include <zlib.h>
#include <stack>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <map>
#include <variant>
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasFileError.h"   // WriteFileAtomically, FileWriteFailureReason
#include <cerrno>

namespace UltraCanvas {

namespace {
// The marker attributes XAR carries are dot-decimal, like the format itself.
// std::atof reads through LC_NUMERIC and returns 0 on anything it cannot
// read, so a comma-decimal desktop silently truncated every dash length,
// width profile and stamp matrix it loaded - with no error to say so.
inline double XarFloat(const std::string& text, double fallback = 0.0) {
    double value = fallback;
    TryParseFloat(text, value);
    return value;
}
}  // namespace

    namespace VectorConverter {

        using namespace VectorStorage;
        using namespace XARTags;
        using namespace XARPathVerbs;
        using namespace XARCoordUtils;
        using namespace XARColourUtils;

// ===== XAR CONVERTER IMPLEMENTATION CLASS =====

        class XARConverter::Impl {
        public:
            Impl() = default;
            ~Impl() = default;

            // Import from file
            std::shared_ptr<VectorDocument> ImportFromFile(
                    const std::string& filename,
                    const ConversionOptions& options,
                    const XARConversionOptions& xarOptions);

            // Import from memory
            std::shared_ptr<VectorDocument> ImportFromMemory(
                    const uint8_t* data, size_t size,
                    const ConversionOptions& options,
                    const XARConversionOptions& xarOptions);

            // Every spread, a page each
            std::vector<std::shared_ptr<VectorDocument>> ImportPagesFromFile(
                    const std::string& filename,
                    const ConversionOptions& options,
                    const XARConversionOptions& xarOptions);

            // Export to file
            bool ExportToFile(
                    const VectorDocument& document,
                    const std::string& filename,
                    const ConversionOptions& options,
                    const XARConversionOptions& xarOptions);
            bool ExportPagesToFile(
                    const std::vector<const VectorDocument*>& pages,
                    const std::string& filename,
                    const ConversionOptions& options,
                    const XARConversionOptions& xarOptions);

            // Export to memory
            std::vector<uint8_t> ExportToMemory(
                    const VectorDocument& document,
                    const ConversionOptions& options,
                    const XARConversionOptions& xarOptions);
            std::vector<uint8_t> ExportPagesToMemory(
                    const std::vector<const VectorDocument*>& pages,
                    const ConversionOptions& options,
                    const XARConversionOptions& xarOptions);

        private:
            // ===== EXPORT STATE =====
            struct ExportState {
                std::map<const VectorElement*, uint32_t> elementRefs;
                std::map<size_t, uint32_t> gradientRefs;
                std::map<size_t, uint32_t> patternRefs;
                std::map<Color, uint32_t> colourRefs;
                uint32_t nextRefId = 1;
                uint32_t nextColourId = 1;
                void Reset() {
                    elementRefs.clear();
                    gradientRefs.clear();
                    patternRefs.clear();
                    colourRefs.clear();
                    nextRefId = 1;
                    nextColourId = 1;
                }
            } exportState;

            // Options
            ConversionOptions currentOptions;
            XARConversionOptions currentXarOptions;

            void LogWarning(const std::string& message);
            void ReportProgress(float progress);
        };

// ===== PUBLIC INTERFACE =====

        XARConverter::XARConverter() : impl(std::make_unique<Impl>()) {}
        XARConverter::~XARConverter() = default;

        // What the reader (the XAR plugin's XARDocument, translated to the
        // model) and the writer implement - not what the Xara format can
        // hold. Multi-stage linear / circular / conical fills, flat and
        // gradient transparency with its mixes, shadows and feathers round
        // trip. Arrowheads and width profiles are written as filled shapes
        // (Xara shows them, the reader gets shapes back). Bitmap / fractal
        // fills, bevel, contour, blend, mould, ClipView, live effects,
        // brushes and pages are read-and-dropped or not written, and a
        // caller choosing a target format by capability must know it.
        FormatCapabilities XARConverter::GetCapabilities() const {
            FormatCapabilities caps;

            // Basic shapes: rectangles and ellipses natively when axis-
            // aligned, everything else as a path.
            caps.SupportsRectangle = true;
            caps.SupportsCircle = true;
            caps.SupportsEllipse = true;
            caps.SupportsLine = true;
            caps.SupportsPolyline = true;
            caps.SupportsPolygon = true;
            caps.SupportsPath = true;

            // Path features: PathOps normalises quadratics and arcs to
            // cubics on the way out, so they survive as geometry.
            caps.SupportsCubicBezier = true;
            caps.SupportsQuadraticBezier = true;
            caps.SupportsArc = true;
            caps.SupportsCompoundPaths = true;

            // Text: stories with styled string chunks; no text on a path,
            // no embedded fonts.
            caps.SupportsText = true;
            caps.SupportsTextPath = false;
            caps.SupportsRichText = true;
            caps.SupportsEmbeddedFonts = false;

            // Fills & strokes: flat colour, linear / radial / conical
            // gradients with any number of stops (multistage records);
            // patterns flatten; a width profile is baked into the outline.
            caps.SupportsSolidFill = true;
            caps.SupportsLinearGradient = true;
            caps.SupportsRadialGradient = true;
            caps.SupportsConicalGradient = true;
            caps.SupportsMeshGradient = false;
            caps.SupportsPattern = false;
            caps.SupportsDashing = true;
            caps.SupportsVariableStrokeWidth = true;
            caps.MaxGradientStops = SIZE_MAX;

            // Effects: flat and gradient transparency with Xara's mixes
            // (the blend modes), shadows and feathers.
            caps.SupportsOpacity = true;
            caps.SupportsBlendModes = true;
            caps.SupportsFilters = false;
            caps.SupportsClipping = false;
            caps.SupportsMasking = false;
            caps.SupportsDropShadow = true;

            // Structure: layers and groups; symbols flatten; one page.
            caps.SupportsGroups = true;
            caps.SupportsLayers = true;
            caps.SupportsSymbols = false;
            caps.SupportsPages = true;   // a spread a page

            caps.SupportsNonDestructiveEffects = true;

            return caps;
        }

        std::shared_ptr<VectorDocument> XARConverter::Import(
                const std::string& filename,
                const ConversionOptions& options) {
            return impl->ImportFromFile(filename, options, xarOptions);
        }

        std::shared_ptr<VectorDocument> XARConverter::ImportFromString(
                const std::string& data,
                const ConversionOptions& options) {
            return impl->ImportFromMemory(
                    reinterpret_cast<const uint8_t*>(data.data()),
                    data.size(), options, xarOptions);
        }

        std::shared_ptr<VectorDocument> XARConverter::ImportFromStream(
                std::istream& stream,
                const ConversionOptions& options) {
            // Read entire stream into memory
            stream.seekg(0, std::ios::end);
            size_t size = stream.tellg();
            stream.seekg(0, std::ios::beg);

            std::vector<uint8_t> data(size);
            stream.read(reinterpret_cast<char*>(data.data()), size);

            return impl->ImportFromMemory(data.data(), size, options, xarOptions);
        }

        bool XARConverter::Export(
                const VectorDocument& document,
                const std::string& filename,
                const ConversionOptions& options) {
            return impl->ExportToFile(document, filename, options, xarOptions);
        }

        std::string XARConverter::ExportToString(
                const VectorDocument& document,
                const ConversionOptions& options) {
            auto data = impl->ExportToMemory(document, options, xarOptions);
            return std::string(data.begin(), data.end());
        }

        bool XARConverter::ExportToStream(
                const VectorDocument& document,
                std::ostream& stream,
                const ConversionOptions& options) {
            auto data = impl->ExportToMemory(document, options, xarOptions);
            stream.write(reinterpret_cast<const char*>(data.data()), data.size());
            return stream.good();
        }

        std::vector<std::shared_ptr<VectorDocument>> XARConverter::ImportPages(
                const std::string& filename,
                const ConversionOptions& options) {
            return impl->ImportPagesFromFile(filename, options, xarOptions);
        }

        bool XARConverter::ExportPages(
                const std::vector<const VectorDocument*>& pages,
                const std::string& filename,
                const ConversionOptions& options) {
            return impl->ExportPagesToFile(pages, filename, options, xarOptions);
        }

        bool XARConverter::ValidateFile(const std::string& filename) const {
            std::ifstream file(UltraCanvas::PathFromUtf8(filename), std::ios::binary);
            if (!file.is_open()) return false;

            uint8_t signature[8];
            file.read(reinterpret_cast<char*>(signature), sizeof(signature));

            return std::memcmp(signature, XAR_SIGNATURE, sizeof(XAR_SIGNATURE)) == 0;
        }

        bool XARConverter::ValidateData(const std::string& data) const {
            if (data.size() < sizeof(XAR_SIGNATURE)) return false;
            return std::memcmp(data.data(), XAR_SIGNATURE, sizeof(XAR_SIGNATURE)) == 0;
        }

// ===== SPEC-CORRECT TAG NUMBERS =====
//
// Tags from the Xar Format Specification Appendix A, matching the XARTag
// enum in Plugins/Vector/XAR/UltraCanvasXARPlugin.h. (The legacy XARTags
// namespace in UltraCanvasXARConverter.h predates the spec-verified reader
// and carries wrong numbers; both the writer below and the reader here use
// these constants instead.)

        namespace {
            namespace XarOut {
                constexpr uint32_t Up = 0;
                constexpr uint32_t Down = 1;
                constexpr uint32_t FileHeader = 2;
                constexpr uint32_t EndOfFile = 3;
                constexpr uint32_t StartCompression = 30;
                constexpr uint32_t EndCompression = 31;
                constexpr uint32_t Document = 40;
                constexpr uint32_t Chapter = 41;
                constexpr uint32_t Spread = 42;
                constexpr uint32_t Layer = 43;
                constexpr uint32_t SpreadInformation = 45;
                constexpr uint32_t LayerDetails = 48;
                constexpr uint32_t DefineRGBColour = 50;
                constexpr uint32_t DefineComplexColour = 51;
                constexpr uint32_t Path = 100;
                constexpr uint32_t PathFilled = 101;
                constexpr uint32_t PathStroked = 102;
                constexpr uint32_t PathFilledStroked = 103;
                constexpr uint32_t Group = 104;
                constexpr uint32_t DefineBitmapJpeg = 67;
                constexpr uint32_t DefineBitmapPng = 68;
                constexpr uint32_t BitmapFill = 157;
                constexpr uint32_t FractalFill = 159;
                constexpr uint32_t FillRepeating = 163;
                constexpr uint32_t FillNonRepeating = 164;
                constexpr uint32_t DiamondFill = 200;
                constexpr uint32_t DiamondFillMultistage = 4088;   // TAG_SQUAREFILLMULTISTAGE
                constexpr uint32_t BitmapTransparentFill = 171;
                constexpr uint32_t FractalTransparentFill = 172;
                constexpr uint32_t NodeBitmap = 198;
                constexpr uint32_t FlatFill = 150;
                constexpr uint32_t LineColour = 151;
                constexpr uint32_t LineWidth = 152;
                constexpr uint32_t LinearFill = 153;
                constexpr uint32_t CircularFill = 154;
                constexpr uint32_t EllipticalFill = 155;
                constexpr uint32_t ConicalFill = 156;
                constexpr uint32_t FlatTransparentFill = 166;
                constexpr uint32_t LinearTransparentFill = 167;
                constexpr uint32_t CircularTransparentFill = 168;
                constexpr uint32_t ConicalTransparentFill = 170;
                constexpr uint32_t LineTransparency = 173;
                constexpr uint32_t ArrowHead = 185;      // the arrow at the path's start (AttrStartArrow)
                constexpr uint32_t ArrowTail = 186;      // the one at its end (AttrEndArrow)
                constexpr uint32_t UserValue = 189;
                constexpr uint32_t StartCap = 174;
                constexpr uint32_t EndCap = 175;
                constexpr uint32_t JoinStyle = 176;
                constexpr uint32_t MitreLimit = 177;
                constexpr uint32_t DashStyle = 183;
                constexpr uint32_t DefineDash = 184;
                constexpr uint32_t DefineDashScaled = 188;
                constexpr uint32_t FlatFillNone = 190;
                constexpr uint32_t LineColourNone = 193;
                constexpr uint32_t EllipseSimple = 1000;
                constexpr uint32_t RectangleSimple = 1100;
                constexpr uint32_t RectangleSimpleRounded = 1104;
                constexpr uint32_t FontDefTrueType = 2000;
                constexpr uint32_t TextStorySimple = 2100;
                constexpr uint32_t TextStoryComplex = 2101;
                constexpr uint32_t TextLine = 2200;
                constexpr uint32_t TextString = 2201;
                constexpr uint32_t TextEOL = 2203;
                constexpr uint32_t TextLineInfo = 2206;          // INT32 width, ascent, baseline step
                constexpr uint32_t TextLineSpaceRatio = 2900;    // FIXED16 baseline step / font size
                constexpr uint32_t TextJustificationLeft = 2902;
                constexpr uint32_t TextJustificationCentre = 2903;
                constexpr uint32_t TextJustificationRight = 2904;
                constexpr uint32_t TextFontSize = 2906;
                constexpr uint32_t TextFontTypeface = 2907;
                constexpr uint32_t TextBoldOn = 2908;
                constexpr uint32_t TextBoldOff = 2909;
                constexpr uint32_t TextItalicOn = 2910;
                constexpr uint32_t TextItalicOff = 2911;
                constexpr uint32_t TextUnderlineOn = 2912;
                constexpr uint32_t TextUnderlineOff = 2913;
                constexpr uint32_t ShadowController = 4050;
                // Phase 5 controllers, as Xara's source writes them.
                constexpr uint32_t Blend = 105;                  // UINT16 steps, BYTE flags
                constexpr uint32_t Blender = 106;                // INT32 path index start, end
                constexpr uint32_t MouldEnvelope = 107;          // INT32 threshold
                constexpr uint32_t MouldPerspective = 108;
                constexpr uint32_t MouldGroup = 109;             // empty
                constexpr uint32_t MouldPath = 110;              // a path record's layout
                constexpr uint32_t MouldBounds = 4012;           // COORD lo, COORD hi
                constexpr uint32_t Bevel = 4052;                 // 6 x INT32
                constexpr uint32_t BevelInk = 4057;              // empty
                constexpr uint32_t ContourController = 4066;     // INT32 steps, INT32 width, BYTE type, 4 x DOUBLE
                constexpr uint32_t Contour = 4067;               // empty
                constexpr uint32_t BlendProfiles = 4072;         // 6 x DOUBLE
                constexpr uint32_t BlenderAdditional = 4073;     // 4 x INT32, BYTE
                constexpr uint32_t ClipViewController = 4084;    // empty
                constexpr uint32_t ClipView = 4085;              // empty
                constexpr uint32_t LinearFillMultistage = 4075;
                constexpr uint32_t CircularFillMultistage = 4076;
                constexpr uint32_t ConicalFillMultistage = 4078;
                constexpr uint32_t Feather = 4086;
            }

            // Xara's stock arrowheads, as its source numbers them
            // (Kernel/cxfarrow.h: REF_ARROW_NULL -1, STRAIGHT -2, ANGLED -3,
            // ROUNDED -4, SPOT -5, DIAMOND -6, FEATHER -7, FEATHER2 -8,
            // HOLLOWDIAMOND -9). A positive reference would name a
            // TAG_DEFINEARROW, which Xara defines but never writes or reads;
            // it is read as the straight arrow and reported.
            int32_t NativeArrowRef(ArrowheadKind k) {
                switch (k) {
                    case ArrowheadKind::StraightArrow: return -2;
                    case ArrowheadKind::AngledArrow: return -3;
                    case ArrowheadKind::RoundedArrow: return -4;
                    case ArrowheadKind::Spot: return -5;
                    case ArrowheadKind::SolidDiamond: return -6;
                    case ArrowheadKind::Feather: return -7;
                    case ArrowheadKind::Feather2: return -8;
                    case ArrowheadKind::HollowDiamond: return -9;
                    default: return 0;
                }
            }
            ArrowheadKind KindFromArrowRef(int32_t ref) {
                switch (ref) {
                    case -2: return ArrowheadKind::StraightArrow;
                    case -3: return ArrowheadKind::AngledArrow;
                    case -4: return ArrowheadKind::RoundedArrow;
                    case -5: return ArrowheadKind::Spot;
                    case -6: return ArrowheadKind::SolidDiamond;
                    case -7: return ArrowheadKind::Feather;
                    case -8: return ArrowheadKind::Feather2;
                    case -9: return ArrowheadKind::HollowDiamond;
                    case -1: case 0: return ArrowheadKind::NoArrowhead;
                    default: return ArrowheadKind::StraightArrow;   // a TAG_DEFINEARROW reference
                }
            }
            // The record's FIXED16 scale is Xara's arrow size (default 3);
            // the model's Scale 1 is that default.
            constexpr float kXaraDefaultArrowSize = 3.0f;

            // The user values this converter writes on objects: what it baked
            // into shapes, so the reader can rebuild the stroke.
            constexpr const char* kLineGalleryKey = "UltraCanvas.LineGallery";

            std::map<std::string, std::string> ParseMarker(const std::string& value) {
                std::map<std::string, std::string> out;
                size_t pos = 0;
                while (pos <= value.size()) {
                    size_t semi = value.find(';', pos);
                    if (semi == std::string::npos) semi = value.size();
                    const std::string item = value.substr(pos, semi - pos);
                    const size_t eq = item.find('=');
                    if (eq != std::string::npos) out[item.substr(0, eq)] = item.substr(eq + 1);
                    pos = semi + 1;
                }
                return out;
            }
            double MarkerNumber(const std::map<std::string, std::string>& m, const char* key, double fallback) {
                auto it = m.find(key);
                if (it == m.end() || it->second.empty()) return fallback;
                return XarFloat(it->second);
            }

        }   // anonymous namespace

// ===== IMPLEMENTATION: IMPORT =====
//
// Reading is the XAR plugin's job: XARDocument is the spec-verified parser
// (compressed and uncompressed files, every fill and transparency record,
// shadow, feather, text stories). The translator below walks its node tree
// into the vector model, so the converter and the viewer read one grammar.

#ifdef ULTRACANVAS_HAS_XAR_PLUGIN
        namespace {
            class XarTranslator {
            public:
                XarTranslator(UltraCanvas::XARDocument& document,
                              std::function<void(const std::string&)> warnFn)
                        : xd(document), warn(std::move(warnFn)) {}

                // The first page: a reader that keeps one page.
                std::shared_ptr<VectorDocument> Run() {
                    std::vector<UltraCanvas::XARNodePtr> spreads;
                    Collect(xd.GetRoot(), UltraCanvas::XARNodeType::Spread, spreads);
                    if (spreads.size() > 1)
                        warn("XAR import: the drawing has " + std::to_string(spreads.size()) +
                             " pages; only the first is imported");
                    auto doc = RunPage(spreads, 0);
                    ReportSkipped();
                    return doc;
                }

                // Every spread, a page each on its own page format.
                std::vector<std::shared_ptr<VectorDocument>> RunPages() {
                    std::vector<UltraCanvas::XARNodePtr> spreads;
                    Collect(xd.GetRoot(), UltraCanvas::XARNodeType::Spread, spreads);
                    std::vector<std::shared_ptr<VectorDocument>> pages;
                    const size_t count = std::max<size_t>(1, spreads.size());
                    for (size_t i = 0; i < count; ++i) pages.push_back(RunPage(spreads, i));
                    ReportSkipped();
                    return pages;
                }

            private:
                std::shared_ptr<VectorDocument> RunPage(const std::vector<UltraCanvas::XARNodePtr>& spreads, size_t index) {
                    auto doc = std::make_shared<VectorDocument>();
                    // The plugin's "pixels" are 72 dpi points.
                    const int page = static_cast<int>(index);
                    pageW = xd.GetPageWidth(page);
                    pageH = xd.GetPageHeight(page);
                    if (pageW <= 0) pageW = 595;
                    if (pageH <= 0) pageH = 842;
                    doc->Size = Size2Dd{pageW, pageH};
                    doc->ViewBox = Rect2Dd{0, 0, pageW, pageH};
                    if (!xd.GetProducer().empty()) doc->Metadata["producer"] = xd.GetProducer();

                    UltraCanvas::XARNodePtr scope = spreads.empty() ? xd.GetRoot()
                                                  : index < spreads.size() ? spreads[index] : nullptr;
                    if (!scope) return doc;

                    std::shared_ptr<VectorLayer> loose;   // objects outside any layer
                    for (const auto& child : scope->children) {
                        if (!child) continue;
                        if (child->type == UltraCanvas::XARNodeType::Layer) {
                            ImportLayer(std::static_pointer_cast<UltraCanvas::XARLayerNode>(child), *doc);
                        } else if (child->type == UltraCanvas::XARNodeType::Page ||
                                   child->type == UltraCanvas::XARNodeType::Unknown) {
                            continue;
                        } else {
                            if (!loose) loose = doc->AddLayer("Layer 1");
                            Translate(child, *loose);
                        }
                    }
                    if (spreads.empty() && doc->Layers.empty()) {
                        // No spread at all: take every layer anywhere.
                        std::vector<UltraCanvas::XARNodePtr> layers;
                        Collect(xd.GetRoot(), UltraCanvas::XARNodeType::Layer, layers);
                        for (const auto& l : layers)
                            ImportLayer(std::static_pointer_cast<UltraCanvas::XARLayerNode>(l), *doc);
                    }
                    return doc;
                }

                UltraCanvas::XARDocument& xd;
                std::function<void(const std::string&)> warn;
                double pageW = 595, pageH = 842;
                std::map<std::string, int> skipped;
                int guideLayers = 0;

                // ----- coordinates: millipoints Y-up to points Y-down -----
                Point2Dd Pt(const Point2Di& mp) const {
                    return Point2Dd(mp.x / 1000.0, pageH - mp.y / 1000.0);
                }
                Point2Dd PtD(double xMp, double yMp) const {
                    return Point2Dd(xMp / 1000.0, pageH - yMp / 1000.0);
                }
                static double Len(int32_t mp) { return mp / 1000.0; }
                static Point2Dd Through(const UltraCanvas::XARMatrix& m, double x, double y) {
                    return Point2Dd(m.a * x + m.c * y + m.e, m.b * x + m.d * y + m.f);
                }

                static void Collect(const UltraCanvas::XARNodePtr& node, UltraCanvas::XARNodeType type,
                                    std::vector<UltraCanvas::XARNodePtr>& out) {
                    if (!node) return;
                    if (node->type == type) out.push_back(node);
                    for (const auto& c : node->children) Collect(c, type, out);
                }

                void Skip(const std::string& what) { ++skipped[what]; }
                void ReportSkipped() {
                    if (guideLayers > 0)
                        warn("XAR import: " + std::to_string(guideLayers) + " guide layer(s) not imported");
                    if (skipped.empty()) return;
                    std::ostringstream msg;
                    msg << "XAR import: not representable, approximated or dropped:";
                    for (const auto& [what, n] : skipped) msg << " " << what << " (x" << n << ")";
                    warn(msg.str());
                }

                // ----- tree -----
                void ImportLayer(const std::shared_ptr<UltraCanvas::XARLayerNode>& ln, VectorDocument& doc) {
                    if (ln->isGuide) { ++guideLayers; return; }
                    auto layer = doc.AddLayer(ln->name.empty() ? "Layer " + std::to_string(doc.Layers.size() + 1) : ln->name);
                    layer->Visible = ln->visible;
                    layer->Locked = ln->locked;
                    layer->Plottable = ln->printable;
                    for (const auto& c : ln->children) Translate(c, *layer);
                }

                void TranslateChildren(const UltraCanvas::XARNodePtr& n, VectorGroup& into) {
                    for (const auto& c : n->children) Translate(c, into);
                }

                // The node's children as one element: the single child
                // itself, or a group of them.
                std::shared_ptr<VectorElement> ChildrenAsElement(const UltraCanvas::XARNodePtr& n) {
                    auto g = std::make_shared<VectorGroup>();
                    TranslateChildren(n, *g);
                    if (g->Children.empty()) return nullptr;
                    if (g->Children.size() == 1) {
                        auto only = g->Children.front();
                        g->Children.clear();
                        only->Parent.reset();
                        return only;
                    }
                    return g;
                }

                void Translate(const UltraCanvas::XARNodePtr& n, VectorGroup& into) {
                    if (!n) return;
                    using UltraCanvas::XARNodeType;
                    std::shared_ptr<VectorElement> made;
                    switch (n->type) {
                        case XARNodeType::Layer:
                        case XARNodeType::Group: {
                            auto marker = n->userValues.find(kLineGalleryKey);
                            if (marker != n->userValues.end()) {
                                made = RebuildLineGallery(n, marker->second);
                                if (!made) return;
                                break;
                            }
                            auto g = std::make_shared<VectorGroup>();
                            TranslateChildren(n, *g);
                            if (n->hasTransparency) ApplyTransparency(n->transparency, g->Style);
                            made = g;
                            break;
                        }
                        case XARNodeType::Shadow: {
                            auto target = ChildrenAsElement(n);
                            if (!target) return;
                            const auto& sh = static_cast<const UltraCanvas::XARShadowNode&>(*n);
                            ShadowEffect e;
                            e.Kind = sh.shadowType == 0 ? ShadowKind::Floor
                                   : sh.shadowType == 2 ? ShadowKind::Glow : ShadowKind::Wall;
                            e.Offset = Point2Dd(Len(sh.offsetX), -Len(sh.offsetY));
                            e.Blur = static_cast<float>(Len(sh.blurRadius));
                            e.Colour = Color(sh.shadowColor.r, sh.shadowColor.g, sh.shadowColor.b, 255);
                            e.Darkness = sh.shadowColor.a / 255.0f;
                            target->Effects.Shadow = e;
                            made = target;
                            break;
                        }
                        case XARNodeType::Feather: {
                            // A feather with children of its own feathers them;
                            // as an attribute child it is picked up by the object.
                            auto target = ChildrenAsElement(n);
                            if (!target) return;
                            target->Effects.Feather = FeatherEffect{static_cast<float>(Len(
                                    static_cast<const UltraCanvas::XARFeatherNode&>(*n).featherRadius))};
                            made = target;
                            break;
                        }
                        case XARNodeType::Path:
                            made = MakePath(static_cast<const UltraCanvas::XARPathNode&>(*n));
                            break;
                        case XARNodeType::Rectangle:
                            made = MakeRect(static_cast<const UltraCanvas::XARRectangleNode&>(*n));
                            break;
                        case XARNodeType::Ellipse:
                            made = MakeEllipse(static_cast<const UltraCanvas::XAREllipseNode&>(*n));
                            break;
                        case XARNodeType::Polygon:
                            made = MakePolygon(static_cast<const UltraCanvas::XARPolygonNode&>(*n));
                            break;
                        case XARNodeType::TextStory:
                            made = MakeText(static_cast<const UltraCanvas::XARTextStoryNode&>(*n));
                            break;
                        case XARNodeType::Bitmap:
                        case XARNodeType::ContonedBitmap:
                            made = MakeImage(static_cast<const UltraCanvas::XARBitmapNode&>(*n));
                            break;
                        case XARNodeType::ClipView: made = MakeClipView(n); break;
                        case XARNodeType::Bevel: made = MakeBevelled(static_cast<const UltraCanvas::XARBevelNode&>(*n)); break;
                        case XARNodeType::Contour: made = MakeContoured(static_cast<const UltraCanvas::XARContourNode&>(*n)); break;
                        case XARNodeType::Blend: made = MakeBlend(static_cast<const UltraCanvas::XARBlendNode&>(*n)); break;
                        case XARNodeType::Mould: made = MakeMould(static_cast<const UltraCanvas::XARMouldNode&>(*n)); break;
                        case XARNodeType::Extrude: made = MakeExtrude(static_cast<const UltraCanvas::XARExtrudeNode&>(*n)); break;
                        case XARNodeType::Skipped:   // an unknown atomic record's subtree
                        case XARNodeType::ClipViewMarker:
                        case XARNodeType::ContourSteps:
                        case XARNodeType::Blender:
                        case XARNodeType::MouldPath:
                        case XARNodeType::MouldGroup:
                        case XARNodeType::BevelInk:
                            return;   // parts of the controllers above, consumed there
                        case XARNodeType::LiveEffect: Skip("live effect"); made = ChildrenAsElement(n); break;
                        case XARNodeType::Brush: Skip("brush"); made = ChildrenAsElement(n); break;
                        case XARNodeType::Text:
                        case XARNodeType::TextLine:
                        case XARNodeType::TextString:
                        case XARNodeType::TextKern:
                            return;   // parts of a story, consumed by MakeText
                        default:
                            TranslateChildren(n, into);
                            return;
                    }
                    if (!made) return;
                    ApplyFeatherChild(n, *made);
                    into.AddChild(made);
                }

                // A group this converter wrote around a baked line gallery: the
                // first child is the object, the rest the shapes Xara shows;
                // the stroke comes back from the marker and, for a brush, the
                // stamp from the first stamped copy placed back into its own
                // space.
                std::shared_ptr<VectorElement> RebuildLineGallery(const UltraCanvas::XARNodePtr& n, const std::string& marker) {
                    auto tmp = std::make_shared<VectorGroup>();
                    TranslateChildren(n, *tmp);
                    if (tmp->Children.empty()) return nullptr;
                    auto element = tmp->Children.front();
                    const auto m = ParseMarker(marker);
                    StrokeData st;
                    Color c(0, 0, 0, 255);
                    auto ci = m.find("colour");
                    if (ci != m.end() && ci->second.size() == 6) {
                        const unsigned v = static_cast<unsigned>(std::strtoul(ci->second.c_str(), nullptr, 16));
                        c = Color((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF, static_cast<uint8_t>(MarkerNumber(m, "alpha", 255)));
                    }
                    st.Fill = c;
                    st.Width = static_cast<float>(MarkerNumber(m, "width", 1.0));
                    st.Opacity = static_cast<float>(MarkerNumber(m, "opacity", 1.0));
                    st.LineCap = static_cast<StrokeLineCap>(static_cast<int>(MarkerNumber(m, "cap", 0)));
                    st.LineJoin = static_cast<StrokeLineJoin>(static_cast<int>(MarkerNumber(m, "join", 0)));
                    st.MiterLimit = static_cast<float>(MarkerNumber(m, "mitre", 4.0));
                    auto kind = [&](const char* key) {
                        const int k = static_cast<int>(MarkerNumber(m, key, 0));
                        return static_cast<ArrowheadKind>(std::max(0, std::min(ArrowheadKindCount - 1, k)));
                    };
                    st.StartArrow.Kind = kind("startArrow");
                    st.StartArrow.Scale = static_cast<float>(MarkerNumber(m, "startScale", 1.0));
                    st.EndArrow.Kind = kind("endArrow");
                    st.EndArrow.Scale = static_cast<float>(MarkerNumber(m, "endScale", 1.0));
                    auto list = [&](const char* key) {
                        std::vector<std::string> items;
                        auto it = m.find(key);
                        if (it == m.end()) return items;
                        size_t pos = 0;
                        while (pos <= it->second.size()) {
                            size_t comma = it->second.find(',', pos);
                            if (comma == std::string::npos) comma = it->second.size();
                            items.push_back(it->second.substr(pos, comma - pos));
                            pos = comma + 1;
                        }
                        return items;
                    };
                    for (const auto& d : list("dash")) if (!d.empty()) st.DashArray.push_back(XarFloat(d));
                    for (const auto& p : list("profile")) {
                        const size_t colon = p.find(':');
                        if (colon == std::string::npos) continue;
                        st.WidthProfile.push_back({static_cast<float>(XarFloat(p.substr(0, colon))),
                                                   static_cast<float>(XarFloat(p.substr(colon + 1)))});
                    }
                    if (MarkerNumber(m, "brush", 0) > 0 && tmp->Children.size() >= 2) {
                        // The stamps group is the last child; its first copy,
                        // placed back through the inverse of its placement, is
                        // the stamp in its own space.
                        auto stamps = std::dynamic_pointer_cast<VectorGroup>(tmp->Children.back());
                        std::shared_ptr<VectorGroup> copy;
                        if (stamps && !stamps->Children.empty()) copy = std::dynamic_pointer_cast<VectorGroup>(stamps->Children.front());
                        const auto mm = list("stampm");
                        if (copy && mm.size() == 6) {
                            const Matrix3x3 placement = Matrix3x3::FromValues(XarFloat(mm[0]), XarFloat(mm[1]),
                                                                              XarFloat(mm[2]), XarFloat(mm[3]),
                                                                              XarFloat(mm[4]), XarFloat(mm[5]));
                            stamps->Children.erase(stamps->Children.begin());
                            copy->Parent.reset();
                            copy->Transform = placement.Inverse();
                            BrushData b;
                            b.Stamp = copy;
                            b.Spacing = static_cast<float>(MarkerNumber(m, "spacing", 1.0));
                            b.Scale = static_cast<float>(MarkerNumber(m, "scale", 1.0));
                            b.Rotate = MarkerNumber(m, "rotate", 1) > 0;
                            st.Brush = b;
                        } else {
                            Skip("brush stroke (stamps kept as shapes)");
                            return tmp;   // keep what Xara shows
                        }
                    }
                    element->Style.Stroke = st;
                    element->Parent.reset();
                    return element;
                }

                // An object's own children are its attribute-derived nodes;
                // a feather among them is the object's.
                void ApplyFeatherChild(const UltraCanvas::XARNodePtr& n, VectorElement& e) {
                    for (const auto& c : n->children) {
                        if (c && c->type == UltraCanvas::XARNodeType::Feather && c->children.empty()) {
                            e.Effects.Feather = FeatherEffect{static_cast<float>(Len(
                                    static_cast<const UltraCanvas::XARFeatherNode&>(*c).featherRadius))};
                        }
                    }
                }

                // ----- shapes -----
                // ----- phase 5 controllers -----
                std::shared_ptr<VectorElement> ElementOf(const std::vector<UltraCanvas::XARNodePtr>& nodes) {
                    auto g = std::make_shared<VectorGroup>();
                    for (const auto& c : nodes) Translate(c, *g);
                    if (g->Children.empty()) return nullptr;
                    if (g->Children.size() == 1) {
                        auto only = g->Children.front();
                        g->Children.clear();
                        only->Parent.reset();
                        return only;
                    }
                    return g;
                }
                static std::vector<UltraCanvas::XARNodePtr> ChildrenExcept(const UltraCanvas::XARNode& n, UltraCanvas::XARNodeType skip) {
                    std::vector<UltraCanvas::XARNodePtr> out;
                    for (const auto& c : n.children) if (c && c->type != skip) out.push_back(c);
                    return out;
                }

                std::shared_ptr<VectorElement> MakeClipView(const UltraCanvas::XARNodePtr& n) {
                    size_t marker = n->children.size();
                    for (size_t i = 0; i < n->children.size(); ++i)
                        if (n->children[i] && n->children[i]->type == UltraCanvas::XARNodeType::ClipViewMarker) { marker = i; break; }
                    const size_t keyholes = marker < n->children.size() ? marker : std::min<size_t>(1, n->children.size());
                    auto clip = std::make_shared<VectorClipView>();
                    for (size_t i = 0; i < keyholes; ++i) Translate(n->children[i], *clip);
                    clip->Keyholes = static_cast<int>(clip->Children.size());
                    for (size_t i = keyholes; i < n->children.size(); ++i)
                        if (n->children[i] && n->children[i]->type != UltraCanvas::XARNodeType::ClipViewMarker) Translate(n->children[i], *clip);
                    if (clip->Keyholes == 0) return ChildrenAsElement(n);
                    if (n->hasTransparency) ApplyTransparency(n->transparency, clip->Style);
                    return clip;
                }

                static ColourBlendKind BlendKindFrom(uint8_t v) {
                    switch (v) {
                        case 1: return ColourBlendKind::Rainbow;
                        case 2: return ColourBlendKind::AltRainbow;
                        case 3: return ColourBlendKind::Constant;
                        default: return ColourBlendKind::Fade;
                    }
                }

                std::shared_ptr<VectorElement> MakeContoured(const UltraCanvas::XARContourNode& c) {
                    auto target = ElementOf(ChildrenExcept(c, UltraCanvas::XARNodeType::ContourSteps));
                    if (!target) return nullptr;
                    ContourEffect e;
                    e.Steps = std::max(1, c.steps);
                    e.Width = static_cast<float>(-Len(c.width));   // Xara: negative is outer
                    e.Blend = BlendKindFrom(c.colourBlend);
                    e.InsetPath = c.insetPath;
                    e.ObjectBias = c.objectBias; e.ObjectGain = c.objectGain;
                    e.AttributeBias = c.attributeBias; e.AttributeGain = c.attributeGain;
                    for (const auto& ch : c.children)
                        if (ch && ch->type == UltraCanvas::XARNodeType::ContourSteps && ch->hasFill) {
                            e.Colour = ch->fill.startColor;
                            e.Colour.a = 255;
                        }
                    target->Effects.Contour = e;
                    return target;
                }

                std::shared_ptr<VectorElement> MakeBlend(const UltraCanvas::XARBlendNode& b) {
                    auto blend = std::make_shared<VectorBlend>();
                    for (const auto& ch : ChildrenExcept(b, UltraCanvas::XARNodeType::Blender)) Translate(ch, *blend);
                    if (blend->Children.empty()) return nullptr;
                    blend->Steps = std::max(0, b.numSteps);
                    blend->ColourEffect = BlendKindFrom(b.colourEffect);
                    blend->OneToOne = b.oneToOne;
                    blend->Antialiased = b.antialiased;
                    blend->Tangential = b.tangential;
                    blend->ObjectBias = b.profiles[0]; blend->ObjectGain = b.profiles[1];
                    blend->AttributeBias = b.profiles[2]; blend->AttributeGain = b.profiles[3];
                    if (b.hasTransparency) ApplyTransparency(b.transparency, blend->Style);
                    return blend;
                }

                std::shared_ptr<VectorElement> MakeMould(const UltraCanvas::XARMouldNode& m) {
                    auto mould = std::make_shared<VectorMould>();
                    mould->Kind = m.isPerspective ? MouldKind::Perspective : MouldKind::Envelope;
                    mould->Threshold = m.threshold;
                    bool haveShape = false;
                    for (const auto& ch : m.children) {
                        if (!ch) continue;
                        if (ch->type == UltraCanvas::XARNodeType::MouldPath) {
                            if (auto p = MakePath(static_cast<const UltraCanvas::XARPathNode&>(*ch))) {
                                mould->Shape = VectorMould::ShapeStartingAt(p->Path, 1);   // Xara starts at the source's bottom-left
                                haveShape = true;
                            }
                        } else if (ch->type == UltraCanvas::XARNodeType::MouldGroup) {
                            const auto& g = static_cast<const UltraCanvas::XARMouldGroupNode&>(*ch);
                            if (g.hasBounds) {
                                const Point2Dd lo = Pt(g.boundsLo), hi = Pt(g.boundsHi);   // lo is the bottom-left, Y down
                                mould->SourceBounds = Rect2Dd(lo.x, hi.y, hi.x - lo.x, lo.y - hi.y);
                            }
                            for (const auto& src : g.children) Translate(src, *mould);
                        }
                        // The moulded results are regenerated from the sources.
                    }
                    if (!haveShape || mould->Children.empty()) {
                        Skip("mould without a shape or sources (results kept as shapes)");
                        auto g = std::make_shared<VectorGroup>();
                        for (const auto& ch : m.children)
                            if (ch && ch->type != UltraCanvas::XARNodeType::MouldPath && ch->type != UltraCanvas::XARNodeType::MouldGroup)
                                Translate(ch, *g);
                        return g->Children.empty() ? nullptr : g;
                    }
                    if (m.hasTransparency) ApplyTransparency(m.transparency, mould->Style);
                    return mould;
                }

                // Designer's 3D extrude: the plugin has turned it into a 2D
                // affine map (orthographic view) and lit the source's colours,
                // so the source becomes a group carrying the map. The map is
                // millipoints Y-up; the group's Transform works in points
                // Y-down, so it is conjugated by Pt's flip. The extrusion's
                // side walls are not drawn (see XARExtrudeNode).
                std::shared_ptr<VectorElement> MakeExtrude(const UltraCanvas::XARExtrudeNode& x) {
                    auto g = std::make_shared<VectorGroup>();
                    for (const auto& c : x.children) Translate(c, *g);
                    if (g->Children.empty()) return nullptr;
                    if (!x.resolved) {
                        Skip("3D extrude (drawn flat)");
                        return g;
                    }
                    const UltraCanvas::XARMatrix& m = x.projection;
                    Matrix3x3 t = Matrix3x3::Identity();
                    t.m[0][0] = m.a;  t.m[0][1] = -m.c; t.m[0][2] = m.c * pageH + m.e / 1000.0;
                    t.m[1][0] = -m.b; t.m[1][1] = m.d;  t.m[1][2] = pageH * (1.0 - m.d) - m.f / 1000.0;
                    g->Transform = t;
                    if (x.depth > 0) Skip("3D extrude depth (the face is drawn, not the sides)");
                    if (x.hasTransparency) ApplyTransparency(x.transparency, g->Style);
                    return g;
                }

                std::shared_ptr<VectorElement> MakeBevelled(const UltraCanvas::XARBevelNode& b) {
                    auto target = ElementOf(ChildrenExcept(b, UltraCanvas::XARNodeType::BevelInk));
                    if (!target) return nullptr;
                    BevelEffect e;
                    e.Kind = static_cast<BevelKind>(std::max(0, std::min(BevelKindCount - 1, b.bevelType)));
                    e.Indent = static_cast<float>(Len(b.indent));
                    e.LightAngle = static_cast<float>(b.lightAngle);
                    e.Contrast = std::max(0.0f, std::min(1.0f, b.contrast / 100.0f));
                    e.Outer = b.outer;
                    e.Tilt = static_cast<float>(b.tilt);
                    target->Effects.Bevel = e;
                    return target;
                }

                std::shared_ptr<VectorPath> MakePath(const UltraCanvas::XARPathNode& n) {
                    auto path = std::make_shared<VectorPath>();
                    auto map = [&](const Point2Di& mp) {
                        if (n.hasTransform) {
                            const Point2Dd t = Through(n.transform, mp.x, mp.y);
                            return PtD(t.x, t.y);
                        }
                        return Pt(mp);
                    };
                    for (const auto& cmd : n.commands) {
                        switch (cmd.verb) {
                            case UltraCanvas::XARPathVerb::MoveTo:
                                if (!cmd.points.empty()) { const Point2Dd p = map(cmd.points[0]); path->MoveTo(static_cast<float>(p.x), static_cast<float>(p.y)); }
                                break;
                            case UltraCanvas::XARPathVerb::LineTo:
                                if (!cmd.points.empty()) { const Point2Dd p = map(cmd.points[0]); path->LineTo(static_cast<float>(p.x), static_cast<float>(p.y)); }
                                break;
                            case UltraCanvas::XARPathVerb::BezierTo:
                                if (cmd.points.size() >= 3) {
                                    const Point2Dd a = map(cmd.points[0]), b = map(cmd.points[1]), c = map(cmd.points[2]);
                                    path->CurveTo(static_cast<float>(a.x), static_cast<float>(a.y),
                                                  static_cast<float>(b.x), static_cast<float>(b.y),
                                                  static_cast<float>(c.x), static_cast<float>(c.y));
                                }
                                break;
                            case UltraCanvas::XARPathVerb::ClosePath:
                                path->ClosePath();
                                break;
                        }
                    }
                    if (path->Path.commands.empty()) return nullptr;
                    ApplyAttributes(n, path->Style, n.isFilled, n.isStroked);
                    return path;
                }

                static bool Aligned(const Point2Di& major, const Point2Di& minor) {
                    return major.y == 0 && minor.x == 0;
                }

                // Unit-square / unit-circle geometry placed by two axis vectors
                // from a centre (millipoints), optionally through a matrix.
                std::shared_ptr<VectorPath> PlacedPath(const std::vector<PathOps::FlatSeg>& unit,
                                                       const Point2Di& centre, const Point2Di& major,
                                                       const Point2Di& minor, const UltraCanvas::XARMatrix* extra) {
                    auto path = std::make_shared<VectorPath>();
                    std::vector<PathOps::FlatSeg> segs = unit;
                    for (auto& seg : segs)
                        for (auto& p : seg.p) {
                            double x = centre.x + major.x * p.x + minor.x * p.y;
                            double y = centre.y + major.y * p.x + minor.y * p.y;
                            if (extra) { const Point2Dd t = Through(*extra, x, y); x = t.x; y = t.y; }
                            p = PtD(x, y);
                        }
                    path->Path = PathOps::SegsToPathData(segs);
                    return path;
                }

                std::shared_ptr<VectorElement> MakeRect(const UltraCanvas::XARRectangleNode& n) {
                    const bool identity = n.transform.IsIdentity();
                    if (n.isSimple && Aligned(n.majorAxis, n.minorAxis)) {
                        auto r = std::make_shared<VectorRect>();
                        const double hw = std::fabs(Len(n.majorAxis.x)), hh = std::fabs(Len(n.minorAxis.y));
                        const Point2Dd c = Pt(n.centre);
                        r->Bounds = Rect2Dd(c.x - hw, c.y - hh, 2 * hw, 2 * hh);
                        if (n.isRounded && n.cornerRadius > 0) r->RadiusX = r->RadiusY = static_cast<float>(Len(n.cornerRadius));
                        ApplyAttributes(n, r->Style, true, true);
                        return r;
                    }
                    // Anything else becomes a path: the unit square through the
                    // axes (simple) or the half sizes and matrix (complex).
                    const double rx = n.isRounded ? Len(n.cornerRadius) : 0.0;
                    std::vector<PathOps::FlatSeg> unit;
                    if (rx > 0) {
                        const double hw = std::fabs(n.isSimple ? std::hypot(n.majorAxis.x, n.majorAxis.y) : n.halfWidth) / 1000.0;
                        const double hh = std::fabs(n.isSimple ? std::hypot(n.minorAxis.x, n.minorAxis.y) : n.halfHeight) / 1000.0;
                        // Rounded corners in the unit square: the radius as a fraction of the half sizes.
                        unit = PathOps::RoundedRectSegs(Rect2Dd(-1, -1, 2, 2), hw > 0 ? rx / hw : 0, hh > 0 ? rx / hh : 0);
                    } else {
                        unit = PathOps::RectSegs(Rect2Dd(-1, -1, 2, 2));
                    }
                    auto path = PlacedPath(unit, n.centre, n.majorAxis, n.minorAxis, identity ? nullptr : &n.transform);
                    ApplyAttributes(n, path->Style, true, true);
                    return path;
                }

                std::shared_ptr<VectorElement> MakeEllipse(const UltraCanvas::XAREllipseNode& n) {
                    if (n.isSimple && Aligned(n.majorAxis, n.minorAxis)) {
                        const double rx = std::fabs(Len(n.majorAxis.x)), ry = std::fabs(Len(n.minorAxis.y));
                        const Point2Dd c = Pt(n.centre);
                        if (std::fabs(rx - ry) < 1e-6) {
                            auto circle = std::make_shared<VectorCircle>();
                            circle->Center = c;
                            circle->Radius = static_cast<float>(rx);
                            ApplyAttributes(n, circle->Style, true, true);
                            return circle;
                        }
                        auto e = std::make_shared<VectorEllipse>();
                        e->Center = c;
                        e->RadiusX = static_cast<float>(rx);
                        e->RadiusY = static_cast<float>(ry);
                        ApplyAttributes(n, e->Style, true, true);
                        return e;
                    }
                    auto path = PlacedPath(PathOps::EllipseSegs(Point2Dd(0, 0), 1, 1), n.centre, n.majorAxis, n.minorAxis,
                                           n.transform.IsIdentity() ? nullptr : &n.transform);
                    ApplyAttributes(n, path->Style, true, true);
                    return path;
                }

                std::shared_ptr<VectorElement> MakePolygon(const UltraCanvas::XARPolygonNode& n) {
                    if (n.HasRoundedCorners()) {
                        // Rounded corners: the outline the plugin builds
                        // (millipoints through the node transform, Y up).
                        UltraCanvas::XARPathNode outline;
                        outline.commands = n.GenerateOutline();
                        auto path = MakePath(outline);
                        if (!path) return nullptr;
                        ApplyAttributes(n, path->Style, true, true);
                        return path;
                    }
                    // GeneratePolygonPoints applies the node transform and gives
                    // Y-up points; flip against the page.
                    auto pts = n.GeneratePolygonPoints(1.0f);
                    if (pts.size() < 3) return nullptr;
                    auto poly = std::make_shared<VectorPolygon>();
                    for (const auto& p : pts) poly->Points.emplace_back(p.x, pageH - p.y);
                    ApplyAttributes(n, poly->Style, true, true);
                    return poly;
                }

                // A text's width (pt) without a font engine, from Helvetica's
                // advances (Arial's are the same): enough to end a list number
                // on its right tab - "1." in 10pt Arial is 8.34pt, as in Xara's
                // PDF - and to find the stop after it.
                static double EstimateTextWidth(const std::string& s, double size, bool bold) {
                    double em = 0;
                    for (size_t i = 0; i < s.size(); ++i) {
                        const unsigned char c = static_cast<unsigned char>(s[i]);
                        if ((c & 0xC0) == 0x80) continue;          // inside a UTF-8 sequence
                        double w;
                        if (c >= '0' && c <= '9') w = 0.556;
                        else if (c >= 0x80) w = 0.6;                 // a bullet, a dingbat, a letter beyond ASCII
                        else switch (c) {
                            case ' ': case '.': case ',': case ':': case ';': case '!': case '/': case 'f': case 't': case 'I': w = 0.278; break;
                            case 'i': case 'j': case 'l': case '\'': w = 0.222; break;
                            case '(': case ')': case '-': case 'r': w = 0.333; break;
                            case 'm': case 'M': w = 0.833; break;
                            case 'w': case 'C': case 'D': case 'H': case 'N': case 'R': case 'U': w = 0.722; break;
                            case 'W': w = 0.944; break;
                            case 'G': case 'O': case 'Q': w = 0.778; break;
                            case 'F': case 'T': case 'Z': w = 0.611; break;
                            case 'c': case 'k': case 's': case 'v': case 'x': case 'y': case 'z': w = 0.5; break;
                            default: w = (c >= 'A' && c <= 'Z') ? 0.667 : 0.556; break;
                        }
                        em += w;
                    }
                    return em * size * (bold ? 1.05 : 1.0);
                }

                std::shared_ptr<VectorElement> MakeText(const UltraCanvas::XARTextStoryNode& n) {
                    using UltraCanvas::XARNodeType;
                    auto text = std::make_shared<VectorText>();
                    Point2Dd origin = Pt(n.position);
                    if (n.hasTransform) {
                        const UltraCanvas::XARMatrix& m = n.transform;
                        const Point2Dd t = Through(m, n.position.x, n.position.y);
                        if (std::fabs(m.b) > 1e-9 || std::fabs(m.c) > 1e-9 ||
                            std::fabs(m.a - 1) > 1e-9 || std::fabs(m.d - 1) > 1e-9) {
                            // Turned, scaled or skewed: laid out from (0, 0) in
                            // the story's own frame (pt, Y down), which the
                            // matrix - flipped into the page's Y-down space -
                            // carries onto the page.
                            text->Transform = Matrix3x3::FromValues(m.a, -m.c, -m.b, m.d, t.x / 1000.0, pageH - t.y / 1000.0);
                            origin = Point2Dd(0, 0);
                        } else {
                            origin = PtD(t.x, t.y);
                        }
                    }
                    text->Position = origin;
                    const UltraCanvas::XARTextStringNode* firstString = nullptr;
                    int lineIndex = 0;
                    for (const auto& lc : n.children) {
                        if (!lc || lc->type != XARNodeType::TextLine) continue;
                        const auto& line = static_cast<const UltraCanvas::XARTextLineNode&>(*lc);
                        // The line's spans in order, with the tabs before
                        // each (an empty span hands its tabs on).
                        std::vector<std::pair<const UltraCanvas::XARTextStringNode*, int>> strs;
                        int carriedTabs = 0;
                        for (const auto& sc : line.children) {
                            if (!sc || sc->type != XARNodeType::TextString) continue;
                            const auto& str = static_cast<const UltraCanvas::XARTextStringNode&>(*sc);
                            carriedTabs += str.tabsBefore;
                            if (str.text.empty()) continue;
                            strs.emplace_back(&str, carriedTabs);
                            carriedTabs = 0;
                        }
                        // A list item (and the lines its text wraps onto),
                        // and any line with tabs, is laid out as the XAR
                        // plugin's renderer lays it out (XARLayoutTabbedLine):
                        // on the paragraph's tab ruler - Xara writes a
                        // number between tabs ("%t%1.%t"), so it ends on a
                        // right tab and the text starts on the next stop;
                        // without the tabs the text was glued to its number
                        // ("1.short") and tabbed columns ran together. The
                        // widths are estimated here; a span the layout moves
                        // the caret for starts a positioned chunk, the rest
                        // follow by their real width. Left-aligned lines
                        // only: a centred or right-aligned text anchors every
                        // positioned span.
                        std::vector<double> tabX(strs.size(), -1.0);
                        bool hasTabs = false;
                        for (const auto& st : strs) hasTabs = hasTabs || st.second > 0;
                        if (!strs.empty() && (line.isListItem || line.hangingIndent || hasTabs) &&
                            (strs.front().first->textAttr.justification == UltraCanvas::XARTextAttribute::Justification::Left ||
                             strs.front().first->textAttr.justification == UltraCanvas::XARTextAttribute::Justification::Full)) {
                            std::vector<UltraCanvas::XARLineSpan> spans;
                            for (const auto& [str, tabs] : strs)
                                spans.push_back({tabs, EstimateTextWidth(str->text, Len(str->textAttr.fontSize), str->textAttr.bold),
                                                 str->fromCharRecord, false});
                            using UltraCanvas::XARLineRole;
                            const XARLineRole role = line.isListItem ? XARLineRole::ListItem
                                                   : line.hangingIndent ? XARLineRole::ListContinuation : XARLineRole::Plain;
                            const std::vector<double> starts =
                                    UltraCanvas::XARLayoutTabbedLine(spans, role, strs.front().first->textAttr, 1.0 / 1000.0);
                            for (size_t i = 0; i < strs.size(); ++i) {
                                if (i == 0 || std::fabs(starts[i] - (starts[i - 1] + spans[i - 1].width)) > 1e-6) tabX[i] = starts[i];
                            }
                        }
                        bool firstInLine = true;
                        for (size_t si = 0; si < strs.size(); ++si) {
                            const auto& str = *strs[si].first;
                            if (!firstString) firstString = &str;
                            TextSpanData span;
                            span.Text = str.text;
                            span.Style.FontFamily = str.textAttr.fontName;
                            span.Style.FontSize = static_cast<float>(Len(str.textAttr.fontSize));
                            if (span.Style.FontSize <= 0) span.Style.FontSize = 12.0f;
                            span.Style.Weight = str.textAttr.bold ? FontWeight::Bold : FontWeight::Normal;
                            span.Style.Slant = str.textAttr.italic ? FontSlant::Italic : FontSlant::Normal;
                            span.Style.Underline = str.textAttr.underline;
                            if (firstInLine || tabX[si] >= 0) {
                                double y;
                                if (line.hasYOffset) y = origin.y - line.yOffsetMP / 1000.0;
                                else y = origin.y + lineIndex * span.Style.FontSize * 1.15;
                                span.Position = Point2Dd(origin.x + Len(line.leftIndentMP) + std::max(0.0, tabX[si]), y);
                                firstInLine = false;
                            }
                            text->Spans.push_back(span);
                        }
                        ++lineIndex;
                    }
                    if (text->Spans.empty()) return nullptr;
                    if (firstString) {
                        text->BaseStyle = text->Spans.front().Style;
                        // The story's line spacing (TAG_TEXT_LINESPACE_RATIO,
                        // 1.2 when the file sets none): the step between
                        // baselines over the font size, as LineHeight is.
                        if (firstString->textAttr.lineSpaceRatio > 0.0f)
                            text->BaseStyle.LineHeight = firstString->textAttr.lineSpaceRatio;
                        switch (firstString->textAttr.justification) {
                            case UltraCanvas::XARTextAttribute::Justification::Centre: text->BaseStyle.Anchor = TextAnchor::Middle; break;
                            case UltraCanvas::XARTextAttribute::Justification::Right: text->BaseStyle.Anchor = TextAnchor::End; break;
                            default: text->BaseStyle.Anchor = TextAnchor::Start; break;
                        }
                        text->Style.Fill = firstString->hasFill ? firstString->fill.startColor : Color(0, 0, 0, 255);
                    }
                    if (n.hasTransparency) ApplyTransparency(n.transparency, text->Style);
                    return text;
                }

                std::shared_ptr<VectorElement> MakeImage(const UltraCanvas::XARBitmapNode& n) {
                    auto img = std::make_shared<VectorImage>();
                    const Point2Dd bl = Pt(n.bottomLeft), br = Pt(n.bottomRight), tl = Pt(n.topLeft);
                    const double w = std::hypot(br.x - bl.x, br.y - bl.y);
                    const double h = std::hypot(tl.x - bl.x, tl.y - bl.y);
                    if (std::fabs(br.y - bl.y) > 1e-6 || std::fabs(tl.x - bl.x) > 1e-6) {
                        // Turned, skewed or mirrored: the picture upright in
                        // its own space and the parallelogram as its Transform.
                        img->Bounds = Rect2Dd(0, 0, w, h);
                        if (w > 1e-9 && h > 1e-9) {
                            img->Transform = Matrix3x3::FromValues((br.x - bl.x) / w, (bl.x - tl.x) / h,
                                                                   (br.y - bl.y) / w, (bl.y - tl.y) / h, tl.x, tl.y);
                        }
                    } else {
                        img->Bounds = Rect2Dd(std::min(bl.x, tl.x), std::min(bl.y, tl.y), w, h);
                    }
                    if (auto* def = xd.GetBitmap(n.bitmapRef)) {
                        // A contone bitmap is tinted between its two colours,
                        // and a PNG's transparency is stored the wrong way
                        // round for every other reader: either way the
                        // picture is handed on as a plain PNG.
                        UltraCanvas::XARFillAttribute f;
                        f.type = n.isContoned ? UltraCanvas::XARFillType::ContoneBitmap : UltraCanvas::XARFillType::Bitmap;
                        f.bitmapDef = def;
                        if (n.isContoned) {
                            f.startColor = xd.ResolveColorRef(n.startColourRef);
                            f.endColor = xd.ResolveColorRef(n.endColourRef);
                        }
                        const bool isJpeg = def->format == UltraCanvas::XARBitmapDefinition::Format::JPEG ||
                                            def->format == UltraCanvas::XARBitmapDefinition::Format::JPEG8BPP;
                        std::vector<uint8_t> png;
                        if ((n.isContoned || !isJpeg) && UltraCanvas::XARBitmapToPng(f, png)) {
                            img->EmbeddedData = std::move(png);
                            img->MimeType = "image/png";
                        } else {
                            img->EmbeddedData = def->data;
                            switch (def->format) {
                                case UltraCanvas::XARBitmapDefinition::Format::JPEG:
                                case UltraCanvas::XARBitmapDefinition::Format::JPEG8BPP: img->MimeType = "image/jpeg"; break;
                                case UltraCanvas::XARBitmapDefinition::Format::BMP: img->MimeType = "image/bmp"; break;
                                case UltraCanvas::XARBitmapDefinition::Format::GIF: img->MimeType = "image/gif"; break;
                                default: img->MimeType = "image/png"; break;
                            }
                            if (n.isContoned) Skip("contone bitmap tint");
                        }
                        // The renderer draws an image from its Source; an
                        // inline one carries the bytes as a data: URI.
                        if (!img->EmbeddedData.empty())
                            img->Source = "data:" + img->MimeType + ";base64," + Base64Encode(img->EmbeddedData, false);
                    }
                    if (n.hasTransparency) ApplyTransparency(n.transparency, img->Style);
                    return img;
                }

                // ----- attributes -----
                void ApplyAttributes(const UltraCanvas::XARNode& n, VectorStyle& st, bool allowFill, bool allowStroke) {
                    if (allowFill && n.hasFill) st.Fill = FillFrom(n.fill);
                    else st.Fill.reset();
                    // The winding rule in force (TAG_WINDINGRULE, or Xara's
                    // even-odd default): a letter's counters, wound like its
                    // outline, stay open only even-odd (Midget.xar).
                    st.ShapeFillRule = n.windingRule == UltraCanvas::XARWindingRule::NonZero
                                               ? VectorStorage::FillRule::NonZero
                                               : VectorStorage::FillRule::EvenOdd;
                    if (allowStroke && n.hasLine && n.line.hasColor) st.Stroke = StrokeFrom(n.line);
                    else st.Stroke.reset();
                    if (n.hasTransparency) ApplyTransparency(n.transparency, st);
                }

                std::vector<GradientStop> StopsFrom(const UltraCanvas::XARFillAttribute& f) {
                    std::vector<GradientStop> stops;
                    if (f.stops.size() >= 2) {
                        for (const auto& s : f.stops) stops.emplace_back(s.position, s.color);
                    } else {
                        stops.emplace_back(0.0, f.startColor);
                        stops.emplace_back(1.0, f.endColor);
                    }
                    return stops;
                }

                FillData FillFrom(const UltraCanvas::XARFillAttribute& f) {
                    using UltraCanvas::XARFillType;
                    switch (f.type) {
                        case XARFillType::NoneFill:
                            return std::monostate{};
                        case XARFillType::Flat:
                            return f.startColor;
                        case XARFillType::LinearGradient: {
                            LinearGradientData g;
                            g.Units = GradientUnits::UserSpaceOnUse;
                            g.Start = Pt(f.startPoint);
                            g.End = Pt(f.endPoint);
                            g.Stops = StopsFrom(f);
                            return GradientData{g};
                        }
                        case XARFillType::CircularGradient:
                        case XARFillType::EllipticalGradient: {
                            RadialGradientData g;
                            g.Units = GradientUnits::UserSpaceOnUse;
                            g.Center = g.FocalPoint = Pt(f.startPoint);
                            g.Radius = static_cast<float>(std::hypot((static_cast<double>(f.endPoint.x) - f.startPoint.x) / 1000.0,
                                                                     (static_cast<double>(f.endPoint.y) - f.startPoint.y) / 1000.0));
                            g.Stops = StopsFrom(f);
                            if (f.type == XARFillType::EllipticalGradient) Skip("elliptical fill (read as circular)");
                            return GradientData{g};
                        }
                        case XARFillType::ConicalGradient: {
                            ConicalGradientData g;
                            g.Units = GradientUnits::UserSpaceOnUse;
                            g.Center = Pt(f.startPoint);
                            const double a = std::atan2(-(static_cast<double>(f.endPoint.y) - static_cast<double>(f.startPoint.y)),
                                                        (static_cast<double>(f.endPoint.x) - static_cast<double>(f.startPoint.x)));
                            g.StartAngle = static_cast<float>(a * 180.0 / M_PI);
                            g.EndAngle = g.StartAngle + 360.0f;
                            g.Stops = StopsFrom(f);
                            return GradientData{g};
                        }
                        case XARFillType::Bitmap:
                        case XARFillType::ContoneBitmap: {
                            // The picture on the fill's parallelogram (start:
                            // bottom-left, end: bottom-right, end2: top-left),
                            // repeated when the fill repeats (TAG_FILL_REPEATING).
                            std::vector<uint8_t> png;
                            const Point2Dd bl = Pt(f.startPoint), br = Pt(f.endPoint), tl = Pt(f.endPoint2);
                            const Point2Dd tr(tl.x + (br.x - bl.x), tl.y + (br.y - bl.y));
                            if (f.bitmapDef && UltraCanvas::XARBitmapToPng(f, png)) {
                                int pw = f.bitmapDef->width, ph = f.bitmapDef->height;
                                if (pw <= 0 || ph <= 0) {
                                    if (auto image = UCImage::LoadFromMemory(png)) { pw = image->GetWidth(); ph = image->GetHeight(); }
                                }
                                if (pw > 0 && ph > 0) {
                                    // Not repeating: drawn once, nothing
                                    // beyond it.
                                    PatternData p = MakeBitmapFill("data:image/png;base64," + Base64Encode(png, false), "image/png",
                                                                   pw, ph, tl, tr, bl);
                                    if (f.repeat == UltraCanvas::XARFillRepeat::NonRepeating) p.Extend = PatternExtend::NoExtend;
                                    return p;
                                }
                            }
                            Skip("bitmap fill whose bitmap does not decode (read as flat grey)");
                            return Color(160, 160, 160, 255);
                        }
                        case XARFillType::Fractal:
                        case XARFillType::Noise: {
                            // The fill's own seed, roughness and colours on
                            // its parallelogram: the same kind of cloud as
                            // Xara's, not the same pixels.
                            const Point2Dd bl = Pt(f.startPoint), br = Pt(f.endPoint), tl = Pt(f.endPoint2);
                            const Point2Dd tr(tl.x + (br.x - bl.x), tl.y + (br.y - bl.y));
                            FractalParameters fp = FractalFrom(f.fractalSeed, f.graininess, f.gravity, f.squash,
                                                               f.resolution, std::hypot(br.x - bl.x, br.y - bl.y));
                            if (f.type == XARFillType::Noise) fp.Graininess = std::max(fp.Graininess, 6.0f);
                            fp.StartColour = f.startColor;
                            fp.EndColour = f.endColor;
                            return MakeFractalFill(fp, tl, tr, bl);
                        }
                        case XARFillType::Diamond: {
                            // Contours like the fill's parallelogram, the end
                            // colour beyond it - or the parallelogram tiled
                            // when the fill repeats.
                            PatternData p = MakeDiamondFill(StopsFrom(f), Pt(f.startPoint), Pt(f.endPoint), Pt(f.endPoint2));
                            if (f.repeat != UltraCanvas::XARFillRepeat::NonRepeating) p.Extend = PatternExtend::Repeat;
                            return p;
                        }
                        default:
                            Skip("three- / four-colour fill (read as its first colour)");
                            return f.startColor;
                    }
                }

                std::optional<StrokeData> StrokeFrom(const UltraCanvas::XARLineAttribute& l) {
                    StrokeData st;
                    st.Fill = l.color;
                    st.Width = static_cast<float>(Len(l.width));
                    if (st.Width <= 0) st.Width = 0.25f;   // Xara's hairline
                    st.LineCap = l.cap == LineCap::Round ? StrokeLineCap::Round
                               : l.cap == LineCap::Square ? StrokeLineCap::Square : StrokeLineCap::Butt;
                    st.LineJoin = l.join == LineJoin::Round ? StrokeLineJoin::Round
                                : l.join == LineJoin::Bevel ? StrokeLineJoin::Bevel : StrokeLineJoin::Miter;
                    st.MiterLimit = l.mitreLimit;
                    st.DashArray = l.dashPattern;
                    if (l.lineTransparency > 0) st.Opacity = 1.0f - l.lineTransparency / 255.0f;
                    if (l.startArrowRef != 0) {
                        st.StartArrow.Kind = KindFromArrowRef(l.startArrowRef);
                        st.StartArrow.Scale = l.startArrowWidthScale / kXaraDefaultArrowSize;
                    }
                    if (l.endArrowRef != 0) {
                        st.EndArrow.Kind = KindFromArrowRef(l.endArrowRef);
                        st.EndArrow.Scale = l.endArrowWidthScale / kXaraDefaultArrowSize;
                    }
                    if (l.startArrowRef > 0 || l.endArrowRef > 0) Skip("arrowhead definition reference (read as the straight arrow)");
                    return st;
                }

                static TransparencyMix MixFrom(UltraCanvas::XARTransparencyMix m) {
                    using UltraCanvas::XARTransparencyMix;
                    switch (m) {
                        case XARTransparencyMix::Stained: return TransparencyMix::StainedGlass;
                        case XARTransparencyMix::Bleach: return TransparencyMix::Bleach;
                        case XARTransparencyMix::Contrast: return TransparencyMix::Contrast;
                        case XARTransparencyMix::Saturation: return TransparencyMix::Saturation;
                        case XARTransparencyMix::Darken: return TransparencyMix::Darken;
                        case XARTransparencyMix::Lighten: return TransparencyMix::Lighten;
                        case XARTransparencyMix::Brightness: return TransparencyMix::Brightness;
                        case XARTransparencyMix::Luminosity: return TransparencyMix::Luminosity;
                        case XARTransparencyMix::Hue: return TransparencyMix::Hue;
                        default: return TransparencyMix::Mix;
                    }
                }

                void ApplyTransparency(const UltraCanvas::XARTransparencyAttribute& t, VectorStyle& st) {
                    using UltraCanvas::XARTransparencyType;
                    if (t.type == XARTransparencyType::NoTrans) return;
                    const TransparencyMix mix = MixFrom(t.mix);
                    TransparencyData d;
                    d.Mix = mix;
                    switch (t.type) {
                        case XARTransparencyType::Flat:
                            if (mix == TransparencyMix::Mix) {
                                st.Opacity = 1.0f - t.startTransparency / 255.0f;
                                return;
                            }
                            d.Shape = TransparencyShape::Flat;
                            d.Level = t.startTransparency / 255.0f;
                            break;
                        case XARTransparencyType::LinearGradient:
                        case XARTransparencyType::CircularGradient:
                        case XARTransparencyType::EllipticalGradient:
                        case XARTransparencyType::ConicalGradient:
                            d.Shape = t.type == XARTransparencyType::LinearGradient ? TransparencyShape::Linear
                                    : t.type == XARTransparencyType::ConicalGradient ? TransparencyShape::Conical
                                    : TransparencyShape::Radial;
                            d.Start = Pt(t.startPoint);
                            d.End = Pt(t.endPoint);
                            if (t.stops.size() >= 2) {
                                for (const auto& s : t.stops) d.Stops.push_back({s.position, s.level / 255.0f});
                            } else {
                                d.Stops.push_back({0.0, t.startTransparency / 255.0f});
                                d.Stops.push_back({1.0, t.endTransparency / 255.0f});
                            }
                            if (t.type == XARTransparencyType::EllipticalGradient) Skip("elliptical transparency (read as circular)");
                            break;
                        case XARTransparencyType::Bitmap:
                        case XARTransparencyType::Fractal:
                        case XARTransparencyType::Noise: {
                            // The picture's (or the cloud's) brightness runs
                            // from the start level (dark) to the end level
                            // (light), on the parallelogram.
                            const Point2Dd bl = Pt(t.startPoint), br = Pt(t.endPoint), tl = Pt(t.endPoint2);
                            const Point2Dd tr(tl.x + (br.x - bl.x), tl.y + (br.y - bl.y));
                            const float dark = t.startTransparency / 255.0f, light = t.endTransparency / 255.0f;
                            if (t.type == XARTransparencyType::Bitmap) {
                                UltraCanvas::XARFillAttribute f;
                                f.type = UltraCanvas::XARFillType::Bitmap;
                                f.bitmapDef = xd.GetBitmap(t.bitmapRef);
                                std::vector<uint8_t> png;
                                auto image = f.bitmapDef && UltraCanvas::XARBitmapToPng(f, png) ? UCImage::LoadFromMemory(png) : nullptr;
                                if (!image || image->GetWidth() <= 0) {
                                    Skip("bitmap transparency whose bitmap does not decode (read as flat)");
                                    d.Shape = TransparencyShape::Flat;
                                    d.Level = dark;
                                    break;
                                }
                                d.Shape = TransparencyShape::Picture;
                                d.Picture = MakeBitmapFill("data:image/png;base64," + Base64Encode(png, false), "image/png",
                                                           image->GetWidth(), image->GetHeight(), tl, tr, bl);
                                d.Stops = {{0.0, dark}, {1.0, light}};
                            } else {
                                FractalParameters fp = FractalFrom(t.fractalSeed, t.graininess, t.gravity, t.squash,
                                                                   t.resolution, std::hypot(br.x - bl.x, br.y - bl.y));
                                if (t.type == XARTransparencyType::Noise) fp.Graininess = std::max(fp.Graininess, 6.0f);
                                const TransparencyMix keepMix = d.Mix;
                                d = MakeFractalTransparency(fp, dark, light, tl, tr, bl);
                                d.Mix = keepMix;
                            }
                            break;
                        }
                        default:
                            Skip("diamond / multi-colour transparency (read as flat)");
                            d.Shape = TransparencyShape::Flat;
                            d.Level = t.startTransparency / 255.0f;
                            break;
                    }
                    st.Transparency = d;
                }

                // A fractal's parameters from Xara's: the resolution is dots
                // per inch over the tile, taken as its pixels a side.
                static FractalParameters FractalFrom(int32_t seed, float graininess, float gravity, float squash,
                                                     uint32_t dpi, double tileWidthPt) {
                    FractalParameters fp;
                    fp.Seed = static_cast<uint32_t>(seed);
                    fp.Graininess = std::clamp(graininess, 0.0f, 10.0f);
                    fp.Gravity = gravity;
                    fp.Squash = squash;
                    const double px = (dpi > 0 ? dpi : 96) * tileWidthPt / 72.0;
                    fp.Resolution = static_cast<int>(std::clamp(px, 64.0, 512.0));
                    return fp;
                }
            };
        }   // anonymous namespace
#endif   // ULTRACANVAS_HAS_XAR_PLUGIN

        std::shared_ptr<VectorDocument> XARConverter::Impl::ImportFromFile(
                const std::string& filename,
                const ConversionOptions& options,
                const XARConversionOptions& xarOptions) {
            currentOptions = options;
            currentXarOptions = xarOptions;
#ifdef ULTRACANVAS_HAS_XAR_PLUGIN
            UltraCanvas::XARDocument xd;
            if (!xd.LoadFromFile(filename)) {
                LogWarning("Failed to read XAR file: " + filename);
                for (const auto& w : xd.GetDiagnostics().warnings) LogWarning("XAR: " + w);
                return nullptr;
            }
            for (const auto& w : xd.GetDiagnostics().warnings) LogWarning("XAR: " + w);
            XarTranslator translator(xd, [this](const std::string& msg) { LogWarning(msg); });
            auto document = translator.Run();
            ReportProgress(1.0f);
            return document;
#else
            LogWarning("XAR import needs the XAR plugin (ULTRACANVAS_PLUGIN_XAR); " + filename + " not read");
            return nullptr;
#endif
        }

        std::vector<std::shared_ptr<VectorDocument>> XARConverter::Impl::ImportPagesFromFile(
                const std::string& filename,
                const ConversionOptions& options,
                const XARConversionOptions& xarOptions) {
            currentOptions = options;
            currentXarOptions = xarOptions;
#ifdef ULTRACANVAS_HAS_XAR_PLUGIN
            UltraCanvas::XARDocument xd;
            if (!xd.LoadFromFile(filename)) {
                LogWarning("Failed to read XAR file: " + filename);
                for (const auto& w : xd.GetDiagnostics().warnings) LogWarning("XAR: " + w);
                return {};
            }
            for (const auto& w : xd.GetDiagnostics().warnings) LogWarning("XAR: " + w);
            XarTranslator translator(xd, [this](const std::string& msg) { LogWarning(msg); });
            auto pages = translator.RunPages();
            ReportProgress(1.0f);
            return pages;
#else
            LogWarning("XAR import needs the XAR plugin (ULTRACANVAS_PLUGIN_XAR); " + filename + " not read");
            return {};
#endif
        }

        std::shared_ptr<VectorDocument> XARConverter::Impl::ImportFromMemory(
                const uint8_t* data, size_t size,
                const ConversionOptions& options,
                const XARConversionOptions& xarOptions) {
            currentOptions = options;
            currentXarOptions = xarOptions;
#ifdef ULTRACANVAS_HAS_XAR_PLUGIN
            UltraCanvas::XARDocument xd;
            if (!xd.LoadFromMemory(data, size)) {
                LogWarning("Failed to parse XAR data");
                for (const auto& w : xd.GetDiagnostics().warnings) LogWarning("XAR: " + w);
                return nullptr;
            }
            for (const auto& w : xd.GetDiagnostics().warnings) LogWarning("XAR: " + w);
            XarTranslator translator(xd, [this](const std::string& msg) { LogWarning(msg); });
            auto document = translator.Run();
            ReportProgress(1.0f);
            return document;
#else
            (void)data; (void)size;
            LogWarning("XAR import needs the XAR plugin (ULTRACANVAS_PLUGIN_XAR); data not read");
            return nullptr;
#endif
        }

// ===== UTILITY FUNCTIONS =====

        void XARConverter::Impl::LogWarning(const std::string& message) {
            if (currentOptions.WarningCallback) {
                currentOptions.WarningCallback(message);
            }
            if (currentXarOptions.WarningCallback) {
                currentXarOptions.WarningCallback(message);
            }
        }

        void XARConverter::Impl::ReportProgress(float progress) {
            if (currentOptions.ProgressCallback) {
                currentOptions.ProgressCallback(progress);
            }
            if (currentXarOptions.ProgressCallback) {
                currentXarOptions.ProgressCallback(progress);
            }
        }

// ===== EXPORT IMPLEMENTATION =====
//
// The emitter below writes the uncompressed XAR record grammar exactly as the
// spec-verified reader in Plugins/Vector/XAR/UltraCanvasXARPlugin.cpp consumes
// it: 8-byte signature, then records of (TAG:UINT32, size:UINT32, body), with
// the tree encoded as "object record, TAG_DOWN, child records, TAG_UP".
// Attribute records are emitted as children of the object they style, and
// colour/font definition records are referenced by their 1-based record
// sequence number (every record counts, TAG_UP/TAG_DOWN included).
//
// NOTE: the legacy XARTags namespace in UltraCanvasXARConverter.h predates the
// spec-verified reader and carries wrong tag numbers (e.g. TAG_ENDOFFILE=4,
// TAG_DEFINERGBCOLOUR=1000). The writer therefore defines its own constants,
// taken from the Xar Format Specification Appendix A and matching the XARTag
// enum in UltraCanvasXARPlugin.h.

        namespace {
            // Little-endian record body builder.
            // A PNG of straight (not premultiplied) RGBA: Xara keeps a
            // bitmap's transparency where PNG keeps opacity, so an opaque
            // pixel is stored with 0 in that byte - which an encoder working
            // on premultiplied pixels (cairo's) would turn black.
            std::vector<uint8_t> EncodeStraightRgbaPng(const std::vector<uint8_t>& rgba, int w, int h) {
                std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
                auto u32 = [](std::vector<uint8_t>& v, uint32_t x) {
                    v.push_back(static_cast<uint8_t>(x >> 24)); v.push_back(static_cast<uint8_t>(x >> 16));
                    v.push_back(static_cast<uint8_t>(x >> 8)); v.push_back(static_cast<uint8_t>(x));
                };
                auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
                    u32(out, static_cast<uint32_t>(data.size()));
                    std::vector<uint8_t> body(type, type + 4);
                    body.insert(body.end(), data.begin(), data.end());
                    out.insert(out.end(), body.begin(), body.end());
                    u32(out, static_cast<uint32_t>(crc32(0L, body.data(), static_cast<uInt>(body.size()))));
                };
                std::vector<uint8_t> ihdr;
                u32(ihdr, static_cast<uint32_t>(w));
                u32(ihdr, static_cast<uint32_t>(h));
                ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});   // 8 bits, RGBA, deflate, no filter, no interlace
                chunk("IHDR", ihdr);
                std::vector<uint8_t> raw;
                raw.reserve(static_cast<size_t>(h) * (static_cast<size_t>(w) * 4 + 1));
                for (int y = 0; y < h; ++y) {
                    raw.push_back(0);   // filter: none
                    const auto row = rgba.begin() + static_cast<ptrdiff_t>(y) * w * 4;
                    raw.insert(raw.end(), row, row + static_cast<ptrdiff_t>(w) * 4);
                }
                uLongf size = compressBound(static_cast<uLong>(raw.size()));
                std::vector<uint8_t> z(size);
                if (compress2(z.data(), &size, raw.data(), static_cast<uLong>(raw.size()), 6) != Z_OK) return {};
                z.resize(size);
                chunk("IDAT", z);
                chunk("IEND", {});
                return out;
            }

            struct XarBody {
                std::vector<uint8_t> bytes;

                void U8(uint8_t v) { bytes.push_back(v); }
                void U32(uint32_t v) {
                    bytes.push_back(static_cast<uint8_t>(v));
                    bytes.push_back(static_cast<uint8_t>(v >> 8));
                    bytes.push_back(static_cast<uint8_t>(v >> 16));
                    bytes.push_back(static_cast<uint8_t>(v >> 24));
                }
                void I32(int32_t v) { U32(static_cast<uint32_t>(v)); }
                void U16(uint16_t v) { bytes.push_back(static_cast<uint8_t>(v & 0xFF)); bytes.push_back(static_cast<uint8_t>(v >> 8)); }
                void F64(double v) {
                    uint64_t bits = 0;
                    std::memcpy(&bits, &v, sizeof(bits));
                    for (int i = 0; i < 8; ++i) bytes.push_back(static_cast<uint8_t>(bits >> (8 * i)));
                }
                void Ascii(const std::string& s) {
                    bytes.insert(bytes.end(), s.begin(), s.end());
                    bytes.push_back(0);
                }
                // UTF-8 in, UTF-16LE + 0x0000 terminator out.
                void Utf16(const std::string& utf8) {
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
                        if (cp >= 0x10000) {
                            cp -= 0x10000;
                            uint16_t hi = static_cast<uint16_t>(0xD800 | (cp >> 10));
                            uint16_t lo = static_cast<uint16_t>(0xDC00 | (cp & 0x3FF));
                            bytes.push_back(static_cast<uint8_t>(hi));
                            bytes.push_back(static_cast<uint8_t>(hi >> 8));
                            bytes.push_back(static_cast<uint8_t>(lo));
                            bytes.push_back(static_cast<uint8_t>(lo >> 8));
                        } else {
                            bytes.push_back(static_cast<uint8_t>(cp));
                            bytes.push_back(static_cast<uint8_t>(cp >> 8));
                        }
                    }
                    bytes.push_back(0);
                    bytes.push_back(0);
                }
            };

            // Paths are normalised to absolute move/line/cubic segments by the
            // shared PathOps helpers (UltraCanvasVectorPathOps.h).
            using namespace PathOps;
            using XarPathSeg = PathOps::FlatSeg;

            class XarEmitter {
            public:
                // Each page a spread of its own, in order: the definitions
                // (colours, fonts, dashes, pictures) are written once, where
                // first used, and shared by the spreads after it.
                XarEmitter(std::vector<const VectorDocument*> documents,
                           std::function<void(const std::string&)> warnFn,
                           bool preserveEffects = true)
                        : pages(std::move(documents)), warn(std::move(warnFn)), effectsOn(preserveEffects) {}

                std::vector<uint8_t> Build() {
                    const uint8_t signature[8] = {0x58, 0x41, 0x52, 0x41, 0xA3, 0xA3, 0x0D, 0x0A};
                    out.assign(signature, signature + 8);

                    XarBody fh;
                    fh.bytes.push_back('C'); fh.bytes.push_back('X'); fh.bytes.push_back('N');
                    fh.U32(0);   // file size, patched below
                    fh.U32(0);   // web link
                    fh.U32(0);   // refinement flags
                    fh.Ascii("UltraCanvas");
                    fh.Ascii("1.0");
                    fh.Ascii("");
                    Rec(XarOut::FileHeader, fh);

                    Rec(XarOut::Document);
                    Down();
                    Rec(XarOut::Chapter);
                    Down();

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

                        Rec(XarOut::Spread);
                        Down();

                        XarBody si;
                        si.I32(Mp(pageW));
                        si.I32(Mp(pageH));
                        si.I32(0);   // margin
                        si.I32(0);   // bleed
                        si.U8(0);    // flags
                        Rec(XarOut::SpreadInformation, si);

                        for (const auto& layer : doc.Layers) {
                            if (layer) EmitLayer(*layer);
                        }

                        Up();   // spread
                    }
                    Up();   // chapter
                    Up();   // document
                    Rec(XarOut::EndOfFile);

                    // Patch the file-size hint inside the FILEHEADER body:
                    // 8 signature + 4 tag + 4 size + 3 "CXN" = offset 19.
                    uint32_t total = static_cast<uint32_t>(out.size());
                    out[19] = static_cast<uint8_t>(total);
                    out[20] = static_cast<uint8_t>(total >> 8);
                    out[21] = static_cast<uint8_t>(total >> 16);
                    out[22] = static_cast<uint8_t>(total >> 24);
                    return out;
                }

            private:
                std::vector<const VectorDocument*> pages;
                std::function<void(const std::string&)> warn;
                std::vector<uint8_t> out;
                uint32_t seq = 0;
                double pageW = 0, pageH = 0;                 // points
                std::map<uint32_t, uint32_t> colourRefs;     // 0xRRGGBB -> record seq
                std::map<std::string, uint32_t> fontRefs;    // family -> record seq
                std::map<std::string, uint32_t> dashRefs;    // pattern -> record seq
                std::map<const std::string*, uint32_t> bitmapRefs;   // a picture's source -> record seq
                bool effectsOn = true;                       // XARConversionOptions::PreserveEffects
                const VectorEffects* activeEffects = nullptr; // the element whose attributes are being written
                Rect2Dd attrBounds;                          // its untransformed bounds, for bbox gradients
                bool galleryWarned = false;

                // ===== RECORD PRIMITIVES =====

                uint32_t Rec(uint32_t tag, const XarBody& body = XarBody()) {
                    ++seq;
                    XarBody hdr;
                    hdr.U32(tag);
                    hdr.U32(static_cast<uint32_t>(body.bytes.size()));
                    out.insert(out.end(), hdr.bytes.begin(), hdr.bytes.end());
                    out.insert(out.end(), body.bytes.begin(), body.bytes.end());
                    return seq;
                }
                void Down() { Rec(XarOut::Down); }
                void Up() { Rec(XarOut::Up); }

                // ===== COORDINATES =====
                // Document space is points, Y down; XAR is millipoints, Y up.

                static int32_t Mp(double pt) {
                    return static_cast<int32_t>(std::lround(pt * 1000.0));
                }
                void Coord(XarBody& b, const Point2Dd& pPt) const {
                    b.I32(Mp(pPt.x));
                    b.I32(Mp(pageH - pPt.y));
                }
                static void Vec(XarBody& b, double dxPt, double dyPt) {
                    b.I32(Mp(dxPt));
                    b.I32(Mp(-dyPt));
                }
                static bool AxisAligned(const Matrix3x3& m) {
                    return std::fabs(m.m[0][1]) < 1e-6 && std::fabs(m.m[1][0]) < 1e-6;
                }
                static double AvgScale(const Matrix3x3& m) {
                    double det = std::fabs(static_cast<double>(m.m[0][0]) * m.m[1][1] -
                                           static_cast<double>(m.m[0][1]) * m.m[1][0]);
                    return det > 0 ? std::sqrt(det) : 1.0;
                }

                // ===== REFERENCED DEFINITIONS =====
                // Definitions are emitted lazily, immediately before the first
                // record that references them; the reader keys both colours and
                // fonts by record sequence number, position-independent.

                int32_t ColourRef(const Color& c) {
                    uint32_t key = (static_cast<uint32_t>(c.r) << 16) |
                                   (static_cast<uint32_t>(c.g) << 8) | c.b;
                    auto it = colourRefs.find(key);
                    if (it != colourRefs.end()) return static_cast<int32_t>(it->second);
                    XarBody b;
                    b.U8(c.r); b.U8(c.g); b.U8(c.b);
                    uint32_t ref = Rec(XarOut::DefineRGBColour, b);
                    colourRefs[key] = ref;
                    return static_cast<int32_t>(ref);
                }

                // A picture as a bitmap definition: JPEG as it is, anything
                // else as PNG - with its alpha stored as Xara stores it, as
                // transparency (255 clear), so Xara and the reader agree.
                // 0 when there are no bytes or they do not decode.
                int32_t BitmapRef(const VectorImage& image) {
                    auto it = bitmapRefs.find(&image.Source);
                    if (it != bitmapRefs.end()) return static_cast<int32_t>(it->second);
                    std::vector<uint8_t> bytes;
                    std::string mime;
                    if (!PictureBytes(image, bytes, mime)) return 0;
                    const bool jpeg = IsJpeg(bytes, mime);
                    XarBody b;
                    b.Utf16("Picture " + std::to_string(bitmapRefs.size() + 1));
                    uint32_t ref = 0;
                    if (jpeg) {
                        b.bytes.insert(b.bytes.end(), bytes.begin(), bytes.end());
                        ref = Rec(XarOut::DefineBitmapJpeg, b);
                    } else {
                        PicturePixels pixels;
                        if (!DecodePicture(bytes, pixels)) return 0;
                        // Xara keeps transparency, not opacity: 255 clear.
                        for (size_t i = 3; i < pixels.rgba.size(); i += 4) pixels.rgba[i] = static_cast<uint8_t>(255 - pixels.rgba[i]);
                        const std::vector<uint8_t> png = EncodeStraightRgbaPng(pixels.rgba, pixels.width, pixels.height);
                        if (png.empty()) return 0;
                        b.bytes.insert(b.bytes.end(), png.begin(), png.end());
                        ref = Rec(XarOut::DefineBitmapPng, b);
                    }
                    bitmapRefs[&image.Source] = ref;
                    return static_cast<int32_t>(ref);
                }

                // TAG_NODE_BITMAP: the picture on its parallelogram (bottom-
                // left, bottom-right, top-left), turned with its transform.
                void EmitImage(const VectorImage& im, const Matrix3x3& ctm) {
                    const int32_t ref = BitmapRef(im);
                    if (ref == 0) {
                        warn("XAR export: a picture with no readable bytes, skipped");
                        return;
                    }
                    const Rect2Dd r = im.Bounds;
                    XarBody b;
                    Coord(b, ctm.Transform(Point2Dd(r.x, r.y + r.height)));
                    Coord(b, ctm.Transform(Point2Dd(r.x + r.width, r.y + r.height)));
                    Coord(b, ctm.Transform(Point2Dd(r.x, r.y)));
                    b.I32(ref);
                    Rec(XarOut::NodeBitmap, b);
                }

                int32_t FontRef(const std::string& family) {
                    auto it = fontRefs.find(family);
                    if (it != fontRefs.end()) return static_cast<int32_t>(it->second);
                    XarBody b;
                    b.Utf16(family);
                    b.Utf16(family);
                    for (int i = 0; i < 10; ++i) b.U8(0);   // panose
                    uint32_t ref = Rec(XarOut::FontDefTrueType, b);
                    fontRefs[family] = ref;
                    return static_cast<int32_t>(ref);
                }

                int32_t DashRef(const std::vector<double>& dash, double scale) {
                    std::ostringstream key;
                    for (double d : dash) key << d * scale << ",";
                    auto it = dashRefs.find(key.str());
                    if (it != dashRefs.end()) return static_cast<int32_t>(it->second);
                    XarBody b;
                    b.I32(static_cast<int32_t>(dash.size()));
                    for (double d : dash) b.I32(Mp(d * scale));
                    uint32_t ref = Rec(XarOut::DefineDash, b);
                    dashRefs[key.str()] = ref;
                    return static_cast<int32_t>(ref);
                }

                // ===== TREE =====

                void EmitLayer(const VectorLayer& layer) {
                    Rec(XarOut::Layer);
                    Down();
                    XarBody ld;
                    uint8_t flags = 0;
                    if (layer.Visible) flags |= 0x1;
                    if (layer.Locked) flags |= 0x2;
                    flags |= 0x4;   // printable
                    ld.U8(flags);
                    ld.Utf16(layer.Name.empty() ? std::string("Layer 1") : layer.Name);
                    Rec(XarOut::LayerDetails, ld);

                    for (const auto& child : layer.Children) {
                        if (child) EmitElement(*child, layer.Style, Matrix3x3::Identity());
                    }
                    Up();
                }

                void EmitElement(const VectorElement& e, const VectorStyle& inherited,
                                 const Matrix3x3& parentCtm) {
                    if (!e.Style.Visible || !e.Style.Display) return;

                    VectorStyle eff = e.Style;
                    eff.Inherit(inherited);
                    Matrix3x3 ctm = e.Transform ? parentCtm * (*e.Transform) : parentCtm;

                    // A shadow is a controller group around the object.
                    const bool shadow = effectsOn && e.Effects.Shadow.has_value() && e.Effects.Shadow->Darkness > 0;
                    if (shadow) { EmitShadowController(*e.Effects.Shadow, ctm); Down(); }
                    // A contour is a controller group holding the (empty)
                    // node Xara regenerates the steps into - carrying the
                    // contour colour as its fill - and the object; a bevel
                    // likewise, its node empty.
                    const bool contour = effectsOn && e.Effects.Contour.has_value() && e.Effects.Contour->Steps > 0 &&
                                         std::fabs(e.Effects.Contour->Width) > 1e-3f;
                    if (contour) {
                        EmitContourController(*e.Effects.Contour, ctm);
                        Down();
                        Rec(XarOut::Contour);
                        Down();
                        EmitFlatFill(e.Effects.Contour->Colour);
                        Up();
                    }
                    const bool bevel = effectsOn && e.Effects.Bevel.has_value();
                    if (bevel) {
                        EmitBevelController(*e.Effects.Bevel, ctm);
                        Down();
                        Rec(XarOut::BevelInk);
                    }
                    // The line gallery: Xara's own arrowheads are line
                    // attributes; a width profile, a brush or another arrowhead
                    // kind is baked into shapes after the object, and the
                    // whole thing is a group carrying a user value the reader
                    // rebuilds the stroke from. A profile or brush replaces the
                    // plain stroke.
                    const StrokeData* st = HasVisibleStroke(eff) ? &*eff.Stroke : nullptr;
                    const bool bakedArrows = st && ((st->StartArrow.IsSet() && NativeArrowRef(st->StartArrow.Kind) == 0) ||
                                                    (st->EndArrow.IsSet() && NativeArrowRef(st->EndArrow.Kind) == 0));
                    const bool baked = st && (bakedArrows || st->HasWidthProfile() || (st->HasBrush() && st->Brush->Stamp));
                    VectorStyle drawStyle = eff;
                    if (st && (st->HasWidthProfile() || st->HasBrush())) drawStyle.Stroke.reset();
                    std::vector<Matrix3x3> stampPlacements;
                    std::vector<std::vector<Point2Dd>> stampLines;
                    if (baked) {
                        if (st->HasBrush()) {
                            PathData outline;
                            if (BuildOutlinePath(e, outline))
                                for (const auto& sub : FlattenPathData(outline)) {
                                    const std::vector<Matrix3x3> placements = BrushStampPlacements(sub.Points, *st);
                                    if (!placements.empty()) {
                                        stampLines.push_back(sub.Points);
                                        stampPlacements.insert(stampPlacements.end(), placements.begin(), placements.end());
                                    }
                                }
                        }
                        Rec(XarOut::Group);
                        Down();
                        std::optional<Matrix3x3> firstStamp;
                        if (!stampPlacements.empty()) firstStamp = ctm * stampPlacements.front();
                        EmitUserValue(kLineGalleryKey, LineGalleryMarker(*st, eff, ctm, firstStamp ? &*firstStamp : nullptr));
                    }
                    activeEffects = effectsOn ? &e.Effects : nullptr;
                    // A shape left with neither fill nor stroke (its stroke is
                    // baked below) has no record of its own - unless the baked
                    // group needs its outline back.
                    const bool container = IsGroupType(e.Type) || e.Type == VectorElementType::Text ||
                                           e.Type == VectorElementType::Image;
                    const bool invisible = !container && !baked && !HasVisibleFill(drawStyle) && !HasVisibleStroke(drawStyle);

                    switch (invisible ? VectorElementType::NoneType : e.Type) {
                        case VectorElementType::NoneType:
                            break;
                        case VectorElementType::Group:
                        case VectorElementType::Symbol: {
                            const auto& g = static_cast<const VectorGroup&>(e);
                            Rec(XarOut::Group);
                            Down();
                            for (const auto& child : g.Children) {
                                if (child) EmitElement(*child, eff, ctm);
                            }
                            Up();
                            break;
                        }
                        case VectorElementType::ClipView:
                            EmitClipView(static_cast<const VectorClipView&>(e), eff, ctm);
                            break;
                        case VectorElementType::Blend:
                            EmitBlend(static_cast<const VectorBlend&>(e), eff, ctm);
                            break;
                        case VectorElementType::Mould:
                            EmitMould(static_cast<const VectorMould&>(e), eff, ctm);
                            break;
                        case VectorElementType::Layer: {
                            // Nested layers degrade to groups.
                            const auto& g = static_cast<const VectorGroup&>(e);
                            Rec(XarOut::Group);
                            Down();
                            for (const auto& child : g.Children) {
                                if (child) EmitElement(*child, eff, ctm);
                            }
                            Up();
                            break;
                        }
                        case VectorElementType::Rectangle:
                        case VectorElementType::RoundedRectangle:
                            EmitRect(static_cast<const VectorRect&>(e), drawStyle, ctm);
                            break;
                        case VectorElementType::Circle: {
                            const auto& c = static_cast<const VectorCircle&>(e);
                            EmitEllipseShape(c.Center, c.Radius, c.Radius, drawStyle, ctm);
                            break;
                        }
                        case VectorElementType::Ellipse: {
                            const auto& el = static_cast<const VectorEllipse&>(e);
                            EmitEllipseShape(el.Center, el.RadiusX, el.RadiusY, drawStyle, ctm);
                            break;
                        }
                        case VectorElementType::Line: {
                            const auto& ln = static_cast<const VectorLine&>(e);
                            std::vector<XarPathSeg> segs;
                            segs.push_back({XarPathSeg::Move, {ln.Start}, false});
                            segs.push_back({XarPathSeg::Line, {ln.End}, false});
                            EmitPathRecord(segs, drawStyle, ctm, false);
                            break;
                        }
                        case VectorElementType::Polyline:
                            EmitPolySegs(static_cast<const VectorPolyline&>(e).Points, false, drawStyle, ctm);
                            break;
                        case VectorElementType::Polygon:
                            EmitPolySegs(static_cast<const VectorPolygon&>(e).Points, true, drawStyle, ctm);
                            break;
                        case VectorElementType::Path: {
                            const auto& p = static_cast<const VectorPath&>(e);
                            auto segs = NormalizePath(p.Path);
                            EmitPathRecord(segs, drawStyle, ctm, true);
                            break;
                        }
                        case VectorElementType::Text:
                            EmitText(static_cast<const VectorText&>(e), drawStyle, ctm);
                            break;
                        case VectorElementType::Image:
                            EmitImage(static_cast<const VectorImage&>(e), ctm);
                            break;
                        default:
                            warn("XAR export: element type not supported, skipped (type " +
                                 std::to_string(static_cast<int>(e.Type)) + ")");
                            break;
                    }
                    activeEffects = nullptr;
                    if (baked) {
                        EmitBakedGallery(e, eff, ctm, bakedArrows);
                        if (!stampPlacements.empty()) {
                            Rec(XarOut::Group);
                            Down();
                            for (const auto& placement : stampPlacements) EmitElement(*st->Brush->Stamp, VectorStyle(), ctm * placement);
                            Up();
                        }
                        Up();
                    }
                    if (bevel) Up();
                    if (contour) Up();
                    if (shadow) Up();
                }

                // ===== PHASE 5 CONTAINERS =====

                // TAG_CLIPVIEWCONTROLLER: the keyholes, TAG_CLIPVIEW, the contents.
                void EmitClipView(const VectorClipView& c, const VectorStyle& eff, const Matrix3x3& ctm) {
                    Rec(XarOut::ClipViewController);
                    Down();
                    for (const auto& k : c.KeyholeShapes()) if (k) EmitElement(*k, eff, ctm);
                    Rec(XarOut::ClipView);
                    for (const auto& child : c.Contents()) if (child) EmitElement(*child, eff, ctm);
                    Up();
                }

                static uint8_t BlendKindByte(ColourBlendKind k) {
                    switch (k) {
                        case ColourBlendKind::Rainbow: return 1;
                        case ColourBlendKind::AltRainbow: return 2;
                        case ColourBlendKind::Constant: return 3;
                        default: return 0;
                    }
                }

                // TAG_BLENDPROFILES then TAG_BLEND (NodeBlend::WritePreChildren),
                // the blended objects with a TAG_BLENDER (and its
                // TAG_BLENDERADDITIONAL) between each pair; Xara regenerates
                // the steps.
                void EmitBlend(const VectorBlend& b, const VectorStyle& eff, const Matrix3x3& ctm) {
                    XarBody pb;
                    pb.F64(b.ObjectBias); pb.F64(b.ObjectGain);
                    pb.F64(b.AttributeBias); pb.F64(b.AttributeGain);
                    pb.F64(0.0); pb.F64(0.0);
                    Rec(XarOut::BlendProfiles, pb);
                    XarBody bb;
                    bb.U16(static_cast<uint16_t>(std::max(0, std::min(65535, b.Steps))));
                    const uint8_t flags = static_cast<uint8_t>((b.OneToOne ? 1 : 0) | (b.Antialiased ? 2 : 0) | (b.Tangential ? 4 : 0) |
                                                               (BlendKindByte(b.ColourEffect) << 4));
                    bb.U8(flags);
                    Rec(XarOut::Blend, bb);
                    Down();
                    for (size_t i = 0; i < b.Children.size(); ++i) {
                        if (!b.Children[i]) continue;
                        EmitElement(*b.Children[i], eff, ctm);
                        if (i + 1 < b.Children.size() && b.Children[i + 1]) {
                            XarBody blender;
                            blender.I32(0); blender.I32(0);
                            Rec(XarOut::Blender, blender);
                            Down();
                            XarBody add;
                            add.I32(0); add.I32(-1); add.I32(0); add.I32(0); add.U8(0);
                            Rec(XarOut::BlenderAdditional, add);
                            Up();
                        }
                    }
                    Up();
                }

                // TAG_MOULD_ENVELOPE / _PERSPECTIVE, then the shape as a
                // TAG_MOULD_PATH in Xara's order, the sources under
                // TAG_MOULD_BOUNDS + TAG_MOULD_GROUP, and the moulded results
                // as plain shapes (what any reader shows; Xara re-moulds).
                void EmitMould(const VectorMould& m, const VectorStyle& eff, const Matrix3x3& ctm) {
                    Point2Dd corners[4];
                    const Rect2Dd src = m.EffectiveSourceBounds();
                    if (!m.ShapeCorners(corners) || src.width <= 0 || src.height <= 0) {
                        Rec(XarOut::Group);
                        Down();
                        for (const auto& child : m.Children) if (child) EmitElement(*child, eff, ctm);
                        Up();
                        return;
                    }
                    XarBody hb;
                    hb.I32(m.Threshold);
                    Rec(m.Kind == MouldKind::Perspective ? XarOut::MouldPerspective : XarOut::MouldEnvelope, hb);
                    Down();
                    {
                        XarBody pb;
                        EncodePath(NormalizePath(VectorMould::ShapeStartingAt(m.Shape, 3)), ctm, pb);   // from the bottom-left, Xara's way
                        Rec(XarOut::MouldPath, pb);
                    }
                    {
                        XarBody bb;
                        const Rect2Dd r = ctm.Transform(src);
                        Coord(bb, Point2Dd(r.x, r.y + r.height));   // lo: bottom-left
                        Coord(bb, Point2Dd(r.x + r.width, r.y));    // hi: top-right
                        Rec(XarOut::MouldBounds, bb);
                        Rec(XarOut::MouldGroup);
                        Down();
                        for (const auto& child : m.Children) if (child) EmitElement(*child, eff, ctm);
                        Up();
                    }
                    for (const auto& child : m.Children) if (child) EmitMoulded(*child, m, eff, ctm, Matrix3x3::Identity());
                    Up();
                }

                // A moulded copy of the element: its outline warped through
                // the mould as a path with its style; groups recurse; text
                // and images move to their moulded anchor.
                void EmitMoulded(const VectorElement& e, const VectorMould& m, const VectorStyle& inherited,
                                 const Matrix3x3& ctm, const Matrix3x3& parentToMould) {
                    const Matrix3x3 M = e.Transform.has_value() ? parentToMould * (*e.Transform) : parentToMould;
                    VectorStyle eff = e.Style;
                    eff.Inherit(inherited);
                    if (IsGroupType(e.Type)) {
                        for (const auto& c : static_cast<const VectorGroup&>(e).Children) if (c) EmitMoulded(*c, m, eff, ctm, M);
                        return;
                    }
                    PathData pd;
                    if (!BuildOutlinePath(e, pd)) {
                        const Rect2Dd box = e.GetBoundingBox();
                        const Point2Dd anchor = M.Transform(Point2Dd(box.x, box.y + box.height));
                        const Point2Dd moved = m.Warp(anchor);
                        EmitElement(e, inherited, ctm * Matrix3x3::Translate(moved.x - anchor.x, moved.y - anchor.y) * parentToMould);
                        return;
                    }
                    const Rect2Dd src = m.EffectiveSourceBounds();
                    const double maxSeg = std::max(0.5, std::min(src.width, src.height) / 40.0);
                    VectorPath warped;
                    warped.Style = e.Style;
                    for (const FlatSubpath& sub : FlattenPathData(pd)) {
                        std::vector<Point2Dd> pts = sub.Points;
                        if (pts.empty()) continue;
                        if (sub.Closed) pts.push_back(pts.front());
                        for (size_t i = 0; i < pts.size(); ++i) {
                            const Point2Dd p = M.Transform(pts[i]);
                            if (i == 0) {
                                const Point2Dd w = m.Warp(p);
                                warped.MoveTo(static_cast<float>(w.x), static_cast<float>(w.y));
                                continue;
                            }
                            const Point2Dd prev = M.Transform(pts[i - 1]);
                            const double len = std::hypot(p.x - prev.x, p.y - prev.y);
                            const int pieces = std::max(1, static_cast<int>(std::ceil(len / maxSeg)));
                            for (int k = 1; k <= pieces; ++k) {
                                const double t = static_cast<double>(k) / pieces;
                                const Point2Dd w = m.Warp(Point2Dd(prev.x + (p.x - prev.x) * t, prev.y + (p.y - prev.y) * t));
                                warped.LineTo(static_cast<float>(w.x), static_cast<float>(w.y));
                            }
                        }
                        if (sub.Closed) warped.ClosePath();
                    }
                    if (!warped.Path.commands.empty()) EmitElement(warped, inherited, ctm);
                }

                // ===== EFFECTS =====

                // TAG_CONTOURCONTROLLER (NodeContourController::WritePreChildrenWeb):
                // INT32 steps, INT32 width in millipoints (negative for an outer
                // contour), BYTE colour blend type with bit 7 the inset-path
                // flag, DOUBLE object bias, gain, attribute bias, gain.
                void EmitContourController(const ContourEffect& c, const Matrix3x3& ctm) {
                    XarBody b;
                    b.I32(std::max(1, c.Steps));
                    b.I32(Mp(-c.Width * AvgScale(ctm)));
                    b.U8(static_cast<uint8_t>(BlendKindByte(c.Blend) | (c.InsetPath ? 0x80 : 0)));
                    b.F64(c.ObjectBias); b.F64(c.ObjectGain);
                    b.F64(c.AttributeBias); b.F64(c.AttributeGain);
                    Rec(XarOut::ContourController, b);
                }

                // TAG_BEVEL (NodeBevelController::WritePreChildrenNative): INT32
                // type, indent (millipoints), light angle (degrees), outer flag,
                // contrast (percent), tilt (degrees).
                void EmitBevelController(const BevelEffect& bv, const Matrix3x3& ctm) {
                    XarBody b;
                    b.I32(static_cast<int32_t>(bv.Kind));
                    b.I32(Mp(bv.Indent * AvgScale(ctm)));
                    b.I32(static_cast<int32_t>(std::lround(bv.LightAngle)));
                    b.I32(bv.Outer ? 1 : 0);
                    b.I32(static_cast<int32_t>(std::lround(std::max(0.0f, std::min(1.0f, bv.Contrast)) * 100.0f)));
                    b.I32(static_cast<int32_t>(std::lround(bv.Tilt)));
                    Rec(XarOut::Bevel, b);
                }

                void EmitFlatFill(const Color& c) {
                    XarBody b;
                    b.I32(ColourRef(c));
                    Rec(XarOut::FlatFill, b);
                }

                // TAG_SHADOWCONTROLLER, the group that holds a shadowed object.
                // Layout as the XAR plugin reads it (verified there against
                // Designer output): BYTE type (0 floor, 1 wall, 2 glow),
                // INT32 penumbra width, INT32 offset X, INT32 offset Y (all
                // millipoints, Y up), INT32 wall angle (microradians), INT32
                // darkness (percent), then two scale / height fields.
                void EmitShadowController(const ShadowEffect& sh, const Matrix3x3& ctm) {
                    XarBody b;
                    b.U8(sh.Kind == ShadowKind::Floor ? 0 : sh.Kind == ShadowKind::Glow ? 2 : 1);
                    const double k = AvgScale(ctm);
                    b.I32(Mp(sh.Blur * k));
                    b.I32(Mp(sh.Offset.x * k));
                    b.I32(Mp(-sh.Offset.y * k));
                    b.I32(0);
                    b.I32(static_cast<int32_t>(std::lround(std::max(0.0f, std::min(1.0f, sh.Darkness)) * 100.0f)));
                    b.I32(0);
                    b.I32(0);
                    Rec(XarOut::ShadowController, b);
                }

                // TAG_USERVALUE: STRING key, STRING value, an attribute of the
                // object being written; Xara keeps it.
                void EmitUserValue(const std::string& key, const std::string& value) {
                    XarBody b;
                    b.Utf16(key);
                    b.Utf16(value);
                    Rec(XarOut::UserValue, b);
                }

                static std::string Num(double v) {
                    // snprintf renders through LC_NUMERIC: on a comma-decimal
                    // desktop this wrote `1,5` into marker attributes whose
                    // own separator is a comma, so one value became two.
                    // Every number the writer emits comes through here.
                    return FormatFloatClassic(v);
                }
                static std::string HexColour(const Color& c) {
                    char buf[16];
                    std::snprintf(buf, sizeof(buf), "%02x%02x%02x", c.r, c.g, c.b);
                    return buf;
                }

                // What the line gallery bakes: everything the reader needs to
                // rebuild the stroke, in document points.
                std::string LineGalleryMarker(const StrokeData& st, const VectorStyle& eff, const Matrix3x3& ctm,
                                              const Matrix3x3* stampPlacement) {
                    const double k = AvgScale(ctm);
                    Color c(0, 0, 0, 255);
                    if (const Color* col = std::get_if<Color>(&st.Fill)) c = *col;
                    std::string m = "v=1;width=" + Num(st.Width * k) + ";colour=" + HexColour(c) + ";alpha=" + Num(c.a) +
                                    ";opacity=" + Num(st.Opacity * eff.StrokeOpacity) +
                                    ";cap=" + Num(static_cast<int>(st.LineCap)) + ";join=" + Num(static_cast<int>(st.LineJoin)) +
                                    ";mitre=" + Num(st.MiterLimit) +
                                    ";startArrow=" + Num(static_cast<int>(st.StartArrow.Kind)) + ";startScale=" + Num(st.StartArrow.Scale) +
                                    ";endArrow=" + Num(static_cast<int>(st.EndArrow.Kind)) + ";endScale=" + Num(st.EndArrow.Scale);
                    if (!st.DashArray.empty()) {
                        m += ";dash=";
                        for (size_t i = 0; i < st.DashArray.size(); ++i) m += (i ? "," : "") + Num(st.DashArray[i] * k);
                    }
                    if (st.HasWidthProfile()) {
                        m += ";profile=";
                        for (size_t i = 0; i < st.WidthProfile.size(); ++i)
                            m += (i ? "," : "") + Num(st.WidthProfile[i].T) + ":" + Num(st.WidthProfile[i].Factor);
                    }
                    if (st.HasBrush() && stampPlacement) {
                        const BrushData& b = *st.Brush;
                        m += ";brush=1;spacing=" + Num(b.Spacing) + ";scale=" + Num(b.Scale) + ";rotate=" + (b.Rotate ? "1" : "0");
                        m += ";stampm=";
                        const Matrix3x3& M = *stampPlacement;
                        // Row-major, the FromValues(a, b, c, d, e, f) order.
                        m += Num(M.m[0][0]) + "," + Num(M.m[0][1]) + "," + Num(M.m[1][0]) + "," + Num(M.m[1][1]) + "," +
                             Num(M.m[0][2]) + "," + Num(M.m[1][2]);
                    }
                    return m;
                }

                // TAG_FEATHER, an attribute of the object being written.
                void EmitFeather(const Matrix3x3& ctm) {
                    if (!activeEffects || !activeEffects->Feather.has_value() || activeEffects->Feather->Radius <= 0) return;
                    XarBody b;
                    b.I32(Mp(activeEffects->Feather->Radius * AvgScale(ctm)));
                    Rec(XarOut::Feather, b);
                }

                static uint8_t MixByte(TransparencyMix m) {
                    switch (m) {
                        case TransparencyMix::StainedGlass: return 2;
                        case TransparencyMix::Bleach: return 3;
                        case TransparencyMix::Contrast: return 4;
                        case TransparencyMix::Saturation: return 5;
                        case TransparencyMix::Darken: return 6;
                        case TransparencyMix::Lighten: return 7;
                        case TransparencyMix::Brightness: return 8;
                        case TransparencyMix::Luminosity: return 9;
                        case TransparencyMix::Hue: return 10;
                        case TransparencyMix::Mix:
                        default: return 1;
                    }
                }
                static uint8_t LevelByte(double level) {
                    return static_cast<uint8_t>(std::lround(std::max(0.0, std::min(1.0, level)) * 255.0));
                }

                // The transparency attribute: the style's ramp (with its mix),
                // the flat Opacity folded in, or the flat opacity alone.
                void EmitTransparency(const VectorStyle& style, const Matrix3x3& ctm, uint8_t fillAlpha) {
                    const double opacity = style.Opacity * style.FillOpacity * (fillAlpha / 255.0);
                    const TransparencyData* t = style.Transparency.has_value() ? &*style.Transparency : nullptr;
                    if (t && t->IsPicture()) {
                        // A fractal cloud as TAG_FRACTALTRANSPARENTFILL, any
                        // other picture as TAG_BITMAPTRANSPARENTFILL.
                        Point2Dd tl, tr, bl;
                        const PatternData& pic = *t->Picture;
                        const VectorImage* image = BitmapFillImage(pic);
                        const int32_t ref = pic.Fractal || !image ? 0 : BitmapRef(*image);
                        if (PatternTileCorners(pic, attrBounds, tl, tr, bl) && (pic.Fractal || ref != 0)) {
                            auto level = [&](float l) { return LevelByte(1.0 - (1.0 - l) * opacity); };
                            const Point2Dd br(bl.x + tr.x - tl.x, bl.y + tr.y - tl.y);
                            XarBody b;
                            Coord(b, ctm.Transform(bl));
                            Coord(b, ctm.Transform(br));
                            Coord(b, ctm.Transform(tl));
                            b.U8(level(t->Stops.front().Level));
                            b.U8(level(t->Stops.back().Level));
                            b.U8(MixByte(t->Mix));
                            if (pic.Fractal) {
                                FractalTail(b, *pic.Fractal, std::hypot(br.x - bl.x, br.y - bl.y) * AvgScale(ctm));
                                Rec(XarOut::FractalTransparentFill, b);
                            } else {
                                b.I32(ref);
                                Rec(XarOut::BitmapTransparentFill, b);
                            }
                            return;
                        }
                        warn("XAR export: a picture transparency without a picture, written flat");
                    }
                    if (t && t->IsGradient()) {
                        if (t->Stops.size() > 2) warn("XAR export: only the first and last transparency levels are written");
                        auto level = [&](float l) { return LevelByte(1.0 - (1.0 - l) * opacity); };
                        XarBody b;
                        Coord(b, ctm.Transform(t->Start));
                        Coord(b, ctm.Transform(t->End));
                        b.U8(level(t->Stops.front().Level));
                        b.U8(level(t->Stops.back().Level));
                        b.U8(MixByte(t->Mix));
                        Rec(t->Shape == TransparencyShape::Linear ? XarOut::LinearTransparentFill
                          : t->Shape == TransparencyShape::Conical ? XarOut::ConicalTransparentFill
                          : XarOut::CircularTransparentFill, b);
                        return;
                    }
                    double level = 1.0 - opacity;
                    uint8_t mix = 1;
                    if (t) {
                        level = 1.0 - (1.0 - t->Level) * opacity;
                        mix = MixByte(t->Mix);
                    }
                    if (level > 0.001 || mix != 1) {
                        XarBody b;
                        b.U8(LevelByte(level));
                        b.U8(mix);
                        Rec(XarOut::FlatTransparentFill, b);
                    }
                }

                // Arrowheads and width profiles as filled shapes after the
                // object: Xara shows them, and they read back as shapes.
                void EmitBakedGallery(const VectorElement& e, const VectorStyle& eff, const Matrix3x3& ctm, bool bakedArrows) {
                    const StrokeData& st = *eff.Stroke;
                    if (!bakedArrows && !st.HasWidthProfile()) return;
                    PathData outline;
                    if (!BuildOutlinePath(e, outline)) return;
                    if (!galleryWarned) {
                        galleryWarned = true;
                        warn("XAR export: width profiles, brush stamps and non-Xara arrowheads are written as shapes "
                             "in a group Xara shows; the group's user value lets this converter read the stroke back");
                    }
                    VectorStyle fillStyle;
                    if (std::holds_alternative<Color>(st.Fill) || std::holds_alternative<GradientData>(st.Fill)) fillStyle.Fill = st.Fill;
                    else fillStyle.Fill = Color(0, 0, 0, 255);
                    fillStyle.Opacity = eff.Opacity;
                    fillStyle.FillOpacity = eff.StrokeOpacity * st.Opacity;
                    VectorStyle strokeStyle;
                    StrokeData plain = st;
                    plain.StartArrow = plain.EndArrow = ArrowheadData{};
                    plain.WidthProfile.clear();
                    plain.Brush.reset();
                    plain.DashArray.clear();
                    strokeStyle.Stroke = plain;
                    strokeStyle.Opacity = eff.Opacity;
                    strokeStyle.StrokeOpacity = eff.StrokeOpacity;

                    if (st.HasWidthProfile()) {
                        const PathData band = VariableWidthOutline(outline, st);
                        if (!band.commands.empty()) EmitPathRecord(NormalizePath(band), fillStyle, ctm, true);
                    }
                    if (bakedArrows) {
                        Point2Dd start, startDir, end, endDir;
                        if (PathEndpoints(outline, start, startDir, end, endDir)) {
                            auto emitArrow = [&](const ArrowheadData& a, const Point2Dd& tip, const Point2Dd& dir) {
                                if (!a.IsSet() || NativeArrowRef(a.Kind) != 0) return;
                                bool stroked = false;
                                const PathData shape = ArrowheadOutline(a, tip, dir, st.Width, stroked);
                                if (shape.commands.empty()) return;
                                EmitPathRecord(NormalizePath(shape), stroked ? strokeStyle : fillStyle, ctm, !stroked);
                            };
                            emitArrow(st.StartArrow, start, startDir);
                            emitArrow(st.EndArrow, end, endDir);
                        }
                    }
                }

                // ===== SHAPES =====

                void EmitRect(const VectorRect& r, const VectorStyle& style, const Matrix3x3& ctm) {
                    double rx = std::min<double>(r.RadiusX, r.Bounds.width / 2);
                    double ry = std::min<double>(r.RadiusY, r.Bounds.height / 2);
                    if (rx <= 0 && ry > 0) rx = ry;
                    if (ry <= 0 && rx > 0) ry = rx;

                    if (!AxisAligned(ctm)) {
                        auto segs = (rx > 0)
                                ? RoundedRectSegs(r.Bounds, rx, ry)
                                : RectSegs(r.Bounds);
                        EmitPathRecord(segs, style, ctm, true);
                        return;
                    }

                    Point2Dd p0 = ctm.Transform(Point2Dd(r.Bounds.x, r.Bounds.y));
                    Point2Dd p1 = ctm.Transform(Point2Dd(r.Bounds.x + r.Bounds.width,
                                                         r.Bounds.y + r.Bounds.height));
                    Point2Dd centre((p0.x + p1.x) / 2, (p0.y + p1.y) / 2);
                    double halfW = std::fabs(p1.x - p0.x) / 2;
                    double halfH = std::fabs(p1.y - p0.y) / 2;
                    double sx = std::fabs(ctm.m[0][0]);
                    double sy = std::fabs(ctm.m[1][1]);

                    XarBody b;
                    Coord(b, centre);
                    Vec(b, halfW, 0);
                    Vec(b, 0, -halfH);   // "up" in document space
                    uint32_t tag = XarOut::RectangleSimple;
                    if (rx > 0) {
                        tag = XarOut::RectangleSimpleRounded;
                        b.I32(Mp((rx * sx + ry * sy) / 2));
                    }
                    Rec(tag, b);
                    attrBounds = r.Bounds;
                    EmitShapeAttributes(style, ctm);
                }

                void EmitEllipseShape(const Point2Dd& center, double radX, double radY,
                                      const VectorStyle& style, const Matrix3x3& ctm) {
                    if (!AxisAligned(ctm)) {
                        EmitPathRecord(EllipseSegs(center, radX, radY), style, ctm, true);
                        return;
                    }
                    Point2Dd c = ctm.Transform(center);
                    double rx = radX * std::fabs(ctm.m[0][0]);
                    double ry = radY * std::fabs(ctm.m[1][1]);
                    XarBody b;
                    Coord(b, c);
                    Vec(b, rx, 0);
                    Vec(b, 0, -ry);
                    Rec(XarOut::EllipseSimple, b);
                    attrBounds = Rect2Dd(center.x - radX, center.y - radY, 2 * radX, 2 * radY);
                    EmitShapeAttributes(style, ctm);
                }

                void EmitPolySegs(const std::vector<Point2Dd>& pts, bool closed,
                                  const VectorStyle& style, const Matrix3x3& ctm) {
                    if (pts.size() < 2) return;
                    std::vector<XarPathSeg> segs;
                    segs.push_back({XarPathSeg::Move, {pts[0]}, false});
                    for (size_t i = 1; i < pts.size(); ++i) {
                        segs.push_back({XarPathSeg::Line, {pts[i]}, false});
                    }
                    if (closed) segs.back().closeAfter = true;
                    EmitPathRecord(segs, style, ctm, true);
                }

                // ===== PATHS =====

                // A path record's body: UINT32 count, the verbs, the
                // coordinates straight after them - Xara's layout. (Until
                // 2026-12 the verbs were padded to 4 bytes, which Xara reads
                // as the first coordinate; the plugin's reader still accepts
                // a padded record by its size.)
                void EncodePath(const std::vector<XarPathSeg>& segs, const Matrix3x3& ctm, XarBody& b) const {
                    std::vector<uint8_t> verbs;
                    std::vector<Point2Dd> coords;
                    for (const auto& s : segs) {
                        switch (s.kind) {
                            case XarPathSeg::Move:
                                verbs.push_back(0x06);
                                coords.push_back(ctm.Transform(s.p[0]));
                                break;
                            case XarPathSeg::Line:
                                verbs.push_back(s.closeAfter ? 0x03 : 0x02);
                                coords.push_back(ctm.Transform(s.p[0]));
                                break;
                            case XarPathSeg::Cubic:
                                verbs.push_back(0x04);
                                verbs.push_back(0x04);
                                verbs.push_back(s.closeAfter ? 0x05 : 0x04);
                                coords.push_back(ctm.Transform(s.p[0]));
                                coords.push_back(ctm.Transform(s.p[1]));
                                coords.push_back(ctm.Transform(s.p[2]));
                                break;
                        }
                    }
                    b.U32(static_cast<uint32_t>(verbs.size()));
                    for (uint8_t v : verbs) b.U8(v);
                    for (const auto& c : coords) Coord(b, c);
                }

                void EmitPathRecord(const std::vector<XarPathSeg>& segs, const VectorStyle& style,
                                    const Matrix3x3& ctm, bool fillable) {
                    if (segs.empty()) return;

                    bool filled = fillable && HasVisibleFill(style);
                    bool stroked = HasVisibleStroke(style);

                    // Xara fills even-odd (its default, and what the winding
                    // record's byte 0 says - XARFidelityTest). A non-zero
                    // shape goes by the subpaths that bound its fill
                    // (UltraCanvasVectorFillRule.h); when that drops some
                    // and the shape is outlined, the fill and the full
                    // outline are two objects.
                    if (filled && style.ShapeFillRule != VectorStorage::FillRule::EvenOdd) {
                        bool exact = true;
                        std::vector<XarPathSeg> boundary = NonZeroAsEvenOdd(segs, &exact);
                        if (!exact) warn("XAR export: a non-zero fill whose subpaths cross is written even-odd");
                        if (boundary.size() != segs.size()) {
                            VectorStyle fillOnly = style;
                            fillOnly.ShapeFillRule = VectorStorage::FillRule::EvenOdd;
                            fillOnly.Stroke.reset();
                            EmitPathRecord(boundary, fillOnly, ctm, true);
                            if (stroked) {
                                VectorStyle outlineOnly = style;
                                outlineOnly.Fill = FillData(std::monostate{});
                                EmitPathRecord(segs, outlineOnly, ctm, false);
                            }
                            return;
                        }
                    }
                    uint32_t tag = filled && stroked ? XarOut::PathFilledStroked
                                 : filled           ? XarOut::PathFilled
                                 : stroked          ? XarOut::PathStroked
                                                    : XarOut::Path;

                    XarBody b;
                    EncodePath(segs, ctm, b);
                    Rec(tag, b);
                    // Untransformed extents for object-bounding-box gradients.
                    double minX = 1e300, minY = 1e300, maxX = -1e300, maxY = -1e300;
                    for (const auto& s : segs)
                        for (int i = 0; i < (s.kind == XarPathSeg::Cubic ? 3 : 1); ++i) {
                            minX = std::min(minX, s.p[i].x); maxX = std::max(maxX, s.p[i].x);
                            minY = std::min(minY, s.p[i].y); maxY = std::max(maxY, s.p[i].y);
                        }
                    attrBounds = minX <= maxX ? Rect2Dd(minX, minY, maxX - minX, maxY - minY) : Rect2Dd(0, 0, 0, 0);
                    EmitShapeAttributes(style, ctm);
                }

                // ===== ATTRIBUTES =====

                static bool HasVisibleFill(const VectorStyle& s) {
                    return s.Fill.has_value() &&
                           !std::holds_alternative<std::monostate>(*s.Fill);
                }
                static bool HasVisibleStroke(const VectorStyle& s) {
                    return s.Stroke.has_value() && s.Stroke->Width > 0 &&
                           !std::holds_alternative<std::monostate>(s.Stroke->Fill);
                }

                // Emits the attribute children (fill, line, transparency) of the
                // object record written immediately before.
                void EmitShapeAttributes(const VectorStyle& style, const Matrix3x3& ctm) {
                    Down();
                    uint8_t fillAlpha = 255;

                    if (HasVisibleFill(style)) {
                        const FillData& fill = *style.Fill;
                        if (const Color* c = std::get_if<Color>(&fill)) {
                            fillAlpha = c->a;
                            XarBody b;
                            b.I32(ColourRef(*c));
                            Rec(XarOut::FlatFill, b);
                        } else if (const GradientData* g = std::get_if<GradientData>(&fill)) {
                            EmitGradientFill(*g, ctm, attrBounds);
                        } else if (const PatternData* pat = std::get_if<PatternData>(&fill);
                                   pat && pat->Diamond && EmitDiamondFill(*pat, ctm)) {
                            // TAG_DIAMONDFILL written
                        } else if (const PatternData* pat = std::get_if<PatternData>(&fill);
                                   pat && pat->Fractal && EmitFractalFill(*pat, ctm)) {
                            // TAG_FRACTALFILL written
                        } else if (const PatternData* pat = std::get_if<PatternData>(&fill);
                                   pat && BitmapFillImage(*pat) && EmitBitmapFill(*pat, ctm)) {
                            // TAG_BITMAPFILL written
                        } else {
                            warn("XAR export: pattern/reference fills are not supported, "
                                 "filling flat black");
                            XarBody b;
                            b.I32(ColourRef(Color(0, 0, 0, 255)));
                            Rec(XarOut::FlatFill, b);
                        }
                    } else {
                        Rec(XarOut::FlatFillNone);
                    }

                    if (HasVisibleStroke(style)) {
                        const StrokeData& st = *style.Stroke;
                        Color sc(0, 0, 0, 255);
                        if (const Color* c = std::get_if<Color>(&st.Fill)) {
                            sc = *c;
                        } else {
                            warn("XAR export: non-solid stroke paint replaced with black");
                        }
                        XarBody lc;
                        lc.I32(ColourRef(sc));
                        Rec(XarOut::LineColour, lc);

                        XarBody lw;
                        lw.I32(Mp(st.Width * AvgScale(ctm)));
                        Rec(XarOut::LineWidth, lw);

                        uint8_t cap = st.LineCap == StrokeLineCap::Round ? 1
                                    : st.LineCap == StrokeLineCap::Square ? 2 : 0;
                        XarBody cb1; cb1.U8(cap); Rec(XarOut::StartCap, cb1);
                        XarBody cb2; cb2.U8(cap); Rec(XarOut::EndCap, cb2);

                        uint8_t join = st.LineJoin == StrokeLineJoin::Round ? 1
                                     : st.LineJoin == StrokeLineJoin::Bevel ? 2 : 0;
                        XarBody jb; jb.U8(join); Rec(XarOut::JoinStyle, jb);

                        XarBody mb;
                        mb.I32(static_cast<int32_t>(st.MiterLimit * 65536.0f));
                        Rec(XarOut::MitreLimit, mb);

                        if (!st.DashArray.empty()) {
                            XarBody db;
                            db.I32(DashRef(st.DashArray, AvgScale(ctm)));
                            Rec(XarOut::DashStyle, db);
                        }
                        // INT32 reference, FIXED16 width and height scale.
                        auto arrowRecord = [&](const ArrowheadData& a, uint32_t tag) {
                            if (!a.IsSet() || NativeArrowRef(a.Kind) == 0) return;
                            const int32_t size = static_cast<int32_t>(std::lround(a.Scale * kXaraDefaultArrowSize * 65536.0f));
                            XarBody ab; ab.I32(NativeArrowRef(a.Kind)); ab.I32(size); ab.I32(size);
                            Rec(tag, ab);
                        };
                        arrowRecord(st.StartArrow, XarOut::ArrowHead);
                        arrowRecord(st.EndArrow, XarOut::ArrowTail);
                        const float strokeOpacity = style.StrokeOpacity * st.Opacity;
                        if (strokeOpacity < 0.999f) {
                            XarBody lt;
                            lt.U8(LevelByte(1.0 - strokeOpacity));
                            lt.U8(1);
                            Rec(XarOut::LineTransparency, lt);
                        }
                    } else {
                        Rec(XarOut::LineColourNone);
                    }

                    EmitTransparency(style, ctm, fillAlpha);
                    EmitFeather(ctm);
                    Up();
                }

                // A gradient point in document space: bounding-box units
                // resolve against the object's extents, then the gradient's
                // own transform and the CTM apply.
                static Point2Dd GradientPoint(const Point2Dd& p, GradientUnits units,
                                              const std::optional<Matrix3x3>& gradTransform,
                                              const Rect2Dd& bounds, const Matrix3x3& ctm) {
                    Point2Dd q = gradTransform ? gradTransform->Transform(p) : p;
                    if (units == GradientUnits::ObjectBoundingBox)
                        q = Point2Dd(bounds.x + q.x * bounds.width, bounds.y + q.y * bounds.height);
                    return ctm.Transform(q);
                }

                // Two-stop records for two stops; the multistage variants carry
                // the inner stops as (position, colour) pairs.
                void EmitStops(XarBody& b, const std::vector<GradientStop>& stops, bool multistage) {
                    Color c0(0, 0, 0, 255), c1(255, 255, 255, 255);
                    if (!stops.empty()) { c0 = stops.front().color; c1 = stops.back().color; }
                    b.I32(ColourRef(c0));
                    b.I32(ColourRef(c1));
                    if (multistage) {
                        b.I32(static_cast<int32_t>(stops.size() - 2));
                        for (size_t i = 1; i + 1 < stops.size(); ++i) {
                            b.F64(stops[i].position);
                            b.I32(ColourRef(stops[i].color));
                        }
                    }
                }

                // The fractal's parameters as Xara keeps them: seed,
                // graininess, gravity, squash (FIXED16), dots per inch over
                // the tile, tileable.
                static void FractalTail(XarBody& b, const FractalParameters& f, double tileWidthPt) {
                    auto fixed16 = [](double v) { return static_cast<int32_t>(std::lround(v * 65536.0)); };
                    b.I32(static_cast<int32_t>(f.Seed));
                    b.I32(fixed16(f.Graininess));
                    b.I32(fixed16(f.Gravity));
                    b.I32(fixed16(f.Squash));
                    const double inches = tileWidthPt / 72.0;
                    b.I32(static_cast<int32_t>(std::clamp(inches > 1e-6 ? f.Resolution / inches : 96.0, 8.0, 2400.0)));
                    b.U8(1);
                }

                // TAG_FRACTALFILL: a fractal cloud Xara makes again from its
                // parameters, on the tile's three points.
                bool EmitFractalFill(const PatternData& p, const Matrix3x3& ctm) {
                    Point2Dd tl, tr, bl;
                    if (!p.Fractal || !PatternTileCorners(p, attrBounds, tl, tr, bl)) return false;
                    const Point2Dd br(bl.x + tr.x - tl.x, bl.y + tr.y - tl.y);
                    XarBody b;
                    Coord(b, ctm.Transform(bl));
                    Coord(b, ctm.Transform(br));
                    Coord(b, ctm.Transform(tl));
                    b.I32(ColourRef(p.Fractal->StartColour));
                    b.I32(ColourRef(p.Fractal->EndColour));
                    FractalTail(b, *p.Fractal, std::hypot(br.x - bl.x, br.y - bl.y) * AvgScale(ctm));
                    Rec(XarOut::FractalFill, b);
                    return true;
                }

                // TAG_DIAMONDFILL (TAG_SQUAREFILLMULTISTAGE with more than
                // two stops): the centre and the middles of two sides of the
                // picture's parallelogram, the stops, a neutral profile; and
                // whether it repeats.
                bool EmitDiamondFill(const PatternData& p, const Matrix3x3& ctm) {
                    Point2Dd tl, tr, bl;
                    if (!p.Diamond || p.Diamond->empty() || !PatternTileCorners(p, attrBounds, tl, tr, bl)) return false;
                    const Point2Dd a((tr.x - tl.x) / 2, (tr.y - tl.y) / 2), b((bl.x - tl.x) / 2, (bl.y - tl.y) / 2);
                    const Point2Dd c(tl.x + a.x + b.x, tl.y + a.y + b.y);
                    const bool multi = p.Diamond->size() > 2;
                    XarBody body;
                    Coord(body, ctm.Transform(c));
                    Coord(body, ctm.Transform(Point2Dd(c.x + a.x, c.y + a.y)));
                    Coord(body, ctm.Transform(Point2Dd(c.x + b.x, c.y + b.y)));
                    EmitStops(body, *p.Diamond, multi);
                    body.F64(0.0);   // profile bias
                    body.F64(0.0);   // profile gain
                    Rec(multi ? XarOut::DiamondFillMultistage : XarOut::DiamondFill, body);
                    Rec(p.Extend == PatternExtend::Repeat ? XarOut::FillRepeating : XarOut::FillNonRepeating);
                    return true;
                }

                // TAG_BITMAPFILL: the picture's tile as Xara's three points
                // (bottom-left, bottom-right, top-left) and the bitmap.
                bool EmitBitmapFill(const PatternData& p, const Matrix3x3& ctm) {
                    Point2Dd tl, tr, bl;
                    if (!PatternTileCorners(p, attrBounds, tl, tr, bl)) return false;
                    const int32_t ref = BitmapRef(*BitmapFillImage(p));
                    if (ref == 0) return false;
                    const Point2Dd br(bl.x + tr.x - tl.x, bl.y + tr.y - tl.y);
                    XarBody b;
                    Coord(b, ctm.Transform(bl));
                    Coord(b, ctm.Transform(br));
                    Coord(b, ctm.Transform(tl));
                    b.I32(ref);
                    b.F64(0.0);   // profile bias
                    b.F64(0.0);   // profile gain
                    Rec(XarOut::BitmapFill, b);
                    Rec(p.Extend == PatternExtend::Repeat ? XarOut::FillRepeating : XarOut::FillNonRepeating);
                    return true;
                }

                void EmitGradientFill(const GradientData& g, const Matrix3x3& ctm, const Rect2Dd& bounds) {
                    if (const LinearGradientData* lg = std::get_if<LinearGradientData>(&g)) {
                        const bool multi = lg->Stops.size() > 2;
                        XarBody b;
                        Coord(b, GradientPoint(lg->Start, lg->Units, lg->Transform, bounds, ctm));
                        Coord(b, GradientPoint(lg->End, lg->Units, lg->Transform, bounds, ctm));
                        EmitStops(b, lg->Stops, multi);
                        Rec(multi ? XarOut::LinearFillMultistage : XarOut::LinearFill, b);
                    } else if (const RadialGradientData* rg = std::get_if<RadialGradientData>(&g)) {
                        const bool multi = rg->Stops.size() > 2;
                        XarBody b;
                        Coord(b, GradientPoint(rg->Center, rg->Units, rg->Transform, bounds, ctm));
                        Coord(b, GradientPoint(Point2Dd(rg->Center.x + rg->Radius, rg->Center.y), rg->Units, rg->Transform, bounds, ctm));
                        EmitStops(b, rg->Stops, multi);
                        Rec(multi ? XarOut::CircularFillMultistage : XarOut::CircularFill, b);
                    } else if (const ConicalGradientData* cg = std::get_if<ConicalGradientData>(&g)) {
                        const bool multi = cg->Stops.size() > 2;
                        const double a = cg->StartAngle * M_PI / 180.0;
                        const double r = cg->Units == GradientUnits::ObjectBoundingBox ? 0.5
                                       : std::max(1.0, std::max(bounds.width, bounds.height) / 2.0);
                        XarBody b;
                        Coord(b, GradientPoint(cg->Center, cg->Units, cg->Transform, bounds, ctm));
                        Coord(b, GradientPoint(Point2Dd(cg->Center.x + r * std::cos(a), cg->Center.y + r * std::sin(a)),
                                               cg->Units, cg->Transform, bounds, ctm));
                        EmitStops(b, cg->Stops, multi);
                        Rec(multi ? XarOut::ConicalFillMultistage : XarOut::ConicalFill, b);
                    } else {
                        warn("XAR export: mesh gradients are not supported, filling flat with grey");
                        XarBody b;
                        b.I32(ColourRef(Color(128, 128, 128, 255)));
                        Rec(XarOut::FlatFill, b);
                    }
                }

                // ===== TEXT =====

                struct TextChunkStyle {
                    std::string family;
                    float size = 12.0f;
                    bool bold = false, italic = false, underline = false;
                };

                static TextChunkStyle ResolveChunkStyle(const VectorTextStyle& s,
                                                        const VectorTextStyle& base) {
                    TextChunkStyle out;
                    out.family = s.FontFamily.empty() ? base.FontFamily : s.FontFamily;
                    out.size = s.FontSize > 0 ? s.FontSize : base.FontSize;
                    out.bold = s.Weight == FontWeight::Bold || s.Weight == FontWeight::ExtraBold;
                    out.italic = s.Slant != FontSlant::Normal;
                    out.underline = s.Underline;
                    return out;
                }

                void EmitTextStyleDelta(const TextChunkStyle& want, TextChunkStyle& have) {
                    if (want.family != have.family && !want.family.empty()) {
                        XarBody b;
                        b.I32(FontRef(want.family));
                        Rec(XarOut::TextFontTypeface, b);
                    }
                    if (want.size != have.size && want.size > 0) {
                        XarBody b;
                        b.I32(Mp(want.size));
                        Rec(XarOut::TextFontSize, b);
                    }
                    if (want.bold != have.bold) Rec(want.bold ? XarOut::TextBoldOn : XarOut::TextBoldOff);
                    if (want.italic != have.italic) Rec(want.italic ? XarOut::TextItalicOn : XarOut::TextItalicOff);
                    if (want.underline != have.underline) {
                        Rec(want.underline ? XarOut::TextUnderlineOn : XarOut::TextUnderlineOff);
                    }
                    have = want;
                }

                void EmitText(const VectorText& text, const VectorStyle& style,
                              const Matrix3x3& ctm) {
                    XarBody sb;
                    if (AxisAligned(ctm)) {
                        Coord(sb, ctm.Transform(text.Position));
                        sb.U32(0);
                        Rec(XarOut::TextStorySimple, sb);
                    } else {
                        // Turned or skewed: a complex story, whose matrix (a-d
                        // as FIXED16, e,f the story's start in millipoints)
                        // takes the place of the simple story's position. The
                        // linear part flips between Y down and Xara's Y up.
                        auto fixed16 = [](double v) { return static_cast<int32_t>(std::lround(v * 65536.0)); };
                        sb.I32(fixed16(ctm.m[0][0]));
                        sb.I32(fixed16(-ctm.m[1][0]));
                        sb.I32(fixed16(-ctm.m[0][1]));
                        sb.I32(fixed16(ctm.m[1][1]));
                        Coord(sb, ctm.Transform(text.Position));
                        sb.U32(0);
                        Rec(XarOut::TextStoryComplex, sb);
                    }
                    Down();

                    switch (text.BaseStyle.Anchor) {
                        case TextAnchor::Middle: Rec(XarOut::TextJustificationCentre); break;
                        case TextAnchor::End: Rec(XarOut::TextJustificationRight); break;
                        default: Rec(XarOut::TextJustificationLeft); break;
                    }

                    Color tc(0, 0, 0, 255);
                    if (style.Fill.has_value()) {
                        if (const Color* c = std::get_if<Color>(&*style.Fill)) tc = *c;
                    }
                    XarBody fb;
                    fb.I32(ColourRef(tc));
                    Rec(XarOut::FlatFill, fb);
                    Rec(XarOut::LineColourNone);
                    EmitTransparency(style, ctm, tc.a);
                    EmitFeather(ctm);

                    TextChunkStyle storyState;   // reader defaults
                    storyState.size = 0;         // force explicit size on first delta
                    TextChunkStyle baseState = ResolveChunkStyle(text.BaseStyle, text.BaseStyle);
                    EmitTextStyleDelta(baseState, storyState);

                    // Flatten spans into lines. A line starts at each '\n' in a
                    // span's text and at each span placed on a lower baseline
                    // than the line before it - the way ArtCreator's text
                    // editor (and the XAR and SVG readers) give every line
                    // after the first: its first span carries the line's
                    // Position, with no '\n' anywhere. A gap of more than one
                    // line spacing keeps the empty lines in between.
                    //
                    // Each line keeps its baseline (lineYs, document units),
                    // written as TAG_TEXT_LINE_INFO's step from the line
                    // before, and the spacing itself as the story's
                    // TAG_TEXT_LINESPACE_RATIO, as Xara writes them both
                    // (text_test_2.xar: a ratio of 1.2, steps of 1.2 times
                    // the font size). Without them the reader spaced the
                    // lines 1.15 times the font size, not the text's own.
                    struct Chunk { std::string text; TextChunkStyle style; };
                    std::vector<std::vector<Chunk>> lines(1);
                    const double lineRatio = text.BaseStyle.LineHeight > 0.0f ? text.BaseStyle.LineHeight : 1.2;
                    const double lineAdvance = std::max(1.0f, text.BaseStyle.FontSize) * lineRatio;
                    double lineY = text.Position.y;
                    std::vector<double> lineYs{lineY};
                    for (const auto& span : text.Spans) {
                        TextChunkStyle cs = ResolveChunkStyle(span.Style, text.BaseStyle);
                        if (span.Position.has_value() && span.Position->y - lineY > 1e-6) {
                            const double gap = span.Position->y - lineY;
                            const double steps = std::round(gap / lineAdvance);
                            const int count = static_cast<int>(std::clamp(steps, 1.0, 1000.0));
                            // The empty lines in between share the gap evenly;
                            // the span's own line sits exactly where it is.
                            for (int i = 1; i <= count; ++i) {
                                lines.emplace_back();
                                lineYs.push_back(i == count ? span.Position->y : lineY + gap * i / count);
                            }
                            lineY = span.Position->y;
                        }
                        std::string piece;
                        for (char ch : span.Text) {
                            if (ch == '\n') {
                                if (!piece.empty()) lines.back().push_back({piece, cs});
                                piece.clear();
                                lines.emplace_back();
                                lineY += lineAdvance;
                                lineYs.push_back(lineY);
                            } else {
                                piece.push_back(ch);
                            }
                        }
                        if (!piece.empty()) lines.back().push_back({piece, cs});
                    }

                    {
                        XarBody rb;
                        rb.I32(static_cast<int32_t>(std::lround(lineRatio * 65536.0)));
                        Rec(XarOut::TextLineSpaceRatio, rb);
                    }

                    // A simple story's lines are placed on the page, so their
                    // steps carry the drawing's vertical scale; a complex
                    // story's matrix carries it for them.
                    const double stepScale = AxisAligned(ctm) ? ctm.m[1][1] : 1.0;
                    for (size_t li = 0; li < lines.size(); ++li) {
                        const auto& line = lines[li];
                        Rec(XarOut::TextLine);
                        Down();
                        {
                            // Width and ascent 0, as Xara writes them for an
                            // empty line: a reader measures the line itself.
                            // The step is negative going down (Y up).
                            const double step = li == 0 ? 0.0 : (lineYs[li] - lineYs[li - 1]) * stepScale;
                            XarBody ib;
                            ib.I32(0);
                            ib.I32(0);
                            ib.I32(-Mp(step));
                            Rec(XarOut::TextLineInfo, ib);
                        }
                        TextChunkStyle lineState = storyState;
                        for (const auto& chunk : line) {
                            EmitTextStyleDelta(chunk.style, lineState);
                            XarBody b;
                            b.Utf16(chunk.text);
                            Rec(XarOut::TextString, b);
                        }
                        Rec(XarOut::TextEOL);
                        Up();
                    }

                    Up();
                }
            };
        }   // anonymous namespace

        bool XARConverter::Impl::ExportToFile(
                const VectorDocument& document,
                const std::string& filename,
                const ConversionOptions& options,
                const XARConversionOptions& xarOptions) {
            return ExportPagesToFile({&document}, filename, options, xarOptions);
        }

        bool XARConverter::Impl::ExportPagesToFile(
                const std::vector<const VectorDocument*>& pages,
                const std::string& filename,
                const ConversionOptions& options,
                const XARConversionOptions& xarOptions) {

            auto data = ExportPagesToMemory(pages, options, xarOptions);
            if (data.empty()) return false;

            // Staged: the drawing goes to a temporary file beside the target and
            // replaces it only once complete, so a write that fails partway (a
            // full disk, a dropped network share) leaves the file that was there.
            const std::string failure = UltraCanvas::WriteFileAtomically(
                    filename, [&data](const std::string& staged) -> std::string {
                errno = 0;
                std::ofstream file(UltraCanvas::PathFromUtf8(staged), std::ios::binary);
                if (!file.is_open())
                    return "Failed to create XAR file: " + UltraCanvas::FileWriteFailureReason(staged, errno);
                file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
                file.close();
                if (!file)
                    return "Failed to write XAR file: " + UltraCanvas::FileWriteFailureReason(staged, errno);
                return std::string();
            });
            if (!failure.empty()) {
                LogWarning(failure);
                return false;
            }
            return true;
        }

        std::vector<uint8_t> XARConverter::Impl::ExportToMemory(
                const VectorDocument& document,
                const ConversionOptions& options,
                const XARConversionOptions& xarOptions) {

            currentOptions = options;
            currentXarOptions = xarOptions;
            exportState.Reset();

            XarEmitter emitter({&document}, [this](const std::string& msg) { LogWarning(msg); },
                               xarOptions.PreserveEffects);
            auto data = emitter.Build();
            ReportProgress(1.0f);
            return data;
        }

        std::vector<uint8_t> XARConverter::Impl::ExportPagesToMemory(
                const std::vector<const VectorDocument*>& pages,
                const ConversionOptions& options,
                const XARConversionOptions& xarOptions) {

            currentOptions = options;
            currentXarOptions = xarOptions;
            exportState.Reset();

            XarEmitter emitter(pages, [this](const std::string& msg) { LogWarning(msg); },
                               xarOptions.PreserveEffects);
            auto data = emitter.Build();
            ReportProgress(1.0f);
            return data;
        }

    } // namespace VectorConverter
} // namespace UltraCanvas