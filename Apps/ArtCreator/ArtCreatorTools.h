// Apps/ArtCreator/ArtCreatorTools.h
// The tools of ArtCreator: one class per tool, each turning the vector
// canvas's pointer events (document coordinates, raw and snapped) into
// edits of the VectorDocument through VectorEdit inside a VectorHistory
// edit, plus the option widgets it shows in the option bar and the
// preview it draws over the canvas.
//
// The tools own no document state; ArtToolOptions is the shared,
// user-editable state (line width, shape sides, text font, ...) that
// survives tool switches, and ArtToolContext is what the window lets a
// tool reach.
// Version: 1.13.0 - ArtToolContext::runCommand; GradientEnds, SetGradient: shared with scripts
// Version: 1.12.0 - the line width field has a list of widths and applies what is typed as it is typed;
//                  LineWidths; ArtToolContext::setLineWidth
// Version: 1.11.1 - the line gallery's logic is ArtCreatorLineGallery.h; ArtLineGallery::StyleOf
// Version: 1.11.0 - options shown as what they do: ArtOptionPreviews (a line with its arrowhead, profile,
//                  brush or dashes, a bevel, a colour run - rendered, not named), AddPictureDropdown,
//                  AddIconSwitch and AddIconToggles; ArtToolOptions::lineDash and the line gallery's
//                  dash patterns
// Version: 1.10.0 - ArtOptionBar and ArtOptionStrip: a tool's options as cells of the option bar, two
//                  rows of them; the ArtOptionWidgets helpers make a card's row or a bar's cell
// Version: 1.9.0 - ArtOptionWidgets::AddLineWidthRow / RefreshLineWidthRows (a 0.25 pt field and a
//                  preview at the zoom); ArtToolId::Spiral, Wave, Bubble and Crop, their options; AddLengthRow
// Version: 1.8.0 - rounded corners: ArtToolOptions::roundCorners and cornerRadius for rectangles,
//                  polygons and stars; ArtToolContext::lengthUnit
// Version: 1.7.0 - text is typed on the page: ArtToolContext::requestText starts typing at a
//                  point or in a text; ArtToolOptions' text attributes are the window's text
//                  bar's (italic, underline, strikethrough, alignment, line and letter spacing)
// Version: 1.6.0 - ArtToolContext::setRotationHandleStyle
// Version: 1.5.0 - ArtOptionWidgets::AddSection; AddSwitch takes icons
// Version: 1.4.0 - ArtToolContext::iconPath; ArtOptionWidgets::AddIconBar and AddSwitch
// Version: 1.3.0 - ArtToolContext::lockAspectRatio
// Version: 1.2.0 - ArtToolContext::iconPixel
// Version: 1.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
#pragma once

#include "ArtCreatorLineGallery.h"
#include "UltraCanvasVectorCanvas.h"
#include "UltraCanvasBezierPath.h"
#include "DataFormats/UltraCanvasVectorEdit.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasToolbar.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace UltraCanvas {

enum class ArtToolId {
    Selector = 0, ShapeEditor, Pen, Freehand, Line, Rectangle, Ellipse, QuickShape,
    Text, Fill, Transparency, Shadow, Feather, Contour, Bevel, Blend, Mould, Zoom, Push,
    Spiral, Wave, Bubble, Crop,
    Count
};

// ===== THE LOOK =====
// A colour ArtCreator chose for its light look, in the look in force: the
// same under a light theme, its dark counterpart under a dark one
// (UltraCanvasTheme::ForThisLook).
inline Color ArtLook(const Color& lightLookColour) { return UltraCanvasTheme::Current().ForThisLook(lightLookColour); }

// ===== A PICTURE =====
// A picture as the drawing holds one: its bytes inline ("data:image/png;
// base64,...") so a saved drawing carries it, and its size in pixels.
struct ArtPicture {
    std::string source;      // the data: URI
    std::string mimeType;
    int width = 0, height = 0;
    std::string name;        // what it was called (a file's name), for the panel
    bool Valid() const { return !source.empty() && width > 0 && height > 0; }
};

// Fills `element` with the picture, one copy covering its outline's box
// (centred, the picture's shape kept), repeated beyond it.
void ArtApplyBitmapFill(VectorStorage::VectorElement& element, const ArtPicture& picture);
// Fills `element` with a fractal cloud from the fill colour to white, one
// square tile covering its outline's box.
void ArtApplyFractalFill(VectorStorage::VectorElement& element, uint32_t seed, float graininess, const Color& colour);
// The element's bitmap fill as a picture (empty when it has none).
ArtPicture ArtBitmapFillPicture(const VectorStorage::VectorElement& element);

