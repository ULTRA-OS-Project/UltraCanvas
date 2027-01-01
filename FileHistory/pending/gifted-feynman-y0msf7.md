## UltraCanvas/include/UltraCanvasDrawingMLPresets.h
## UltraCanvas/core/UltraCanvasDrawingMLPresets.cpp
new: DrawingML's 187 preset shapes worked out from ECMA-376's definitions for a size and adjust values - paths (filled, shaded, stroked) and the text rectangle

## UltraCanvas/core/UltraCanvasDrawingMLPresetData.inc
## scripts/generate_drawingml_presets.py
new: the preset definitions table, generated from presetShapeDefinitions.xml

## UltraCanvas/core/UltraCanvasPptxSlideRender.cpp
preset shapes drawn from UltraCanvasDrawingMLPresets with their adjust values - fill, shaded parts and stroke apart; every preset's text in its text rectangle

## UltraCanvas/include/UltraCanvasPresentationPptx.h
PptxShape::adjustValues: a preset's a:avLst

## UltraCanvas/core/UltraCanvasPresentationPptx.cpp
## UltraCanvas/core/UltraCanvasPresentationPptxWriter.cpp
a preset's adjust values read and written (a:avLst)

## UltraCanvas/core/UltraCanvasPresentationOdp.cpp
an ooxml-<preset> shape's draw:modifiers read as its adjust values; every DrawingML preset known

## UltraCanvas/core/UltraCanvasPresentationOdpWriter.cpp
a preset written as LibreOffice writes one: ooxml-<preset>, draw:modifiers, its exact path and text area; bent and curved connectors bend where their adjust values say

## UltraCanvas/core/UltraCanvasPresentationPpt.cpp
MS-ODRAW adjust values of the shape types that match turned into DrawingML's

## UltraCanvas/Plugins/Documents/Word/UltraCanvasOfficeArt.h
## UltraCanvas/Plugins/Documents/Word/UltraCanvasOfficeArt.cpp
ShapeProperties::adjustStated: which adjust values a shape states

## Tests/PresentationPptxTest.cpp
preset geometry: presets worked out, adjust values drawn and kept through .pptx and .odp

## Apps/DemoApp/UltraCanvasDependenciesExamples.cpp
ECMA-376's preset shape definitions listed (bundled data)

## Tests/PresentationPptTest.cpp
## Tests/fixtures/make-ppt-fixtures.py
ppt-adjusted-shapes.ppt: shape types' adjust values read as DrawingML's

## UltraCanvas/core/UltraCanvasPresentationOdpWriter.cpp
a preset's shaded parts written as LibreOffice's H / I / J / K, its mirroring as draw:mirror-* with the turn the other way

## UltraCanvas/core/UltraCanvasPresentationOdp.cpp
an enhanced path's shading commands (H, I, J, K) read, drawn as the fill
