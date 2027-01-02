// include/UltraCanvasDrawingMLPresets.h
// DrawingML's preset shapes (a:prstGeom: "roundRect", "hexagon", "rightArrow",
// "star5", "wedgeRectCallout", "bentConnector3" ... - all 187 of ECMA-376
// Part 1, §20.1.9.18) worked out as the standard defines them: for a shape's
// size and its adjust values (a:avLst - a rounded rectangle's corner, an
// arrow's head and shaft, a callout's tail, a connector's bend), its outline
// and the rectangle its text is laid out in.
//
// The definitions (guide formulas, paths, text rectangles) are ECMA-376's
// presetShapeDefinitions.xml, compiled in - UltraCanvasDrawingMLPresetData.inc,
// made by scripts/generate_drawingml_presets.py.
//
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasRichDocument.h"   // RichShape::PathPoint

#include <string>
#include <vector>

namespace UltraCanvas {

// An adjust value a shape states (a:avLst/a:gd: name "adj", "adj1" ...,
// fmla "val 25000"), in the preset's own units (most are 1/100000 of a side).
struct DrawingMLAdjustValue {
    std::string name;
    double value = 0;
};

// How a path of a preset is filled: as the shape says, not at all (NoFill:
// X11 defines None), or in the shape's fill made darker or lighter (a can's
// top, a cube's sides).
enum class DrawingMLPathFill { Normal, NoFill, Darken, DarkenLess, Lighten, LightenLess };

struct DrawingMLPresetPath {
    // Each point from 0 to 1 across and down the shape's box (as
    // RichShape::path); arcs come as curves. A box with no width (or no
    // height) has every point at 0 across (or down).
    std::vector<RichShape::PathPoint> points;
    DrawingMLPathFill fill = DrawingMLPathFill::Normal;
    bool stroked = true;
};

struct DrawingMLPresetGeometry {
    std::vector<DrawingMLPresetPath> paths;   // back to front
    // The text rectangle (a:rect), 0..1 across and down the box; the whole
    // box for a preset without one (a line).
    double textLeft = 0, textTop = 0, textRight = 1, textBottom = 1;
};

// Whether `preset` is one of DrawingML's preset names.
bool IsDrawingMLPreset(const std::string& preset);

// The preset's adjust values with their defaults, in the order the standard
// lists them (which is the order LibreOffice writes draw:modifiers in); empty
// for a preset without any, or an unknown name.
std::vector<DrawingMLAdjustValue> DrawingMLPresetAdjustDefaults(const std::string& preset);

// Works `preset` out for a box `width` x `height` (any unit - EMU, pixels;
// only the proportion and the adjust values' share of it matter), taking the
// adjust values in `adjust` over the defaults (a name the preset does not
// have is ignored). False for an unknown preset.
bool EvaluateDrawingMLPreset(const std::string& preset, double width, double height,
                             const std::vector<DrawingMLAdjustValue>& adjust, DrawingMLPresetGeometry& out);

} // namespace UltraCanvas