// ===== USER-EDITABLE TOOL STATE =====
struct ArtToolOptions {
    bool  shapeFill = true;
    bool  shapeStroke = true;
    float strokeWidth = 2.0f;
    // Rounded corners for new rectangles, polygons and stars (Xara's curved
    // corners): the switch, and the radius in document units it rounds to.
    bool  roundCorners = false;
    float cornerRadius = 10.0f;
    int   quickShapeSides = 5;
    bool  quickShapeStar = true;
    float quickShapeInner = 0.5f;      // star inner radius as a fraction
    // Spiral: its turns, whether they widen outward (else evenly spaced),
    // which way it winds outward, and where it starts (a fraction of its
    // radius).
    float spiralTurns = 4.0f;
    bool  spiralWidening = false;
    bool  spiralClockwise = true;
    float spiralInner = 0.0f;
    // Wave: its form (ArtShapes::WaveForm), a full wave's length in
    // document units, and whether its height oscillates - over how long, and
    // down to how low (a fraction of the full height).
    int   waveForm = 0;
    float waveLength = 72.0f;
    bool  waveOscillate = false;
    float waveOscillation = 240.0f;
    float waveMinHeight = 0.3f;
    // Speech bubble: its body (BubbleBody: rounded, oval or a cloud), the
    // corners' radius (a cloud's puff size) and the tail's width where it
    // meets the body, document units; the tail straight, curved or a
    // thought bubble's dots (BubbleTail), and how many dots.
    int   bubbleBody = 0;
    int   bubbleTail = 0;
    int   bubbleDots = 3;
    float bubbleRadius = 12.0f;
    float bubbleTailWidth = 24.0f;
    float freehandSmoothing = 2.0f;    // simplification tolerance in screen pixels
    int   fillKind = 1;                // 0 flat, 1 linear, 2 radial, 3 bitmap, 4 fractal cloud
    uint32_t fractalSeed = 1;          // the fractal fill's and fractal transparency's cloud
    float fractalGraininess = 1.0f;    // 0..10, Xara's
    ArtPicture fillPicture;            // what the bitmap fill paints (not kept between runs)
    float transparency = 0.0f;         // 0..100 %
    int   transparencyShape = 0;       // 0 flat, 1 linear, 2 radial, 3 conical (VectorStorage::TransparencyShape)
    int   transparencyMix = 0;         // VectorStorage::TransparencyMix
    int   shadowKind = 0;              // VectorStorage::ShadowKind
    float shadowBlur = 4.0f;           // document units
    float shadowDarkness = 50.0f;      // 0..100 %
    float featherRadius = 6.0f;        // document units
    int   contourSteps = 5;
    float contourWidth = 20.0f;        // document units, < 0 inward
    int   contourBlend = 0;            // VectorStorage::ColourBlendKind
    int   bevelKind = 0;               // VectorStorage::BevelKind
    float bevelIndent = 8.0f;          // document units
    float bevelLight = 135.0f;         // degrees
    float bevelTilt = 45.0f;           // degrees
    float bevelContrast = 50.0f;       // 0..100 %
    bool  bevelOuter = false;
    int   blendSteps = 5;
    int   blendColour = 0;             // VectorStorage::ColourBlendKind
    int   mouldKind = 0;               // VectorStorage::MouldKind
    int   lineStartArrow = 0;          // VectorStorage::ArrowheadKind
    int   lineEndArrow = 0;
    float lineArrowScale = 1.0f;
    int   lineProfile = 0;             // 0 none, 1 taper end, 2 taper start, 3 taper both, 4 bulge
    int   lineBrush = 0;               // 0 none, 1 dots, 2 dashes, 3 hearts
    int   lineDash = 0;                // 0 solid, 1 dotted, 2 dashed, 3 dash-dot, 4 long dashes;
                                       // ArtLineGallery::kOwnDashes: a pattern of the line's own, left as it is
    // The text bar: what a new text is set in, and what the bar shows.
    std::string textFont = "Sans";
    float textSize = 24.0f;            // points (the drawing's units)
    bool  textBold = false;
    bool  textItalic = false;
    bool  textUnderline = false;
    bool  textStrike = false;
    int   textAlign = 0;               // 0 left, 1 centre, 2 right (VectorStorage::TextAnchor)
    float textLineSpacing = 120.0f;    // % of the size from one baseline to the next
    float textLetterSpacing = 0.0f;    // points added between letters
};

