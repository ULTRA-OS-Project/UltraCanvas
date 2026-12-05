# UltraCanvasXAR Documentation

## Contents

- [Overview](#overview)
- [Where the format comes from](#where-the-format-comes-from)
- [Class Hierarchy](#class-hierarchy)
- [Features](#features)
- [Header Include](#header-include)
- [Class Reference](#class-reference)
  - [Format Constants](#format-constants)
  - [Coordinate Helper](#coordinate-helper)
  - [Key Enumerations](#key-enumerations)
  - [XARMatrix](#xarmatrix)
  - [XARDocument](#xardocument)
  - [How colours resolve](#how-colours-resolve)
  - [Two attributes that are easy to read wrong](#two-attributes-that-are-easy-to-read-wrong)
  - [XARNode](#xarnode)
  - [UltraCanvasXARElement](#ultracanvasxarelement)
  - [UltraCanvasXARPlugin](#ultracanvasxarplugin)
  - [XARElementBuilder](#xarelementbuilder)
- [XAR Converter (`UltraCanvasXARConverter.h`)](#xar-converter-ultracanvasxarconverterh)
  - [Writing XAR files](#writing-xar-files)
  - [Filer thumbnails](#filer-thumbnails)
- [Examples](#examples)
  - [Example 1: Loading and Displaying a XAR File](#example-1-loading-and-displaying-a-xar-file)
  - [Example 2: Click-to-Fullscreen Handler with Zoom](#example-2-click-to-fullscreen-handler-with-zoom)
  - [Example 3: Hover Highlight + Click-to-Open](#example-3-hover-highlight--click-to-open)
  - [Example 4: Building an Element with `XARElementBuilder`](#example-4-building-an-element-with-xarelementbuilder)
  - [Example 5: Registering the Plugin and Inspecting the Document](#example-5-registering-the-plugin-and-inspecting-the-document)
- [Best Practices](#best-practices)
- [See Also](#see-also)

## Overview

The `UltraCanvasXARElement` is a UI element that loads and renders **Xara vector graphics** (`.xar`, `.web`, `.wix`) inside an UltraCanvas window. It is part of the `UltraCanvasXARPlugin`, which parses the binary Xara record stream (per the Xara Format Specification, Appendix A) into an in-memory tree of `XARNode` objects — spreads, layers, groups, paths, regular shapes (rectangles, ellipses, polygons), text stories, bitmaps and effect nodes — and then plays that tree back through the standard `IRenderContext`. Coordinates are stored internally in millipoints (1/72000 inch) and converted to pixels at render time.

XAR support is **implemented**: the document structure and every core renderable node (paths, rectangles, ellipses, polygons, groups, layers, text stories, bitmaps) parse and render, along with flat / gradient / bitmap / contone fills, soft shadows, line attributes, transparency and the attribute stack. The one documented gap is at the top end of the format — the higher-level effect nodes `XARBlendNode`, `XARMouldNode`, `XARBevelNode`, `XARContourNode`, `XARFeatherNode` and `XARLiveEffectNode` are parsed into the tree but have limited or no visual rendering, so a file that leans on them draws its geometry without the effect rather than failing to open. The element exposes a multi-page API (`GetPageCount` / `GetCurrentPage` / `SetCurrentPage` / `onPageChanged` — one page per spread) and viewport handling with a uniform `scale` plus an aspect-ratio flag; there is **no `CDRFitMode`-style fit-mode enum**. The demo's XAR page (`DemoApp/UltraCanvasXARExamples.cpp`) shows all four shipped samples from `media/vector/XAR/` (`Midget.xar`, `Apple5.xar`, `Backside.xar`, and `text_test_2.xar` - a Designer Pro X19 text page with a numbered list on its tab ruler and a diamond-filled ball) with a fullscreen viewer, page navigation and zoom.

**Version:** 1.0.0  
**Header:** `Plugins/Vector/XAR/UltraCanvasXARPlugin.h`  
**Namespace:** `UltraCanvas`  
**Base Class:** `UltraCanvasUIElement` (the plugin class derives from `IGraphicsPlugin`)

## Where the format comes from

The Xara file format is the successor of the ArtWorks vector graphics file
format. ArtWorks is a powerful vector graphics editor for RISC OS, the
operating system of the 32-bit ARM machines — RISC OS was the first OS that
ran on ARM CPUs. Two things set ArtWorks apart: its ultra-fast CPU-based
vector graphics rendering, and its user-friendly user interface. It was later
ported to Windows, where it got the name Xara.

- [ArtWorks](https://en.wikipedia.org/wiki/ArtWorks) (Wikipedia)
- [Xara Designer Pro+](https://en.wikipedia.org/wiki/Xara_Designer_Pro%2B) (Wikipedia)

The demo's XAR page carries the same note, with both links clickable.

## Class Hierarchy

```
UltraCanvasUIElement
    └── UltraCanvasXARElement

IGraphicsPlugin
    └── UltraCanvasXARPlugin

XARNode
    ├── XARGroupNode
    ├── XARPathNode
    ├── XARRectangleNode
    ├── XAREllipseNode
    ├── XARPolygonNode
    ├── XARTextStoryNode / XARTextLineNode / XARTextStringNode
    ├── XARLayerNode / XARSpreadNode / XARChapterNode / XARPageNode
    ├── XARBitmapNode
    └── XARShadowNode / XARBevelNode / XARContourNode / XARBlendNode /
        XARMouldNode / XARClipViewNode / XARFeatherNode / XARLiveEffectNode / XARBrushNode
```

The element owns an `XARDocument`, which parses the file into the `XARNode` tree (rooted at `XARDocument::GetRoot()`) and renders it via `XARDocument::Render()`.

## Features

- Xara `.xar` format parsing (the plugin also advertises `web` and `wix` extensions)
- Binary record stream parsing per the official Xara spec (Appendix A tag values), including zlib-compressed sections
- Vector paths (filled / stroked / filled-stroked, absolute and relative encodings)
- Regular shapes: rectangles (simple/rounded/stellated variants), ellipses, polygons
- Document structure: spreads, chapters, layers (visibility / guide handling), pages
- Fills: flat, linear / circular / elliptical / conical gradients, diamond, three-colour, four-colour, bitmap, contone bitmap, fractal and noise (`XARFillType`), including multistage gradient stops
- Transparency attributes with composition modes (`XARTransparencyMix`)
- Line attributes: width, colour, caps, joins, mitre limit, dash patterns, arrowheads
- Text stories, lines and strings with font / size / style / justification attributes (`XARTextAttribute`)
- Embedded bitmaps (JPEG / PNG / BMP / GIF / 8bpp / XPE) and named colour, font, arrow and dash definitions
- Uniform scaling and aspect-ratio-preserving display through the UI element
- Registers with `UltraCanvasGraphicsPluginRegistry` for extension-based file dispatch

> Effect nodes (blend, mould, bevel, contour, feather, live effect, brush) are captured during parsing but are not yet fully rendered — treat rendering of these as work in progress.

## Header Include

```cpp
#include "Plugins/Vector/XAR/UltraCanvasXARPlugin.h"
```

## Class Reference

### Format Constants

```cpp
namespace XARConstants {
    constexpr uint32_t MAGIC_XARA = 0x41524158;        // "XARA" little-endian
    constexpr uint32_t MAGIC_SIGNATURE = 0x0A0DA3A3;
    constexpr float MILLIPOINTS_PER_INCH = 72000.0f;
    constexpr float MILLIPOINTS_TO_PIXELS = 72.0f / 72000.0f;
}
```

### Coordinate Helper

```cpp
// Convert a millipoint coordinate to pixels at the given scale.
inline Point2Dd MillipointsToPixels(const Point2Di& mp, float scale = 1.0f);
```

### Key Enumerations

```cpp
enum class XARPathVerb : uint8_t { MoveTo = 6, LineTo = 2, BezierTo = 4, ClosePath = 1 };

enum class XARFillType {
    NoneFill, Flat, LinearGradient, CircularGradient, EllipticalGradient,
    ConicalGradient, Diamond, ThreeColour, FourColour,
    Bitmap, ContoneBitmap, Fractal, Noise
};

enum class XARFillRepeat { NonRepeating, Repeating, RepeatingInverted, RepeatingExtra };
enum class XARFillEffect { Fade, Rainbow, AltRainbow };

enum class XARTransparencyType {
    NoTrans, Flat, LinearGradient, CircularGradient, EllipticalGradient,
    ConicalGradient, Diamond, ThreeColour, FourColour, Bitmap, Fractal, Noise
};

enum class XARTransparencyMix {
    NoMix = 0, Mix = 1, Stained = 2, Bleach = 3, Contrast = 4,
    Saturation = 5, Darken = 6, Lighten = 7, Brightness = 8,
    Luminosity = 9, Hue = 10
};

enum class XARWindingRule { EvenOdd, NonZero };   // TAG_WINDINGRULE byte 0 is EvenOdd (see below)

enum class XARNodeType {
    Document, Chapter, Spread, Layer, Page,
    Group, Path, Rectangle, Ellipse, Polygon,
    Text, TextStory, TextLine, TextString,
    Bitmap, ContonedBitmap,
    Blend, Mould, Bevel, Contour, Shadow,
    ClipView, Feather, LiveEffect, Brush, Unknown,
    ClipViewMarker, ContourSteps, Blender, MouldPath, MouldGroup, BevelInk,
    Extrude,   // TAG_EXTRUDE: a shape turned in 3D (see "3D extrude" below)
    Skipped    // an unknown atomic record: its subtree, read, never drawn
};
```

> `XARTag` (in the same header) and `VectorConverter::XARTags` (in `UltraCanvasXARConverter.h`) enumerate the full set of Xara record tag IDs from Appendix A; you rarely touch these directly unless extending the parser.

### XARMatrix

A 2x3 affine transform stored with `double` components; translation (`e`, `f`) is in millipoints.

```cpp
struct XARMatrix {
    double a = 1.0, b = 0.0;
    double c = 0.0, d = 1.0;
    double e = 0.0, f = 0.0;   // translation in millipoints

    XARMatrix();
    XARMatrix(double a_, double b_, double c_, double d_, double e_, double f_);

    bool IsIdentity() const;
    void ApplyToContext(IRenderContext* ctx) const;
    Point2Di Transform(const Point2Di& coord) const;
};
```

### XARDocument

Owns the parsed node tree and the reusable definition tables (colours, bitmaps, fonts, arrows, dashes). The `UltraCanvasXARElement` constructs and drives this for you; you only need it directly via `GetDocument()` for inspection.

```cpp
class XARDocument {
public:
    XARDocument();
    ~XARDocument();

    bool LoadFromFile(const std::string& filepath);
    bool LoadFromMemory(const uint8_t* data, size_t size);

    float GetWidth() const;
    float GetHeight() const;
    Rect2Dd GetViewBox() const;          // Rect2Dd(0, 0, width, height)

    XARNodePtr GetRoot() const;

    XARColorDefinition*  GetColor(int32_t ref);
    XARBitmapDefinition* GetBitmap(int32_t ref);
    XARFontDefinition*   GetFont(int32_t ref);
    XARArrowDefinition*  GetArrow(int32_t ref);
    XARDashDefinition*   GetDash(int32_t ref);
    Color ResolveColorRef(int32_t ref);

    void Render(IRenderContext* ctx, float scale = 1.0f);

    const std::string& GetProducer() const;
    const std::string& GetProducerVersion() const;
    const std::string& GetProducerBuild() const;
    const std::string& GetFileType() const;

    // Parse diagnostics — filled during LoadFromFile / LoadFromMemory
    struct XARParseDiagnostics {
        size_t recordCount;                                 // records dispatched
        std::unordered_map<uint32_t, size_t> unhandledTags; // tag value -> occurrences
        std::vector<std::string> warnings;                  // structural problems
    };
    const XARParseDiagnostics& GetDiagnostics() const;
};
```

#### Parse Diagnostics & Triage

The format is larger than any one reader covers, so a file can still display
partially or incorrectly — the effect nodes above are the usual reason.
`GetDiagnostics()` is how such a file is triaged after a load (successful or
not):

- `unhandledTags` — record types the parser consumed without acting on. A
  file that leans on one of these needs the matching record handler
  implemented; tag values are the Xar Format Specification, Appendix A.
- `warnings` — structural parse problems (bad signature, truncated record,
  failed decompression). These are parser defects or corrupt files.
- `recordCount` — how much of the file was walked before parsing stopped.
- `atomicRecordsHidden` — unknown records the file itself lists as atomic
  (`TAG_ATOMICTAGS`), see *Unknown records* below.

`Tests/XARProbeTest` (built with `-DBUILD_TESTS=ON` whenever the XAR plugin
target exists) runs this triage from the command line: it prints the node
tree by type, the unhandled tags and the warnings for the repo's `media/vector/XAR/`
samples or for any `.xar` files passed as arguments — the first thing to run
on a file that renders wrong. With `--render <dir>` it writes two pictures per
file: `<stem>.png`, the plugin's own renderer (what `UltraCanvasXARElement`
draws), and `<stem>-model.png`, the file read by the Vector plugin's
`XARConverter` into a `VectorDocument` and drawn by the vector renderer — what
the Filer's preview pane, the media viewer and ArtCreator show — with the
converter's "approximated or dropped" report printed beside it. The two differ
where one of them approximates.

#### Unknown records

Newer Xara writers add records the published specification does not have. The
file says which of them are *atomic* - their children are part of the record
and mean nothing drawn on their own - in `TAG_ATOMICTAGS`. An unknown atomic
record becomes an `XARNodeType::Skipped` node: its subtree is still read,
because definitions inside it are referred to from outside (a paragraph style
carries the font and colour definitions its text uses), but neither renderer
draws it. The children of any other unknown record stay in the scope the
record is in. Before 2026-12 both kinds handed their children to whatever
object came before them, so a MAGIX Designer 3D extrude drew its shape inside
the mould ahead of it.

#### 3D extrude

MAGIX Photo & Graphic Designer 16 writes its 3D extrude as records the
specification does not have; they were read off a Designer file against
Xara's own PDF export of it, which clips each extruded object's bitmap with
the turned outline - the reference geometry:

| Tag | Body | Meaning |
|---|---|---|
| `TAG_EXTRUDE = 4301` | MATRIX | the object; scales and places the turned shape |
| `TAG_EXTRUDE_ROTATE_X / _Y / _Z = 4143 / 4144 / 4145` | INT32 | the turn, whole degrees |
| `TAG_EXTRUDE_DEPTH = 4302` | INT32 | the extrusion's depth (kept, not drawn) |
| `TAG_EXTRUDE_SOURCE = 4148` | none | holds the flat shape that is turned |

The shape is turned about its own centre - Z, then Y, then X - and seen
straight on, so the turn is a 2D affine map (`XARExtrudeNode::projection`).
The source sits in spread coordinates, so the matrix places its centre plus
the spread margin (`TAG_SPREADINFORMATION`). The face is lit from the viewer:
its colours are scaled by how squarely it faces the eye, which reproduced
Xara's colour exactly (a green turned 34 and 43 degrees came out at 0.606 of
itself in both). The side walls are not drawn; in the files seen they are a
hair's breadth, and Xara's lighting of them is not known. The records
4303 - 4315 in the same scope (lighting, by their values) stay unhandled.

`Tests/XARFidelityTest` covers the other half of "parses fine, looks wrong":
it checks that the samples' colours, winding rules and text kerns resolve to
what Xara itself draws.

### How colours resolve

A `TAG_DEFINECOMPLEXCOLOUR` record opens with the RGB triple Xara itself puts
on screen for that colour — already run through the colour model and, for
Tint / Shade / Linked colours, through the whole parent chain — and that
triple is what the renderer paints. The record's colour model, type, parent
reference and four `<ColourDescription>` components are parsed alongside it as
the file's colour definition, for callers that edit or re-write colours rather
than paint them.

Do not repaint from those components. They are absolute coordinates only for
Normal colours; for a Shade they are two *signed* parameters relative to the
parent, so treating them as absolute drives the colour towards black. And even
for Normal colours they only ever reproduce the stored triple (RGB, HSV and
greyscale) or fail to (CMYK, whose screen appearance comes from Xara's
separation tables — the naive `(1-ink)(1-K)` conversion is up to 38/255 off on
the bundled samples).

### Two attributes that are easy to read wrong

**Winding rule.** Xara fills paths by the **even-odd** rule, and that is the
default here — a path with no `TAG_WINDINGRULE` record in scope still fills
the way Xara draws it. Do not assume non-zero: Xara writes each subpath of a
glyph outline in the same direction, so under non-zero a letter's counters
fill solid instead of punching through (the "B" and "9" on `Midget.xar`'s
number plate). Byte 0 on the record, the value both samples use throughout,
is the even-odd rule. The Vector plugin's XAR converter carries it into the model (`VectorStyle::ShapeFillRule`), and writes a non-zero shape as the subpaths that bound its fill, since Xara fills even-odd (see *Fill rule* in [UltraCanvasVectorConverters](UltraCanvasVectorConverters.md)).

**Text kerns.** `TAG_TEXT_KERN`'s eight bytes are *not* a `Coord`. Only the
first INT32 is the kern, in millipoints, and it is horizontal; applying the
second as a Y offset puts a visible step in the middle of a line of text.

Known renderer gaps (parse succeeds, display is approximate): conical
gradients fall back to a linear ramp (cairo
has no such primitive), fractal /
noise fills fall back to simplified paints, transparency tiling modes are
treated as flat, brush strokes render as plain lines, and some text layout remains
approximate (explicit tab stops and ruler indents are not applied; lines,
justification — full justification included — kerns, list indents and
Xara's own per-line baseline steps are). Bitmap and contone-bitmap fills render the embedded bitmap mapped
onto the fill parallelogram (both decode with the alpha channel inverted,
the transparency convention xar-embedded PNGs use; contone maps the
bitmap's luminance between the fill's two colours and keeps that alpha).
Soft shadows (`TAG_SHADOWCONTROLLER`) render as flat silhouettes of the
shadowed objects — glows as a symmetric halo, wall/floor shadows offset —
with the penumbra approximated by widened fainter strokes instead of a true
blur. Regular shapes (QuickShapes) render as polygons and ellipses with
their rounded corners (`XARPolygonNode::GenerateOutline`: Xara cuts each
corner at `curvature` times the centre-to-corner distance and pulls the
curve's handles 0.552 of the way back to the corner); stellation is ignored.
A mould draws its moulded result when the file stores one. When it does not
(Designer 16 stores only the sources), the plugin's renderer warps the sources
into the shape when the mould's scope closes (`XARDocument::ResolveMould`,
the copies in `XARMouldNode::warped`), through the vector model's own mould
(`VectorMould::Warp`) - so the plugin and the converter's model bend a mould
the same way. Xara maps by the order of the mould path's corners, not by where
they lie: the path's first corner takes the source's bottom-left, the second
its top-left, the third its top-right (`VectorMould::ShapeStartingAt(shape, 1)`
gives the model's order, which starts at the top-left). Paths and QuickShapes
are flattened and bent, a gradient's and a bitmap fill's points move with
them; a text story is not bent but drawn through the straight map nearest
the mould (`VectorMould::AffineAt`), its start where the mould takes it - so
text on a cube's face slants with the face; bitmaps and effect nodes among the sources are not drawn by
the plugin.

Arrowheads (`TAG_ARROWHEAD` for the line's start, `TAG_ARROWTAIL` for its end:
Xara's stock reference, -2 straight to -9 hollow diamond, and the FIXED16 size,
3 by default) are drawn by the plugin after the stroke, with the vector
model's geometry (`VectorStorage::ArrowheadOutline`), so both renderers agree:
at size 3 a straight arrow is 3.5 line widths long and 3 across, and the head
grows with the size and with the line width.

A text story turned, scaled or skewed in Xara is a complex story
(`TAG_TEXT_STORY_COMPLEX` and its four start / end variants): the record
starts with the story's matrix (a-d as FIXED16, e,f in millipoints - the
story's start) where a simple story has its position, then Xara's 4-byte
autokern flag. The reader took the first eight bytes as a position until
2026-12, so turned labels lost their turn and landed near the page's corner.
A diamond fill (`TAG_DIAMONDFILL`, and `TAG_SQUAREFILLMULTISTAGE` with
its stops) draws as Xara draws it: every contour a parallelogram like the
fill's own (centre plus and minus each axis), the end colour beyond it - the
vector model's diamond picture (`VectorStorage::DiamondGradientPixels`) laid
on that parallelogram with its edge carried outward. It was drawn as a radial
fill, and the multistage record was read as an elliptical one.

Absolute path
records (`TAG_PATH`, `TAG_MOULD_PATH`, ...) carry their coordinates straight
after the verbs; this reader padded to 4 bytes first until 2026-12, and so
read a perspective mould's five-verb outline three bytes off. The framework's
own writer padded the same way; a record whose size says it was padded is
still read with the padding.

### XARNode

Base node in the parsed tree. Each node captures a snapshot of the fill / line / transparency / text attributes that were active when it was parsed, plus its children.

```cpp
using XARNodePtr = std::shared_ptr<XARNode>;

class XARNode {
public:
    XARNodeType type = XARNodeType::Unknown;
    std::vector<XARNodePtr> children;
    std::weak_ptr<XARNode> parent;

    XARFillAttribute fill;
    XARTransparencyAttribute transparency;
    XARLineAttribute line;
    XARWindingRule windingRule = XARWindingRule::EvenOdd;   // Xara's default
    XARTextAttribute textAttr;
    bool hasFill = false;
    bool hasLine = false;
    bool hasTransparency = false;

    Rect2Dd bounds;
    bool boundsCached = false;

    virtual void Render(IRenderContext* ctx, float scale = 1.0f);
    void AddChild(XARNodePtr child);
    Rect2Dd CalculateBounds() const;
};
```

### UltraCanvasXARElement

#### Constructor

```cpp
UltraCanvasXARElement(const std::string& identifier,
                      float x, float y, float w, float h);
```

#### Loading

```cpp
bool LoadFromFile(const std::string& filepath);
bool LoadFromMemory(const uint8_t* data, size_t size);

// Reason for the most recent failed load (locked / missing / not a valid
// XAR file). Empty after a successful load.
const std::string& GetLastError() const;
```

#### Display (Scale & Aspect Ratio)

```cpp
void  SetScale(float s);
float GetScale() const;
void  SetPreserveAspectRatio(bool preserve);   // default true
bool  GetPreserveAspectRatio() const;
```

> There is no `SetFitMode` / `SetZoom` / page-navigation API on this element. Zoom is performed by multiplying / dividing `GetScale()` and calling `SetScale()` (see Example 2). Aspect-ratio-preserving "fit page" behaviour is toggled with `SetPreserveAspectRatio(true)`.

#### Inspection & Rendering

```cpp
const XARDocument* GetDocument() const;   // nullptr until a file is loaded
void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
```

### UltraCanvasXARPlugin

Registers as an `IGraphicsPlugin` so the framework's graphics plugin registry can auto-detect and load Xara files.

```cpp
class UltraCanvasXARPlugin : public IGraphicsPlugin {
public:
    std::string GetPluginName() const override;       // "UltraCanvas XAR Plugin"
    std::string GetPluginVersion() const override;    // "2.0.0"
    std::vector<std::string> GetSupportedExtensions() const override;
        // returns {"xar", "web", "wix"}

    bool CanHandle(const std::string& filePath) const override;
    bool CanHandle(const GraphicsFileInfo& fileInfo) const override;

    std::shared_ptr<UltraCanvasUIElement> LoadGraphics(const std::string& filePath) override;
    std::shared_ptr<UltraCanvasUIElement> LoadGraphics(const GraphicsFileInfo& fileInfo) override;
    std::shared_ptr<UltraCanvasUIElement> CreateGraphics(int width, int height,
                                                         GraphicsFormatType type) override;

    GraphicsManipulation GetSupportedManipulations() const override;
        // Move | Rotate | Scale | Flip | Transform
    GraphicsFileInfo GetFileInfo(const std::string& filePath) override;
    bool ValidateFile(const std::string& filePath) override;
};
```

#### Plugin Registration

```cpp
inline std::shared_ptr<UltraCanvasXARPlugin> CreateXARPlugin();

inline void RegisterXARPlugin() {
    UltraCanvasGraphicsPluginRegistry::RegisterPlugin(CreateXARPlugin());
}
```

Call `RegisterXARPlugin()` once during application startup to wire XAR support into the framework's file-loading pipeline.

### XARElementBuilder

A fluent builder that constructs, configures and (optionally) loads an element in one expression.

```cpp
class XARElementBuilder {
public:
    XARElementBuilder& SetIdentifier(const std::string& s);
    XARElementBuilder& SetPosition(long px, long py);
    XARElementBuilder& SetSize(long ww, long hh);
    XARElementBuilder& SetFilePath(const std::string& p);
    XARElementBuilder& SetScale(float s);
    XARElementBuilder& SetPreserveAspectRatio(bool p);

    std::shared_ptr<UltraCanvasXARElement> Build();
};
```

## XAR Converter (`UltraCanvasXARConverter.h`)

A separate, lower-level converter lives in the `UltraCanvas::VectorConverter` namespace. It implements the generic `IVectorFormatConverter` interface (import/export to the framework's `VectorStorage::VectorDocument`), independent of the UI element above. Use it when you need format conversion rather than on-screen display.

```cpp
namespace UltraCanvas { namespace VectorConverter {

class XARConverter : public IVectorFormatConverter {
public:
    XARConverter();
    ~XARConverter() override;

    VectorFormat GetFormat() const override;              // VectorFormat::XAR
    std::string  GetFormatName() const override;          // "Xara Format"
    std::string  GetFormatVersion() const override;       // "2.0"
    std::vector<std::string> GetFileExtensions() const override;  // {".xar", ".xar", ".web"}
    std::string  GetMimeType() const override;            // "application/x-xara"

    bool CanImport() const override;                      // true
    bool CanExport() const override;                      // true

    std::shared_ptr<VectorStorage::VectorDocument> Import(
        const std::string& filename,
        const ConversionOptions& options = ConversionOptions()) override;
    std::shared_ptr<VectorStorage::VectorDocument> ImportFromString(...);
    std::shared_ptr<VectorStorage::VectorDocument> ImportFromStream(...);

    bool Export(const VectorStorage::VectorDocument& document,
                const std::string& filename,
                const ConversionOptions& options = ConversionOptions()) override;
    std::string ExportToString(...);
    bool ExportToStream(...);

    bool ValidateFile(const std::string& filename) const override;
    bool ValidateData(const std::string& data) const override;

    void SetXAROptions(const XARConversionOptions& opts);
    const XARConversionOptions& GetXAROptions() const;
};

}} // namespace UltraCanvas::VectorConverter
```

`XARConversionOptions` controls compression, progressive rendering, layer/effect preservation, strict mode, a feather-fallback opacity, and optional warning / progress callbacks. The header also provides `XARCoordUtils` and `XARColourUtils` helpers for millipoint / 16.16-fixed-point / colour conversions.

### Writing XAR files

`Export` / `ExportToString` / `ExportToStream` serialize a `VectorStorage::VectorDocument` into the XAR record grammar (signature, `FILEHEADER`, the `DOCUMENT`→`CHAPTER`→`SPREAD`→`LAYER` tree, per-object attribute children, `ENDOFFILE`). What the writer covers:

- **Shapes.** Rectangles, rounded rectangles, circles and ellipses become native `RECTANGLE_SIMPLE`/`ELLIPSE_SIMPLE` records while the accumulated transform is axis-aligned; under rotation or skew they are baked into path records instead. Lines, polylines and polygons always write as paths.
- **Paths.** Every `PathCommandType` is normalised to XAR's move/line/bezier verbs — quadratics and smooth variants become cubics, SVG arcs are converted via the standard endpoint-to-centre parameterisation.
- **Fills & strokes.** Solid colours, linear and radial gradients (first and last stop; XAR's plain gradient records hold two colours), stroke colour/width/caps/joins/mitre limit. Style opacity and fill alpha fold into a `FLATTRANSPARENTFILL` record. Colours and fonts are emitted as definition records referenced by record sequence number.
- **Text.** Stories with per-line `TEXT_LINE`/`TEXT_STRING` records; per-span typeface, size, bold/italic/underline deltas; left/centre/right justification from `TextAnchor`. Coordinates are converted to millipoints with the Y-axis flip (XAR is Y-up).
- **Not written yet:** dash patterns, conical/mesh gradients (flat fallback), pattern fills, bitmap objects, story rotation matrices, an embedded preview bitmap, and compressed output (files are written uncompressed, which every XAR reader must accept).

Round-trip coverage lives in `Tests/XARWriterTest.cpp`: it builds a document, exports it, re-reads it through the plugin's `XARDocument`, and checks structure, millipoint placement, colour references and text content. The exported file also renders through `XARProbeTest --render`.

### Filer thumbnails

Xara files embed a preview bitmap (GIF/JPEG/PNG record 61/62/63) in the uncompressed file head. `UltraCanvasFilerWidget` extracts those bytes directly on its thumbnail workers — no XAR renderer involved — and decodes them through the image pipeline, so a folder of `.xar` files thumbnails like a folder of photos. Files without a preview record keep the generic glyph.

## Examples

All examples below are drawn from or based on `Apps/DemoApp/UltraCanvasXARExamples.cpp`.

### Example 1: Loading and Displaying a XAR File

```cpp
// Create a bordered container to host the XAR view
auto xarContainer1 = std::make_shared<UltraCanvasContainer>(
    "XARContainer1", 20, 100, 300, 280);
xarContainer1->SetBackgroundColor(Colors::White);
xarContainer1->SetBorders(2, Color(180, 180, 180, 255));

// Create the XAR element
auto xarElement1 = std::make_shared<UltraCanvasXARElement>(
    "XAR1", 10, 10, 280, 220);

// Resolve the demo asset path and load
std::string xarFile1 = NormalizePath(GetResourcesDir() + "media/vector/XAR/Midget.xar");
if (xarElement1->LoadFromFile(xarFile1)) {
    statusLabel->SetText("Loaded: " + xarFile1);
} else {
    statusLabel->SetText("Failed: " + xarElement1->GetLastError());
}

auto xarLabel1 = std::make_shared<UltraCanvasLabel>("XARLabel1", 10, 240, 280, 30);
xarLabel1->SetText("Midget.xar");
xarLabel1->SetAlignment(TextAlignment::Center);
xarLabel1->SetFontSize(11);
xarContainer1->AddChild(xarLabel1);

xarContainer1->AddChild(xarElement1);
container->AddChild(xarContainer1);
```

### Example 2: Click-to-Fullscreen Handler with Zoom

The demo defines a small handler class that opens any clicked XAR file in a dedicated fullscreen window. Zoom is implemented purely through `SetScale()` / `GetScale()`, and "Fit Page" via `SetPreserveAspectRatio(true)`.

```cpp
class XARDemoHandler {
private:
    std::shared_ptr<UltraCanvasWindow> fullscreenWindow;
    std::string xarFilePath;

public:
    XARDemoHandler(const std::string& filePath) : xarFilePath(filePath) {}

    void OnXARClick() {
        if (!fullscreenWindow) {
            CreateFullscreenWindow();
        }
    }

    void CreateFullscreenWindow() {
        int screenWidth  = 1920;
        int screenHeight = 1080;

        WindowConfig config;
        config.title     = "XAR Fullscreen Viewer";
        config.width     = screenWidth;
        config.height    = screenHeight;
        config.x         = 0;
        config.y         = 0;
        config.type      = WindowType::Fullscreen;
        config.resizable = false;

        fullscreenWindow = CreateWindow(config);
        fullscreenWindow->SetBackgroundColor(Color(32, 32, 32, 255));

        // Fullscreen XAR viewer
        auto fullscreenXAR = std::make_shared<UltraCanvasXARElement>(
                "FullscreenXAR", 0, 50, screenWidth, screenHeight - 100);
        if (!xarFilePath.empty()) {
            fullscreenXAR->LoadFromFile(xarFilePath);
        }
        fullscreenWindow->AddChild(fullscreenXAR);

        // Zoom controls — scale up / down by 1.25x each click
        auto btnZoomOut = std::make_shared<UltraCanvasButton>("BtnZoomOut", 400, 10, 40, 30);
        btnZoomOut->SetText("-");
        btnZoomOut->onClick = [fullscreenXAR]() {
            fullscreenXAR->SetScale(fullscreenXAR->GetScale() / 1.25f);
        };
        fullscreenWindow->AddChild(btnZoomOut);

        auto btnZoomIn = std::make_shared<UltraCanvasButton>("BtnZoomIn", 450, 10, 40, 30);
        btnZoomIn->SetText("+");
        btnZoomIn->onClick = [fullscreenXAR]() {
            fullscreenXAR->SetScale(fullscreenXAR->GetScale() * 1.25f);
        };
        fullscreenWindow->AddChild(btnZoomIn);

        auto btnFitPage = std::make_shared<UltraCanvasButton>("BtnFit", 500, 10, 80, 30);
        btnFitPage->SetText("Fit Page");
        btnFitPage->onClick = [fullscreenXAR]() {
            fullscreenXAR->SetPreserveAspectRatio(true);
        };
        fullscreenWindow->AddChild(btnFitPage);

        // ESC closes the fullscreen window
        fullscreenWindow->SetEventCallback([this](const UCEvent& event) {
            if (event.type == UCEventType::KeyUp &&
                event.virtualKey == UCKeys::Escape) {
                if (fullscreenWindow) {
                    fullscreenWindow->Close();
                    fullscreenWindow.reset();
                }
                return true;
            }
            return false;
        });

        fullscreenWindow->Show();
    }
};
```

### Example 3: Hover Highlight + Click-to-Open

Per-element `SetEventCallback()` wired to an `XARDemoHandler`. Mouse-enter / leave swap the container's border colour for visual feedback; mouse-up triggers the fullscreen viewer.

```cpp
auto demoHandler1 = std::make_shared<XARDemoHandler>(xarFile1);

xarElement1->SetEventCallback(
    [demoHandler1, xarContainer1, statusLabel, xarFile1](const UCEvent& event) {
        switch (event.type) {
            case UCEventType::MouseUp:
                demoHandler1->OnXARClick();
                statusLabel->SetText("Opened fullscreen: " + xarFile1);
                return true;
            case UCEventType::MouseEnter:
                xarContainer1->SetBordersColor(Color(0, 122, 204, 255));
                return true;
            case UCEventType::MouseLeave:
                xarContainer1->SetBordersColor(Color(180, 180, 180, 255));
                return true;
            default:
                return false;
        }
    });
```

### Example 4: Building an Element with `XARElementBuilder`

```cpp
auto xarElement = XARElementBuilder()
    .SetIdentifier("Logo")
    .SetPosition(10, 10)
    .SetSize(280, 220)
    .SetFilePath(NormalizePath(GetResourcesDir() + "media/vector/XAR/logo.xar"))
    .SetPreserveAspectRatio(true)
    .SetScale(1.0f)
    .Build();   // file is loaded inside Build()

container->AddChild(xarElement);
```

### Example 5: Registering the Plugin and Inspecting the Document

```cpp
// During application startup, wire XAR into the file-loading pipeline:
RegisterXARPlugin();

// Later, load and inspect parsed document metadata:
auto element = std::make_shared<UltraCanvasXARElement>("Inspect", 0, 0, 400, 400);
if (element->LoadFromFile(path)) {
    if (const XARDocument* doc = element->GetDocument()) {
        std::cout << "Producer: "    << doc->GetProducer()        << "\n"
                  << "Version: "      << doc->GetProducerVersion() << "\n"
                  << "Size (px): "    << doc->GetWidth() << " x "  << doc->GetHeight() << "\n";
    }
} else {
    std::cerr << "Load failed: " << element->GetLastError() << "\n";
}
```

## Best Practices

- **Check the return value of `LoadFromFile()`** and surface `GetLastError()` on failure — it distinguishes a locked file, a missing file, and an invalid (non-XAR) file.
- **Register the plugin once** with `RegisterXARPlugin()` at startup if you want extension-based dispatch through `UltraCanvasGraphicsPluginRegistry`; otherwise instantiate `UltraCanvasXARElement` directly.
- **Use `SetScale()` for zoom.** There is no fit-mode or page API here — multiply/divide `GetScale()` for zoom in/out, and use `SetPreserveAspectRatio(true)` for aspect-correct "fit" display.
- **Prefer `XARElementBuilder`** when constructing-and-loading in one place; it applies scale / aspect-ratio settings and loads the file inside `Build()`.
- **Treat effect nodes as best-effort.** Blend, mould, bevel, contour, feather, live-effect and brush nodes are parsed but not yet fully rendered; do not rely on their visual output.
- **Don't follow the commented-out demo blocks verbatim.** The `SetFitMode` / `SetZoom` / `GetCurrentPage` / `onPageChanged` calls in `UltraCanvasXARExamples.cpp` are disabled because that API does not exist on this element — only the methods documented above are real.
- **Use `XARConverter` (not the UI element) for format conversion.** When you need to import a XAR into a `VectorStorage::VectorDocument` or export one, reach for `VectorConverter::XARConverter` and its `XARConversionOptions`.
- **Remember the coordinate system.** Internal geometry is in millipoints (1/72000 inch); use `MillipointsToPixels()` / `XARConstants::MILLIPOINTS_TO_PIXELS` when working with raw node coordinates.

## See Also

- `Apps/DemoApp/UltraCanvasXARExamples.cpp` — the demo source these examples are based on
- `Plugins/Vector/XAR/UltraCanvasXARPlugin.h` — element, plugin, node tree, attribute and builder declarations
- `Plugins/Vector/UltraCanvasXARConverter.h` — the `VectorConverter::XARConverter` import/export converter, tag tables and conversion utilities
- [UltraCanvasCDRExamples](UltraCanvasCDRExamples.md) — sibling CorelDRAW vector plugin
- [UltraCanvasSVGExamples](UltraCanvasSVGExamples.md) — SVG: showing, rasterizing, reading and writing
- [UltraCanvasBitmapExamples](UltraCanvasBitmapExamples.md) — Raster image display