// The line gallery's named choices, shared by the Line panel and the
// tools that draw new lines.
namespace ArtLineGallery {
    // The names the lists show. What they choose between - the profiles, the
    // brushes, the dash patterns, Apply and Read - is ArtCreatorLineGallery.h.
    const std::vector<std::string>& ArrowheadNames();   // indexed by VectorStorage::ArrowheadKind
    const std::vector<std::string>& ProfileNames();     // indexed by ArtToolOptions::lineProfile
    const std::vector<std::string>& BrushNames();       // indexed by ArtToolOptions::lineBrush
    const std::vector<std::string>& DashNames();        // indexed by ArtToolOptions::lineDash
    // The tool options' line style.
    LineStyle StyleOf(const ArtToolOptions& o);
    // Applies the options' arrowheads, profile, brush and dashes to a stroke.
    void ApplyToStroke(VectorStorage::StrokeData& stroke, const ArtToolOptions& o);
    // Reads them back from a stroke into the options (for the option bar).
    void ReadFromStroke(const VectorStorage::StrokeData& stroke, ArtToolOptions& o);
}

// ===== WHAT A TOOL CAN REACH =====
struct ArtToolContext {
    std::function<std::shared_ptr<VectorStorage::VectorDocument>()> getDocument;
    std::function<std::shared_ptr<VectorStorage::VectorLayer>()> activeLayer;
    VectorEdit::VectorSelection* selection = nullptr;
    VectorEdit::VectorHistory* history = nullptr;
    UltraCanvasVectorCanvas* canvas = nullptr;
    ArtToolOptions* options = nullptr;
    std::function<Color()> fillColor;      // the colour picker's foreground
    std::function<Color()> lineColor;      // its background
    std::function<void(const std::string&)> setStatus;
    // The text tool asks the window to start typing on the page: into
    // `text` when one was clicked, else a new text whose first line's
    // baseline starts at the document point.
    // Its font, size, style, alignment and spacing are set on the window's
    // text bar.
    std::function<void(const Point2Dd&, const std::shared_ptr<VectorStorage::VectorText>&)> requestText;
    // A tool wants another tool (the selector hands a double-clicked path
    // to the shape editor).
    std::function<void(ArtToolId)> selectTool;
    // A command of the menus by its id, as if picked there.
    std::function<void(const std::string&)> runCommand;
    std::function<void()> refreshOptions;
    // Asks for a picture file and hands the picture back (not called when
    // the dialog is cancelled or the file is no picture).
    std::function<void(std::function<void(const ArtPicture&)>)> choosePicture;
    // Icon mode's pixel in document units (0: off): the arrow keys nudge by it.
    double iconPixel = 0;
    // The transform bar's ratio lock: the selector's handles scale width and
    // height alike (shift frees a corner handle for the drag).
    bool lockAspectRatio = false;
    // A panel icon's full path from its name in media/icons/artcreator/.
    std::function<std::string(const std::string&)> iconPath;
    // The Selector's Dial / Stem switch: the window shows the rotation
    // handle that way and keeps the choice in its settings.
    std::function<void(VectorRotationHandleStyle)> setRotationHandleStyle;
    // The unit lengths are typed in, as the transform bar's: the page's
    // (or icon pixels in icon mode) - document points per unit and the
    // unit's symbol.
    std::function<void(double& pointsPerUnit, std::string& symbol)> lengthUnit;
    // The line width field's: the width for new lines and for what is
    // selected; `merge` when it goes on with the last change's undo step.
    std::function<void(float widthPt, bool merge)> setLineWidth;
};

class ArtTool {
public:
    ArtTool(ArtToolId toolId, std::string toolName, std::string icon, char key, std::string toolHint)
        : id(toolId), name(std::move(toolName)), iconFile(std::move(icon)), shortcutKey(key), hint(std::move(toolHint)) {}
    virtual ~ArtTool() = default;

    virtual void Activate(ArtToolContext&) {}
    virtual void Deactivate(ArtToolContext&) {}
    virtual void OnPress(ArtToolContext&, const VectorPointerEvent&) {}
    virtual void OnDrag(ArtToolContext&, const VectorPointerEvent&) {}
    virtual void OnRelease(ArtToolContext&, const VectorPointerEvent&) {}
    virtual void OnHover(ArtToolContext&, const VectorPointerEvent&) {}
    virtual void OnDoubleClick(ArtToolContext&, const VectorPointerEvent&) {}
    virtual bool OnKey(ArtToolContext&, const UCEvent&) { return false; }
    virtual void DrawOverlay(ArtToolContext&, IRenderContext*, const VectorViewTransform&) {}
    // Add option widgets to `panel` - the option bar under the toolbar (an
    // ArtOptionBar: two rows of cells) - with the ArtOptionWidgets helpers;
    // `changed` runs after any option changes.
    virtual void BuildOptions(ArtToolContext&, UltraCanvasContainer& panel, const std::function<void()>& changed) {
        (void)panel; (void)changed;
    }
    virtual UCMouseCursor Cursor() const { return UCMouseCursor::Cross; }
    // The selection changed while this tool is active (panels, the shape
    // editor's node set).
    virtual void OnSelectionChanged(ArtToolContext&) {}

    const ArtToolId id;
    const std::string name;
    const std::string iconFile;     // relative to media/icons/artcreator/
    const char shortcutKey;         // single letter, 0 for none
    const std::string hint;         // status-bar text while active
};

// Every tool in palette order.
std::vector<std::unique_ptr<ArtTool>> CreateArtTools();

// ===== SHARED HELPERS =====
namespace ArtToolHelpers {
    // Applies the options' fill / line to a new element: the fill colour,
    // or no fill; the line colour and width, or no line.
    void ApplyNewShapeStyle(VectorStorage::VectorElement& element, const ArtToolContext& ctx);
    // Adds a new element to the active layer inside a history edit, gives
    // it an Id and selects it.
    void AddNewElement(ArtToolContext& ctx, const std::string& label, const std::shared_ptr<VectorStorage::VectorElement>& element);
    // The rectangle between two points, optionally square / from the centre.
    Rect2Dd DragRect(const Point2Dd& from, const Point2Dd& to, bool square, bool fromCentre);
    // Puts `container` into `parent` at `index` and moves `members` into it
    // in drawing order, keeping their document placement.
    void WrapInContainer(const std::shared_ptr<VectorStorage::VectorGroup>& container,
                         const std::shared_ptr<VectorStorage::VectorGroup>& parent, int index,
                         const std::vector<std::shared_ptr<VectorStorage::VectorElement>>& members);
    // A gradient's start and end in document space (linear: start / end;
    // radial: centre / a point on the radius); false for any other fill, and
    // for a gradient measured in the shape's box.
    bool GradientEnds(const VectorStorage::VectorElement& e, Point2Dd& a, Point2Dd& b);
    // Fills a shape with a gradient between two document points.
    void SetGradient(VectorStorage::VectorElement& e, bool radial, const Point2Dd& from, const Point2Dd& to,
                     const std::vector<GradientStop>& stops);
    // Names for the option dropdowns.
    const std::vector<std::string>& ColourBlendNames();
    const std::vector<std::string>& BevelKindNames();
}

// ===== OPTIONS AS PICTURES =====
// What an option does, drawn rather than named: each choice of a list as a
// small picture rendered by the drawing's own renderer from the very data
// the choice puts into the drawing, so the picture is the result. The line
// samples are black on nothing and are drawn as masks, in the ink of the
// look; bevels and colour runs are in their own colours. Rendered once and
// kept.
namespace ArtOptionPreviews {
    constexpr float kLineWidth = 56.0f;    // a line sample's box, in pixels
    constexpr float kTileWidth = 34.0f;    // a bevel's or a colour run's
    constexpr float kHeight = 16.0f;
    std::vector<std::shared_ptr<UCImage>> Arrowheads(bool atStart);   // by VectorStorage::ArrowheadKind
    std::vector<std::shared_ptr<UCImage>> Profiles();                 // by ArtToolOptions::lineProfile
    std::vector<std::shared_ptr<UCImage>> Brushes();                  // by ArtToolOptions::lineBrush
    std::vector<std::shared_ptr<UCImage>> Dashes();                   // by ArtToolOptions::lineDash
    std::vector<std::shared_ptr<UCImage>> Bevels();                   // by VectorStorage::BevelKind
    std::vector<std::shared_ptr<UCImage>> ColourBlends();             // by VectorStorage::ColourBlendKind
}

// ===== THE OPTION BAR =====
// The options of the tool in use, in the bar under the toolbar: two rows
// high. What the ArtOptionWidgets helpers below make goes into a card (any
// other container) as a row across it, and into an ArtOptionBar as a cell -
// two cells to a column, upper then lower, the columns side by side, each as
// wide as its wider cell. A section (AddSection) is a bar of its own inside
// the bar, a hairline either side of it.
class ArtOptionBar : public UltraCanvasContainer {
public:
    static constexpr float kRowHeight = 21.0f;
    static constexpr float kRowGap = 4.0f;
    static constexpr float kHeight = 2 * kRowHeight + kRowGap;

    explicit ArtOptionBar(const std::string& id);
    // A cell: the upper row of a new column, or the lower row of the last.
    void AddCell(const std::shared_ptr<UltraCanvasUIElement>& cell);
    // Something as tall as both rows, in a column of its own.
    void AddTall(const std::shared_ptr<UltraCanvasUIElement>& element);
    // The next cell starts a new column.
    void EndColumn() { column = nullptr; }
    // The next cell starts a new column after a hairline.
    void EndGroup() { column = nullptr; dividerDue = true; }
    // Empties the bar.
    void Reset();
    bool HasOptions() const { return added > 0; }

private:
    void BeforeAdding();
    std::shared_ptr<UltraCanvasContainer> column;
    int inColumn = 0;
    int columns = 0;
    int added = 0;
    bool dividerDue = false;
};

// The strip the option bar's groups stand in, side by side: as wide as the
// window leaves it, and where the groups are wider than that - a narrow
// window, a language of long words, a line selected with the Selector -
// scrolled sideways: by the wheel over it, or by the arrows the window puts
// at its ends while something is hidden (Hidden, Step, onEndsChanged).
class ArtOptionStrip : public UltraCanvasContainer {
public:
    ArtOptionStrip(const std::string& id, float height);
    bool OnEvent(const UCEvent& event) override;
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    // How many pixels of the groups lie beyond the strip's left end, or its right.
    int Hidden(bool right) const;
    // Scrolls most of a strip's width: -1 back towards the start, +1 on.
    void Step(int direction);
    void ScrollToStart();
    // What Hidden answers changed (the groups, the window's width or a scroll).
    std::function<void()> onEndsChanged;

private:
    int lastLeft = -1, lastRight = -1;
};

// ===== OPTION WIDGET HELPERS =====
// Each adds one row to a card, or one cell to an ArtOptionBar (see above):
// the same caption and control, narrower and 21 px high.
namespace ArtOptionWidgets {
    std::string FormatValue(float v, bool integer);
    void AddSliderRow(UltraCanvasContainer& panel, const std::string& id, const std::string& label,
                      float minVal, float maxVal, float value, float step, bool integer,
                      const std::function<void(float)>& onChange, float labelWidth = 0);
    void AddCheckbox(UltraCanvasContainer& panel, const std::string& id, const std::string& label,
                     bool checked, const std::function<void(bool)>& onChange);
    void AddDropdown(UltraCanvasContainer& panel, const std::string& id, const std::string& label,
                     const std::vector<std::string>& items, int selected,
                     const std::function<void(int)>& onChange);
    // A choice shown as pictures: a dropdown whose rows are each choice's
    // picture (`pictures`, one a name, in a box `pictureWidth` wide), the
    // name the row's tooltip; the button shows the picture chosen. With
    // `showNames` the name stands beside the picture in the rows and on the
    // button (a bevel profile, which a small picture alone does not tell
    // from the next). `asMask`: the pictures are black shapes, drawn in the
    // ink. `selected` < 0 selects none.
    std::shared_ptr<UltraCanvasDropdown> AddPictureDropdown(UltraCanvasContainer& panel, const std::string& id,
                                                            const std::string& label, const std::vector<std::string>& names,
                                                            const std::vector<std::shared_ptr<UCImage>>& pictures, int selected,
                                                            const std::function<void(int)>& onChange,
                                                            float pictureWidth = ArtOptionPreviews::kLineWidth,
                                                            bool asMask = true, bool showNames = false);
    // A choice of a few, each an icon: a segmented switch of icons (full
    // paths; the 16 px drawings) after its caption, each segment's name its
    // tooltip.
    std::shared_ptr<UltraCanvasSegmentedControl> AddIconSwitch(UltraCanvasContainer& panel, const std::string& id,
                                                               const std::string& label, const std::vector<std::string>& icons,
                                                               const std::vector<std::string>& names, int selected,
                                                               const std::function<void(int)>& onChange);
    // Yes-or-no options as icon buttons that stay pressed while on, side by
    // side in one row (cell); each says what it is in its tooltip.
    struct IconToggle {
        std::string icon;          // full path
        std::string tooltip;
        bool on = false;
        std::function<void(bool)> onChange;
    };
    std::vector<std::shared_ptr<UltraCanvasButton>> AddIconToggles(UltraCanvasContainer& panel, const std::string& id,
                                                                   const std::string& label, const std::vector<IconToggle>& toggles);
    void AddCaption(UltraCanvasContainer& panel, const std::string& id, const std::string& text);
    // A row of text buttons sharing the width equally (in an option bar:
    // each as wide as its caption).
    void AddButtonRow(UltraCanvasContainer& panel, const std::string& id,
                      const std::vector<std::pair<std::string, std::function<void()>>>& buttons);
    // One flat 24 px icon button of an icon bar; an empty `icon` puts a
    // divider between two groups instead.
    struct IconAction {
        std::string icon;          // full path
        std::string tooltip;
        std::function<void()> action;
    };
    // A row of flat icon buttons, as the Layers card's, each with its
    // tooltip; returns the buttons in the order given (no dividers). In an
    // option bar the buttons are a row high and show the icon's 16 px
    // drawing (the file of the same name under 16/) where there is one.
    std::vector<std::shared_ptr<UltraCanvasButton>> AddIconBar(UltraCanvasContainer& panel, const std::string& id,
                                                               const std::vector<IconAction>& items);
    // A section of a tool's options in a group box of its own, captioned
    // `title` in small grey text; its content is a column. Add the
    // section's rows to the returned box. In an option bar it is a bar of
    // its own between two hairlines, without the caption.
    std::shared_ptr<UltraCanvasContainer> AddSection(UltraCanvasContainer& panel, const std::string& id,
                                                     const std::string& title);
    // The line width: a field in points to type in, its arrow opening the
    // list of widths (LineWidths), and a preview of the line at the view's
    // zoom (`zoom`) in the line colour. 0 is no line. The arrow keys and the
    // wheel step it, finer for thin lines and coarser for thick ones.
    // `onChange` gets the width - as it is typed, with every key - and
    // whether it continues a run (a held key's steps, one number's typing:
    // one undo step). Every row shows the same width: RefreshLineWidthRows
    // updates them all, without calling `onChange`.
    void AddLineWidthRow(UltraCanvasContainer& panel, const std::string& id, const std::string& label,
                         float widthPt, double zoom, const Color& colour,
                         const std::function<void(float, bool)>& onChange);
    // The rows' fields and previews after the width, the zoom or the line
    // colour changed.
    void RefreshLineWidthRows(float widthPt, double zoom, const Color& colour);
    // The widths the field's list offers, in points.
    const std::vector<double>& LineWidths();
    // The step of the width field's arrow keys at a width: 0.25 pt below 1 pt,
    // then 0.5, 1, 2 and 5 pt.
    double LineWidthStep(double widthPt);
    // A length in the page's unit (`perUnit` document units each, shown
    // with `symbol`), from `minPt` up: a field whose `onChange` gets the
    // length in document units and whether it continues a held arrow's run
    // (one undo step).
    void AddLengthRow(UltraCanvasContainer& panel, const std::string& id, const std::string& label,
                      double valuePt, double minPt, double perUnit, const std::string& symbol,
                      const std::string& tooltip, const std::function<void(double, bool)>& onChange);
    // A segmented switch between a few modes, `selected` lit; `icons`
    // (full paths, one per item, or none) go before the captions, in the
    // caption's colour.
    std::shared_ptr<UltraCanvasSegmentedControl> AddSwitch(UltraCanvasContainer& panel, const std::string& id,
                                                           const std::vector<std::string>& items, int selected,
                                                           const std::function<void(int)>& onChange,
                                                           const std::vector<std::string>& icons = {});
}

} // namespace UltraCanvas
