# Masterfile_modules

Authoritative module registry for the ULTRA OS / UltraCanvas framework.
This file enumerates the top-level modules and the rules each module must
follow. Each section pairs a one-paragraph purpose with the public function
surface that downstream applications and plugins can depend on.

---

### **1. UltraCanvas**

UI widget framework — windows, controls, layout, rendering. Sources under
`UltraCanvas/{include,core,libspecific,OS/<Platform>,Plugins}`.

**DataFormats section** — framework-wide structured-data facilities under
`UltraCanvas/{include,core}/DataFormats/`. These are core services (usable by
core, plugins and applications alike; never implemented inside a file-type
plugin). Public engines are always wrapped behind an UltraCanvas-owned API so
the backing implementation can be replaced without affecting callers.

- **UltraCanvasJSON** (`DataFormats/UltraCanvasJSON.h`) — general-purpose JSON
  parsing and serialization, backed by the vendored yyjson engine
  (`UltraCanvas/third_party/yyjson`, MIT). Public surface:
  - `JSONValue` — value-semantic DOM (Null / Boolean / Number / String /
    Array / Object; objects preserve insertion order); accessors
    `GetBoolean/GetInteger/GetNumber/GetString` (fallback-based, never throw),
    structure access `At/Find/Get/Contains/GetSize/operator[]`, mutation
    `Append/Set/Remove`, builders `MakeArray/MakeObject`.
  - `JSON::Parse`, `JSON::ParseFile` — strict RFC 8259 by default; opt-in
    comments / trailing commas / Inf-NaN via `JSONParseOptions`; errors are
    reported through `JSONParseResult` (message, byte position, line, column);
    nesting depth is limited to defend against hostile input.
  - `JSON::Serialize`, `JSON::SerializeToFile` — compact or pretty output via
    `JSONSerializeOptions`; output is always strictly valid JSON.
  - `JSON::EscapeString` and framework-type helpers
    `FromColor/ToColor`, `FromPoint/ToPoint`, `FromRect/ToRect`.

- **UltraCanvasVectorStorage** (`DataFormats/UltraCanvasVectorStorage.h`) — the
  framework's universal 2D vector document structure,
  `VectorStorage::VectorDocument`: the in-memory drawing every vector file
  format reads into and writes out of (SVG, XAR, EMF, WMF, DXF, DWG, ODG read;
  those plus PDF, AI, EPS, CDR written — the converters are the Vector
  plugin, `Plugins/Vector/`, documented in
  `Docs/UltraCanvas/UltraCanvasVectorConverters.md`). Core rather than
  plugin-owned so that elements, tests and applications can hold and draw a
  drawing whether or not the converter plugin is built. Implementation in
  `core/DataFormats/UltraCanvasVectorStorage.cpp`. Public surface:
  - `VectorDocument` — `Size` (points), `ViewBox`, `BackgroundColor`,
    `Layers`, `Definitions`, `SourceUnit` / `PointsPerSourceUnit`,
    `AddLayer` / `RemoveLayer` / `FindElementById` / `GetBoundingBox` /
    `FitToContent` / `Clone`.
  - `VectorLayer : VectorGroup` (`Name`, `Visible`, `Locked`, `Opacity`, CAD
    layer-table fields) → `VectorGroup` → elements: `VectorRect`,
    `VectorCircle`, `VectorEllipse`, `VectorLine`, `VectorPolyline`,
    `VectorPolygon`, `VectorPath` (`MoveTo/LineTo/CurveTo/QuadraticTo/ArcTo/
    ClosePath`, `GetLength`, `GetPointAtLength`, `Flatten`), `VectorText`
    (spans), `VectorImage`, `VectorSymbol` / `VectorUse`; every element has
    `Id`, `Style` (`FillData` variant of colour / gradient / pattern,
    `StrokeData` with the line gallery — `StartArrow` / `EndArrow`,
    `WidthProfile`, `Brush` — opacities, blend, an optional Xara-style
    `Transparency` ramp with its mix, clip, mask, `ShapeFillRule` - non-zero
    or even-odd), `Effects` (optional
    `ShadowEffect`, `FeatherEffect`, `ContourEffect` and `BevelEffect`),
    an optional double-precision `Matrix3x3` `Transform`,
    `GetBoundingBox()` in its parent's space and `Clone()`. The Xara-class
    containers `VectorClipView` (keyholes clip the rest), `VectorBlend`
    (steps between children) and `VectorMould` (children warped into an
    envelope or perspective shape) are groups too (`IsGroupType`).
  - Geometry helpers shared by the renderer, the editor and the writers:
    `BuildOutlinePath` (any shape's outline as path data), `FlattenPathData`,
    `PathEndpoints`, `ArrowheadOutline`, `VariableWidthOutline`.
  - `DataFormats/UltraCanvasVectorGeometry.h` — polygon booleans and
    offsetting over path data, a planar-map clipper in core:
    `PolygonBoolean` / `PathBoolean` (union, subtract, intersect, exclude,
    per-input fill rules), `SlicePath`, `OffsetPolygons` / `OffsetPath`
    (round, mitre, bevel joins), `FlattenToPolygons`, `PolygonsToPath`,
    `PolygonSetArea`, `WindingNumber`, `PolygonSetContains`. What
    `CombineShapes`, the contour effect and the XAR writer use.
  - `ParsePathString` / `SerializePathData`, `ParseColorString`,
    `ParseTransformString` / `SerializeTransform`; `LengthUnit`,
    `PointsPerUnit`, `LengthUnitSymbol`.
  - `DataFormats/UltraCanvasVectorRenderer.h` — `VectorRenderer` draws a
    document, layer or element into any `IRenderContext`
    (`VectorRenderOptions`, `VectorRenderStats`), effects included: shadows
    and feathers from a blurred silhouette raster cached per object
    (`ClearCaches`, `EffectCacheSize`), transparency ramps and mixes through
    masked groups and blend modes, arrowheads / width bands / brush stamps
    from the outline; `HitTestElement` / `HitTestDocument` (bounding boxes,
    carried through ancestor transforms).
  - `DataFormats/UltraCanvasVectorPathOps.h` — `PathOps::NormalizePath` and
    friends: any command mix down to absolute move / line / cubic segments
    (SVG arcs via endpoint-to-centre conversion), rect / rounded-rect /
    ellipse segment builders; what every writer and hit test walks.
  - `UltraCanvasVectorElement` (`UltraCanvasVectorElement.h`) — the viewer
    element: `SetDocument`, zoom ladder with cursor-anchored smooth wheel
    zoom, drag pan, `ScreenToDocument` / `DocumentToScreen`, layer
    visibility, bounding-box `Select` interaction mode. View only.

- **UltraCanvasVectorEdit** (`DataFormats/UltraCanvasVectorEdit.h`,
  namespace `VectorEdit`) — the editing layer over `VectorDocument`, no UI
  in it; doc `Docs/UltraCanvas/UltraCanvasVectorCanvas.md`. Tree helpers
  `EnsureIds` / `GenerateId` / `ReserveId` / `ParentOf` / `IndexInParent` / `LayerOf` /
  `TopLevelOf` / `ParentToDocument` / `DocumentBounds` / `AllElements` /
  `Detach`. `VectorSelection` (ordered elements, `Bounds`, listeners,
  `Rebind` by Id after an undo). `VectorHistory` (`BeginEdit` / `EndEdit`
  with coalescing / `CancelEdit` / `Record` / `Undo` / `Redo`, labels, a
  memory budget; whole-document snapshots restored into the live document
  object). `VectorHitTester` (`HitTest` on fill and stroke with a
  tolerance through every ancestor transform, `ElementsIn`; a geometry-only
  render context, no window). Operations: `TransformElements` /
  `TranslateElements` / `ScaleElements` / `RotateElements` /
  `SkewElements` about a document-space pivot, `BakeTransform`,
  `ReorderElements` (`ZOrderMove`), `GroupElements` / `UngroupElements` /
  `ReparentElement` (placement preserved), `DeleteElements`,
  `DuplicateElements`, `AlignElements` / `DistributeElements`,
  `ConvertToPath` / `OutlineOf`, `CombineShapes` (`CombineOp` Add /
  Subtract / Intersect / Slice, Xara's Combine Shapes over the outlines);
  `UngroupElements` dissolves the ClipView / Blend / Mould containers too.
- **UltraCanvasBezierPath** (`UltraCanvasBezierPath.h`) — the editing model
  of a path: `BezierNode` (anchor, two handles, `BezierNodeType` Corner /
  Smooth / Symmetric), `UltraCanvasBezierSubpath` (`InsertNodeAt` by de
  Casteljau, `RemoveNode`, `SetNodeType`, `MoveAnchor`, `MoveHandle` under
  the type rules, `DragSegment`, `Reverse`, `HitTestOutline`,
  `ContainsPoint`, `Flatten`, `Bounds`, `BuildPath`) and
  `UltraCanvasBezierPath` (`FromPathData` / `ToPathData` - every command
  kind in, absolute M / L / C / Z out - `FromSVGPathData` /
  `ToSVGPathData`, `FromPolyline` with Douglas-Peucker simplification and
  Catmull-Rom tangents, `HitTestNode`, `Transform`). `SimplifyPolyline`.
- **UltraCanvasVectorCanvas** (`UltraCanvasVectorCanvas.h`) — the editing
  element, the vector twin of `UltraCanvasPaintSurface`: pasteboard, page
  with shadow, grid (`VectorGridSpec`), rulers in any unit, guides pulled
  from the rulers (`VectorGuide`), snapping to guides / page / objects /
  grid (`VectorSnapOptions`, `Snap` → `VectorSnapResult`), the selection's
  handles in scale or rotate mode (`VectorHandle`, `HitTestHandle`,
  `SetRotationCenter`), `HitTest` / `ElementsIn`, zoom / pan (`SetZoomAt`,
  `ZoomToPage` / `ZoomToDrawing` / `ZoomToSelection`, `DocToView` /
  `ViewToDoc` / `PixelsToDoc`), and the tool hooks `onToolPress / Drag /
  Release / Hover / DoubleClick / Key`, `onDrawOverlay`, `onViewChanged`,
  `onGuidesChanged`, `onFilesDropped`; `VectorPointerEvent` carries the raw
  and snapped document point. Edits nothing itself.
- **UltraCanvasGradientEditor** (`UltraCanvasGradientEditor.h`) — the stops
  of a gradient on a strip: select / drag / add / remove, `SetStops` /
  `GetStops` / `AddStopAt` / `RemoveStop` / `SetStopColor` /
  `SetStopPosition` / `ColorAt` / `Reverse`, `onStopsChanged` /
  `onStopsChanging` / `onSelectionChanged`. Doc:
  `Docs/UltraCanvas/UltraCanvasGradientEditor.md`.

- **UltraCanvasModelStorage** (`DataFormats/UltraCanvasModelStorage.h`) — the
  framework's universal 3D scene structure, `ModelStorage::ModelDocument`: the
  in-memory model every 3D file format reads into and writes out of, as
  `VectorStorage::VectorDocument` is for 2D. Core implementation in
  `core/DataFormats/UltraCanvasModelStorage.cpp`. Content is addressed by
  index (glTF-style flat arrays), because 3D formats are natively
  reference-based and one mesh drawn by many nodes is the normal case.
  Public surface:
  - `ModelDocument` — asset metadata; `SourceUnit` / `UnitScaleToMeters` /
    `Up` / `Chirality` (what the file declared; readers never rescale
    geometry); `Scenes`, `Nodes`, `Meshes`, `Materials`, `Images`,
    `Samplers`, `Skins`, `Animations`, `Cameras`, `Lights`.
  - `ModelMesh` / `MeshPrimitive` — `Positions` (double, for CAD-scale
    coordinates), `Normals`, `Tangents`, open-ended named `Attributes`
    (texture coordinate and colour sets, skin joints/weights, and arbitrary
    per-vertex properties such as PLY's or LiDAR intensity), `Indices` and
    `FaceStarts` (n-gons survive), `SmoothingGroups` (a 32-bit mask per face,
    filled from OBJ `s` statements and the 3DS `SMOOTH_GROUP` chunk, so
    creases round-trip instead of being resolved into normals and lost),
    `Material`, morph `Targets`.
  - `ModelMaterial` — PBR metallic-roughness plus an optional fixed-function
    `PhongParams`, whichever the source stated; `DeriveMissingModel()` fills
    the other. `TextureRef`, `ModelImage`, `ModelSampler`.
  - `ModelNode` / `ModelScene` / `ModelSkin` / `ModelAnimation` — scene graph
    with TRS or matrix transforms, instancing, skinning and keyframe
    animation.
  - `Brep` (`BrepData`, `DataFormats/UltraCanvasBrepStorage.h`) — exact
    boundary representation held **beside** the meshes, not instead of them:
    what STEP, IGES, ACIS/SAT, Parasolid XT, OpenNURBS `.3dm` and DWG's
    `3DSOLID` / `REGION` / `BODY` / `SURFACE` actually contain. Trimmed
    surfaces — plane, cylinder, cone, sphere, torus, extrusion, revolution,
    ruled and rational B-spline — with the topology that closes them into
    solids (solid → shell → face → loop → coedge → edge → vertex), curves in
    space and in the surface's parameter space, and `Validate()` for the
    structural soundness a reader owes its caller. A `ModelNode::Solid` places
    a body as `ModelNode::Mesh` places a mesh. Implementation in
    `core/DataFormats/UltraCanvasBrepStorage.cpp`.
  - Operations: `Triangulate` / `TriangulateAll` (ear clipping, so concave
    n-gons are right), `RecomputeNormals` (area-weighted, and
    smoothing-group-aware — it splits a vertex where a crease requires two
    normals), `WeldVertices` (attribute-aware, and searching a cell's 26
    neighbours so vertices straddling a lattice boundary still merge),
    `FlattenTransforms`, `ConvertUpAxis`, `GlobalTransform`, `ComputeBounds`,
    `TessellateBreps` (approximating exact bodies at a tolerance the *caller*
    chooses, and leaving them in place), `Matrix4x4::DecomposeTRS`.
  - Supporting core headers, both used by the mesh and B-rep halves:
    `DataFormats/UltraCanvasModelMath.h` (`Vec2d`, `Vec3d`, `Vec3f`, `Vec4f`,
    `Quatd`, `Matrix4x4`, `Bounds3D` — separate so `BrepStorage.h` can use
    them without a circular include) and
    `DataFormats/UltraCanvasPolygonTriangulation.h` (ear clipping with hole
    bridging, and Newell projection for polygons in space).
  - `ModelConverter::IModelFormatConverter`
    (`DataFormats/UltraCanvasModelConverter.h`) — the read/write interface
    every 3D format implements, mirroring `IVectorFormatConverter`:
    file/memory/stream import and export, signature validation,
    `FormatCapabilities`, a `WarningCallback` a lossy conversion must use, and
    `Precision` (`NumericPrecision::Compact` / `Full`) choosing between six
    significant digits and exact round-trip digits for text formats.
    The first B-rep converter is **STEP** (`Plugins/Models/STEP/`), split into
    a Part 21 syntax layer (`UltraCanvasStepFile.h` - instances, complex
    instances, strings, escapes, comments; it interprets nothing) and an
    AP203/214/242 entity layer (`UltraCanvasStepConverter.h`) that fills
    `ModelDocument::Brep` and writes it back out. Consult that header for what
    it reads and what it deliberately does not.
    **PLY** (`Plugins/Models/PLY/`) reads and writes all three encodings and is
    the format with no fixed schema: a per-vertex property nothing else has a
    field for survives as a named `AttributeSemantic::Custom`.
    **Alembic** (`Plugins/Models/Alembic/`) is split the same way: an Ogawa
    container and object/property layer (`UltraCanvasOgawaFile.h`) under an
    AbcGeom reader (`UltraCanvasAlembicConverter.h`) for Xform, PolyMesh, SubD
    and FaceSet. First time sample only, and read-only.
    **FBX** (`Plugins/Models/FBX/`) is split the same way again: the container
    - header, node records, typed properties and deflate arrays, in both the
    binary and the ASCII encoding (`UltraCanvasFbxFile.h`) - under a reader for
    Autodesk's object set (`UltraCanvasFbxConverter.h`). It is the one format
    whose scene is a *connection graph* rather than a tree, and the one with a
    real transform chain (pivots, offsets, pre- and post-rotations); consult
    that header before assuming a node's placement is TRS. `.fbx` is also the
    one extension naming two file formats: 7.x binary and 6.x ASCII share
    neither a byte layout nor an object model (6.x has no object ids, keeps
    geometry inside the `Model`, and writes animation as `Takes`), and both are
    read. Read-only, and gated on zlib.

    **X3D and VRML97** (`Plugins/Models/X3D/`) are split the same way again,
    along an axis none of the others need: one *semantic* layer over two
    *encodings*. `UltraCanvasX3DScene.h` is the scene as a tree of typed nodes,
    with a reader per encoding under it — XML via tinyxml2, and the Classic
    VRML syntax that `.x3dv` and `.wrl` both use — and
    `UltraCanvasX3DConverter.h` is the node set on top, which does not know
    which syntax it was handed. It reads the `Transform`/`Group` hierarchy with
    DEF/USE instancing, `IndexedFaceSet` and the other `*Set` nodes, the
    Immersive profile's Box/Sphere/Cylinder/Cone,
    `Appearance`/`Material`/`ImageTexture`, lights, viewpoints, and animation
    assembled from TimeSensor, interpolators and `ROUTE`s. Which encoding a
    file holds is decided from its first line, not its extension. Read-only;
    VRML 1.0 is a different node set under the same extension and is refused by
    name.
    **DirectX .x** (`Plugins/Models/XFile/`) is split the same way again: the
    `xof` container and its two tokenisers, text and binary
    (`UltraCanvasXFile.h`), under a reader for Direct3D's object set
    (`UltraCanvasXFileConverter.h`) - Frame, Mesh, MeshNormals,
    MeshTextureCoords, MeshVertexColors, MeshMaterialList and Material.
    Read-only and geometry only. It is the framework's one **left-handed**
    format, and the reader converts it: Z is negated in every position and
    normal, each frame matrix is conjugated by the same reflection, and every
    face's corners are reversed, so the document is right-handed and a model
    is not delivered as its mirror image. An exporter's own root-frame
    reflection and reversed winding survive that and still cancel, which the
    reader *checks* against the file's own normals. Consult that header before
    assuming anything about its handedness.
    **MilkShape 3D** (`Plugins/Models/MS3D/UltraCanvasMS3DConverter.h`) is the
    one reader with no container layer, because an `.ms3d` has no container to
    speak of: a fixed sequence of packed little-endian structs, a count then
    that many records, with no chunks or offsets. It reads the triangle groups
    as meshes, per-corner normals and UVs, materials with their texture and
    alpha-map paths, smoothing groups as `MeshPrimitive::SmoothingGroups`
    bitmasks, the joint hierarchy (parented by name) with its rotation and
    translation keyframes, and both of the format's two skinning records.
    Read-only, and no optional dependency.
    Converters live in the **Models plugin** (`UltraCanvasModelsPlugin`,
    `Plugins/Models/`, gated by `ULTRACANVAS_PLUGIN_MODELS` and announced by
    `ULTRACANVAS_HAS_MODELS_PLUGIN`), built as its own static library like the
    Vector/CDR/XAR/EPS plugins, with COLLADA and X3D (both tinyxml2) and
    `.blend` and FBX (both zlib) as options inside it.
    `UltraCanvasModelFormatsPlugin`
    (`Plugins/Models/UltraCanvasModelFormatsPlugin.h`) is the façade:
    `CreateConverterForExtension`, `LoadModelDocument`, `SaveModelDocument`,
    `SupportedLoadExtensions` / `SupportedSaveExtensions`, and an
    `IGraphicsPlugin` implementation reaching `LoadGraphicsFile` /
    `SaveGraphicsFile` and the `Model3D` category.
    `RegisterModelFormatsPlugin()` registers it and the STL plugin together,
    and installs the **model preview provider**
    (`include/UltraCanvasModelPreview.h`) that lets core display a format only
    this plugin can read. Core carries one reader, STL, because the Filer's
    thumbnails have always needed one; the plugin links against core, so core
    cannot call it. The seam inverts the question instead of the dependency -
    core asks "is this extension one you read" and "turn this path into a
    `Mesh3D`", and falls back to STL when nothing has answered. That is what
    `UltraCanvasFilerWidget`'s 3D thumbnails, `UltraCanvasMediaViewer`'s
    `MediaKind::Model` and `UltraCanvasSTLElement::LoadFromFile` all go
    through. `.dxf` is dispatchable but not claimed, so a DXF still opens as a
    drawing by default - and still previews as one. Per-format converters, under `Plugins/Models/<FORMAT>/`:
    `ThreeDSConverter` (`Plugins/Models/3DS/UltraCanvas3DSConverter.h`) reads
    Autodesk 3DS - meshes, object matrices, Phong materials with texture maps,
    per-face material groups, cameras and lights - and is read-only.
    `OBJConverter` (`Plugins/Models/OBJ/UltraCanvasOBJConverter.h`) reads and
    writes Wavefront OBJ with its MTL library: n-gon faces kept as n-gons,
    the position/texcoord/normal index streams resolved into unique corners,
    objects, groups and `usemtl`, vertex colours, and the MTL PBR extension.
    `DXFModelConverter` (`Plugins/Models/DXF/UltraCanvasDXFModelConverter.h`)
    reads DXF's 3D entity set - `3DFACE`, polyface and polygon meshes, 3D
    polylines, lines and points - one mesh per layer with the layer's ACI
    colour, complementing the Vector plugin's DXF reader rather than replacing
    it (a drawing belongs in `VectorDocument`, a model here).
    `ColladaConverter` (`Plugins/Models/COLLADA/UltraCanvasColladaConverter.h`)
    reads COLLADA 1.4/1.5 - `<unit>`, `<up_axis>`, the node hierarchy with
    ordered transform elements, `<polylist>`/`<triangles>`/`<polygons>`,
    `profile_COMMON` materials with transparency and textures, vertex colours,
    and matrix or TRS animation channels (matrix keyframes are decomposed into
    translation, rotation and scale). XML through tinyxml2.
    **Blender** (`Plugins/Models/Blend/`) is split the same way as the others,
    and the container half is the unusual one: a `.blend` is Blender's heap
    written out, with an embedded SDNA block describing every struct and field
    in the build that wrote it. `UltraCanvasBlendFile.h` is that container -
    blocks, structs, and a `Ref` that reads a field *by name* at whatever
    offset this file gives it, so a build that moved a field still reads -
    and `UltraCanvasBlendConverter.h` is Blender's object model on top:
    the object hierarchy, meshes in both layouts Blender has shipped
    (MVert/MPoly/MLoop through 3.x, named CustomData attribute layers from
    3.6), n-gons, per-corner UVs and colours, and materials. `ReadBlendFileInfo`
    remains for callers that want only a description. **What is read is the
    cage before modifiers** - a `.blend` stores them unapplied, so the
    evaluated model is not in the file - and the reader warns naming them and
    records them in `Metadata`. Read-only; needs zlib.

- **UltraCanvasCADPalette** (`DataFormats/UltraCanvasCADPalette.h`) - the
  AutoCAD Color Index palette, `AciPaletteColor(aci)`: exact classic colours
  1-9, the 250-255 grey ramp, and the standard 24-hue construction for 10-249.
  Core rather than plugin-owned because both the 2D vector converters and the
  3D model converters resolve ACI.
  See `Docs/Research/UltraCanvas3DModelProposal.md` for the format survey the
  structure is derived from, and what is deliberately out of scope (B-rep
  solids: STEP, IGES, ACIS, DWG `3DSOLID`).

**HTMLReader section** — the framework's one implementation of reading HTML
and CSS, under `UltraCanvas/{include,core}/HTMLReader/`, always built, in
`namespace UltraCanvas::HTML`. HTML, CSS and HTML entities are read through
it and nowhere else (AGENTS.md, *Core conventions*; `scripts/check_html_reuse.py`
blocks a new tag stripper, entity table, `style=""` splitter or selector
matcher). Used by the eBook viewer and engines, UltraMail, the Vector
plugin's SVG reader and UltraWeb's web pages. Doc:
`Docs/UltraCanvas/UltraCanvasHTMLReader.md`.

- **HTMLParser / HTMLDocument** (`HTMLReader/HTMLParser.h`,
  `HTMLReader/HTMLDocument.h`) — `Parser::Parse(html)` → `Document`
  (tolerant HTML/XHTML: unclosed elements, void and self-closing tags,
  comments, CDATA, doctype and `quirksMode`, entities, raw-text `<style>` /
  `<script>`; `Errors()` lists repairs; inside an inline `<svg>` / `<math>`
  the names keep their vocabulary's case, `linearGradient`, `viewBox`;
  every node read from the text carries `sourceStart` / `sourceEnd`, its
  byte range there).
  `Node` (one struct per node; HTML tag and attribute names lower-case,
  attribute lookup exact then case-insensitive) with `GetAttribute`, `HasClass`,
  `ClassList`, `TextContent`, `FindFirst`, `ForEachElement`; `Document` with
  `Body`, `Head`, `GetElementById`, `title`, `meta`, `styleSheets`,
  `styleSheetLinks`. Elements nest at most `kMaxTreeDepth` (128) deep,
  deeper ones are kept as leaves (a hostile mail's nesting cannot overflow
  the stack). Helpers without a DOM: `DecodeEntities` (every HTML 4
  entity and numeric references), `ExtractPlainText(html, layout)` (tags
  gone, `<script>`/`<style>` bodies dropped, entities decoded; one line by
  default - whitespace and no-break spaces collapsed, an inline element such
  as `<b>` keeping a word whole, a block separating words -
  `PlainTextLayout::Lines` keeps the text's line structure - paragraphs,
  `<br>`, table rows and cells, list items, `<pre>` - and leaves out hidden
  content; `ExtractPlainText(const Node&)` the single line for a parsed
  element).
- **HTMLSourceText** (`HTMLReader/HTMLSourceText.h`) — a line of text edited
  in the HTML source and nowhere else: `SourceText(source, parts)` maps the
  nodes one line shows (`SourceTextPart`; the element builder's
  `BuildResult::textRuns` lists them per label) onto the bytes they were
  read from, `Text()` is the line as a field shows it, `EditsFor(edited)`
  the fewest `SourceEdit`s that make it read `edited` (word-level diff,
  entities and markup kept, typed text escaped, a newline the line's own
  `<br>`, `asciiOnly` for files that are not UTF-8); `ApplySourceEdits`,
  `EscapeSourceText`. Used by UltraPress's website editor.
- **CSSStyleSheet** (`HTMLReader/CSSStyleSheet.h`) — `StyleSheet::ParseAppend`
  (rules with specificity and source order, `@media` against
  `SetMediaWidth`, comments), `ParseDeclarationList` (a `style=""` value),
  `MediaMatches`; `CssColor::Parse`, `CssLength::Parse` / `ToPx`; selectors:
  type, class, id, attribute (`[a]`, `=`, `~=`, `^=`, `$=`, `*=`, `|=`, `i`),
  `:link`, the structural pseudo-classes, descendant chains (`>` read as
  descendant). **Selector matching for any tree**: `SelectorMatches<Traits>`,
  `CompoundMatches<Traits>`, `MatchingRules<Traits>` (the matching rules in
  cascade order) over a Traits type the tree supplies (ten static members:
  `TagIs`, `IdIs`, `HasClass`, `GetAttribute`, `IsLink`, `IsRoot`,
  `IsEmpty`, `SiblingPosition`, `Parent`); `AttributeValueMatches`,
  `NthPositionMatches` are the tree-independent halves.
- **HTMLStyleResolver** (`HTMLReader/HTMLStyleResolver.h`) — the cascade for a
  document: `StyleResolver::AddStyleSheet` / `SetMediaWidth` /
  `Resolve(document, ResolverOptions)` / `StyleOf(node)` → `ComputedStyle`
  (display, inherited text properties, margins, padding, borders per side,
  backgrounds, sizes in px or percent, floats, `box-sizing`, `overflow`,
  `object-fit`, flex and grid - `layoutMode`, the flex / grid container and
  item fields, `GridTemplate`, `GridTrackSpec`, `GridLineSpec`, capped at
  `kMaxGridLines` - links); user-agent defaults and the presentational
  attributes mail uses. `NodeSelectorTraits` is the DOM's view for the
  matcher; `Matches(selector, node)` the stand-alone test.
- **HTMLElementBuilder** (`HTMLReader/HTMLElementBuilder.h`) —
  `ElementBuilder::Build(html, BuildOptions)` / `BuildDocument(document,
  options)` → `BuildResult` (`root` container tree on the CSSLayout engine,
  `title`, `warnings`, `anchors` id → element). `BuildOptions`: `style`
  (ResolverOptions), `userCss`, `viewportWidth`, `enableImages`,
  `resourceLoader`, `onLinkActivated`, `onLinkHovered`, `linkTooltips`,
  `selectableText` (every label joins one `UltraCanvasTextSelection`,
  `BuildResult::textSelection`: the page's text selects and copies as in a
  browser). Blocks become containers, inline runs `UltraCanvasLabel` with Pango
  markup, pictures `UltraCanvasImageElement`, tables the CSSLayout table
  engine, `display: flex` / `grid` the CSSLayout flex and grid engines
  (child elements are items, text between them anonymous items); the tree's
  own scrollbars are off, the host scrolls. Fuzz targets for the parser, the
  CSS and the builder with the layout: `Tests/Fuzz` (ctest smoke runs,
  libFuzzer with `ULTRACANVAS_BUILD_FUZZERS`).
- **HTMLPageLoader** (`HTMLReader/HTMLPageLoader.h`) - `PageLoader(PageLoaderServices,
  PageLoaderLimits)`: `Load(url, onReady)` → `LoadedPage` (kind Html / Text /
  Image / Other / Error, final URL, base, charset, the parsed `Document`,
  warnings), `Cancel`, `GetResource(href)` for the builder's `resourceLoader`
  (cached, fetched on demand, `onResourcesArrived`), `Resolve`, and the static
  `DetectCharset`, `RewriteCssUrls`, `DecodeDataUrl`, `DownloadFileName`;
  `LoadPost` for a form's POST; a non-page answer keeps its bytes and file
  name for the host to save. Fetch, POST, URL resolution and charset conversion are services the
  caller passes in, so it is framework-independent; linked style sheets and
  their `@import`s load before a page is ready;
  mixed-content and file rules; 16 MB / 32 sheets / 512 resources a page.
  `EscapeText` (`HTMLDocument.h`) is DecodeEntities' inverse.
- **UltraCanvasWebView** (`UltraCanvasWebView.h`) - the element that shows a
  page from a URL: `SetServices`, `SetScheduler`, `SetBuildOptions`,
  `Navigate`, `Reload`, `Stop`, `GoBack` / `GoForward` (scroll positions kept),
  `ScrollToFragment`, `ScrollBy`, `Clear`, `SetOpensWebLinks` (off: web
  links to `onExternalLink`, for a viewer of local files), `GetUrl`,
  `GetTitle`, `ResolveLink`; `onUrlChanged`,
  `onTitleChanged`, `onLoadingChanged`, `onLinkHovered`, `onExternalLink`,
  `onNonHtml`. Rebuilds on a new width or arriving pictures; error pages; no
  JavaScript (`<noscript>` shown). Forms the reader fills in and sends
  (`SetInteractiveForms`, `SubmitForm`: GET as a navigation, POST through
  `PageLoader::LoadPost`), what was typed kept across a rebuild.
- **HTMLForms** (`HTMLReader/HTMLForms.h`) - `FormSubmission` (action, method,
  enctype, the entry list; `Encoded`, `Multipart`, `PlainText`, `Body`,
  `ContentType`) and `FormController`, one per `<form>` built with
  `BuildOptions::interactiveForms`: its widgets (held weakly), radio groups,
  `Collect`, `Submit`, `Reset`, `Save` / `Restore`; file inputs (`SetFiles`,
  `BuildOptions::onChooseFiles`, multipart file parts in
  `FormSubmission::files`) and `ActivateControl` for a `<label>`'s click.
- **HTMLRichDocumentImporter** (`HTMLReader/HTMLRichDocumentImporter.h`,
  `namespace UltraCanvas`) — `ImportHTMLToRichDocument(html,
  HTMLRichImportOptions)` / `AppendHTMLToRichDocument(document, html,
  options)` → `UCRichDocument` through the same parser and cascade
  (`quoteLevel`, `resolveImage`, `baseFontSizePx`, `keepFonts`,
  `keepColors`, and for a paste `preAsCodeBlock`, `skipWordListLabels`);
  `dir="rtl"` makes right-to-left paragraphs, and Word's list paragraphs
  (`mso-list`) list items, their typed labels the markers. `UCRichDocument::FromHTML`
  (a rich paste) reads through it; `UCRichDocument::ToHTML` is the writer.

- **UltraCanvasFileAssociations** (`UltraCanvasFileAssociations.h`) — the
  cross-platform "Open with" service: which applications the OS registers
  for a file, and detached launching. Core worker/cache in
  `core/UltraCanvasFileAssociations.cpp`; per-platform backends behind the
  internal `UltraCanvasFileAssociationsBackend.h` under `OS/<Platform>/`
  (Linux/BSD: freedesktop, reading its `.desktop` entries and their icon
  names through `UltraCanvasDesktopEntry`; Windows: SHAssocEnumHandlers /
  IAssocHandler; macOS: NSWorkspace / Launch Services — all three enumerate,
  launch and extract application icons).
  Public surface (`namespace FileAssociations` + `FileAssociationApp`):
  - `GetApplicationsForFiles` — candidates for a selection (intersection),
    default application first, cache-served once prewarmed.
  - `HasDefaultApplication` — does the OS name a default program for this
    file, i.e. would opening it start one? Ask this before handling a file
    some other way; the candidate list also carries applications that merely
    offer to open the type.
  - `OpenWithDefaultApplication` / `OpenWithApplication` /
    `OpenWithApplicationPath` — detached launches (default handler /
    enumerated app / user-picked executable; on Linux/BSD that path may also
    be a `.desktop` file, whose own command is what then runs). A folder
    opens in the file manager; `CanOpenFolders` says whether there is one.
  - `ShowInFileManager` — a file's folder in the file manager, the file
    selected ("Show in folder").
  - `RunsCodeWhenOpened` — whether opening a file of this name would run
    code (a program, script, installer, shortcut, disk image), by name
    alone: what a mail attachment or a preview must never open. UltraMail,
    its threat scanner and the media viewer ask it. Header-only
    (`UltraCanvasRunsCodeWhenOpened.h`), so headless modules can.
  - `GetMimeType` / `GetMimeGenericIcon` — the freedesktop MIME name of a
    file (matched by name, never by reading it) and the generic icon name
    that type falls back to (`application/pdf` → `x-office-document`). Both
    empty on Windows and macOS, which keep no MIME database; exposed because
    the icon-naming rules of `UltraCanvasHostFileIcons` need them.
  - `GetApplicationFilter` / `GetApplicationsDirectory` — file-dialog setup
    for an "Other application…" picker (the picker UI lives with the caller).
  - `PrewarmAsync` / `PrewarmExtensionsAsync` — background-worker warm-up;
    the worker only exists once a caller asks for it.
  See `Docs/UltraCanvas/UltraCanvasFileAssociations.md`.

- **UltraCanvasElevatedFileOperations** (`UltraCanvasElevatedFileOperations.h`)
  — "Delete as administrator": the retry Explorer offers when a delete answers
  "You need permission to perform this action". A second copy of the host
  executable is started through the shell's `runas` verb (Windows shows its
  consent prompt), deletes what the user named and exits; consent is asked
  every time and nothing else is elevated. Platform-free half (the helper's
  delete, the command-line and report encodings) in
  `core/UltraCanvasElevatedFileOperations.cpp`; Windows backend in
  `OS/MSWindows/UltraCanvasWindowsElevatedFileOperations.cpp`; every other
  platform answers Unavailable. Public surface (`namespace
  ElevatedFileOperations`):
  - `RunHelperIfRequested(argc, argv, exitCode)` — host side, first in
    `main()`: turns an elevated relaunch into the helper, and installs the
    retry for this executable.
  - `IsAvailable` / `ProcessIsElevated` / `IsPermissionFailure(ec)` — whether
    to offer the retry, and whether a failure is the kind it resolves.
  - `DeleteElevated(paths)` — one consent prompt, one helper run; returns
    `ElevatedDeleteResult` (Completed with per-entry failures / Declined /
    Failed / Unavailable).
  - `RegisterHelperTask(flag, task)` / `RunElevatedTask(flag, arguments)` —
    another module's task run by the same helper (one consent prompt; the
    task's exit code and report file handed back); only a registered flag is
    ever started elevated. UltraCanvasRemovableDrives lists a drive's holders
    this way, and closes those only an administrator may close.
  `UltraCanvasFilerWidget` offers it from its delete-problem dialog wherever
  the host wired the helper - for `FileRemovalProblem::NotPermitted` only.
  See `Docs/UltraCanvas/UltraCanvasElevatedFileOperations.md`.

- **UltraCanvasFileRemoval** (`UltraCanvasFileRemoval.h`) — deleting for
  good, and why it failed in terms of the user's next step. On Windows
  "access denied" means four things and only one is about permission: a
  read-only file or FOLDER (lifted, put back if the delete still fails), an
  entry already deleted that a program still holds ("delete pending" -
  counted as removed, its folder waited for about two seconds), a file mapped
  into a process (a running program, a picture libvips memory-mapped -
  `InUse`, no administrator gets past it) and the access list
  (`NotPermitted`). Where available (Windows 10 1809+, NTFS) the delete uses
  POSIX semantics, so a held file's name goes at once. Public surface:
  - `RemoveFileSystemEntry(path, ec, &problem)` — one file, link or empty
    folder.
  - `RemoveFileSystemTree(path, ec, &problem, &stoppedAt)` — `remove_all`
    with the reason and the entry that refused.
  - `FileSystemEntryIsDeletePending(path)`, `ClassifyFileRemovalError(ec)`,
    `FileRemovalProblem` (`NoProblem`, `InUse`, `NotPermitted`, `NotEmpty`,
    `Other`).
  Core and the std::filesystem backend in `core/UltraCanvasFileRemoval.cpp`,
  Windows in `OS/MSWindows/UltraCanvasWindowsFileRemoval.cpp`,
  `Tests/FileRemovalTest.cpp`. `UltraCanvasFilerWidget`'s delete and the
  elevated helper remove through it. See
  `Docs/UltraCanvas/UltraCanvasFileRemoval.md`.

- **UltraCanvasCoderModuleRepair** (`UltraCanvasCoderModuleRepair.h`) —
  repairs an installed Windows package whose ImageMagick coder carries a
  Windows system DLL's name (`mpr.dll` in packages up to 0.9.92, or left by a
  newer package extracted over an older one): once loaded, such a coder
  answered every later import of that name in the process, and the shell's
  own DLLs failed with "entry point not found". The image subsystem calls
  `RepairPackagedCoderModules(exeDir)` on Windows before anything can load a
  coder; the pseudo-formats `mpr` and `url` are deleted, a real format (`dpx`,
  `vid`, anything else `System32` holds) is renamed to `<name>-coder.dll` with
  its `.la` pointed at the new file. Platform-free half (and the no-op for
  other platforms) in `core/UltraCanvasCoderModuleRepair.cpp`, the System32
  lookup in `OS/MSWindows/UltraCanvasWindowsCoderModuleRepair.cpp`,
  `Tests/CoderModuleRepairTest.cpp`. See
  `Docs/UltraCanvas/UltraCanvasCoderModuleRepair.md`.

- **UltraCanvasTrash** (`UltraCanvasTrash.h`) — moves files and folders into
  the desktop's trash, from where the system's own file manager restores them.
  `MoveToTrash(path, error)`, `TrashAvailable()`, `TrashDisplayName()`
  ("Recycle Bin" / "Trash"). Backends: `OS/MSWindows/UltraCanvasWindowsTrash.cpp`
  (SHFileOperationW + FOF_ALLOWUNDO, the shell asks before an item the Bin
  cannot hold is destroyed), `OS/MacOS/UltraCanvasMacOSTrash.mm`
  (NSFileManager trashItemAtURL, Finder's Put Back), and
  `OS/Linux/UltraCanvasLinuxTrash.cpp` (freedesktop.org Trash 1.0: home trash,
  or the drive's own `.Trash/$uid` / `.Trash-$uid` - never a cross-drive copy).
  Android and WebAssembly get the failing fallback in `core/UltraCanvasTrash.cpp`
  (`ULTRACANVAS_HAS_NATIVE_TRASH` unset). `UltraCanvasFilerWidget`'s delete
  confirmation uses it for its "Move to the Trash" choice. (UltraCleaner keeps
  its own copy in its headless engine, which does not link UltraCanvas.)
- **UltraCanvasLaunchAtLogin** (`UltraCanvasLaunchAtLogin.h`) — starting a
  program when the user signs in: `SetLaunchAtLogin(entry, enabled, error)`,
  `IsLaunchAtLoginEnabled(id)`, `LaunchAtLoginAvailable()`,
  `LaunchAtLoginCommand(entry)`, `LaunchAtLoginArguments(entry)` (to start the
  same now); `LaunchAtLoginEntry` (id, name, comment, icon,
  executable - empty for this program, the AppImage, the package's launcher
  script or the .app bundle -, arguments, `background` for a program without a
  window). The computer's own list is the record, so an entry switched
  off there reads as off. Backends: `OS/Linux/UltraCanvasLinuxLaunchAtLogin.cpp`
  (an XDG autostart entry in `$XDG_CONFIG_HOME/autostart`, `Hidden=true` over a
  system one), `OS/MSWindows/UltraCanvasWindowsLaunchAtLogin.cpp` (the HKCU
  `Run` key, the Task Manager's `StartupApproved` on / off respected) and
  `OS/MacOS/UltraCanvasMacOSLaunchAtLogin.cpp` (a LaunchAgent with
  `RunAtLoad`). Not available in a Flatpak, a Snap or an MSIX package; Android,
  iOS and WebAssembly get the fallback in `core/UltraCanvasLaunchAtLogin.cpp`
  (`ULTRACANVAS_HAS_NATIVE_LAUNCH_AT_LOGIN` unset). ChatCube's *Settings >
  General > Startup*, UltraToDo and UltraAI (sharing with the Ultra AI Pool
  while it is closed) use it. See `Docs/UltraCanvas/UltraCanvasLaunchAtLogin.md`.
- **UltraCanvasUserFonts** (`UltraCanvasUserFonts.h`) — installing a font
  for the user, without an administrator, and taking it away again:
  `InstallUserFontFile(source, options, result, error)` (`fileName` to install
  under, `replaceExisting`, `makeAvailableHere` - registered in this program
  too), `UninstallUserFontFile(path, error)` (only a file in the user's font
  folder, never one reached through a link or `..`), `IsUserFontFile(path)`,
  `GetUserFontFiles()`, `GetUserFontDirectory()`,
  `UserFontInstallAvailable()`. Only TrueType and OpenType files FreeType
  reads are installed (`.ttf`, `.otf`, `.ttc`, `.otc`). Backends:
  `OS/Linux/UltraCanvasLinuxUserFonts.cpp` (`$XDG_DATA_HOME/fonts`, its
  fontconfig cache rebuilt), `OS/MSWindows/UltraCanvasWindowsUserFonts.cpp`
  (`%LOCALAPPDATA%\Microsoft\Windows\Fonts`, the HKCU `Fonts` value,
  `AddFontResourceEx`, `WM_FONTCHANGE`; Windows 10 1809 and later) and
  `OS/MacOS/UltraCanvasMacOSUserFonts.cpp` (`~/Library/Fonts`). Not available
  in a Flatpak, a Snap, an MSIX package or an App Sandbox; Android, iOS and
  WebAssembly get the fallback in `core/UltraCanvasUserFonts.cpp`
  (`ULTRACANVAS_HAS_NATIVE_USER_FONTS` unset). For FontFinder. See
  `Docs/UltraCanvas/UltraCanvasUserFonts.md`.
- **UltraCanvasFileTimes** (`UltraCanvasFileTimes.h`) — a file's dates read,
  set, and carried to a copy. `FileTimes` (created / modified / accessed,
  nanoseconds since 1970, 0 = unknown), `GetFileTimes(path, out)`,
  `SetFileTimes(path, times)` (0 leaves a date alone),
  `CopyFileTimes(from, to)` (files or folders; true when at least the
  modification date was set), `CanCopyCreationTime()`. Backends:
  `OS/MSWindows/UltraCanvasWindowsFileTimes.cpp` (GetFileTime / SetFileTime:
  created, modified, accessed), `OS/MacOS/UltraCanvasMacOSFileTimes.cpp`
  (utimensat, then setattrlist `ATTR_CMN_CRTIME`), and
  `OS/Linux/UltraCanvasLinuxFileTimes.cpp` (utimensat: modified and accessed -
  the kernel keeps the creation date to itself). Android and WebAssembly copy
  the modification date through `std::filesystem` in
  `core/UltraCanvasFileTimes.cpp` (`ULTRACANVAS_HAS_NATIVE_FILE_TIMES` unset).
  `UltraCanvasFilerWidget` calls it after every file and folder it copies;
  UltraCloud's providers read a file's dates for an upload and set the
  server's on a download with it (UltraNet stays free of it: its FTP options
  carry the date to set, `setRemoteModificationTime`, and report the server's,
  `onRemoteModificationTime`).

- **UltraCanvasInstanceLock** (`UltraCanvasInstanceLock.h`) — one running
  copy of an application per user. `InstanceLock::Acquire(path)` answers
  `Acquired`, `HeldElsewhere` (another copy runs), `Failed` or `Unsupported`;
  the operating system drops the lock when the process ends, so a crash never
  leaves a stale one. Backends: `OS/Linux/UltraCanvasLinuxInstanceLock.cpp`
  and `OS/MacOS/UltraCanvasMacOSInstanceLock.cpp` (`flock`),
  `OS/MSWindows/UltraCanvasWindowsInstanceLock.cpp` (`LockFileEx`); Android and
  WebAssembly get the `Unsupported` fallback in
  `core/UltraCanvasInstanceLock.cpp` (`ULTRACANVAS_HAS_NATIVE_INSTANCE_LOCK`
  unset). `Tests/InstanceLockTest.cpp`. Used by UltraCanvasSingleInstance. See
  `Docs/UltraCanvas/UltraCanvasInstanceLock.md`.

- **UltraCanvasUnixSocketAddress** (`UltraCanvasUnixSocketAddress.h`,
  header-only, not Windows) — the address of a Unix socket at a path of any
  length. `UnixSocketAddress::Resolve(path, error)` fills a `sockaddr_un`;
  a path longer than the 107 bytes it holds is reached through its folder
  on Linux (`/proc/self/fd/<n>/<file>`), and refused with the reason on
  macOS and the BSDs. `Fits(path)` says whether a path needs that. Used by
  UltraMessage's transport and UltraWin's QMP client. See
  `Docs/UltraCanvas/UltraCanvasUnixSocketAddress.md`.

- **UltraCanvasSettingsPageKit** (`UltraCanvasSettingsPageKit.h`, namespace
  `SettingsPageKit`) — the look of an application's settings window, once:
  `UltraCanvasSettingsWindow` (`Create`, `AddSection`, `AddTreeNode`,
  `AddPage`, `resets`, `Finish`, `ShowPage`, `SelectPage`, `onPageShown`,
  `onClosed`) - the tree of pages on the left, the page on the right, the
  page's Restore defaults and Close at the foot; a page's skeleton
  (`MakePage` → `PageParts`, `AddNote`, `AddBodyCaption`) and the controls in
  the window's one type scale (`MakeChoice`, `MakeCheckbox`, `MakeIntSlider`
  / `MakeSliderRow`, `MakeButton` / `MakeButtonRow`, `MakeChoiceRow`,
  `MakeLabelledRow`, `MakeColorBox`, `MakeLabel` / `MakeText`). UltraFiler's
  settings window set the style; it, UltraSnip's and UOS-Settings (a main
  window with the logo above its tree, through `SettingsWindowOptions`) are
  built on the kit; the demo's *Widgets > Settings Window* page shows it.
  A section takes an icon (`AddSection`), a group of settings a framed box
  (`MakeCard`). Core in `core/UltraCanvasSettingsPageKit.cpp`. See
  `Docs/UltraCanvas/UltraCanvasSettingsPageKit.md`.

- **UltraCanvasAppExtension** (`UltraCanvasAppExtension.h`, header only) —
  features another edition of an application adds from source files the
  application does not know: `UltraCanvasAppExtensions<Interface>` keeps the
  ones registered before `main()`, and the application calls them through its
  own interface (`UltraPaintExtension`, `ArtCreatorExtension`,
  `UltraOfficeExtension`, `UltraFilerExtension`, `ChatCubeExtension`). The
  CMake variable `ULTRACANVAS_EXTRA_DIRS` builds such an edition's folder with
  this repository. See `Docs/UltraCanvas/UltraCanvasAppExtension.md`.

- **UltraCanvasSingleInstance** (`UltraCanvasSingleInstance.h`) — one running
  copy of an application per user, built on UltraCanvasInstanceLock: a second
  start asks the running copy over UltraMessage (`<appId>.show`) to come
  forward - or hands it its files to open - and quits. `Claim()`,
  `ListenRaise()` / `ListenOpen(openPaths)` with `MakeOpenRequest(paths)` /
  `Listen(handler)`,
  `Close()`, `BringToFront()`, `RunAlreadyRunningAlert()`. Not in the core
  library: `ultracanvas_single_instance(<target>)`
  (`cmake/UltraCanvasSingleInstance.cmake`) compiles
  `core/AppEntry/UltraCanvasSingleInstance.cpp` into the application and links
  UltraMessage where present. Used by the single-window applications (UltraMail,
  UltraClipboard, UltraNotifications, UltraSnip, UltraToDo, UltraAlbum, FontFinder, DeviceExplorer, UOS-Settings, UltraNetMonitor, UltraDBAdmin, UltraPassword,
  UltraAuthenticator, UltraAccount, UltraAdminSupport, UltraAffiliates, UltraVerify, UltraCleaner, EmailCleaner, UltraClaude, UltraAI,
  UltraSocial, UltraFIBU, UltraWin Manager) and, with their files handed over,
  the document applications (Texter, UltraFiler, UltraViewer, UltraPaint,
  ArtCreator, UltraVideo, AnchorPoint). While it listens, scripts of other
  applications can control the application once its user has allowed it
  (`UltraCanvasScriptBridge.h`, §13; `SetScriptable(false)` keeps them out). See
  `Docs/UltraCanvas/UltraCanvasSingleInstance.md`.

- **UltraCanvasLaunchScreen** (`UltraCanvasLaunchScreen.h`) — the monitor a
  program is started from, handed to it in its environment: its first window
  opens there, and a copy already running shows its window there. Automatic at
  both ends; a desktop names the clicked monitor with
  `SetLaunchScreenProvider(provider)`. Core in
  `core/UltraCanvasLaunchScreen.cpp`, `Tests/LaunchScreenTest.cpp`.

- **UltraCanvasArchiveRun** (`UltraCanvasArchiveRun.h`) — "Extract and
  run": what it takes to start a program that is inside an archive, whose
  virtual path no system can execute. The run folders and the rule for which
  entries are programs, plus the POSIX launch (Linux, the BSDs and macOS
  alike), in `core/UltraCanvasArchiveRun.cpp`; the Windows launch (a job
  object) and download mark in `OS/MSWindows/UltraCanvasWindowsArchiveRun.cpp`.
  Public surface:
  - `IsRunnableArchiveEntry(extension, executableBit[, host])` — Windows by
    extension (`.exe` `.com` `.bat` `.cmd` `.msi`), POSIX by the execute bit
    the archive recorded, or `.AppImage`.
  - `LaunchWatchedProgram(path, workingDirectory, error)` → `WatchedProcess`
    (`IsRunning()`, `GetProcessId()`) — a launch whose end can be waited for,
    counting what the program started (its job on Windows, its process group
    on POSIX); `IsProcessAlive(pid)`, `CurrentProcessId()`.
  - `CopyDownloadMarking(archive, folder)` — Windows: the archive's
    `Zone.Identifier` onto every unpacked file; 0 elsewhere.
  - `DefaultArchiveRunRoot` / `CreateArchiveRunFolder` /
    `RecordArchiveRunProcess` / `RemoveArchiveRunFolder` (only once nothing
    holds a file in it) / `SweepArchiveRunFolders` (what an application that
    closed while its program ran left behind).
  `UltraCanvasFilerWidget::ExtractAndRunEntry` is the caller. See
  `Docs/UltraCanvas/UltraCanvasFilerWidget.md`, *Programs inside archives*.

- **UltraCanvasShellLink** (`UltraCanvasShellLink.h`) — reads a Windows
  shortcut (`.lnk`, the MS-SHLLINK format) on **every** platform: what it
  points at, the icon it is drawn with, and the command line it starts. Byte
  parsing plus `std::filesystem` in `core/UltraCanvasShellLink.cpp` — no
  Windows API, no state between calls, safe on background threads. Public
  surface:
  - `IsShellLinkPath` — recognition by extension, before a file is opened.
  - `ReadShellLink` — `UCShellLink` (target, arguments, working directory,
    comment, relative path, icon location + index, target attributes, size
    and time). False for a file that is missing, truncated or not a link, so
    a file that merely ends in `.lnk` is never mistaken for one.
  - `ResolveWindowsPathOnHost` — maps `C:\…` onto this host by walking up
    from a context path for a Wine prefix (`drive_c` / `dosdevices`), the
    root of a mounted Windows disk, then `$WINEPREFIX` / `~/.wine`. Case
    -insensitive per component, canonical result, empty when the file is not
    here.
  - `ExpandWindowsEnvironmentPath` — `%ProgramFiles%` and the rest of the
    well-known set; an unknown variable is left visible rather than dropped.
  See `Docs/UltraCanvas/UltraCanvasShellLink.md`.

- **UltraCanvasDesktopEntry** (`UltraCanvasDesktopEntry.h`) — freedesktop
  desktop entries (`.desktop`), the Linux/BSD counterpart of a Windows
  shortcut, and the icon themes their `Icon=` names point into. **The
  framework's single reader for the format**: the "Open with" service builds
  its Linux application index with it and the filer widget draws and launches
  the entries a folder holds, so the two cannot disagree about what a
  launcher is called or what it looks like. Plain text plus
  `std::filesystem` in `core/UltraCanvasDesktopEntry.cpp` — no GIO, no GTK,
  safe on background threads. Public surface:
  - `IsDesktopEntryPath` — recognition by extension, before a file is opened.
  - `ReadDesktopEntry` — `UCDesktopEntry` (Type, localized Name / GenericName
    / Comment, Exec / TryExec / Path, Icon, URL, MimeType, Categories,
    StartupWMClass, Terminal / NoDisplay / Hidden) plus `program`, the
    executable it resolves to on this
    machine. False for a file with no `[Desktop Entry]` group, so a file that
    merely ends in `.desktop` is never mistaken for one.
  - `FindDesktopIconFile` — an icon *name* resolved to an image file through
    the configured theme, what it inherits, hicolor and the pixmap
    directories, at the nearest installed size (exact, else scalable, else
    nearest larger). Cached per theme and per lookup.
  - `SetDesktopIconTheme` / `GetDesktopIconTheme` /
    `RefreshDesktopIconThemes` — the theme in use (detected from the GTK and
    KDE settings files) and the way to drop everything cached after it
    changes.
  - `DesktopEntryCommand` — `Exec=` expanded into an argv (field codes
    `%f/%F/%u/%U` filled, `%i/%c/%k` dropped, `%%` literal).
  See `Docs/UltraCanvas/UltraCanvasDesktopEntry.md`.

- **UltraCanvasPropertyList** (`UltraCanvasPropertyList.h`) — Apple property
  lists in both encodings (XML through tinyxml2, binary `bplist00` parsed in
  `core/UltraCanvasPropertyList.cpp`). Deliberately not a general plist
  library: it serves the **top-level dictionary, flattened to text**, which
  is what a bundle or a web location is asked for; nested containers are
  skipped rather than half-modelled. Every offset in a binary plist is
  bounds-checked. `UCPropertyList::Read` / `ReadBytes`, then `Has`,
  `GetString`, `GetBool`, `GetInteger`, `Values`.
  See `Docs/UltraCanvas/UltraCanvasPropertyList.md`.

- **UltraCanvasMacBundle** (`UltraCanvasMacBundle.h`) — macOS application
  bundles and the shortcut files a Mac desktop uses, the third desktop's
  answer beside `UltraCanvasShellLink` and `UltraCanvasDesktopEntry`. Read
  from the files themselves (`core/UltraCanvasMacBundle.cpp`), so a Mac disk
  mounted anywhere shows its applications with their real names and icons.
  Public surface:
  - `IsBundlePath` / `IsApplicationBundlePath` — the packages the Finder
    presents as one object, and the narrower "is it an application".
  - `ReadApplicationBundle` — `UCAppBundle` (display name, identifier,
    version, the executable inside it, the `.icns` it is drawn with, whether
    it is an application). False for a directory with no readable
    Info.plist. The icon search covers the usual omissions: the named file,
    the name plus `.icns`, `CFBundleIconName`, then the `.icns` in Resources.
  - `IsWebLocationPath` / `ReadWebLocation` — the address in a `.webloc`.
  - `IsFinderAliasFile` / `ResolveFinderAlias` — an alias is recognised by
    its bookmark-data magic anywhere, but only macOS can follow one
    (`OS/MacOS/UltraCanvasMacOSAlias.mm`); elsewhere the resolver reports
    false rather than guessing.
  See `Docs/UltraCanvas/UltraCanvasMacBundle.md`.

- **UltraCanvasFolderAccess** (`UltraCanvasFolderAccess.h`) — folders a
  person picked kept reachable across launches. On iOS a folder outside the
  app's container is reachable only through the document picker
  (`UltraCanvasNativeDialogs::SelectFolder`) and only until the app quits:
  `Remember` keeps the access as a security-scoped bookmark and `Restore`
  opens it again at the next start (`OS/iOS/UltraCanvasiOSFolderAccess.mm`);
  `Forget` ends it. Elsewhere `Supported()` is false and nothing is kept
  (`core/UltraCanvasFolderAccess.cpp`). Files a provider has not put on the
  device: `ReadCloudPlaceholder` (an iCloud `.<name>.icloud` stand-in read as
  its file, every platform), `CloudPlaceholderPath`, `NeedsDownload`,
  `Download` (a coordinated read on iOS, done on the UI thread) and
  `DownloadNow` (the same, waited for on a worker, with Cancel) - the file
  display lists them (`FilerEntry::notDownloaded`) and fetches them before an
  open, an *Open with* another application, a copy or a move, and for a
  thumbnail or text page up to `SetPreviewDownloadLimit` (50 MB); the media
  viewer lists them among a folder's files and fetches the one it reaches
  (`onFileDownloaded`). Test:
  `FolderAccessTest`.
  See `Docs/UltraCanvas/UltraCanvasFolderAccess.md`.

- **UltraCanvasCompoundFile** (`UltraCanvasCompoundFile.h`) — read-only OLE2
  compound files ([MS-CFB]), the container of the legacy Office formats
  (`.doc`, `.xls`, `.ppt`, `.msg`). In `core/UltraCanvasCompoundFile.cpp`;
  every chain and offset is bounded. `UCCompoundFileReader::HasSignature`,
  `Open` (UTF-8 path) / `OpenFromMemory`, `ReadStream` / `HasStream` (root
  storage, ASCII case-insensitive), `StreamNames`, `GetLastError`; below the
  root by '/'-separated path: `ReadStreamAt` / `HasStreamAt`,
  `StreamNamesAt` / `StorageNamesAt`. Used by the `.doc` importer, the `.xls`
  reader, the `.ppt` reader, UltraCanvasOfficeEncryption and UltraCanvasOutlookMessage.
  `UCCompoundFileWriter` builds one in memory (`AddStream` with '/'-separated
  storages, `Build`: version 3, mini stream, DIFAT, valid red-black trees), for
  the password-protected Office files.
  See `Docs/UltraCanvas/UltraCanvasCompoundFile.md`.

- **UltraCanvasOutlookMessage** (`UltraCanvasOutlookMessage.h`) — Outlook
  `.msg` messages ([MS-OXMSG]) read through the compound-file reader:
  `UCOutlookMessage::Load` / `LoadFromMemory` → `subject`, `messageId`,
  `inReplyTo`, `from`, `to`,
  `cc`, `date` (UTC, RFC 5322 form), `bodyText`, `bodyHtml` (`PR_HTML`, else
  the HTML encapsulated in the compressed RTF), `attachments`
  (`UCOutlookAttachment`: `filename`, `mediaType`, `contentId`, `hidden`,
  `embeddedMessage`, `data`). `UCDecompressRtf` ([MS-OXRTFCP] LZFu / MELA) and
  `UCHtmlFromEncapsulatedRtf` ([MS-OXRTFEX] `\fromhtml1`). 8-bit text in the
  message's code page (`DecodeWindowsCodePage`). In
  `core/UltraCanvasOutlookMessage.cpp`; used by the media viewer.
  See `Docs/UltraCanvas/UltraCanvasOutlookMessage.md`.

- **UltraCanvasOfficeEncryption** (`UltraCanvasOfficeEncryption.h`) —
  password-protected `.xlsx` / `.docx` / `.pptx` (ECMA-376 agile encryption:
  AES-CBC, SHA-512/256 and Office 2010's SHA-1; Office 2007's standard
  encryption, AES-ECB with no integrity check), decrypted back into their ZIP
  package with UltraCrypt, and written: `EncryptOfficePackage` /
  `EncryptOfficePackageToFile` (AES-256, SHA-512, the DataSpaces storage, in a
  compound file `UCCompoundFileWriter` builds).
  In `core/UltraCanvasOfficeEncryption.cpp`; the integrity HMAC is checked
  before anything is decrypted. `DecryptOfficePackage` / `DecryptOfficePackageFile`
  (`OfficeDecryptStatus`: Decrypted, NotEncrypted, PasswordRequired,
  WrongPassword, Tampered, Unsupported, Damaged, NoCryptoBackend),
  `CheckOfficePassword` (the verifier only), `IsEncryptedOfficePackage`. Used by
  `UltraCanvasSpreadsheet::LoadXLSX` / `LoadXLS` / `LoadFromFile`,
  `UCWordDocumentIO::Load` / `LoadDocx` (each with an optional password) and
  `UltraCanvasFileLoader::RequestDocumentPassword`, which prompts for it; and
  by the writers `SaveToFile` / `SaveXLSX`, `UCWordDocumentIO::Save` /
  `SaveDocx`, `UltraCanvasFileLoader::SaveTextDocument`, with
  `RequestNewDocumentPassword` to ask for a new one. `CheckOfficePassword`
  answers for an OpenDocument file through UltraCanvasOdfEncryption.
  See `Docs/UltraCanvas/UltraCanvasOfficeEncryption.md`.

- **UltraCanvasOdfEncryption** (`UltraCanvasOdfEncryption.h`) — password-protected
  OpenDocument files (`.odt`, `.ods`, `.odp`) as LibreOffice and
  OpenOffice.org 3.2+ save them: each package entry deflated, then
  AES-256-CBC keyed by PBKDF2-HMAC-SHA-1 from a SHA-256 (or SHA-1) start key,
  checked by its 1K checksum. `IsEncryptedOdfPackage`, `DecryptOdfPackage` /
  `DecryptOdfPackageFile` (an ordinary package rebuilt in memory, statuses
  `OfficeDecryptStatus`), `CheckOdfPassword` (one key derivation, for the
  prompt). ODF 1.4's encryption too - the whole package in one
  `encrypted-package`, AES-256-GCM, Argon2id with its lanes (what LibreOffice
  writes for ODF 1.4 in experimental mode). Blowfish is refused by name. No writer. Used by the `.odt` reader
  (`UCWordDocumentIO::Load` / `LoadOdt` with a password), the `.ods` loader
  (`UltraCanvasSpreadsheet::LoadFromFile` / `LoadODS`), `ReadOdpPresentation`,
  and `CheckOfficePassword` - so `RequestDocumentPassword` prompts for them.
  In `core/UltraCanvasOdfEncryption.cpp`.
  See `Docs/UltraCanvas/UltraCanvasOdfEncryption.md`.

- **UltraCanvasPresentationPptx** (`UltraCanvasPresentationPptx.h`) — PowerPoint
  decks (`.pptx`, `.pptm`, `.ppsx`, `.potx`) read as text into a UI-free model:
  `PptxPresentation` → `PptxSlide` (title, hidden, notes) → `PptxShape`
  (title / subtitle / body / text / table / picture, EMU place) →
  `PptxParagraph` (level, bullet, numbered) → `PptxRun`. `ReadPptxPresentation`
  (path, optional password - protected decks decrypt through
  UltraCanvasOfficeEncryption), `ReadPptxPresentationFromPackage`,
  `IsPptxPackage`, `IsPptxExtension`, `PptxPresentationToRichDocument` (an
  outline). `UltraCanvasFileLoader::LoadTextDocument` opens a deck that way.
  For drawing it resolves places, text sizes / colours / fonts / alignment /
  spacing / indents / bullets, insets, turn and mirroring, preset and custom
  outlines, gradients, dashes and arrowheads, fills and backgrounds through the
  layout, master and theme (`themeColors`, `majorFont` / `minorFont`, and the
  pictures' bytes `withPictures`); connectors, styled tables with merged cells
  (`PptxCellStyle`), picture crops, hyperlinks, charts (UltraCanvasDrawingML)
  and SmartArt (its drawing part); `PptxNumberLabel`. Writer:
  `WritePptxPresentation` / `WritePptxPresentationToPackage` (every shape
  kind, tables, pictures, charts, notes, the theme; .pptx / .potx / .ppsx and
  the macro-enabled kinds; a password encrypts it), and
  `PptxPresentationFromRichDocument` (a document laid out as a deck, a slide
  per first-level heading; a deck's outline back as its slides). In
  `core/UltraCanvasPresentationPptxWriter.cpp` and
  `core/UltraCanvasPresentationPptx.cpp`.
  See `Docs/UltraCanvas/UltraCanvasPresentationPptx.md`.
- **UltraCanvasPptxSlideRender** (`UltraCanvasPptxSlideRender.h`) —
  `RenderPptxSlide(deck, index, widthPx)`: a slide of a `PptxPresentation` as
  a `UCPixmap` (background; shapes turned and mirrored in their outlines,
  fills, gradients, dashes and arrowheads; cropped pictures; styled and merged
  tables; charts through the chart engine; text in its fonts, spacing, indents
  and bullets, shrunk to fit). UltraClipboard's slide previews, UltraViewer's
  slides, the Filer's deck thumbnails. In `core/UltraCanvasPptxSlideRender.cpp`.
- **UltraCanvasPresentationPages** (`UltraCanvasPresentationPages.h`) — a deck's
  slides (`.pptx` and kin, `.odp` / `.otp` / `.fodp`) as an `IPDFDocument`'s
  pages: `UltraCanvasPDFView` shows them as a PDF's - zoom, thumbnails, page
  keys, search framed on the shapes; `GetNotes`, `GetPresentation`; protected
  decks report `NeedsPassword` / `WrongPassword`. Read-only. MediaViewer's
  slides and slide show. In `core/UltraCanvasPresentationPages.cpp`.
  See `Docs/UltraCanvas/UltraCanvasPresentationPages.md`.
- **UltraCanvasOdfChart** (`UltraCanvasOdfChart.h`) — OpenDocument chart
  objects for every ODF format: `WriteOdfChartObject` (a `RichChart` as an
  `office:chart` document with its series, styles and table) and
  `ReadOdfChartObject` (back, and LibreOffice's); a spreadsheet's chart with
  its series' ranges into the sheets (`OdfChartSeriesSource`,
  `ReadOdfChartSources`). The `.odt` reader and writer, the `.odp` reader and
  writer, the `.ods` charts. In `core/UltraCanvasOdfChart.cpp`.
  See `Docs/UltraCanvas/UltraCanvasOdfChart.md`.
- **UltraCanvasDrawingML** (`UltraCanvasDrawingML.h`) — DrawingML read once
  for every Office format: `ReadDrawingMLChart` (a `c:chartSpace` chart part
  into `RichChart` - kind, series, colours, categories, title, legend, axis
  ranges), `DrawingMLColor` (srgb / sys / scrgb / preset / scheme colours with
  tint, shade and luminance), `DrawingMLDefaultThemeColors`,
  `WriteDrawingMLChart` (literals, or with `DrawingMLSeriesSource` the
  series' `c:f` cell references and caches - `ReadDrawingMLChartSources`
  reads them back). Local names, any prefix. The `.docx` reader's and the
  PowerPoint reader's charts, and a workbook's. In
  `core/UltraCanvasDrawingML.cpp`.
  See `Docs/UltraCanvas/UltraCanvasDrawingML.md`.
- **UltraCanvasDrawingMLPresets** (`UltraCanvasDrawingMLPresets.h`) — DrawingML's
  187 preset shapes as ECMA-376 defines them: `EvaluateDrawingMLPreset` (a
  preset's paths - filled, shaded, stroked - and its text rectangle for a
  box's size and the shape's adjust values), `DrawingMLPresetAdjustDefaults`,
  `IsDrawingMLPreset`, `DrawingMLAdjustValue` (`PptxShape::adjustValues`).
  The slide renderer's outlines and text boxes, the `.odp` writer's presets.
  In `core/UltraCanvasDrawingMLPresets.cpp`, its table
  `core/UltraCanvasDrawingMLPresetData.inc` generated by
  `scripts/generate_drawingml_presets.py` from the standard's
  `presetShapeDefinitions.xml`.
  See `Docs/UltraCanvas/UltraCanvasDrawingMLPresets.md`.
- **UltraCanvasSpreadsheetChart** (`UltraCanvasSpreadsheetChart.h`) — charts
  on a spreadsheet: `SpreadsheetChart` (a `RichChart` anchored to two cells
  with offsets, its series `SpreadsheetChartSeries` ranges of cells),
  `MakeSpreadsheetChart` (from a block, names and categories found),
  `RefreshSpreadsheetChart` (the data read from the cells again),
  `SpreadsheetChartBox` / `SpreadsheetChartAnchorForBox`,
  `DrawSpreadsheetChart`, and the .xlsx / .ods parts
  (`ReadXlsxSheetCharts`, `WriteXlsxCharts`, `ReadOdsCharts`,
  `WriteOdsSheetCharts`). A sheet keeps them (`SpreadsheetSheet::GetCharts`);
  the grid inserts (`InsertChartFromSelection`), draws, selects, moves,
  resizes, deletes and undoes them and prints them. Every chart of the
  framework a block of cells can feed is a type (`SpreadsheetChartTypes`,
  `MakeSpreadsheetChartOfType`, `SetSpreadsheetChartType`,
  `SpreadsheetChartFitMessage`), picked in the chart gallery
  (`ShowSpreadsheetChartGallery`, on `UltraCanvasGalleryPicker`; the grid's
  `ShowInsertChartDialog` / `ShowChartTypeDialog`) and drawn by
  `CreateRichChartElement` / `DrawRichChart` (`UltraCanvasRichDocumentChart.h`);
  a kind a file format has no form for is kept as an UltraCanvas extension
  beside a column chart. In
  `core/UltraCanvasSpreadsheetChart.cpp`, `core/UltraCanvasSpreadsheetChartIO.cpp`,
  `core/UltraCanvasSpreadsheetChartGallery.cpp`.
  See `Docs/UltraCanvas/UltraCanvasSpreadsheetExamples.md#charts`.
- **UltraCanvasSpreadsheetPicture** (`UltraCanvasSpreadsheetPicture.h`) —
  pictures on a spreadsheet: `SpreadsheetPicture` (the bytes as their file
  holds them, the type, a name, the alt text, a two-cell
  `SpreadsheetChartAnchor`), `MakeSpreadsheetPicture`,
  `SpreadsheetPictureMimeType` / `SpreadsheetPictureExtension`,
  `SpreadsheetPictureOwnSize`, `PlaceSpreadsheetPicture` (at a cell at its own
  size, made smaller to fit), `DrawSpreadsheetPicture` (decoded through
  `UCImage`, a metafile through the vector formats), and the .ods parts
  (`ReadOdsPictures`, `WriteOdsSheetPictureFrames`,
  `OdsPictureManifestEntries`); the .xlsx `xdr:pic` and `xl/media` parts are
  read and written with the charts' drawing (`ReadXlsxSheetCharts`,
  `WriteXlsxCharts`). A sheet keeps them (`SpreadsheetSheet::GetPictures`);
  the grid inserts (`InsertPicture`, `InsertPictureFromData`), draws,
  selects, moves, resizes, deletes, copies, pastes and undoes them, and
  prints them. In `core/UltraCanvasSpreadsheetPicture.cpp`,
  `core/UltraCanvasSpreadsheetChartIO.cpp`.
  See `Docs/UltraCanvas/UltraCanvasSpreadsheetExamples.md#pictures`.
- **UltraCanvasSpreadsheetPivot** (`UltraCanvasSpreadsheetPivot.h`) — pivot
  tables: `SpreadsheetPivotTable` (a source block, row / column / filter
  fields `PivotField` with order, subtotals, hidden items and `PivotGrouping`,
  value fields `PivotValueField` with `PivotSummary` and `PivotShowAs`,
  grand totals), `MakeSpreadsheetPivot`, `MakePivotValueField`,
  `ComputeSpreadsheetPivot` (laid out as `PivotOutput` cells),
  `RefreshSpreadsheetPivot` / `ClearSpreadsheetPivotCells` (written onto a
  sheet), `SpreadsheetPivotFieldItems`, `SpreadsheetPivotDrillDownRows`, and
  the .xlsx / .ods parts (`WriteXlsxPivots`, `ReadXlsxSheetPivots`,
  `WriteOdsPivots`, `ReadOdsPivots`). A sheet keeps them
  (`SpreadsheetSheet::GetPivotTables`); the grid inserts, changes, refreshes
  and removes them (`InsertPivotTable`, `SetPivotTable`, `RefreshPivotTables`,
  `RemovePivotTable`), keeps their cells read-only, refreshes them when the
  source changes and drills into a value. The field list:
  `UltraCanvasSpreadsheetPivotPanel` (`UltraCanvasSpreadsheetPivotPanel.h`),
  `ShowSpreadsheetPivotDialog`. In `core/UltraCanvasSpreadsheetPivot.cpp`,
  `core/UltraCanvasSpreadsheetPivotIO.cpp`,
  `core/UltraCanvasSpreadsheetPivotDialog.cpp`.
  See `Docs/UltraCanvas/UltraCanvasSpreadsheetExamples.md#pivot-tables`.
- **UltraCanvasSpreadsheetFormulaValues** (`UltraCanvasSpreadsheetFormulaValues.h`)
  — what every spreadsheet calculation shares, in formulas and outside them:
  `FormulaSum` (sums without rounding noise), `FormulaRoundNumber`,
  `FormulaNumbersEqual`, `FormulaTextNumber` / `FormulaTextDate` (the number or
  date a text names), `FormulaNumberText`, `CompareFormulaTexts` /
  `CompareFormulaValues`. `core/UltraCanvasSpreadsheetFormulaValues.cpp`.
  See `Docs/UltraCanvas/UltraCanvasSpreadsheetExamples.md#what-counts-as-what`.

- **UltraCanvasPresentationOdp** (`UltraCanvasPresentationOdp.h`) — OpenDocument
  presentations (`.odp`, `.otp` templates, flat `.fodp`) read into
  UltraCanvasPresentationPptx's model (`PptxPresentation` and the rest), so
  `PptxPresentationToRichDocument` outlines either kind of deck and
  `RenderPptxSlide` draws it: `ReadOdpPresentation`,
  `ReadOdpPresentationFromMemory` (a package or a flat file's XML; with
  `withPictures` the pictures' bytes), `IsOdpPresentationFile` (by content),
  `IsOdpExtension`. Titles, subtitles, outline and text-box paragraphs with
  list levels, bullets and numbering from the list styles, groups, tables
  (covered cells kept as empty cells), pictures, speaker notes, hidden slides,
  the slide size from the master's page layout; the look as drawn, each style
  through its parents and defaults: fills and gradients, outlines (dashes,
  arrowheads), outlines' shapes (Office presets, ODF types, enhanced and SVG
  paths, lines and connectors), turns and mirroring, text areas, runs' size,
  colour, typeface and decoration, paragraphs' spacing and margins, list
  labels, table cells' fills, borders and padding (table templates too),
  backgrounds, the theme's colours;
  slide furniture, prompting placeholders, embedded objects and page comments
  left out. A password-protected deck opens with its password
  (UltraCanvasOdfEncryption). Charts are read as chart objects
  (UltraCanvasOdfChart). Writer: `WriteOdpPresentation` /
  `WriteOdpPresentationToMemory` - the deck model as an Impress deck (.odp,
  .otp, flat .fodp): presentation frames, custom shapes turned and mirrored,
  fills, gradients, markers, connectors, pictures, tables, chart objects,
  list-styled bullets and numbering, notes; no password. In
  `core/UltraCanvasPresentationOdp.cpp` and `core/UltraCanvasPresentationOdpWriter.cpp`.
  See `Docs/UltraCanvas/UltraCanvasPresentationOdp.md`.

- **UltraCanvasPresentationPpt** (`UltraCanvasPresentationPpt.h`) — PowerPoint
  97-2003 decks (`.ppt`, `.pps`, `.pot`; [MS-PPT]) read into
  UltraCanvasPresentationPptx's model, so everything that draws, shows,
  prints, edits or outlines a deck takes them: `ReadPptPresentation`,
  `ReadPptPresentationFromMemory` (`withPictures`: the pictures' bytes),
  `IsPptPresentationFile` (a compound file with a "PowerPoint Document"
  stream), `IsPptExtension`. The Current User stream and the UserEditAtom /
  persist directory chain (the last edit of an incrementally saved deck);
  the slide size, fonts, hyperlinks, the picture store; masters (text styles
  by type and level, colour schemes, placeholders, backgrounds; a title
  master as a layout) and layouts from the slides' SlideAtom geom; shapes
  through the .doc reader's OfficeArt layer
  (`Plugins/Documents/Word/UltraCanvasOfficeArt.h`: properties, BStore,
  BLIPs, freeforms, MSOSPT as DrawingML presets) - places in EMU, turns,
  mirroring, fills, gradients, outlines, pictures with crops, placeholders,
  tables (a group with tableProperties); text with paragraph and character
  runs, master inheritance, scheme colours, bullets, numbering
  (StyleTextProp9Atom), hyperlinks, outline text (OutlineTextRefAtom);
  notes, hidden slides, backgrounds, transitions. Encrypted decks refused.
  No writer (saved as .pptx / .odp). In `core/UltraCanvasPresentationPpt.cpp`.
  See `Docs/UltraCanvas/UltraCanvasPresentationPpt.md`.

- **UltraCanvasSpreadsheetXls** (`UltraCanvasSpreadsheetXls.h`) — legacy Excel
  workbooks (`.xls`): Excel 97-2003 (BIFF8) and 5.0/95 (BIFF5), plus the HTML
  tables and Excel 2003 XML files saved under the name, read into a UI-free
  model (`XlsWorkbook` → `XlsSheet` → `XlsCell`, `XlsCellFormat`, `XlsFont`,
  `XlsDefinedName`). Formulas are translated into the spreadsheet engine's
  syntax and every formula cell keeps Excel's cached result. In
  `core/UltraCanvasSpreadsheetXls.cpp`; `UltraCanvasSpreadsheet::LoadXLS`
  (`core/UltraCanvasSpreadsheetXlsIO.cpp`, called by `LoadFromFile`) builds a
  sheet from it, and the file display previews from it. Public surface:
  `DetectXlsFileKind`, `ReadXlsWorkbook(path, out, error, XlsReadOptions)`,
  `ReadXlsWorkbookFromMemory`, `XlsCellText`, `XlsErrorText` /
  `XlsErrorType`, and `ExcelNumberFormatCategory` (shared with the `.xlsx`
  loader). Read only: there is no `.xls` writer.
  See `Docs/UltraCanvas/UltraCanvasSpreadsheetXls.md`.

- **UltraCanvasIconResource** (`UltraCanvasIconResource.h`) — the icons the
  other two desktops keep their applications' faces in, read without either
  of them: the frames of an `.ico`, the `RT_GROUP_ICON` / `RT_ICON` resources
  of a PE binary, and the renditions of an Apple `.icns`. In
  `core/UltraCanvasIconResource.cpp`; reads only the header range and the
  resource section of a program rather than the whole file, and treats every
  offset in the format as untrusted. Public surface:
  - `HasIconResourceExtension` — `.ico`, `.icns`, `.exe`, `.dll`, `.icl`,
    `.cpl`, `.ocx`, `.scr`, `.mun`, by extension alone.
  - `LoadIconResource(path, index, desiredSize)` — the frame nearest the
    wanted size as a `UCPixmap`. Windows' index convention: negative names a
    resource id, non-negative counts icons in resource order.
  - `DecodeIconFileBytes` — the same for bytes already in hand.
  Used by `LoadNativeFileIconPixmap` (`UltraCanvasNativeFileIcons.h`) off
  Windows, and as the fallback for a file the shell declines on it.
  See `Docs/UltraCanvas/UltraCanvasIconResource.md`.

- **UltraCanvasHostFileIcons** (`UltraCanvasHostFileIcons.h`) — the icon the
  HOST desktop draws for a file of a given TYPE: what Explorer puts on a
  `.txt`, Finder on a `.pdf`, the icon theme on a folder. The type-wide
  counterpart of `UltraCanvasNativeFileIcons`, which answers the other
  question — what icon a file carries INSIDE itself — and is asked first.
  Shared key plus the no-op backend in `core/UltraCanvasHostFileIcons.cpp`;
  the lookups per platform under `OS/<Platform>/` (Linux/BSD: the file's MIME
  type from `UltraCanvasFileAssociations`, then the icon-naming-spec names
  through `UltraCanvasDesktopEntry`'s theme resolver; Windows: the shell's
  system image list via `SHGetFileInfoW` + `SHGetImageList`; macOS:
  NSWorkspace). WebAssembly and Android report unavailable. Public surface:
  - `HostFileIconsAvailable` — is there a desktop to ask on this build?
  - `HostFileIconKey(path, isDirectory)` — the cache key files of one kind
    share, so a folder of four thousand `.txt` files costs ONE lookup; pure
    string work, no file access.
  - `LoadHostFileIconPixmap(path, isDirectory, desiredSize)` — the icon as a
    `UCPixmap`, or null (no icon for the type, or no desktop): blocking, for
    a worker thread holding a `NativeFileIconThreadScope`.
  - `RefreshHostFileIcons` — forget the lookups after a theme change.
  Used by `UltraCanvasFilerWidget` under Display > File icons > Host OS icons.
  See `Docs/UltraCanvas/UltraCanvasHostFileIcons.md`.

- **UltraCanvasFilePreviews** (`UltraCanvasFilePreviews.h`) — the registry of
  file preview providers: a format registers, under its extensions, a
  thumbnail (`RenderThumbnail`, at a `FileThumbnailRequest` size) and/or a
  preview document (`ReadDocument`, the start of its text as a
  `UCRichDocument`); callers ask `RenderFileThumbnailFromProvider`,
  `RenderFileThumbnailAs`, `ReadPreviewDocument` and `CanRenderFileThumbnail` /
  `CanReadPreviewDocument`. Any number of providers, the latest registration
  of an extension winning; thread-safe for the Filer's thumbnail workers. The
  formats compiled in register on the first query
  (`RegisterBuiltinFilePreviewProviders`, `core/UltraCanvasFilePreviewsBuiltin.cpp`):
  PDF first page, EPUB / Mobipocket covers, video poster frames, Word-processing
  documents and PowerPoint decks. `UltraCanvasFilerWidget` reaches those
  formats only through it. The single-provider seams
  `UltraCanvasVectorPreview.h` and `UltraCanvasModelPreview.h` predate it. See
  `Docs/UltraCanvas/UltraCanvasFilePreviews.md`; tests in
  `Tests/FilePreviewsTest.cpp`.
- **UltraCanvasFontFile** (`UltraCanvasFontFile.h`) — reads a font definition
  file (ttf / ttc / otf / otc / woff / woff2 / Type 1 / bdf / pcf / fon) as a
  document rather than as something to render text with: its name records are
  metadata, and a line of its own glyphs is a thumbnail. Implemented in
  `core/UltraCanvasFontFile.cpp` on FreeType alone — no fontconfig, no Pango,
  no render context and no installed font, with one `FT_Library` per call so
  the whole surface is safe on background threads (which is what lets the
  filer thumbnail a folder of fonts). Public surface:
  - `IsFontFileExtension` / `FontFormatForExtension` / `FontFormatName` —
    recognition by extension, before a file is opened.
  - `ReadFontFileInfo` — `FontFileInfo` (container format, file size, face
    count) with one `FontFaceInfo` per face: the decoded name records
    (family, subfamily, full/PostScript name, version, copyright, trademark,
    manufacturer, designer, license, license URL, sample text) plus glyph
    count, units per em, scalable / fixed-width / kerning / bold / italic and
    the strike sizes of a bitmap face. Never throws on a malformed file.
  - `RenderFontSpecimenPixmap` (+ `FontSpecimenOptions`) — a ready-to-draw
    `UCPixmap` card carrying a line of the font's own glyphs, fitted to the
    box; a symbol face with no Latin glyphs falls back to its own first
    glyphs. No shaping: glyph lookup plus kerning, which is what is possible
    without a registered font and a Pango context.

  Registration for actual text rendering is the application's, not this
  module's: `UltraCanvasApplicationBase::RegisterFontFile` /
  `IsFontFileRegistered` / `GetRegisteredFontFiles` add a file's faces to the
  process by name (FontConfig on Linux/Android/WASM, GDI `FR_PRIVATE` +
  FontConfig on Windows, CoreText process scope on macOS), followed by
  `RefreshFontConfiguration()` so the new family resolves in the next layout
  (the bundled fonts at an application's start through
  `RegisterPlatformBundledFonts()`, one per platform in `OS/<Platform>/`;
  `RegisterBundledFontsWithoutApplication()` runs the same start-up font
  steps in a tool that has no application - the `videofx` tool drawing
  titles),
  and `UltraCanvasWindowBase::RefreshAfterFontChange()` on every window (a new
  layout and a full repaint, popups too; also run when the Windows system
  fonts arrive after a cold start). Process-private and permanent: there is
  no unregister. `UltraCanvasFontCoverage.h` (`core/UltraCanvasFontCoverage.cpp`):
  `CountCharactersWithoutFont` / `FindScriptsWithoutFont` - the characters of
  a text no font covers (drawn as hex boxes), by script, each with a free Noto
  font and its download page - plus `FontDownloadUrl` and
  `IsFontFamilyAvailable`, and `FontFamilySubstitute` /
  `GetFontFamilySubstitutes` - the installed font that stands in for a family
  by name (Helvetica in Arial on Windows; aliases in the generated
  fontconfig set). `UltraCanvasRichTextEdit::GetFontReport` and its
  notice use them (`FontCoverageTest`, `RichTextEditElementTest`).
  See `Docs/UltraCanvas/UltraCanvasFontFile.md`.

  The desktop's interface and monospace fonts are
  `UltraCanvasApplication::GetSystemFontStyle()` /
  `GetDefaultMonospacedFontStyle()` (what an empty `fontFamily` resolves to),
  filled by each platform's `DetectSystemFontStyleNative`: the message font
  of the non-client metrics and Consolas on Windows
  (`OS/MSWindows/UltraCanvasWindowsSystemFont.cpp`), `[NSFont systemFontOfSize:]`
  and the system monospace on macOS, GSettings / `kdeglobals` /
  `settings.ini` on Linux and the BSDs (`OS/Linux/UltraCanvasLinuxSystemFont.cpp`),
  the bundled Ubuntu / Ubuntu Mono at 12 pt where none answers. The parsers
  of those forms are the header-only `UltraCanvasSystemFont.h`
  (`ParseGtkFontName`, `ParseKdeFontEntry`, `ReadIniValue`), tested without
  a desktop. See `Docs/UltraCanvas/UltraCanvasSystemFont.md`.

  The rest of the desktop's look is `UltraCanvasApplication::GetHostAppearance()`
  (`UltraCanvasHostAppearance.h`, header-only and pure: `HostAppearance` -
  dark, high contrast, reduced motion, the accent, the two fonts, the text
  scale, the source - `DefaultHostAppearance`, `ApplyHostAppearanceOverride`
  for `ULTRACANVAS_HOST_APPEARANCE`, `HostAppearanceReport`, `ColorFromHex`,
  the Windows raw-value conversions), filled by `DetectHostAppearanceNative`:
  the registry, the metrics and DWM on Windows
  (`OS/MSWindows/UltraCanvasWindowsHostAppearance.cpp`), AppKit on macOS
  (`OS/MacOS/UltraCanvasMacOSHostAppearance.mm`), on Linux and the BSDs the
  portal's colour scheme, GSettings, the XSETTINGS manager's property (X11),
  `kdeglobals` and `settings.ini` (`OS/Linux/UltraCanvasLinuxHostAppearance.cpp`,
  the pure readers `HostAppearanceLinux` in the header, the session helpers
  `UltraCanvasLinuxDesktop.h`), the browser's media queries in WebAssembly,
  the default with the font detectors' fonts on Android. The platforms'
  change events (`WM_SETTINGCHANGE` and its kin, KVO on
  `effectiveAppearance`, XSETTINGS' `PropertyNotify` and the config folders
  watched by `UltraCanvasLinuxHostAppearanceWatch`, the media queries'
  `change`) call `ScheduleHostAppearanceRefresh`, one read per burst, and
  `AddHostAppearanceHandler` hears a difference; the system fonts are the
  value's. `HostAppearanceTest` covers the pure half,
  `LinuxHostAppearanceTest` the Linux detector against a made-up config
  home. `UltraCanvasTheme::FromHost` builds the theme the desktop asks for
  from it - Light or Dark, the high-contrast presets, the accent derived
  into the five accent roles (`DeriveAccent`), the fonts and text roles
  (`ThemeFonts`, `ThemeTextRole`) - and the application's theme policy
  (`SetThemePolicy`: FollowHost by default, Light, Dark, Own with
  `SetThemeProvider`) applies it in `Initialize` and on every host change,
  a window built with the default background taking the theme's ground.
  `Appearance.conf` (`UltraCanvasAppearanceSettings.h`: `AppearanceSettings`
  `Parse` / `Serialize` / `ApplyTo` / `Load` / `Save` - look, accent, font,
  size, scale, contrast, each `system` when the host decides) is applied
  over the host on every read, before the override, and
  `UltraCanvasSettingsWatcher` (`UltraCanvasSettingsWatcher.h`, one folder
  watcher on the settings folder owned by the application base, a poll where
  the build has no backend) makes a change to it live; UOS-Settings >
  Appearance > Look writes it, and the DemoApp page *ULTRA OS modules >
  Theme* (`Apps/DemoApp/UltraCanvasThemeExamples.cpp`) shows the roles, the
  policy and the host, the fonts by role and the file. `SettingsWatcherTest`
  covers the watcher. Phases T1 to T5 of
  `Docs/UltraCanvas/UltraCanvasHostThemeProposal.md`; see
  `Docs/UltraCanvas/UltraCanvasHostAppearance.md` and
  `Docs/UltraCanvas/UltraCanvasTheme.md`.

  Emoji come from a bundled font the emoji setting picks
  (`UltraCanvasEmojiSettings.h`: `EmojiStyle` Colour / Monochrome / System,
  `EmojiSettings::Load` / `Save` on `Emoji.conf` in the UltraCanvas settings
  folder, edited in UOS-Settings > Appearance > Emoji): Noto Color Emoji or
  Noto Emoji in `media/emoji/`. `ApplyEmojiSettings()`, run by every
  fontconfig platform's `LoadBundledFontsNative`, adds that one font and the
  rule that makes Pango's `emoji` runs use it.
  See `Docs/UltraCanvas/UltraCanvasEmojiSettings.md`.

  The proxy every application connects through
  (`UltraCanvasProxySettings.h`: `ProxySettings` - `ProxyMode` System /
  NoProxy / Manual, `ProxyKind` Http / Socks, host, port, exceptions, a
  sign-in - `Load` / `Save` on `Proxy.conf` in the UltraCanvas settings
  folder, a remembered password in a device-key vault, `ToUltraNet`,
  `CheckProxyConnection`; `UseSharedProxySettings()`, run by
  `UltraCanvasApplicationBase::Initialize`, makes UltraNet follow the file, a
  change saved by another application included). One dialog edits it for
  every application (`UltraCanvasProxySettingsDialog.h`:
  `ShowProxySettingsDialog`, `MakeProxySettingsPage` for a settings window,
  `DescribeProxySettings`); UltraFiler, UltraMail, UltraAI, ChatCube,
  UOS-Settings, UltraClipboard and UltraStore offer it.
  See `Docs/UltraCanvas/UltraCanvasProxySettings.md`.

  One application's own look, whatever the desktop shows
  (`UltraCanvasApplication::GetAppLook` / `SetAppLook`: "system", "light" or
  "dark", kept in `Appearance.<App>.conf` - `AppearanceSettings::LoadFor` /
  `SaveFor` - and applied over the host after `Appearance.conf`, the source
  gaining `+app`). The control for it is `UltraCanvasAppLookChoice.h`:
  `CreateAppLookDropdown`, `CreateAppLookSegments`, `AppLookMenuItem`,
  `MakeAppLookPage` / `MakeAppLookRow` for a settings window and
  `ShowAppLookDialog` for an application with no settings screen; every
  application under `Apps/` that follows the desktop offers it.
  See `Docs/UltraCanvas/UltraCanvasAppLookChoice.md`.

  How a tab strip looks is a design of `UltraCanvasTabDesign.h`: `TabDesign`
  (filled capsule, outlined capsule, boxes, line below, line above, rounded),
  `ApplyTabDesign` puts one on an `UltraCanvasTabbedContainer` in the theme's
  colours, `TabDesignId` / `TabDesignFromId` are its words for a settings
  file, and `CreateTabDesignPicker` is the settings control - an
  `UltraCanvasGalleryPicker` with every design drawn as an example strip.
  `MakeTabDesignPage` is that control on a whole settings page (SettingsPageKit).
  UltraPaint, ArtCreator, UltraFiler, UltraWeb and UltraOffice offer it
  (Settings, Tab style).
  `TabDesignTest` covers it. See `Docs/UltraCanvas/UltraCanvasTabDesign.md`.

  Every scrollbar is one: `UltraCanvasTheme::shape` (`ThemeShape`,
  `ThemeScrollbar`: thumb, distance, ends, when it shows), filled from the
  host and the three choices of `Appearance.conf` (`scrollbar`,
  `scrollbarshow`, `corners`; UOS-Settings > Appearance > Look > Shape), an
  Own theme's by `TakeHostShape`. `UltraCanvasScrollbarPainter.h` holds
  `ScrollbarStyle` (its `Gutter()` is the room a layout keeps beside the
  content), `ScrollbarPainter` (place, geometry, drawing, hit test) and
  `PaintedScrollbar`, one bar of an element that paints its whole view itself
  (file view, album, text area, rich text edit, spreadsheet, Markdown view,
  calendar, video timeline); `UltraCanvasScrollbar` is the element everything
  else uses. `scripts/check_ui_reuse.py` refuses a bar drawn otherwise and
  `ScrollbarShapeTest` measures them all. See *The shape* in
  `Docs/UltraCanvas/UltraCanvasTheme.md` and
  `Docs/UltraCanvas/UltraCanvasScrollbarExamples.md`.

  Corners, the focus line and the rows of an opened list are the theme's as
  well: `ThemeShape::controlRadius`, `surfaceRadius`, `markRadius` and
  `focusWidth`, set by the person's `corners`; a style's radius is one of
  `ThemeRadius` unless it states a number (`ThemeCorners` resolves it), its row
  height 0 means `UltraCanvasTheme::RowHeight`. `UltraCanvasControlFrame.h`
  (`DrawControlFrame`, `DrawFocusLine`) draws the face, border and focus line
  of every control. `check_ui_reuse.py` refuses corners that start at a number
  and a focus line stroked by hand; `ControlShapeTest` measures them.

  Colours an application sets by hand follow a change of look through
  `UltraCanvasThemeFollow.h`: `Fill`, `Ink`, `Frame` (a role, or a function
  of the application's that returns a colour) and `Style(element, slot,
  apply)` run at once and again after every `UltraCanvasTheme::SetCurrent`,
  after the application's own walk of its windows; an entry ends with its
  element. An application whose light look is a design of its own returns
  its constants under a light theme and the theme's roles under a dark one
  (UltraPaint, UltraStoreAdmin, UltraAIServerAdmin). `UltraCanvasThemeTest`
  covers it. See *Colours set by hand that follow the look* in
  `Docs/UltraCanvas/UltraCanvasTheme.md`.

  A click on an application's notification that reaches it outside the bus
  - on Windows a toast clicked in the Action Center after the broker host
  quit, or with the application closed, which Windows then starts - comes to
  `RegisterNotificationActivator(appId, handler)`
  (`UltraCanvasNotificationActivation.h`: the program as the COM activator of
  its AppUserModelID, a CLSID derived from the ID by
  `NotificationActivatorClassId`) as a `NotificationActivation` (the action,
  the notification's id and its `launch` string). `RemoveNotificationRegistrations()`
  and the installer's uninstaller remove every identity listed under
  `HKCU\Software\UltraCanvas\Notifications` (`ListNotificationRegistrations()`
  lists them; UOS-Settings > Notifications > Registrations, its
  `--remove-notification-registrations` and the ZIP's
  `uc-remove-registrations.cmd` remove them where there is no uninstaller);
  `scripts/check_notification_activators.py` (CI) reports an application that
  posts a notification without registering an activator; the argument format is shared,
  header-only (`FormatNotificationArguments` / `ParseNotificationArguments`).
  No-ops elsewhere. See `Docs/UltraCanvas/UltraCanvasNotificationActivation.md`.

- **UltraCanvasFontViewer** (`UltraCanvasFontViewer.h`) — the glyph browser: a
  scrolling grid of a font file's own glyphs, a picker for the ranges it
  covers, a size control and an information line. Built on
  `UltraCanvasFontFace`, so the font need not be installed. Embedded by
  `UltraCanvasMediaViewer` as the display for `MediaKind::Font` (which is what
  gives a file manager's detail pane something to show for a font), and usable
  standalone by a font manager or a coverage-aware font picker - UltraCharMap
  (`Apps/UltraCharMap`) is the character map built on it. Public surface:
  - `LoadFont` / `CloseFont` / `IsFontLoaded` / `GetFontPath` / `GetFace`, and
    `GetFaceCount` / `GetFaceIndex` / `SetFaceIndex` for a `.ttc` collection.
  - `SetCellSize`, `ShowRange`, `ScrollToCodepoint`, `ScrollToEntry`,
    `SetSelectedEntry` / `GetSelectedEntry`, `onGlyphSelected` /
    `onGlyphActivated`.
  - `SetControlsVisible` / `SetStyle` (`FontViewerStyle`) for a host with its
    own chrome.
  - Geometry, public because it is what silently breaks: `GetColumnCount`,
    `GetRowCount`, `GetMaxScroll`, `GetScrollOffset`, `EntryAtPoint`,
    `GetCellRect`.

  A self-rendered view of its *content* only: every control is a real element
  (Dropdown, Slider, Label, Scrollbar) and scrolling eases through
  `UltraCanvasSmoothScroll`.
  See `Docs/UltraCanvas/UltraCanvasFontViewer.md`.

- **UltraCanvasQRCode** (`Plugins/QRCode/UltraCanvasQRCode.h`) — a QR code as
  an element (module and finder styles, colours, gradient, logo), and
  `QRCodeUtils` around it: `GenerateQRCode`, `ExportToSVG`, and the reading
  (zbar; `IsDecoderAvailable`) - `ScanQRCodeImage` for pixels and camera
  frames, `ScanQRCodeFile` for a file, `ScanQRCodePicture` for a still picture
  a person chose, read thoroughly. On Android and iOS as well. QRreader
  (`Apps/QRreader`) is the application built on it: pictures through the last
  one, and on a phone the camera's frames through the first.
  See `Docs/UltraCanvas/UltraCanvasQRCodeExamples.md`.

- **UltraCanvasMediaViewerWindow** (`UltraCanvasMediaViewerWindow.h`) — one
  file, full size, in its own window: an `UltraCanvasMediaViewer` filling a
  top-level window, opened over the window the user is looking at. The
  companion to a preview pane — a pane answers "is this the file I meant", this
  answers "let me look at it", which for a font is the difference between a
  two-letter specimen and every glyph in the file. Shows whatever the media
  viewer shows, so it has no per-format case of its own, and the arrow keys
  walk the rest of the folder. Public surface:
  - `Show(path, host, MediaViewerWindowOptions)` — opens over `host` at its
    size and position when given one; `Close()`, `IsOpen()`, `GetViewer()`.
  - `MediaViewerWindowOptions`: `title` (empty = the file's name),
    `browseFolder`, `width` / `height`, `background`.

  One instance owns at most one window: showing another file reuses it, so
  repeated double-clicks do not litter the desktop. Closes on Escape.
  `UltraCanvasImageViewer` remains the right choice for a picture that wants
  zoom and pan over a dark lightbox; this is the general one.
  See `Docs/UltraCanvas/UltraCanvasMediaViewerWindow.md`.

- **UCAudioStreamDecoder** (`UltraCanvasAudio.h`) — MP3 decoded while it
  comes in, for audio with no end (an internet radio): `Open(read, rate,
  channels)`, `ReadFrames(out, frames)`; its samples go to
  `UltraCanvasAudioPlayer::PushSinkFrames`. See
  `Docs/UltraCanvas/UltraCanvasAudio.md`, *Decoding a stream*.
- **UltraCanvasAudioFileInfo** (`UltraCanvasAudioFileInfo.h`) — a sound
  file's facts and tags from its headers, without a decoder: format, codec,
  length, sample rate, channels, bit depth, bit rate, encoder; title, artist,
  album, track, genre ... in a fixed order, the cover and the tag format.
  MP3 (ID3v2 / v1, Xing / VBRI / LAME), ADTS AAC, FLAC, Ogg Vorbis / Opus /
  FLAC, WAVE / RF64, AIFF, MPEG-4 (iTunes tags), Matroska, ASF / WMA.
  `ReadAudioFileInfo(path, info)`, `AudioFileInfo::Tag(label)`,
  `Id3GenreName(n)`. The audio twin of `UltraCanvasVideoFileInfo`; the media
  viewer's Details panel and info bar use it. See `Docs/UltraCanvas/UltraCanvasAudio.md`.

- **UltraCanvasSvgFileInfo** (`UltraCanvasSvgFileInfo.h`) — what an SVG
  (or `.svgz`) says about itself, for a details panel: the root's size with
  its units, the view box, the program that wrote it (Inkscape, Illustrator)
  and its metadata (`<title>`, `<desc>`, the Dublin Core / Creative Commons
  RDF in `<metadata>`). `ReadSvgFileInfo(path)`, `ParseSvgFileInfo(xml)`,
  `DescribeSvgSize`, `DescribeSvgViewBox`. tinyxml2 and miniz, no libvips;
  built with the MediaViewer widget, whose Details panel uses it instead of
  the facts of the rasterized copy. See the *Details* part of
  `Docs/UltraCanvas/UltraCanvasMediaViewer.md`.

- **UltraCanvasScreenAreaPicker** (`UltraCanvasScreenAreaPicker.h`) — an
  area of the screen chosen over a frozen capture: dimmed, a rectangle
  dragged or a window clicked, Enter for the window under the pointer or the
  whole screen, Escape to give up; the answer in screen pixels, cropped out
  of the capture with `ScreenArea::CropToRgba`. A mouse pointer
  magnification glass in a corner shows the pixels around the pointer
  enlarged, as UltraPaint's does (`SetMagnifier`: on or off, 2 to 6 times,
  its size; `SetCoveredArea`: a window of the caller's over the picker that
  the glass keeps out from under). Moved from UltraSnip, which
  takes its snips with it; ChatCube's screenshot button puts the area into
  the message being written. On macOS placed in points above the menu bar
  (`WindowType::Overlay`). Core in `core/UltraCanvasScreenAreaPicker.cpp`.
  See `Docs/UltraCanvas/UltraCanvasScreenAreaPicker.md`.

- **UltraCanvasScreenPicture** (`UltraCanvasScreenPicture.h`) — a screen as a
  chooser shows it: drawn as what it is (`ScreenShape`: a monitor on its
  stand, a laptop with its keyboard, a tablet; `ScreenPicture::Make`, `Svg`),
  called what a person calls it (`TitleOf`: *DELL U2720Q*, *Built-in screen
  of XPS 13 9310*), with its size, resolution and DPI (`MeasuresOf`,
  `LineOf`). What the screen shows is the caller's: a wallpaper, a number and
  a name, or the real capture. Used by UOS-Settings, UltraSnip and ChatCube.
  Core in `core/UltraCanvasScreenPicture.cpp`. See
  `Docs/UltraCanvas/UltraCanvasScreenPicture.md`.

- **UltraCanvasMapView** (`UltraCanvasMapView.h`) — a map of the world from
  OpenStreetMap's tiles (or another slippy-map server): the element (drag,
  wheel zoom, a pin by a click), `DrawMap` into any rectangle (a map card in
  a list's row) and `RenderMapToRgba` (a map picture); one tile cache for
  the program, fetched through UltraNet within OpenStreetMap's usage policy.
  `SetMarkers` puts many places on it at once (`MapMarker`: colour, radius,
  circle or diamond, tooltip; `onMarkerClicked`), as UltraAI's pool map does.
  Moved from ChatCube's location window. Core in `core/UltraCanvasMapView.cpp`.
  See `Docs/UltraCanvas/UltraCanvasMapView.md`.

- **UltraCanvasGeolocation** (`UltraCanvasGeolocation.h`) — where this device
  is: one position from the system's location service, answered on the UI
  thread with its accuracy. GeoClue 2 over D-Bus on Linux
  (`OS/Linux/UltraCanvasLinuxGeolocation.cpp`), CoreLocation on macOS
  (`OS/MacOS/UltraCanvasMacOSGeolocation.mm`), Windows.Devices.Geolocation
  through C++/WinRT on Windows (`OS/MSWindows/UltraCanvasWindowsGeolocation.cpp`,
  where the projection headers are); none elsewhere. Core in
  `core/UltraCanvasGeolocation.cpp`. See `Docs/UltraCanvas/UltraCanvasGeolocation.md`.

- **UltraCanvasDesktopShell** (`UltraCanvasDesktopShell.h`) — the running
  desktop as a shell sees it: the windows other applications have open and
  which is active, the virtual desktops, the installed applications a launcher
  lists, a screenshot, the live state of the devices an info panel shows, and
  the counts an application publishes for the desktop (UltraMail's unread
  total). The module the ULTRA OS desktop (`Apps/UltraDesktop`) is built on,
  so any application gets the same window list and the same virtual-desktop
  switch. Reports what is *happening* (a window opened, the microphone in
  use) and acts on windows, never on devices - which is what separates it
  from **UltraCanvasHardwareInfo** (describes the machine; this module reads
  its network, USB and Bluetooth lists) and **IODeviceManager** (operates
  peripherals). Core in `core/UltraCanvasDesktopShell.cpp`; the X11 backend
  (EWMH properties and client messages, `XGetImage`, procfs/sysfs) in
  `OS/Linux/UltraCanvasLinuxDesktopShell.cpp`, the Wayland backend (the
  outputs, the devices; the window list and the monitor on
  wlr-foreign-toplevel-management and the virtual desktops on
  ext-workspace over a connection of its own, the reserved edges as
  layer-shell exclusive zones -
  `Docs/UltraCanvas/WaylandDesktopShellProposal.md`) in
  `OS/Linux/Wayland/UltraCanvasWaylandDesktopShell.cpp`, its screenshots and
  global shortcuts through the freedesktop portals in
  `OS/Linux/Wayland/UltraCanvasWaylandPortals.cpp`, and the Win32 backend
  (`EnumWindows` filtered as Explorer's taskbar, appbars, `BitBlt`, WinEvent
  hooks, `RegisterHotKey`, the Start menu) in
  `OS/MSWindows/UltraCanvasWindowsDesktopShell.cpp` and
  `UltraCanvasWindowsTrayHost.cpp` (the notification area), both behind the
  internal `UltraCanvasDesktopShellBackend.h`; the Linux session end and
  lock (logind), loudspeaker (libpulse) and tray (StatusNotifierItem) in
  `OS/Linux/UltraCanvasLinuxDesktopShellSession.cpp`,
  `UltraCanvasLinuxDesktopShellAudio.cpp` and `UltraCanvasLinuxTrayHost.cpp`;
  a null backend elsewhere - except the screen capture on macOS
  (ScreenCaptureKit, the display the mouse pointer is on) in
  `OS/MacOS/UltraCanvasMacOSScreenCapture.mm` and its displays and mouse
  pointer (Quartz Display Services, in points) in
  `OS/MacOS/UltraCanvasMacOSScreens.cpp`; `CanCaptureScreen` says
  whether a build captures at all. On
  Windows also the standalone **UltraCanvasShellGuard** program
  (`OS/MSWindows/ShellGuard/`), what the sign-in starts when a desktop runs
  instead of Explorer; on Windows 11 it starts `ShellAppRuntime.exe` first,
  the host Microsoft Store applications (Settings) need without Explorer. Public surface:
  - `ListWindows` (`DesktopWindowInfo`: id, title, WM class, icon file
    resolved through the icon themes, desktop, pid, active, minimized,
    skipTaskbar), `GetActiveWindow`, `ActivateWindow`, `MinimizeWindow`,
    `CloseWindow` (through the window manager, never kill).
  - `GetVirtualDesktopCount` / `GetCurrentVirtualDesktop` /
    `SetCurrentVirtualDesktop` / `SetVirtualDesktopCount` /
    `MoveWindowToVirtualDesktop`.
  - `GetScreenSize`, `ListScreens` (`DesktopScreenInfo` per monitor, the
    primary first: `EnumDisplayMonitors` / RandR; a `WindowType::Desktop`
    window goes on one through `WindowConfig::desktopArea`),
    `ReserveScreenEdges` (a window's strips along the
    screen's edges, `_NET_WM_STRUT_PARTIAL` on X11 and appbars on Windows,
    so maximised windows stop short of a desktop's bars), `CaptureScreen`
    (PNG), `CaptureScreenImage` (pixels in memory), `CaptureScreenArea` (one
    rectangle of the screen as pixels, clipped to it - a screenshot tool's
    snip, a screen recorder's frames; `DesktopScreenImage::x` / `y` say
    where the pixels came from), `DefaultScreenshotPath`
    (`<Pictures>/Screenshots/Screenshot <date> <time>.png`),
    `DefaultRecordingPath`
    (`<Videos>/Screen Recordings/Screen recording <date> <time>.mp4`).
  - `ReadDeviceActivity` → `DesktopDeviceActivity`: webcam / microphone /
    speaker in use, Bluetooth, Wi-Fi with SSID, LAN, VPN, traffic totals,
    USB device count, battery, keyboard layout, plus `warnings`.
  - `ListApplications` (menu-visible desktop entries, user overrides system,
    icons resolved; the Start menu's program shortcuts on Windows, launched
    by opening the shortcut, and the Microsoft Store applications by
    `appUserModelId`, started through `IApplicationActivationManager`), `MatchApplication` (a window's entry, by
    `StartupWMClass` first), `LaunchApplication`, `LaunchProgram` /
    `FindProgram` (next to this executable first, then `PATH`).
  - `CanReplaceSystemDesktop` / `GetSystemDesktopReplacement` /
    `IsSystemDesktopReplaced` / `ReplaceSystemDesktop` / `RestoreSystemDesktop`
    / `IsSystemDesktopRunning` - a program (UltraDesktop) in place of the
    system's desktop at sign-in, `DesktopReplacement::Beside` or `Instead`,
    and the way back (Windows: beside, the user's Run key and Explorer's
    taskbar on auto-hide, its previous state restored; instead - only where
    Windows has ShellAppRuntime.exe for its Store applications, Windows 11 -
    the account's Winlogon shell setting naming UltraCanvasShellGuard, which restarts a
    crashing desktop and starts Explorer for the session when it cannot run;
    elsewhere the session decides and the calls say so).
    `GetSystemDesktopSwitchUnavailableReason` - why the switch is off where
    the platform has one (a Windows copy running from its MSIX package).
  - `CanEndSession` / `EndSession(SessionEnd)` - sign out, restart, shut down
    (Windows `ExitWindowsEx`; Linux logind over the system bus);
    `CanLockSession` / `LockSession` - the screen lock (`LockWorkStation`;
    logind's `Session.Lock`, else `org.freedesktop.ScreenSaver.Lock`).
  - `CanOpenDisplaySettings` / `OpenDisplaySettings` - the system's own
    display settings (`ms-settings:display`; System Settings > Displays;
    the desktop's display tool on Linux).
  - `ReadAudioOutput` → `DesktopAudioOutput` (the default output's name,
    volume and mute, whether it is a headset, whether it is on Bluetooth), `SetAudioOutputVolume`, `SetAudioOutputMuted` - the
    loudspeaker through the sound server (libpulse loaded at run time:
    PulseAudio or PipeWire; Core Audio's `IAudioEndpointVolume` on Windows).
  - `PublishNotice` / `RemoveNotice` / `ReadNotices` / `ReadNotice` /
    `NoticesDirectory` - one atomically written JSON file per application
    under `$XDG_RUNTIME_DIR/ultraos/notices`.
  - `UltraCanvasDesktopShellMonitor` - `Start(onChanged)` / `Stop()` (joins),
    `IsRunning`, `IsNative`: window list, active window and desktop changes,
    reported on the monitor's thread.
  - `UltraCanvasGlobalShortcut` - `Start("Super+V", onPressed, &error)` /
    `Stop()` (joins) / `IsRunning`: a key combination that reaches this
    program from any window (X11 `XGrabKey` on its own connection and
    thread, Windows `RegisterHotKey` on its own thread; fails with a reason
    elsewhere and when another program holds it). `"Super"` alone is a tap
    of the Super key - a low-level keyboard hook on Windows, XInput2's raw
    key events on X11 - which neither grabs. `IsSessionManaged` (static): the
    session gives the shortcuts out (Wayland).
  - `UltraCanvasTrayHost` - `Start(onChanged, &error)` / `Stop()` (joins) /
    `ListIcons()` (`DesktopTrayIcon`: tooltip, PNG, program, balloon, and
    `menu` as `DesktopTrayMenuItem`s where the program hands it over as
    data) / `Click(id, TrayClick)` / `ActivateMenuItem(id, itemId)`: the
    notification area for a desktop that is the shell (Windows
    `Shell_TrayWnd` on its own thread, refused while Explorer's taskbar runs;
    Linux the StatusNotifierWatcher and host on the session bus with the
    items' dbusmenus, refused while another watcher owns the name).
  See `Docs/UltraCanvas/UltraCanvasDesktopShell.md`.

- **UltraCanvasEmbeddedWindowManager** (`UltraCanvasEmbeddedWindowManager.h`)
  — a window manager inside the program, for a backend that draws many
  windows onto one surface: stacking bands, focus, placement, title bars kept
  with their windows (`AttachFrame`; the bar itself is
  `UltraCanvasEmbeddedWindowFrame`, a borderless window of an
  `UltraCanvasLabel` and three `UltraCanvasButton`s), moving and resizing,
  maximize into the work area reserved edges leave, pointer routing with the
  button grab, damage, and compositing with a drawn pointer. Platform-neutral;
  the Android backend's desktop mode (`OS/Android/UltraCanvasAndroidDesktop`,
  MobilePC) runs on it, and through it answers `UltraCanvasDesktopShell` as
  its embedded host. Core in `core/UltraCanvasEmbeddedWindowManager.cpp` and
  `core/UltraCanvasEmbeddedWindowFrame.cpp`; tested by
  `Tests/EmbeddedWindowManagerTest.cpp`. See
  `Docs/UltraCanvas/UltraCanvasEmbeddedWindowManager.md`.

- **UltraCanvasHostedApps** (`UltraCanvasHostedApps.h`) — applications that
  run inside their host program (MobilePC's): registered with an entry
  point, listed by `UltraCanvasDesktopShell::ListApplications` where the
  platform has none of its own, started in the process by
  `LaunchApplication` - and by `LaunchProgram` with the name of a program an
  application stands in for (`programs`: MobilePC's UltraFiler answers
  "UltraFiler"). Core in `core/UltraCanvasHostedApps.cpp`. See
  `Docs/UltraCanvas/UltraCanvasHostedApps.md`.

- **UltraCanvasWireless** (`UltraCanvasWireless.h`) — Wi-Fi and Bluetooth
  operated from a panel, as UltraDesktop's Wi-Fi and Bluetooth panels do.
  Core in `core/UltraCanvasWireless.cpp` (argument checks, the lists' order,
  the fallback backend); backends `OS/Linux/UltraCanvasLinuxWireless.cpp`
  (NetworkManager and BlueZ over GDBus),
  `OS/MSWindows/UltraCanvasWindowsWireless.cpp` (`wlanapi`, `bthprops`) and
  `OS/MacOS/UltraCanvasMacOSWireless.mm` (CoreWLAN, IOBluetooth,
  CoreLocation); internal `UltraCanvasWirelessBackend.h`. Synchronous calls
  that take seconds: call them from a worker thread.
  - `ReadWifi` → `WirelessWifiStatus` (`WirelessNetwork` per name: signal,
    security, known, connected), `RequestWifiScan`, `SetWifiEnabled`,
    `ConnectWifi(ssid, password)` (a new profile is kept only once joined),
    `DisconnectWifi`, `ForgetWifi`.
  - `ReadBluetooth` → `WirelessBluetoothStatus` (`WirelessBluetoothDevice`:
    address, name, kind, paired, connected, battery), `CanSetBluetoothPower`
    / `SetBluetoothPowered`, `StartBluetoothDiscovery` /
    `StopBluetoothDiscovery`, `PairBluetoothDevice`,
    `ConnectBluetoothDevice`, `DisconnectBluetoothDevice`,
    `RemoveBluetoothDevice`; `SetPairingHandler` (`WirelessPairingRequest`
    ShowCode / ConfirmCode / EnterCode / EnterPin / Authorize / Finished →
    `WirelessPairingAnswer`), served by a BlueZ agent on Linux and
    IOBluetoothDevicePair's requests on macOS.
  - `HasSystemSettings` / `OpenSystemSettings(WirelessRadio)` - the
    platform's own page (Windows, macOS).
  See `Docs/UltraCanvas/UltraCanvasWireless.md`.

- **UltraCanvasRemovableDrives** (`UltraCanvasRemovableDrives.h`) — the drives
  a person plugs in and "Safely remove" for them. `List` →
  `RemovableDrive { id, name, bus, sizeBytes, mountPoints, labels }` (the
  system's own drive never listed); `SafelyRemove(id)` unmounts every volume
  and powers the drive off or ejects it, failing with a sentence when a file
  is still open. When it fails: `ListDriveHolders(mountPoints)` →
  `DriveHolder { pid, name, files, workingFolder, isService, canClose,
  canCloseAsAdministrator, ... }` (who holds it, whether it is a system
  service, whether this process may close it or only an elevated copy;
  `AdministratorWouldSeeMore` - Windows, not elevated - says an elevated
  program would find more, and `ListDriveHoldersAsAdministrator`, where
  `CanLookAsAdministrator`, has an elevated copy of the program look through
  UltraCanvasElevatedFileOperations' helper; `CloseHoldersAsAdministrator`
  closes that way what only an administrator may), `CloseHolder(pid, force)`
  (never a critical Windows process, nor a service's or the window manager's program - its
  account from its token or the session manager), `CloseFileManagerWindows` (Explorer's windows on
  it) and `ForceRemove(id)` (Windows, macOS). Core in `core/UltraCanvasRemovableDrives.cpp` (order,
  fallback); backends `OS/Linux/UltraCanvasLinuxRemovableDrives.cpp`
  (UDisks2 over GDBus, sharing `OS/Linux/UltraCanvasLinuxSystemBus.h` with
  the wireless backend), `OS/MSWindows/UltraCanvasWindowsRemovableDrives.cpp`
  (SetupAPI, storage ioctls, `CM_Request_Device_Eject`; the handle table
  for the holders, `FSCTL_DISMOUNT_VOLUME` to force),
  `OS/MacOS/UltraCanvasMacOSRemovableDrives.mm` (volume resource values
  grouped by DiskArbitration's whole disk, `NSWorkspace
  unmountAndEjectDeviceAtURL`). See
  `Docs/UltraCanvas/UltraCanvasRemovableDrives.md`.

- **UltraCanvasSystemPower** (`UltraCanvasSystemPower.h`) — what a desktop
  needs to save power while nobody is at the computer, where it is the only
  desktop in its session. `HasSystemPowerManager` (Windows, macOS, or a
  desktop environment's power manager on the session bus: then the caller
  keeps its hands off); `GetIdleSeconds`; `IsIdleInhibited` (logind's idle
  inhibitors, and `org.freedesktop.ScreenSaver.Inhibit` once
  `ServeIdleInhibition` serves it); `GetScreenBrightness` /
  `SetScreenBrightness` (the backlight, 1..100); `IsOnBattery`;
  `CanSuspend` / `Suspend`. Core in `core/UltraCanvasSystemPower.cpp`
  (argument checks); on Windows and macOS the idle time, the inhibitors and
  the battery only, since the system dims and suspends itself
  (`OS/MSWindows/UltraCanvasWindowsSystemPower.cpp`,
  `OS/MacOS/UltraCanvasMacOSSystemPower.cpp`); backend
  `OS/Linux/UltraCanvasLinuxSystemPower.cpp` (the X
  server's `IDLETIME` counter and its screen saver's state, or the
  compositor's `ext-idle-notify` in a Wayland build; logind over GDBus,
  `/sys/class/backlight`, `/sys/class/power_supply`); internal `UltraCanvasSystemPowerBackend.h`.
  Used by UltraDesktop (dimming and suspend on idle), UOS-Settings and UltraAI
  (sharing with the Ultra AI Pool while nobody is there). See
  `Docs/UltraCanvas/UltraCanvasSystemPower.md`.

- **UltraCanvasClipboardHistory** (`UltraCanvasClipboardHistory.h`,
  `UltraCanvasClipboardHistoryView.h`; library `UltraClipboardHistory`) — the
  clipboard history of ULTRA OS: every copy (files, images, text with its
  HTML) kept on disk, shared by UltraDesktop, which records it and shows it
  in its `Super+V` panel, and the UltraClipboard application. SQLite through
  UltraDatabase, payloads in content-addressed files, titles, texts and
  payloads sealed with XChaCha20-Poly1305 (UltraCrypt) under an owner-only key
  file; copies marked secret are never recorded. Public surface:
  - `UltraCanvasClipboardHistory` - `Open` / `Close`, `Record`, `List`
    (`ClipboardHistoryQuery`: accent-insensitive text, kinds, pinned),
    `Get`, `ReadFormats`, `ReadText`, `GetStats`, `MarkUsed`, `SetPinned`,
    `Remove` / `Restore` (undo), `Replace` (an edited copy), `Clear`,
    `Prune`, `GetPolicy` / `SetPolicy` (`ClipboardHistoryPolicy`: limits,
    pause, thumbnails, excluded programs), `GetGeneration` (reload when
    another process wrote), `AcquireRecorder` / `ReleaseRecorder` (one
    process records).
  - `CaptureClipboard` / `RestoreToClipboard` - a `ClipboardSnapshot` from and
    to the live clipboard.
  - `UltraCanvasClipboardRecorder` - records from a UI timer, holds the
    lease, skips secret copies, puts the last copy back when its owner quits
    (X11).
  - `ClipboardHistoryListModel` + `ClipboardHistoryRowDelegate`
    (`ClipboardRowStyle::Light()` / `Dark()`) - the history in an
    `UltraCanvasListView`: thumbnails by kind, meta line, painted Copy / Edit
    / Delete hit-tested with `ActionAt`; its text in the person's language
    (`Tr`), with `ClipboardEntryKindLabel` / `ClipboardEntryDisplayTitle` for
    what is stored in English.
  - `EditClipboardText` (trim, join lines, case), `ClipboardImageFile`,
    `FoldForClipboardSearch`, `DescribeClipboardEntry`,
    `PreferredClipboardKinds` (what a program takes when pasted into, from
    its desktop entry's categories and MIME types).
  See `Docs/UltraCanvas/UltraCanvasClipboardHistory.md`.

- **UltraCanvasWaveSeparator** (`UltraCanvasWaveSeparator.h`) — the S-curve
  between two groups on one bar; one group's colour up to the curve, the next
  group's after it. `SetColors`, `SetFlipped`, `SetVerticalBar`, `SetLength`,
  `CreateWaveSeparator`. See `Docs/UltraCanvas/UltraCanvasWaveSeparator.md`.

- **UltraCanvasExportPreview** (`UltraCanvasExportPreview.h`) — what a picture
  will look like in the file it is saved as: written with the image writer on a
  thread and read back, a square part of it enlarged 1 to 5 times beside a map
  of the whole on which the part is chosen, and the file's size. The save settings dialog has one.
  `SetPicture`, `ShowExport`, `GetFileSize`, `SetVisibleAreaCenter`,
  `CanPreview`, `CreateExportPreview`. See
  `Docs/UltraCanvas/UltraCanvasExportPreview.md`.

- **UltraCanvasStrokePreview** (`UltraCanvasStrokePreview.h`) — a sample of a
  line at a width in screen pixels, for a line width field: the width at the
  view's zoom, in the line's colour. `SetStrokeWidth`, `SetStrokeColor`,
  `SetFieldColors`, `CreateStrokePreview`. See
  `Docs/UltraCanvas/UltraCanvasStrokePreview.md`.

- **UltraCanvasToolbar item badges, reordering and scrolling**
  (`UltraCanvasToolbar.h`, 1.6.0) — `SetItemBadge` / `SetItemBadgeCount` /
  `SetItemBadgeDot` / `ClearItemBadge` / `GetItemBadge` anchor an
  `UltraCanvasBadge` to an item; `EnableItemReordering` lets the user drag an
  item along the bar (`onItemReordered(from, to)` on release) and `MoveItem` /
  `GetItemIndex` / `GetItemOrder` / `GetItems` do the same from code;
  `ToolbarOverflowMode::Scroll` keeps items at their size and scrolls a full
  bar with the mouse wheel, with a chevron over the edge the items continue
  past that scrolls a page when clicked (`SetScrollHints`).
  `ToolbarAppearance::enableMagnification` has the items grow under the
  pointer as a dock's do; a host with several toolbars in one dock gives each
  its part (`Magnify`, with `ItemMagnification` from
  `UltraCanvasItemMagnification.h`, the arithmetic of it).
  `WindowType::Desktop` (`UltraCanvasWindow.h`) is
  the screen-sized window at the bottom of the stack a desktop draws into;
  `WindowConfig::desktopArea` puts one on another monitor.

- **UltraCanvasToolGroupButton** (`UltraCanvasToolGroupButton.h`) — several
  tools sharing one slot of a palette or toolbar: the slot shows one of them,
  a bar of the whole group folds out beside it while the pointer rests on it
  (`SetFoldOutDelay`, `SetFoldOutSide`, `OpenFoldOut` / `CloseFoldOut`), and a
  click there picks a tool (`onItemSelected`). `SetItems` / `AddItem`,
  `SetCurrentItem` (the tool in use, set without firing), `GetSlotItem`,
  `SetSlotShowsLastPicked` (adaptive: the tool last picked; static: always
  the first). `UltraCanvasToolbar::AddToolGroup` adds one with the toolbar's
  button look. See `Docs/UltraCanvas/UltraCanvasToolGroupButton.md`.

- **UltraCanvasTableFormatBox** (`UltraCanvasTableFormatBox.h`) — the table
  tools of a word processor in one box, for the table an
  `UltraCanvasRichTextEdit`'s caret is in: ready-made designs shown as small
  pictures (`RichTableDesigns`), the header row, the lines of the selected
  cells, their rows, columns or the whole table (all, outside, inside, none,
  each side, between rows or columns; style, width, colour) and the cells'
  background. In a panel or as a popup (`OpenBelow`, `Toggle`, `Close`);
  `SetEditor`, `Sync`, `onChanged`; each change is one undo step. Core in
  `core/UltraCanvasTableFormatBox.cpp`. See
  `Docs/UltraCanvas/UltraCanvasTableFormatBox.md`.

- **UltraCanvasShortcutInput** (`UltraCanvasShortcutInput.h`) — a button that
  takes a keyboard shortcut by its being pressed: a click makes it listen,
  Escape keeps the old one, Backspace takes it away; `onAccept`, `onChanged`,
  `onListening`. Its value is **KeyShortcut** (`UltraCanvasKeyShortcut.h`, no
  UI): `Parse`, `ToString`, `FromEvent`, `IsUsableGlobally`, in the spelling
  of `UltraCanvasGlobalShortcut::Start`. Core in
  `core/UltraCanvasShortcutInput.cpp` and `core/UltraCanvasKeyShortcut.cpp`.
  See `Docs/UltraCanvas/UltraCanvasShortcutInput.md`.
- **UltraCanvasTableSizePicker** (`UltraCanvasTableSizePicker.h`) — the
  size of a new table picked on a grid: the pointer lights rows × columns
  from the top-left square, a label says "3 × 4 table", a click picks
  (`onPick(rows, columns)`, else `onCancel`); the arrow keys, Enter and
  Escape too. Starts 6 × 8 and grows at its last row or column up to
  `SetMaximumSize` (15 × 20) and the window (`SetStartSize`, `SetHighlight`,
  `Reset`, `Pick`). Shown as a popup under a button: `OpenBelow`, `Toggle`,
  `Close`, `AttachTo(button)`. Themed (`TableSizePickerStyle::FromTheme`).
  Core in `core/UltraCanvasTableSizePicker.cpp`. See
  `Docs/UltraCanvas/UltraCanvasTableSizePicker.md`.

- **UltraCanvasVolumeMonitor** (`UltraCanvasVolumeMonitor.h`) — the mounted
  volumes of the machine, and a notification when that set changes: a USB
  stick, card, optical disc, network share or disk image connected or removed.
  Core enumeration + polling fallback in `core/UltraCanvasVolumeMonitor.cpp`;
  per-platform backends under `OS/<Platform>/` (Linux/BSD: `poll()` on
  `/proc/self/mountinfo`; Windows: `WM_DEVICECHANGE` on a hidden top-level
  window; macOS: `NSWorkspace` mount notifications). Public surface:
  - `ListMountedVolumes` — every mounted volume as `MountedVolume`
    (`path`, `label`, `isSystemRoot`), system root first. **The framework's
    single volume enumeration**: a drive list anywhere else — a folder tree,
    a path strip's *Computer* dropdown, a places list — calls this rather than
    scanning directories of its own, so two lists cannot disagree about what
    is mounted. Never reads a volume label off the medium (that stalls on an
    empty optical drive and on every disconnected network mapping).
  - `ListVolumeRoots` — the same list, mount points only.
  - `ListPlatformMountPoints` — the platform's own mount table, used by the
    enumeration to decide whether a directory is really a mount point; empty
    where no such table is readable.
  - `UltraCanvasVolumeMonitor` — `Start(onChanged)` / `Stop()` (joins, so no
    callback survives it), `IsRunning`, `IsNative`, `SetPollIntervalMs` /
    `GetPollIntervalMs`, static `NativeBackendAvailable`. The callback runs on
    the monitor's thread and must only hand the news over; one insertion
    produces several callbacks, so the receiver coalesces.
  - `ListGvfsVolumes` / `GvfsVolumeLabel` — on Linux, the places the desktop
    mounted through GVFS (a phone over MTP, a camera, an iPhone, an SMB / SFTP
    / WebDAV share) as labelled volumes; part of `ListMountedVolumes`, watched
    by the Linux monitor every two seconds.
  Wired up per platform by the `ULTRACANVAS_HAS_NATIVE_VOLUME_MONITOR`
  condition in `cmake/UltraCanvasPlatformFeatures.cmake`; without it the core file
  compiles null-returning fallbacks and the monitor polls.
  See `Docs/UltraCanvas/UltraCanvasVolumeMonitor.md`.

- **UltraCanvasNetworkPlaces** (`UltraCanvasNetworkPlaces.h`) — the places
  Explorer lists outside *This PC*: `ListNetworkComputers` (the Windows
  network's workgroup / domain and the servers of the user's connections),
  `ListNetworkShares` (a computer's folders, hidden and admin shares left
  out), `ListWslDistributions` (the WSL distributions from the registry,
  `\\wsl$\<name>`), and the path rules `IsNetworkServerPath` /
  `NetworkServerName` / `NetworkServerPath`. The two network calls block.
  Windows backend `OS/MSWindows/UltraCanvasWindowsNetworkPlaces.cpp`, which
  loads `mpr.dll` / `netapi32.dll` from System32 at first use rather than
  importing them; empty lists elsewhere (`ULTRACANVAS_HAS_NETWORK_PLACES`).
  UltraFiler shows them as its *Linux* and *Network* sections. See
  `Docs/UltraCanvas/UltraCanvasNetworkPlaces.md`.

- **UltraCanvasPortableDevices** (`UltraCanvasPortableDevices.h`) — phones,
  cameras and media players plugged in over USB that are not a drive (MTP /
  PTP). `List` (`PortableDeviceInfo`: id, name, manufacturer, kind),
  `ListFolder`, `Download`, `Upload`, `MakeFolder`, `Delete`, `Rename` by path
  (`"/"` is the device, its folders its storages); every call blocks, safe
  from any thread. `UltraCanvasPortableDeviceMonitor` reports plug-in and
  pull-out. Backends: Windows Portable Devices on one COM thread of its own
  (`OS/MSWindows/UltraCanvasWindowsPortableDevices.cpp`); macOS Image
  Capture, read-only (`OS/MacOS/UltraCanvasMacOSPortableDevices.mm`: an
  iPhone's photos, a camera's card); none on Linux (the desktop mounts
  devices through GVFS - see above). Wired up by the
  `ULTRACANVAS_HAS_PORTABLE_DEVICES` condition in the top-level
  `CMakeLists.txt`. UltraFiler carries devices as remote drives
  (`UltraFilerDeviceProvider.h`). See
  `Docs/UltraCanvas/UltraCanvasPortableDevices.md`.

- **UltraCanvasPictureDecodeQueue** (`UltraCanvasPictureDecodeQueue.h`) — the
  pictures a scrolling view draws, decoded on worker threads to the exact
  pixels they cover and kept within a budget: `Find` (a lookup, never a
  decode), `Want` (the most urgent first, in place of what was asked before),
  `Forget`, `SetBudget`. Used by UltraCanvasAlbum
  (`AlbumConfig::decodeInBackground`). See
  `Docs/UltraCanvas/UltraCanvasPictureDecodeQueue.md`.

- **UltraCanvasPhotoLibrary** (`UltraCanvasPhotoLibrary.h`) — the photos and
  videos of the device, behind the platform's permission: `Open`,
  `GetAccess` / `RequestAccess` / `OpenAccessSettings` (`PhotoLibraryAccess`:
  NotAsked, Denied, Blocked, Limited - Android 14's chosen photos - , Full),
  `ListItems` (newest first), `RequestThumbnail`, `RequestFile`, `Perform`
  (share, trash, favourite; `CanPerform`), `onChanged`;
  every call and answer on the UI thread. Backends: Android's MediaStore
  (`OS/Android/UltraCanvasAndroidPhotoLibrary.cpp` with `PhotoLibrary.java`);
  the Pictures and Videos folders on desktops
  (`core/UltraCanvasPhotoLibrary.cpp`); none yet on iOS and in the browser.
  Used by UltraAlbum. See `Docs/UltraCanvas/UltraCanvasPhotoLibrary.md`.

- **UltraCanvasSessionLock** (`UltraCanvasSessionLock.h`) — a call when the
  desktop session locks and when it unlocks, so a program forgets what should
  not outlive the user stepping away (a kept password, a decrypted document on
  screen). Listener list in `core/UltraCanvasSessionLock.cpp`; per-platform
  backends under `OS/<Platform>/` (Linux/BSD: logind `Lock` / `Unlock` and
  `LockedHint` on the system bus plus the screensaver's `ActiveChanged` on the
  session bus, through GDBus on the application's loop; Windows: WTS session
  notifications on a message-only window; macOS: the
  `com.apple.screenIsLocked` / `screenIsUnlocked` distributed notifications).
  Public surface: `AddSessionLockListener(onChange)` /
  `RemoveSessionLockListener(id)` (the platform is watched only while one is
  registered; calls on the UI thread, once per change),
  `IsWatchingSessionLock`, `NotifySessionLockChanged` (what backends, hosts
  with a lock of their own and tests call). Wired up by
  `ULTRACANVAS_HAS_NATIVE_SESSION_LOCK` in `cmake/UltraCanvasPlatformFeatures.cmake`;
  without it nothing is reported. Used by `UltraCanvasMediaViewer` to forget
  Unlock's passwords, and by UltraPaint for the passwords of a drop. See
  `Docs/UltraCanvas/UltraCanvasSessionLock.md`.

- **UltraCanvasTrayIcon** (`UltraCanvasTrayIcon.h`) — a program's own icon in
  the notification area (the tray on Windows, a panel's StatusNotifierItem
  area on Linux, the menu bar on macOS): a click (`onActivate`) and a menu of
  `TrayMenuEntry` items (`Item`, `Check`, `Separator`), callbacks on the UI
  thread. `Show(id, iconFile, tooltip, &error)` / `Hide()` / `SetTooltip` /
  `SetMenu` / `IsAvailable`. Shared half and fallback in
  `core/UltraCanvasTrayIcon.cpp`, the contract in
  `UltraCanvasTrayIconBackend.h`; backends `OS/Linux/UltraCanvasLinuxTrayIcon.cpp`
  (StatusNotifierItem + dbusmenu on a thread and private GDBus connection of
  its own, re-registered when a watcher appears),
  `OS/MSWindows/UltraCanvasWindowsTrayIcon.cpp` (`Shell_NotifyIcon`, a pop-up
  menu, `TaskbarCreated`), `OS/MacOS/UltraCanvasMacOSTrayIcon.mm`
  (`NSStatusItem`). The hosting side is `UltraCanvasTrayHost`
  (UltraCanvasDesktopShell). Tested by `Tests/TrayIconTest.cpp` against that
  host under `dbus-run-session`. Used by UltraClipboard. See
  `Docs/UltraCanvas/UltraCanvasTrayIcon.md`.

- **UltraCanvasSmoothScroll** (`UltraCanvasSmoothScroll.h`) — framework-wide
  smooth scrolling and wheel zoom. Scrolling glides to its target instead of
  jumping, in every UltraCanvas application, with no opt-in: a wheel notch, a
  page step, a keyboard reveal or a zoom step is eased over ~150 ms with an
  ease-out cubic. Public surface:
  - Application-wide defaults, read at the moment a scroll starts:
    `SetSmoothScrollingEnabled` / `IsSmoothScrollingEnabled`,
    `SetSmoothScrollDuration` / `GetSmoothScrollDuration`. `ScrollbarStyle`
    initialises from these, so one switch governs the scrollbar-backed elements
    and the self-rendered views alike.
  - `UltraCanvasSmoothScroll` — one animator per scalar (a scroll offset, a zoom
    level). `Bind(read, write)`, `AnimateBy` / `AnimateTo` (chaining, so a fast
    wheel spin is one glide), `PendingValue`, `Jump`, `Cancel`, `SetDuration`.
    Holds a ~60 Hz timer only while a glide runs.
  - `UltraCanvasSmoothZoom` — eases a multiplicative zoom in log space and hands
    the element a run of small incremental factors, which it applies with its own
    zoom-about-cursor code; no transform maths is duplicated. `Bind(apply,
    repaint)`, `ZoomBy(factor, currentZoom, minZoom, maxZoom)`, `Cancel`.
  Anything that positions the view rather than scrolls it — a thumb drag, a pan,
  keeping the text caret on screen, opening a folder, fitting a diagram — cancels
  the glide and lands at once. Row-indexed views (spreadsheet, hex dump, the two
  dialog file lists) are not converted: their scroll position is a row index, so
  they need a pixel offset in the paint path first.
  See `Docs/UltraCanvas/UltraCanvasSmoothScroll.md`.

- **UltraCanvasHardwareInfo** (`UltraCanvasHardwareInfo.h`) — read-only
  inventory and sensors for the machine the application runs on: CPU (cache
  sizes, hybrid core tiers, instruction sets, temperature, load), GPU, NPU,
  memory down to the individual module, storage (bus, connector, on-drive
  cache, temperature, volumes), network interfaces including Wi-Fi
  association, USB controllers and attached devices, and Bluetooth adapters
  with their connections. Distinct from **IODeviceManager**, which *operates*
  peripherals (scanners, cameras, printers: handles, protocols, a device
  lifecycle) — this module only *describes* the host and holds nothing. Shared
  logic in `core/UltraCanvasHardwareInfo.cpp`; per-platform probes behind the
  internal `UltraCanvasHardwareInfoBackend.h` under `OS/<Platform>/` (Linux:
  procfs/sysfs; Windows: registry, SMBIOS, storage IOCTLs, IP Helper, WLAN,
  SetupAPI and the Bluetooth API — no COM or WMI; macOS: sysctl and the IOKit
  C API), with a fallback for platforms that have none. No new third-party
  dependency on any platform. Public surface:
  - `Capture(HardwareQuery, forceRefresh)` — one consistent snapshot;
    `HardwareQuery` is a bit set (`System`/`CPU`/`GPU`/`NPU`/`Memory`/
    `Storage`/`Network`/`USB`/`Bluetooth`/`Sensors`/`All`) because probing
    costs differ by orders of magnitude, and `HardwareSnapshot::Has` reports
    which categories were actually filled.
  - `RefreshSensors(snapshot)` — re-reads temperatures, clocks, utilisation,
    the memory in use and link state in place, never adding or removing a
    device, so a monitor loop keeps its indices.
  - `MemoryInfo::installedBytes` — the memory in the machine, of which the
    system can use `totalBytes` (built-in graphics and the firmware keep the
    rest); 0 where it cannot be read. On Linux from the device manager's
    database, which needs no root.
  - `MemoryInfo::usage` (`MemoryUsage`) — what the memory is used for:
    applications, the system, the file cache, nothing; `DivideMemory` is its
    arithmetic.
  - `ListProcessMemory` / `GroupProcessMemory` (`ProcessMemory`,
    `ApplicationMemory`) — the memory each running program holds, by process
    and by application.
  - Single-category helpers `GetCPU` / `GetMemory` / `GetSystem` / `ListGPUs` /
    `ListNPUs` / `ListStorageDevices` / `ListNetworkInterfaces` /
    `ListUSBDevices` / `ListUSBControllers` / `ListBluetoothAdapters`.
  - `SetOptions` / `GetOptions` (`HardwareInfoOptions`): identifier masking
    (on by default — serial numbers, MACs and BSSIDs keep only their tail),
    sensor inclusion, USB hubs, snapshot cache lifetime; `MaskIdentifier`
    applies the same rule to a caller's own string.
  - `BuildReport` → `HardwarePropertyGroup` tree in the interface's language,
    each `HardwareProperty` with an `id` that is the same in all of them, and
    `ToText`, its rendering; `ToJSON`, the snapshot in English for programs
    and support; `FormatBytes` / `FormatFrequencyMHz` /
    `FormatTemperature` / `FormatBitrateMbps` / `FormatDuration`.
  - `GetBackendName` (`"sysfs"` / `"win32"` / `"iokit"` / `"null"`),
    `IsAvailable`. A value that cannot be read never becomes a zero: the
    reason goes into `HardwareSnapshot::warnings` (`HardwareWarning`: a
    `HardwareNote` the report says in a sentence, translated, and the technical
    `detail`, which the JSON has).
  - **UltraCanvasHardwareInfoPanel** (`UltraCanvasHardwareInfoPanel.h`) — the
    ready-made system-information view, an `UltraCanvasColumnsTreeView` that
    fills itself from a snapshot: `Refresh`, `RefreshSensors` (updates values
    in place, so expansion, selection and scroll position survive),
    `SetQuery`, `SetSnapshot`, `SetSectionsExpanded`, `ToText` / `ToJSON`,
    `onSnapshotChanged`, and the `CreateHardwareInfoPanel` factory.
  See `Docs/UltraCanvas/UltraCanvasHardwareInfo.md`.

- **IODeviceManager** — scanners, cameras and printers: a module of its own,
  §22.

- **UltraCanvasSpellChecker** (`UltraCanvasSpellChecker.h`) — cross-platform
  spell checking. A singleton service owning one backend, the user dictionary,
  a session ignore list and a worker thread, so checking never runs on the
  render thread. Backends are wrapped behind the UltraCanvas-owned
  `ISpellCheckBackend` (`ISpellCheckBackend.h`), never exposed: enchant-2 on
  Linux, ISpellChecker on Windows 8+, NSSpellChecker on macOS, each in
  `OS/<Platform>/UltraCanvasSpellCheckSupport.*` — each entered from both the
  UI and the worker thread, which on Windows means per-thread COM objects
  because `OleInitialize` puts the UI thread in an STA — with Hunspell
  (`core/SpellCheckBackendHunspell.cpp`) as the portable fallback and the only
  backend on Android and WASM. Every dependency is optional — the service falls
  back native → Hunspell → a no-op reporting zero dictionaries, so a missing
  one never fails a build. Public surface:
  - Lifecycle and backend: `Initialize` / `Shutdown` / `IsInitialized`,
    `SetBackend`, `GetBackendName`.
  - Language: `GetAvailableLanguages` / `SetLanguage` / `GetLanguage` /
    `GetLanguageInfo` / `DetectPreferredLanguage` (the desktop's languages
    from `UltraCanvasSystemLanguage.h`, then the backend's own
    `GetPreferredLanguageHint` as a tie-breaker) / `SetPreferredLanguage` (the
    one an application remembered, said before anything starts) /
    `ResolveAvailableLanguageCode`.
    Codes are matched separator- and case-insensitively, so `en_US` from a
    settings file selects the `en-US` a Windows or macOS backend enumerates.
  - Checking: `IsCorrect`, `GetSuggestions` (closest first,
    `SpellCheckText::SortByCloseness`; a hyphenated word whole), `CheckText` (synchronous), and the
    asynchronous `QueueCheckText` / `TryTakeResult` / `CancelContext` /
    `SetContextNotifier` pair-with-drain used by text elements.
  - Dictionary: `AddToUserDictionary` / `RemoveFromUserDictionary` /
    `IgnoreWord` / `ClearIgnoredWords` / `RequestRecheck`, with
    `SetUserDictionaryPath` / `Load` / `Save`.
  - Correcting as you type (off by default): `SetAutoCorrectEnabled` /
    `SetAutoCorrectOptions` (`SpellAutoCorrectOptions`), `GetAutoCorrection`,
    `QueueAutoCorrection` for the elements, `RejectAutoCorrection` when one is
    undone. The key that opens the suggestions of a misspelled word, F7:
    `SetSuggestionShortcut` (`SpellSuggestionShortcut`), `IsSuggestionShortcut`.
  - A space in the wrong place - "mor eintelligent", "t he", "ofthe" - is
    corrected with it (`SpellAutoCorrectOptions::correctSpaces`) and offered in
    the menu. The rules are internal (`SpellCheckSpacing.h`,
    `core/SpellCheckSpacing.cpp`) and weigh by the 3000 most common words of 27
    languages (`core/SpellCheckCommonWords.cpp`, written by
    `scripts/generate_common_words.py`).
  - The user's own replacement list ("mfg" → "Mit freundlichen Grüßen"), applied
    by the same mechanism in every application: `SetReplacement` /
    `RemoveReplacement` / `GetReplacements` (`SpellReplacement`), kept in
    `ReplacementList.txt` beside the user dictionary. Its window is
    `ShowSpellReplacementsDialog` (`UltraCanvasSpellCheckDialogs.h`, with
    `ShowSpellCheckUnavailable` for a system without a dictionary).
  - Menus: `BuildSpellCheckMenu` (a lambda-provided submenu that shows live
    state), `BuildSpellCheckMenuItems`, `BuildLanguageMenuItems` (radio group,
    with an optional handler so the application decides what picking a
    dictionary does), `BuildCorrectionMenuItems` (right-click list, which
    may replace the word together with its neighbour), `BuildSuggestionMenuItems`
    (for the word alone),
    `BuildSpellingMenuItems` (`SpellingMenuTarget`: the Spelling menu of one
    element, which the spreadsheet and the rich text edit return as theirs).
  - `namespace SpellCheckText` — UTF-8 tokenizer and byte/codepoint mapping;
    `namespace SpellCheckRendering` — squiggle drawing over `IRenderContext`,
    usable by any component that can produce a word rectangle.
  Wired into `UltraCanvasTextArea`, `UltraCanvasRichTextEdit` and
  `UltraCanvasSpreadsheet` via `SetSpellCheckEnabled` (each with
  `OpenSpellSuggestions` and an opt-out `SetAutoCorrectEnabled`); the byte-range →
  screen-rectangle mapping it needs is the element's own
  `GetCharacterRangeBounds`, which is equally usable for search highlighting,
  diff marks and comment anchors. Two element hooks exist for host
  applications: `onContextMenu` takes the right-click before the built-in
  suggestion popup, so an application with its own editor menu splices the
  suggestions into it; `onPrepareSpellCheck` hands over the exact text about to
  be checked plus a per-check copy of the options, which is what
  `SpellCheckOptions::shouldSkipRange` needs — its ranges are byte offsets and
  go stale on the first edit otherwise.
  UltraTexter is the reference consumer: **Edit → Spelling**, an editor context
  menu carrying the suggestions, and a markdown skip scanner
  (`Apps/Texter/UltraCanvasMarkdownSpellRanges.h` — a dependency-free byte
  scanner covering fenced and indented code, inline code spans, link and image
  targets, autolinks, inline HTML, math and YAML front matter, with the
  application half in `Apps/Texter/UltraCanvasTextEditorSpellCheck.cpp`).
  UltraOffice checks its documents and spreadsheets the same way
  (`Apps/UltraOffice/UltraOfficeSpelling.h`). A one-line field has the text
  area's two switches, `UltraCanvasTextInput::SetSpellCheckEnabled` and
  `SetAutoCorrectEnabled` (UltraMail's subject line); a password never reaches
  the checker.
  See `Docs/UltraCanvas/UltraCanvasSpellChecker.md`.

**Raster editing section** — the editable-bitmap layer under UltraPaint
(`UltraCanvas/{include,core}/UltraCanvasRaster*.{h,cpp}`,
`UltraCanvasBrushEngine.{h,cpp}`, `UltraCanvasPaintSurface.{h,cpp}`; doc:
`Docs/UltraCanvas/UltraCanvasPaintSurface.md`). PixelFX stays the whole-image
engine; these classes hold the pixels being edited and hand them to it.

- **UltraCanvasSystemLanguage** (`UltraCanvasSystemLanguage.h`) — the
  languages the person's desktop is set to, best first, as BCP 47 tags: the
  POSIX variables as gettext reads them (`LC_ALL` / `LC_MESSAGES` / `LANG`,
  the `LANGUAGE` list first when the locale is a real one), then the
  platform's own list (`SystemLanguageTagsNative` under `OS/<Platform>/`:
  the preferred UI languages and default locale on Windows, Language &
  Region on macOS, `navigator.languages` in a browser, the device
  configuration on Android). One detector for the spell checker today and
  the localisation module next. Public surface: `SystemLanguageTags`,
  `SystemLanguage`, and the pure `LanguageTagFromPosixLocale`,
  `LanguageTagsFromEnvironment`, `LanguageTagBase`, `LanguageTagsEqual`.
  See `Docs/UltraCanvas/UltraCanvasSystemLanguage.md`.

- **UCRasterLayer** — straight-RGBA 8-bit layer with name / visible / locked /
  opacity / `RasterBlendMode`; `GetPixel/SetPixel/Fill/FillRect/CopyFrom/
  BlendFrom/CropCopy/Clone/ResizeCanvas/Flip*/Rotate*/ResampleBilinear`,
  `CompositeOnto` (premultiplied ARGB32), `ToPixelFX/FromPixelFX`
  (HAS_LIBVIPS). `RasterBlendChannel/RasterBlendPixel` expose the blend maths,
  `RasterReplacePixel` the replace-with-alpha one.
- **UCRasterSelection** — coverage mask: `SelectAll/SelectNone/Invert/
  SetRectangle/SetEllipse/SetPolygon/SetMask` with `RasterSelectionMode`
  (Replace/Add/Subtract/Intersect), `Feather/Grow/Shrink/Translate`,
  `Coverage/GetBounds/GetOutline`.
- **UCRasterDocument** — layer stack + selection + history: `AddLayer/
  DuplicateLayer/RemoveLayer/MoveLayer/MergeLayerDown/FlattenImage`, layer
  attribute setters, `ScaleImage/ResizeCanvas/CropTo/Flip*/Rotate*`,
  `BeginEdit/EndEdit/RecordEdit/NotifyChanged`, `ApplyFilter/
  ApplyFilterToLayer/PreviewFilter` (selection-aware PixelFX ops),
  `CopySelection/CopySelectionMerged/DeleteSelection/FillSelection/
  FlipSelection`,
  `Undo/Redo/SetUndoMemoryLimit`, `GetCompositePixmap/Flatten`,
  `LoadFromFile/SaveToFile/SaveProject/LoadProject` (`.ucraster`),
  `GetDpiX/GetDpiY/SetDpi` and `GetColourProfile` (a file's resolution and ICC
  profile, kept from opening to saving),
  `FindSkew/Straighten` (a page scanned askew, all layers turned upright),
  `SaveUCD/LoadUCD` (`.ucd`, the UCD 2.3 layered image: layers, blend modes,
  text layers as `UCTF` text frames, resolution and ICC profile, a PNG
  thumbnail; no libvips; password
  protection with `SetUCDPassword` / `LoadUCD(path, error, password)` /
  `IsPasswordProtected`), and the
  `onPixelsChanged/onStructureChanged/onSelectionChanged/onStateChanged`
  notifications (single slots) and `AddListener/RemoveListener` for several
  observers of one document.
- **UCBrushStroke / RasterPaint** (`UltraCanvasBrushEngine.h`) — dab-based
  strokes (`UCBrushSettings`: size, hardness, opacity, flow, spacing, shape,
  pressure; `BrushMode`: Paint/Erase/Clone/Smudge/Dodge/Burn) and one-shot
  ops `DrawLine/DrawRectangle/DrawEllipse/DrawPolygon/DrawCurve/DrawArrow/
  FillCoverage/StampMask/FloodFill/MagicWandMask/FillGradient/SampleColour`,
  with `FlattenCubicBezier` and `ArrowShape` for previews (`FillCompositing`:
  Blend paints over, Replace sets the pixels, alpha included). No libvips needed.
- **UCD container** (`UltraCanvasUCDContainer.{h,cpp}`, namespace `UCD`) — the
  UltraCanvas Document v2 container (`Docs/UltraCanvas/UCD-FileFormat-v2.md`):
  `Writer` (descriptor, PNG thumbnail, sections, `INDX` first, staged write),
  `Reader` (`Open/OpenBuffer`, `FindSections`, `Decode`: zlib / gzip),
  `ReadHeaderAndThumbnail` (a filer's read), the sub-format preamble and
  little-endian `ByteWriter` / `ByteReader`; password protection (UCD 2.2):
  `Writer::SetPassword`, `Reader::NeedsPassword/Unlock` (Argon2id key,
  XChaCha20-Poly1305 per section, through UltraCrypt; fails closed without
  libsodium, `EncryptionAvailable()`). Doc:
  `Docs/UltraCanvas/UltraCanvasUCDContainer.md`.
- **UltraCanvasPaintSurface** — the editing element: zoom ladder / pan /
  fit, checkerboard, pixel grid, marching ants, brush cursor,
  `onToolPress/Drag/Release/Hover/DoubleClick/Key`, `onDrawOverlay`,
  `onViewChanged`, `onFilesDropped`; `PaintPointerEvent` carries image
  coordinates.
- **UltraCanvasFormLayout** (`UltraCanvasFormLayout.h`) — the "caption:
  control" form as one `[auto, 1fr]` grid: `CreateFormGrid`, `AddFormRow`,
  `AddFormWideRow`, `CreateFormCellRow`, `CreateFormCaption`. The caption column
  is as wide as the widest caption in the form, so the controls line up and a
  translated caption widens the column rather than clipping. Doc:
  `Docs/UltraCanvas/UltraCanvasFormLayout.md`.
- **UltraCanvasGoToLineDialog** (`UltraCanvasGoToLineDialog.h`) — Go to
  Line for a text editor: "Line number:", a field, Go / Cancel;
  `Initialize(line, lines, column)` takes `line:column` as well,
  `onGoToLine` / `onGoToLineColumn`, `ParseLineColumn`. Used by Texter and
  CoderBox. Doc: `Docs/UltraCanvas/UltraCanvasGoToLineDialog.md`.
- **UltraCanvasScriptWindow** (`UltraCanvasScriptWindow.h`) — the Script
  Editor of an application with UltraScript (§13): the script, its output,
  open / save / run / stop, the reference, the three syntaxes, a draft kept
  between starts. The application hands it what its scripts find and how one is
  run. With it `UltraCanvasScriptPermissionsWindow`. Used by ArtCreator. Doc:
  `Docs/UltraCanvas/UltraCanvasScriptWindow.md`.
- **UltraCanvasMetadataDialog** (`dialogs/UltraCanvasMetadataDialog.h`) —
  read-only popup listing a file's metadata in an `UltraCanvasTextArea`
  (Markdown tables or plain text) with Copy; `ShowMetadataDialog()`. The text
  comes from `PixelFX::Header::MetadataToText` / `ReadMetadata` /
  `HasMetadata`. Doc: `Docs/UltraCanvas/UltraCanvasMetadataDialog.md`.
- **UltraCanvasModelRaster** (`UltraCanvasModelRaster.h`) — a 3D model as
  pixels, and the 3D counterpart of `UltraCanvasVectorRaster`: a model needs a
  *view* as well as a size, so `ModelViewPose` (yaw / pitch / distance, the
  same struct `UltraCanvasSTLElement` orbits with) is part of the question.
  `IsModelGraphicsPath`, `GetModelRasterExtensions`, `InspectModelFile`
  (triangles, vertices, bounds), `RasterizeModelFile` / `RasterizeMesh` →
  `UCRasterLayer`, and the pixmap level underneath: `RenderMeshPreviewPixmap`
  (the Filer's fixed three-quarter thumbnail pose), `RenderMeshPixmap`
  (any pose and colour) and `RenderMeshFramed` (that view enlarged and centred
  until the model fills the picture, as FileLoader's `LoadPicture` shows it).
  Software throughout — no GL, no window, thread-safe —
  which is what lets the Filer call it from decode workers and makes the still
  identical on every build. Formats are whatever this process reads: STL from
  core, the rest once `RegisterModelFormatsPlugin()` has installed the preview
  provider. See `Docs/UltraCanvas/UltraCanvasModelRaster.md`.
- **UltraCanvasModelViewDialog** (`dialogs/UltraCanvasModelViewDialog.h`) —
  "turn this 3D model into a bitmap", asking *which view*: an
  `UltraCanvasMediaViewer` with its top bars off does the 3D (drag to orbit,
  wheel to zoom, every model format the build reads), plus the raster size,
  the background and the model's triangle count. `ModelViewAction` lets the
  caller name the accept buttons (Merge image / Open new window for a drop,
  Open from a menu); `ModelViewResult` carries the pose, and `Rasterize()`
  renders it from the mesh the viewer already holds. `ShowModelViewDialog()`.
  Doc: `Docs/UltraCanvas/UltraCanvasModelViewDialog.md`.
- **UltraCanvasVectorRaster** (`UltraCanvasVectorRaster.h`) — vector artwork
  into an editable layer at a chosen pixel size: `IsVectorGraphicsPath`,
  `GetVectorRasterExtensions`, `InspectVectorFile` (natural size, page count,
  which rasterizer applies) and `RasterizeVectorFile` → `UCRasterLayer`.
  Renders *at* the requested size through libvips (`svgload`/`pdfload`/the
  PostScript delegate) or, for any extension a registered `IGraphicsPlugin`
  claims as vector, through that plugin's element in an offscreen render
  context. See `Docs/UltraCanvas/UltraCanvasVectorRaster.md`.
- **IRenderContext::SetImageSmoothing(bool)** — nearest-neighbour pixmap
  drawing for zoomed pixel display (Cairo backend implemented).
- **UltraCanvasDrawnMarks** (`UltraCanvasDrawnMarks.h`) — marks drawn as
  shapes for self-rendered elements, in place of symbol characters the
  bundled UI font lacks (which show as hex boxes on Windows):
  `DrawTickMark`, `DrawCrossMark`, `DrawSortTriangle`, `DrawCheckboxMark`, and
  `DrawBulletMark` / `IsDrawnBullet` for the list bullets "•", "◦", "▪". Used by the password
  rule legend, the Markdown and rich-text lists, the Filer's details header
  and the new-document dialog. Doc: `Docs/UltraCanvas/UltraCanvasDrawnMarks.md`.
- **UltraCanvasMarkdownLineFormat** / **UltraCanvasMarkdownInlineFormat**
  (`UltraCanvasMarkdownLineFormat.h`, `UltraCanvasMarkdownInlineFormat.h`) —
  Markdown source edited as a toolbar does, on plain lines of text with no
  element: list, quote and heading markers, and bold, italic, strike-through,
  super- and subscript, switched on and off; and where a task's checkbox is.
  Used by `UltraCanvasTextArea` (`ToggleMarkdownLineFormat`,
  `ToggleMarkdownInlineFormat`, `ToggleMarkdownCheckbox`), whose renderer reads
  the inline formats with it. Doc:
  `Docs/UltraCanvas/UltraCanvasTextAreaExamples.md`.
- **IRenderContext compositing and geometry** (`UltraCanvasRenderContext.h`,
  doc `Docs/UltraCanvas/UltraCanvasRenderContext.md`) — `SetBlendMode` /
  `GetBlendMode` (the 16 PDF / CSS modes), groups `BeginGroup` /
  `EndGroup(opacity)` / `EndGroupAsPattern` / `EndGroupMasked` /
  `PaintPattern`, hit testing `IsPointInFill` / `IsPointInStroke` /
  `GetStrokeExtents`, transform readback `GetTransform` / `UserToDevice` /
  `DeviceToUser` / `DeviceToUserDistance`, paint sources
  `CreateConicGradientPattern` / `CreateMeshGradientPattern` /
  `CreatePixmapPattern`, `IPaintPattern::SetMatrix` / `SetExtend`,
  `SetAntialias`, and text outlines `AppendTextPath` /
  `AppendTextLayoutPath`. Base-class defaults keep other backends valid;
  the Cairo backend implements all of it. Tested by `RenderContextTest`.
- **UltraCanvasEditMenu** (`UltraCanvasEditMenu.h`) — Cut, Copy, Paste and
  Select All where a text element is right-clicked or a finger rests on it:
  `ShowEditMenu` (the platform's own menu through
  `UltraCanvasApplicationBase::ShowEditMenuNative` - Apple's on iOS - else an
  `UltraCanvasMenu`), `GetEditCommands` (what the element can do now, read from
  its `IAccessibleText`) and `SendEditCommand` (does it, as its key). Used by
  `UltraCanvasTextInput` and `UltraCanvasTextArea`.
- **UltraCanvasAccessibility** (`UltraCanvasAccessibility.h`) — the
  platform-neutral accessibility layer: `AccessibleRole`,
  `IAccessibleText` (text, caret, selection, character bounds, attributes,
  `GetTextAtOffset` by character/word/line/sentence/paragraph),
  `AccessibilityEvent`, and `UltraCanvasAccessibility::AddListener` /
  `RemoveListener` / `HasListeners` / `Notify` / `TextUnitAt` with UTF-8
  character-offset helpers. Elements answer through
  `UltraCanvasUIElement::GetAccessibleRole` / `GetAccessibleName` /
  `GetAccessibleTextInterface` and, since 1.2, `GetAccessibleDescription`,
  `GetAccessibleToggleState`, `GetAccessibleRange` / `SetAccessibleValue`,
  `GetAccessibleValueText` / `SetAccessibleValueText` and
  `GetAccessibleActionName` / `DoAccessibleAction`, with
  `SetAccessibleName` / `SetAccessibleDescription` overrides on every
  element. The common widgets implement it (button, checkbox, radio, switch,
  label, text input, dropdown, slider, spinner, busy indicator, group box,
  tabbed container, toolbar, list and tree view, image, menu), as does
  `UltraCanvasRichTextEdit`. Platform bridges: AT-SPI on Linux
  (`OS/Linux/UltraCanvasLinuxAccessibility`, GIO D-Bus, tested end to end by
  `Tests/AtspiBridgeTest`), UI Automation on Windows
  (`OS/MSWindows/UltraCanvasWindowsAccessibility`: Text, Invoke, Toggle,
  SelectionItem, RangeValue and Value patterns) and NSAccessibility on macOS
  (`OS/MacOS/UltraCanvasMacOSAccessibility`, VoiceOver), sharing the tree, ids,
  geometry and text diffing in `UltraCanvasAccessibilityBridge.h`. See
  `Docs/UltraCanvas/UltraCanvasAccessibility.md`.
- **UltraCanvasPdfSurface** (`UltraCanvasPdfSurface.h`) — draws PDF pages
  through the ordinary `IRenderContext` (units: points), as vectors with
  selectable text: `CreateForFile(utf8Path, w, h, error)` /
  `CreateInMemory(w, h, error)`, `GetContext`, `NextPage`, `SetMetadata`,
  `Finish`, `GetBytes`. Cairo's PDF surface through a stream, so UTF-8 paths
  work on Windows. Used by `UltraCanvasRichTextEdit::ExportToPdf`.
- **Printing a rendered document** (`IODeviceManager/UltraCanvasIODevicePrintDialog.h`)
  — `PrintDocumentWithDialog(name, bytes, mimeType, parent, pages)`,
  `PrintDocumentWithSettings`, `MakeDocumentPrintJob`: the text versions'
  dialog-to-printer path for a PDF (or any payload a printer's renderer takes).
  The optional `pages` (`IOPrintJob::pages`, an `IPrintPageSource`) is the
  same document as pages to draw, for the renderers that cannot lay out a
  PDF - Windows GDI, GutenPrint, IPP without PDF - which draw them instead of
  refusing the job. `IPrintPageTarget::GetRenderContext()` lets a source draw
  straight into a target's render context.
- **Printing a picture or a PDF** (`UltraCanvasMediaPrint.h`) — what the
  Media Viewer's *Print* (Ctrl+P) sends: `MakePicturePrintPdf(picture, page,
  pdf, error)` puts a `PrintablePicture` (RGBA pixels, or a drawing as
  vectors) on the page that fits it - the dialog's paper turned to the
  picture, fitted inside the margins (`LayoutPictureOnPage`,
  `PrepareOptionsForPicture`); `CreatePicturePrintPages(picture)` and
  `CreatePdfPrintPages(pdf, error)` are the same as pages to draw for the
  printers that cannot read a PDF (turned a quarter where they fit larger,
  up to 300 dpi); `MakeDrawnPagesPdf(document, pdf, error)` draws an open
  `IPDFDocument`'s pages into a new PDF with no password - a PDF opened with
  its password prints that way. `PrintPictureWithDialog` /
  `LoadPrintablePicture` print a picture in one call, and
  `ClassifyPrintableFile` / `PrintFileWithDialog(path, parent)` print a file
  by its type (picture, drawing, PDF, word-processing document, deck);
  `PrintFileWithDialog(path, parent, password)` prints a protected PDF's
  unlocked pages, `PrintNeedsPassword(result)` says one was refused for want
  of it, and `PrintFileAskingForPassword(path, parent, done)` asks for it -
  UltraFiler's *Print* uses them. Tested by `MediaPrintTest`.
- **RichDocumentPrintPages** / `CreateRichDocumentPrintPages(editor)`
  (`UltraCanvasRichTextPrint.h`) — a word-processing document's pages as an
  `IPrintPageSource`, the pages `ExportToPdf` writes, laid out by a hidden
  element of its own. `UltraCanvasRichTextEdit::BeginPrintLayout` /
  `RenderPrintPage` / `EndPrintLayout` draw them into any context. Tested by
  `RichTextPrintTest`.
- **ITextLayout::GetLineExtents()** — each laid-out line's bytes and vertical
  extent; **TextAttributeFactory::CreateAllowBreaks(bool)** keeps a range on
  one line.

**Plug-ins section** — everything under `UltraCanvas/Plugins/` (headers in
`UltraCanvas/include/Plugins/`). Plug-ins are part of the framework, not
modules of their own, but every one is available to applications: an
element is added like any other element (the catalogue is
`Docs/UltraCanvas/UltraCanvasUIElements.md`, *Charts, diagrams and codes —
the plugin elements*), a file format is reached through FileLoader (§3) and
never called directly, and a module's provider is used through that module.
Linking the `UltraCanvasAllFormats` object library
(`Plugins/UltraCanvasAllFormats.h`) registers every format plug-in the
build produced before `main()` runs. The element plug-in registry
(`UltraCanvasElementRegistry`, `Docs/UltraCanvas/UltraCanvasElementPlugins.md`)
describes each pluggable element under a stable type name, compiled in or
loaded from a plug-in library.
- `Charts/` — chart elements on a shared chart engine (`Engine/`): line,
  bar, area, pie, bubble, heatmap, financial, Gantt, funnel, chord,
  calendar heatmap, circular progress, ... (`UltraCanvasChartEngine.md` and
  one doc per chart under `Docs/UltraCanvas/`).
- `Diagrams/` — diagram elements: block, circle, class (with C++ reverse
  engineering), compositor, dendrogram, ER, fishbone, flow chart, gauge,
  git graph (and Mermaid), Gource tree, matrix, mind map, node, packet,
  parliament, performance matrix, PERT, requirement, Sankey, sequence,
  SWOT, ticker board, timeline, tree map, UML, Venn, word cloud; shared
  routing and viewport (`UltraCanvasDiagramRouting.md`,
  `UltraCanvasDiagramViewport.md`).
- `Graphs/` — the timeline chart (`UltraCanvasTimelineChart.md`).
- `Barcode/` — 1D barcodes (EAN, UPC, Code 39 / 128, ITF, Codabar, ...)
  with their human-readable line (`UltraCanvasBarcodeElement.md`).
- `QRCode/` — QR codes (`Docs/Modules/QRCode/README.md`,
  `UltraCanvasQRCodeExamples.md`).
- `LaTeX/` — the LaTeX and maths engine: parser, layout, fonts, rendering
  (`UltraCanvasLaTeXView.md`, `UltraCanvasMathEngine.md`).
- `Text/` — Markdown as a standalone display (`UltraCanvasMarkdownDisplay`).
- `Documents/` — PDF (the `UltraCanvasPDFView` element, the MuPDF backend,
  PDF pages as vector drawings; `Docs/Modules/PDF/README.md`), Word
  documents (DOCX, DOC, ODT; `WordProcessingFeatureCoverage.md`), eBooks
  (EPUB, FB2, MOBI, TXT), LaTeX documents (`UltraCanvasLaTeXDocumentReader.md`),
  text recognition on Tesseract (`OCR/`, `Docs/Modules/OCR/README.md`) and
  the UCD document envelope (`UCDCryptoEnvelope`, on UltraCrypt).
- `Vector/` — the vector format converters into and out of
  `VectorStorage::VectorDocument` (*DataFormats section*): SVG, AI, EPS,
  CDR, XAR, DXF, DWG, EMF / EMF+, WMF, ODG, PDF
  (`UltraCanvasVectorConverters.md`).
- `Vectorizer/` — raster pictures traced into vector graphics (vtracer;
  `Docs/Modules/Vectorizer/README.md`).
- `Models/` — 3D model formats: 3DS, Alembic, Blend, COLLADA, DXF, FBX,
  IGES, MS3D, OBJ, PLY, STEP, STL, X3D, DirectX .x
  (`UltraCanvasModelFormats.md`).
- `Videos/` — WebM.
- `Widgets/` — ready-made composite widgets as element plug-ins: album,
  colour palette manager, media viewer, profile picture, slideshow, vector
  canvas, video timeline (`UltraCanvasAlbumExamples.md`,
  `UltraCanvasColorPaletteManager.md`, `UltraCanvasMediaViewer.md`,
  `UltraCanvasProfilePicture.md`, `UltraCanvasSlideshowExamples.md`,
  `UltraCanvasVectorCanvas.md`, `UltraCanvasVideoTimeline.md`).
- `UltraNet/` — UltraNet's protocol plug-ins: mail, messaging, remote
  access, directory, streaming, IoT, discovery (§4).
- `UltraIM/` — UltraIM's messenger providers: ChatCube Direct, Matrix,
  Telegram, Signal, XMPP, IRC, Mastodon, Mattermost, Zulip (§16).
- `UltraMessage/` — the desktop message centre and the notification toasts
  (§12).

**NetworkMonitor section** — system-wide network activity: the operating
system's socket table with the process behind every connection — the view
`ss -p` / `netstat -p` give, as a library. Sources under
`UltraCanvas/{include,core}/NetworkMonitor/` and
`UltraCanvas/OS/<Platform>/UltraCanvas<Platform>NetworkMonitor.cpp`; see
`Docs/Modules/NetworkMonitor/README.md` and, for the research and the later
phases, `Docs/Modules/NetworkMonitor/NetworkMonitorProposal.md`. Kept in the
framework, not registered as a module of its own: it serves one
application's view (UltraNetMonitor, `Apps/UltraNetMonitor`) rather than
offering services that other applications build on.

**Not part of UltraNet.** UltraNet is a client library and sees only its own
process's traffic; NetworkMonitor observes other processes' sockets, which is
an OS question, and has no dependency on UltraNet. It observes and records;
it never blocks, filters or modifies traffic, and never terminates TLS.

**Implementation status:** Phase 2 complete (platforms, persistence, names, events). Linux — netlink `sock_diag`
with `tcp_info` byte counters, `/proc/net/*` as the fallback, the
`/proc/<pid>/fd` walk for attribution; Windows — IP Helper
(`GetExtendedTcpTable` / `GetExtendedUdpTable`, owner PID with the row);
macOS — libproc, per process. All polling. Persistence: the activity store
over UltraDatabase (flows, daily roll-up, retention, CSV export, DNS
observations). Domain names: the name-source plug-in point with the local
DNS proxy, reverse DNS (weak, labelled) and, on Windows elevated, the DNS
client's ETW events with the asking PID. Connection events: the event-source
plug-in point with the snapshot differ everywhere, `nf_conntrack` on Linux
(root, tracker active) and the kernel network ETW provider on Windows
(elevated), recorded beside the flows. File-transfer correlation is still to
come. Where there is no backend the module reports `NotSupported`.

- Types: `NetworkConnection`, `ProcessIdentity`, `NetworkConnectionState`,
  `NetworkTransport`, `NetworkAddressFamily`, `NetworkMonitorCapabilities`,
  `NetworkMonitorOptions`, `ProcessTrafficSummary`, `NetworkMonitorResult`,
  `NameSource`, `DnsObservation`
- `NetworkMonitor_GetCapabilities`, `NetworkMonitor_IsAvailable`
- `NetworkMonitor_ListConnections`, `NetworkMonitor_SummarizeByProcess`
- `NetworkMonitor_TransportName`, `NetworkMonitor_StateName`,
  `NetworkMonitor_FormatEndpoint`, `NetworkMonitor_NameSourceName`,
  `NetworkMonitor_NameIsObserved`, `NetworkMonitor_ExportSummaryCsv`,
  `NetworkMonitor_ExportConnectionsCsv`, `NetworkMonitor_DecodeLoopback`,
  `NetworkMonitor_LoopbackRoleName`; `LoopbackRole`
- Names (`NetworkMonitorNames.h`): `INameSource`,
  `NetworkMonitor_RegisterNameSource`, `NetworkMonitor_ListNameSources`,
  `NetworkMonitor_StopNameSources`, `NetworkMonitor_WaitForNames`,
  `NetworkMonitor_AddNameListener`, `NetworkMonitor_RemoveNameListener`,
  `NetworkMonitor_ObserveName`, `NetworkMonitor_LookupName`,
  `NetworkMonitor_ListNames`, `NetworkMonitor_ClearNames`,
  `NetworkMonitor_CreateDnsProxySource`, `NetworkMonitor_CreateReverseDnsSource`,
  `NetworkMonitor_CreateSystemDnsSource`, `NetworkMonitor_SystemResolver`;
  types `DnsProxyOptions`, `ReverseDnsOptions`, `NameSourceStatus`,
  `NameRecord`
- Events (`NetworkMonitorEvents.h`): `IConnectionEventSource`,
  `NetworkMonitor_RegisterEventSource`, `NetworkMonitor_ListEventSources`,
  `NetworkMonitor_StopEventSources`, `NetworkMonitor_AddEventListener`,
  `NetworkMonitor_RemoveEventListener`, `NetworkMonitor_RecentEvents`,
  `NetworkMonitor_ClearRecentEvents`, `NetworkMonitor_ReportEvent`,
  `NetworkMonitor_CreateSnapshotDiffEventSource`,
  `NetworkMonitor_CreateSystemEventSource`, `NetworkMonitor_EventKindName`,
  `NetworkMonitor_NowMs`; types `NetworkConnectionEvent`, `NetworkEventKind`,
  `SnapshotDiffOptions`, `EventSourceStatus`
- The activity store (`NetworkMonitorStore.h`, over UltraDatabase):
  `NetworkMonitor_StoreAvailable`, `NetworkMonitor_Now`,
  `NetworkMonitor_OpenStore`, `NetworkMonitor_CloseStore`,
  `NetworkMonitor_RecordSnapshot`, `NetworkMonitor_QueryFlows`,
  `NetworkMonitor_QueryDailyTotals`, `NetworkMonitor_RecordDnsObservation`,
  `NetworkMonitor_QueryDnsObservations`, `NetworkMonitor_RecordConnectionEvent`,
  `NetworkMonitor_QueryConnectionEvents`, `NetworkMonitor_ExportEventsCsv`,
  `NetworkMonitor_RollUp`,
  `NetworkMonitor_ApplyRetention`, `NetworkMonitor_Purge`,
  `NetworkMonitor_StoreStats`, `NetworkMonitor_ExportFlowsCsv`; types
  `NetworkMonitorStoreOptions`, `RecordedFlow`, `DailyProcessTotal`,
  `RecordedDnsObservation`, `RecordedConnectionEvent`, `ActivityQuery`,
  `NetworkMonitorStoreStats`
- Internal: `INetworkMonitorBackend`, `CreateNativeNetworkMonitorBackend`
  (`NetworkMonitorBackend.h`); `NetworkMonitorProcfs::{DecodeAddress,
  StateFromCode, ParseTable}` (`NetworkMonitorProcfs.h`);
  `NetworkMonitorDns::{Parse, ToObservation, BuildQuery, BuildResponse,
  NormalizeName}` (`NetworkMonitorDns.h`); `NetworkMonitorConntrack::Parse`
  (`NetworkMonitorConntrack.h`)

Rules: every blocking call returns `NetworkMonitorResult`; `std::optional`
for anything a backend may not report, so "0" and "not reported" are never
confused; a backend counts and reports what it could not see rather than
leaving it out; platform code only under `OS/<Platform>/`.

### **2. UltraAI**

Provider-agnostic AI capabilities (LLM, embeddings, STT, TTS, vision,
image / video / music generation, translation, code assist). See
`Docs/Modules/UltraAI/README.md`. Translation (`ITranslator`) is served
through any text LLM (`UltraAITextLLMTranslator.h`: `CreateTextLLMTranslator`,
`BuildTranslationPrompt` / `ParseTranslationReply`, `BuildDetectionPrompt` /
`ParseDetectionReply`), registered under each text-LLM provider's id;
`Docs/Modules/UltraAI/Adapters.md` has the option keys. Agents
(`UltraAIAgent.h`: `Agent` with `AddTool` / `RemoveTool` / `Run` /
`RunAsync` / `Cancel` / `History` / `SetHistory` / `ClearHistory`,
`CreateAgent`, `AgentOptions` (`canUseTool`, `afterToolCall`, `maxTurns`,
`stream`), `ToolArguments`, `ToolResult`, `ToolPermission`,
`MakeSubagentTool`) run the model ↔ tool loop over any `ITextLLM`;
`Docs/Modules/UltraAI/Agents.md`. Batches (`UltraAIBatch.h`:
`ITextBatch` with `Submit` / `Get` / `Cancel` / `Results`,
`CreateTextBatch`, `CreateSequentialTextBatch`, `RunBatch`,
`ValidateBatchItems`, `IsFinished`; `CreateAnthropicTextBatch`,
`CreateOpenAITextBatch`) send many chat requests as one job at about half
the price; `Docs/Modules/UltraAI/Batches.md`. Speech on this computer
(`UltraAIMoonshine.h`, opt-in `ULTRAAI_ADAPTER_MOONSHINE`, provider
`moonshine`: `CreateMoonshineTextToSpeech`, `MoonshineVoiceFiles`,
`InstallMoonshineVoice`, `ReviewedMoonshineVoices` /
`IsReviewedMoonshineVoice`, `DefaultMoonshineVoice`) serves
`ITextToSpeech` through Moonshine Voice in-process, with Kokoro voices and
the licence-reviewed Piper ones; `Docs/Modules/UltraAI/Adapters.md`. Hosted
Qwen (`UltraAIQwenCloud.h`, provider `qwen-cloud`, Alibaba Cloud's DashScope
API: `CreateQwenCloudTextLLM`, `CreateQwenCloudEmbeddings`,
`CreateQwenCloudImageGen`, `CreateQwenCloudTextToSpeech`,
`CreateQwenCloudSpeechToText`) serves chat, embeddings, images and speech;
`Docs/Modules/UltraAI/Adapters.md`. Offline
translation with small models (`UltraAIMarianTranslator.h`, opt-in
`ULTRAAI_ADAPTER_MARIAN`, provider `marian`: `CreateMarianTranslator`,
`ListMarianModels`, `GuessMarianLanguage`, `HasWordsToTranslate`) between
German, English, French, Portuguese, Russian and Spanish, its languages
fetched and removed with `UltraAIMarianModels.h` (`MarianLanguages`,
`HasMarianLanguage`, `InstallMarianLanguage`, `RemoveMarianLanguage`);
ChatCube's *Translate* is built on it;
`Docs/Modules/UltraAI/OfflineTranslation.md`. The local runtime
(`UltraAILocalRuntime.h`, `UltraAI/runtime/`: `LocalRuntime::Instance()`,
`ListModels` / `ListEngines` / `Recommend` / `Fit`, `InstallModel` /
`InstallEngine` / `Cancel` / `RemoveModel`, `AddModelFile` /
`AddHuggingFaceModel`, `Ensure` / `Touch` / `StopIdle` / `StopAll`,
`GetSettings` / `SetSettings`, `RefreshGallery`; topics: `ListTopics` /
`ModelForTopic` / `GetTopicPreferences` / `SetTopicPreferences` /
`SetTopicModel` / `NewModels` / `MarkModelsSeen` / `ApplyTopicUpdates`)
downloads an inference engine and a model on demand and supervises the
engine as a loopback process shared between applications, and keeps which
model the user wants for each topic (chat, code, translation, ...) from
the model server's `topics.json`; the `local` provider
(`UltraAILocal.h`: `CreateLocalTextLLM`, `CreateLocalEmbeddings`) serves
chat and embeddings through it; the module's one library that draws,
`UltraAI_UI` (`UltraAI/ui/`, `UltraAILocalModelDialog.h`:
`UltraAILocalModelDialog::Show`, `NeedsInstall`), is the "Get a local model"
dialog an application shows when a service needs a model that is not on
this computer. `Docs/Modules/UltraAI/LocalRuntime.md`. The model server
those catalogues and topics come from is `Server/UltraAIModelServer`
(FastAPI on SQLite), managed with UltraAI ServerAdmin
(`Apps/UltraAIServerAdmin`, `ModelServerClient.h`: the admin API's client;
`Docs/UltraAIServerAdmin/README.md`). The Ultra AI Pool (`UltraAIPool.h`,
`UltraAI/pool/`, `UltraAI_Pool`): `PoolClient` (`GetCapacity`, `Join`,
`GetDonor`, `ChangeDonor`, `Leave`) and `PoolShare`, the worker that answers
universities' and schools' questions with this computer's models or an AI API
(`PoolOffer`, `PoolShareOptions::mayWork`, `GetStatus`) and rests while the
owner uses an AI (`OwnUse`, `UltraAIOwnUse.h`, marked by every adapter);
UltraAI shares through it while it is open, or with a program without a window
(`UltraAIApp --pool-background`); the server is
`Server/UltraAIPool` (FastAPI on SQLite); `Docs/Modules/UltraAI/Pool.md`.

### **3. FileLoader**

Universal file loading / saving / converting facade. See
`Docs/Modules/FileLoader/README.md`. Generic byte-level entry point
`UltraCanvasFileLoader::LoadFile(pathOrUrl, autoDecompress = true)` accepts
both filesystem paths and `http(s)://` URLs (URLs require UltraNet to be
built in). Compressed content (gzip/zlib/Zstandard/LZ4, detected by magic
bytes) is transparently decompressed via the VirtualFS compression API, so
applications never deal with compression formats themselves;
`FileBytesResult::decompressedFrom` records the source format and
`autoDecompress = false` opts out.

The file dialogs follow `UltraCanvasDialogManager::SetUseNativeDialogs`: the
platform's picker, or the framework's `UltraCanvasFileDialog`. What the
framework's dialog remembers (view, size, Details column widths, last used
folder - shared by all applications or per application) is
`UltraCanvas::FileDialogSettings` in `UltraCanvasFileDialogSettings.h`, the
file `FileDialog.conf` in the UltraCanvas settings folder; the ULTRA OS
settings application (UOS-Settings, `Apps/UOSSettings`) edits the last used
folder scope. Every write goes through `FileDialogSettings::Update()`. Its
folder tree opens with the folders pinned in UltraFiler's tree, read (never
written) by `ReadFilerTreePins` in `UltraCanvasFilerPins.h`.

Save settings - how each format is written (JPEG quality, PNG compression,
TIFF codec ...) - are described per format (`UltraCanvasFileSaveSettings.h`:
`FileSaveFormat`, `FileSaveSettingSpec`, `FileSaveSettings`) and kept for every
application in `SaveSettings.conf` in the same folder.
`UltraCanvasFileLoader::HasSaveSettings` / `FindSaveFormat` /
`GetSaveSettings` / `HasStoredSaveSettings` / `SetSaveSettings` /
`ResetSaveSettings` / `RegisterSaveFormat` / `ShowSaveSettingsDialog` /
`GetImageExportOptions` are the surface; the framework Save dialog's Settings
button edits them, its file icon (`UltraCanvasFileDragIcon`) is dropped on a
folder to save there, and `UCRasterDocument::SaveToFile` reads them. A
picture's size for one save (`FileSaveImageSize`, offered when the caller
passes `FileDialogOptions::SetImageSize`, or `SetDrawingSize` for a drawing,
which has no pixel size and is drawn sharp at any) comes back through the
`SaveFileDialog` overload that reports it, never stored. The media viewer's
Save as (UltraViewer) offers it and draws a drawing again at the size
chosen. With the picture's pixels (`FileDialogOptions::SetPicturePixels`,
`PicturePixels` / `DrawingPixels`) those settings show a preview of the file
(`UltraCanvasExportPreview`); a setting another one leaves without effect
(`FileSaveSettingSpec::UnusedWhen`) is greyed out. The platform's and the
browser's save windows have no Settings button: `SaveFileDialog` asks for a
bitmap type's settings after them (`AskSaveSettings`).

A dialog's file types come from the format inventory, never an application's
own list: `AddLoadTypes(opts, label, {categories})` (one Open filter of every
type the build reads), `AddSaveTypes(opts, category)` / `AddImageSaveTypes`
(one Save filter per type it writes, the proposed name's type first),
`AddTextDocumentLoadTypes` / `AddTextDocumentSaveTypes` with
`SaveTextDocument` (what `LoadTextDocument` reads, ODT and DOCX written);
`LoadPresentation(path, deck, error, password, withPictures)` reads any deck
(.pptx, .odp, .ppt, by content) and `SavePresentation` writes .pptx / .odp. A
codec an application brings joins them through `RegisterMediaCodec`, as
UltraVideo's FFmpeg engine does (`VideoFX_GetFileFormats`).

A recording is written in any audio type the build encodes with
`UltraCanvasFileLoader::SaveAudio(audio, path, error)` (a `UCAudio`) or
`ConvertAudioFile(source, target, error)` (decoded and encoded; the same type
copied as it is) - the Save dialog's types are `AddSaveTypes(opts,
MediaFormatCategory::Audio)`. The media viewer's Save as uses it for a
recording, and `AddVectorDocumentSaveTypes` / `SaveVectorDocument` for a
drawing (the vector view's, or an SVG read with `LoadVectorDocument`).

A video is written in another type with
`ConvertVideoFile(source, target, error, progress)` (the same type copied as
it is; another by the converter its registration carries,
`MediaCodecRegistration::convertVideo` - written beside the target and moved
there when complete, `progress` returning false stops it), `CanConvertVideoTo`,
`GetVideoSaveExtensions` and the Save dialog's `AddVideoSaveTypes(opts)`. The
core has no video encoder: an application with VideoFX links
`VideoFXUltraCanvasFormats` and calls `VideoFX_RegisterWithFileLoader()`
(`VideoFX/ultracanvas/VideoFXUltraCanvasFormats.h`), as UltraViewer does.
The media viewer's Save as converts a video it plays with it, on a worker
thread behind a progress ring with Cancel, and offers none without a converter.

A file of any kind saved as itself or as a similar type - *Save as* with a
converter in it: `AddConversionSaveTypes(opts, source)` for the dialog's types,
`ConvertFile(source, target, error, password)` to write the one chosen
(`GetConversionExtensions`, `CanConvertFile`; `core/UltraCanvasFileLoaderConvert.cpp`).
A document, web page, text or e-book as .odt, .docx, .pdf, .html, .md or .txt;
a deck as .pptx, .odp or .pdf; a PDF as its text; a workbook as .ods, .xlsx,
.csv, .tsv or .pdf (`SaveSpreadsheet` for one that is open); a 3D model as any
type `WritableModelExtensions()` lists (`ConvertModelFile`,
`UltraCanvasModelPreview.h`); pictures, drawings, sounds and videos through the
calls above. The same type is copied as it is. `CanSaveWithPassword` says which
types keep a protected file's password. The media viewer's Save as is these calls.

Any file as a picture for one place - a desktop's background, a slide's
backdrop, a card - in exactly the size the place needs:
`UltraCanvasFileLoader::LoadPicture(path, FilePictureRequest, error)`
(`core/UltraCanvasFileLoaderPicture.cpp`; size, device scale, `ImageFitMode`,
background) gives a `UCPixmap` of a bitmap, a layered image, a drawing or PDF
page (drawn at the size) or a 3D model (rendered at it, whole in the place),
on any thread, keeping what it drew in the thumbnail cache.
`AddPictureLoadTypes(opts)` is the Open dialog's types for it;
`GetPictureCategory`, `CanLoadPicture`, `GetPictureLoadExtensions` say what a
file is as a picture and whether. UltraDesktop's wallpaper and UOS-Settings'
wallpaper page are these calls. Never a list of picture types, or the Bitmap
category alone, for such a place.

The same picture as a file for a receiver that shows a few types only - a mail,
a website, a post, an AI model: `UltraCanvasFileLoader::LoadPictureAs(path,
FilePictureFormats, FilePictureFile&, error)`. A file of an accepted type goes
through byte for byte, any other becomes PNG or JPEG bytes with name and MIME
type, within a size and a number of bytes. UltraMail, UltraPress, UltraSocial,
UltraAI's chat and UltraNewsAdmin choose their pictures this way; the picture of
an office document is `LoadOfficePicture` (`UltraCanvasOfficeClipboard.h`), which
calls it for what no office file keeps, and `UltraCanvasProfilePicture` takes any
such file too. `LoadInBackground(load, loaded)` runs such a load on a worker
thread and what it is for on the UI thread.

The words in a file, as plain text: `UltraCanvasFileLoader::ExtractText(path,
password)` (`TextExtractionResult`: text, `TextExtractionMethod`, error) reads
documents and decks (`LoadTextDocument`), PDFs (page text; a scan by text
recognition), spreadsheets (every sheet, tab-separated), text files, pictures
(text recognition) and recordings (speech to text);
`GetTextExtractionMethod` / `CanExtractText` / `WhyNoTextExtraction` say how
and whether. Text recognition and speech to text are hooks:
`SetImageTextRecognizer` (the OCR plugin's `RegisterOCRTextRecognition()`
installs Tesseract) and `SetSpeechTranscriber` (an application's engine, e.g.
UltraAI's `ISpeechToText`: `RegisterUltraAISpeechTranscription()` in
`UltraAI_UI`, a video's sound taken out with VideoFX; `GetSpeechTranscriber`
for the one before). UltraClipboard's *Extract text* uses it.

The system's own list of recently used files, both ways:
`UltraCanvasFileLoader::NotifyRecentFile(path)` adds to it (the file dialogs
do, for what they return), and `ListSystemRecentFiles(maxItems)` reads it -
`SystemRecentFile` entries (path, last used, folder or file), newest first,
of what was used in any program: the Recent folder's shortcuts on Windows,
`recently-used.xbel` on Linux, Spotlight's "last used" on macOS, empty on
Android, iOS and in the browser. Blocking, so called on a worker thread; the
entries are not checked against the disk. UltraFiler's History view merges it
with its own record.

### **4. UltraNet**

The UltraNet module provides comprehensive functionality to equip programmers
with all kinds of network communication services to cover all client and
server connectivity tasks.

UltraNet elements must comply with the following rules:
- Clear structure
- Function and call names must be easily understandable by their names
- Comprehensive options to cover all use cases
- New protocols must use the same function and extension naming patterns as
  previously created functions and callbacks
- TLS verification is ON by default; insecure modes require explicit opt-in
- All blocking operations return `UltraNetResult`; all connection-oriented
  operations return `UltraNetHandle`

UltraNet uses open-source libraries (libcurl, OpenSSL, libssh2, c-ares) and
encapsulates their functionality in an easy-to-understand and usable way to
remain flexible for extending or replacing supporting libraries in the
future.

**Available Functions (Core, Tier 1):**
- `UltraNet_HttpGet`, `UltraNet_HttpPost`, `UltraNet_HttpPut`,
  `UltraNet_HttpDelete`, `UltraNet_HttpHead`, `UltraNet_HttpPatch`
- `UltraNet_HttpRequest`, `UltraNet_HttpRequestAsync` (an async response
  cut off after its status line carries `UltraNetResponse::transferError`,
  `IsComplete()` and `exceededReceiveLimit`)
- `UltraNet_HttpDownloadFile`, `UltraNet_HttpUploadFile`; any request writes
  its body to a file through `UltraNetHttpOptions::outputFilePath`, resumes a
  partial one with `resumeOutputFile` (`resumeFromOffset` for a caller's own
  partial copy), follows redirects to https:// only with
  `httpsOnlyRedirects`, has no whole-transfer timeout but a `stallTimeoutMs`
  when it writes a file, and sees the final response's headers before the
  body through `UltraNetHttpRequest::onHeaders`, which can veto the body
- `UltraNet_WebSocketConnect`, `UltraNet_WebSocketSendText`,
  `UltraNet_WebSocketSendBinary`, `UltraNet_WebSocketClose`
- `UltraNet_FtpDownload`, `UltraNet_FtpUpload`, `UltraNet_FtpListDirectory`,
  `UltraNet_FtpDelete`, `UltraNet_FtpRename`, `UltraNet_FtpCreateDirectory`,
  `UltraNet_FtpRemoveDirectory`; the session log of every call
  (`UltraNetFtpOptions::onLog`, `UltraNet_SetThreadFtpLog`:
  `UltraNetFtpLogLine` steps, commands with the password masked, replies with
  their codes, the error with libcurl's number); connections kept open
  between calls on one thread, closed by `UltraNet_FtpCloseIdleConnections`
- `UltraNet_TcpConnect`, `UltraNet_TcpOpen` (the same with the reason it
  failed), `UltraNet_TcpListen`, `UltraNet_TcpAccept`,
  `UltraNet_TcpSend`, `UltraNet_TcpReceive`, `UltraNet_SocketLocalEndpoint`,
  `UltraNet_SocketDetach` (the OS socket handed to a library that runs its
  own protocol); a TCP connection through a proxy when asked
  (`UltraNetSocketOptions::proxy` / `useProxySetting`: SOCKS 5, 4 / 4a, HTTP
  CONNECT)
- `UltraNet_OAuth2GeneratePkce`, `UltraNet_OAuth2ChallengeFromVerifier`,
  `UltraNet_OAuth2GenerateState`, `UltraNet_OAuth2BuildAuthUrl`,
  `UltraNet_OAuth2WaitForCallback`, `UltraNet_OAuth2ExchangeCode`,
  `UltraNet_OAuth2Refresh`, `UltraNet_OAuth2ParseTokenResponse`,
  `UltraNet_OAuth2AuthorizeInteractive`
- `UltraNet_OAuth2SetApp`, `UltraNet_OAuth2SetBuiltInApp`,
  `UltraNet_OAuth2AddAppEnvPrefix`, `UltraNet_OAuth2AppEnvPrefixes`,
  `UltraNet_OAuth2AppEnvName`, `UltraNet_OAuth2SetAppAlias`,
  `UltraNet_OAuth2ParseAppsIni`, `UltraNet_OAuth2LoadAppsFile`,
  `UltraNet_OAuth2GetApp`, `UltraNet_OAuth2HasApp`, `UltraNet_OAuth2ClearApps` —
  the one OAuth2 *app registry* of a process (`UltraNetOAuth2Apps.h`): the
  client id, secret and redirect URI an application signs in as, per
  provider, looked up as Set() > environment (`ULTRANET_OAUTH_<PROVIDER>_…`
  plus the prefixes modules add) > INI file > baked-in default, then the
  alias chain. UltraMail's `OAuthApps` and UltraCloud's `SetOAuthApp` family
  are profiles of it, so a Google client registered once serves Gmail and
  Google Drive; `UltraNet_OAuth2SignInServiceUrl`,
  `UltraNet_OAuth2SetSignInService`, `UltraNet_OAuth2SetBuiltInSignInService`,
  `UltraNet_OAuth2SignInServiceEnvName` — the sign-in service's address
  through the same tiers (Set > `<PREFIX>OAUTH_SERVICE_URL` > the INI file's
  `[service] url` > the `ULTRANET_OAUTH_SERVICE_URL` build option), which a
  provider without a client of its own signs in through
- `UltraNet_OAuth2ServiceUrl`, `UltraNet_OAuth2ServiceBegin`,
  `UltraNet_OAuth2ServiceWaitForCode`, `UltraNet_OAuth2ServiceExchangeCode`,
  `UltraNet_OAuth2ServiceRefresh`, `UltraNet_OAuth2ServiceProviders`,
  `UltraNet_OAuth2AuthorizeViaService`, `UltraNet_OAuth2ServiceParseSession`,
  `UltraNet_OAuth2ServiceParseStatus` — the client of an OAuth2 *sign-in
  service* (`UltraNetOAuth2Service.h`; `Server/OAuthCallback` is the
  service): the service holds the client registrations and is the https
  address the providers redirect to, the application sends only the PKCE
  challenge and collects the code, and the exchange and the refresh go
  through the service, which adds the secret. UltraMail signs in through
  `https://oauth-callback.ultraos.eu` this way
- `UltraNet_ResolveProxy`, `UltraNet_ResolveTunnelProxy` (a connection that
  is not the web's: the system's SOCKS proxy, else its web proxy as a
  tunnel - IRC, XMPP, Telegram), `UltraNet_DetectSystemProxy`,
  `UltraNet_DetectSystemProxyFor`, `UltraNet_CanEvaluateProxyScript`,
  `UltraNet_SetGlobalProxy`, `UltraNet_GetGlobalProxy`, `UltraNet_DisableProxy`,
  `UltraNet_SetGlobalProxySource`, `UltraNet_ForgetSystemProxy`,
  `UltraNet_HostMatchesNoProxy`, `UltraNet_ParseNoProxyList`,
  `UltraNet_DescribeProxy` — the proxy of every libcurl connection (HTTP,
  WebSocket, FTP / SFTP, the mail and file plug-ins): the operating system's
  by default (`UltraNetProxyType::System` - the environment, GNOME / KDE,
  Windows' WPAD and PAC, macOS' PAC), none, or HTTP / HTTPS / SOCKS with
  exceptions; the machine itself always direct. `UltraNet/UltraNetCurlProxy.h`
  puts the answer on a libcurl handle; the plug-ins reach the resolver through
  the host table (ABI 4)
- `UltraNet_UdpOpen`, `UltraNet_UdpSend`, `UltraNet_UdpReceive`
- `UltraNet_TlsWrap`, `UltraNet_TlsHandshake`, `UltraNet_TlsGetInfo`
- `UltraNet_DnsResolve`, `UltraNet_DnsResolveAsync`, `UltraNet_DnsReverseLookup`
  (each also with an `UltraNetDnsOptions` - the name servers to ask for that
  call only, and the deadline; the reverse lookup without servers is the
  system resolver under the deadline), `UltraNet_DnsClearCache`,
  `UltraNet_DnsSetServers`, `UltraNet_DnsParseServer`, `UltraNet_DnsReverseName`,
  `UltraNet_DnsReverseNameToAddress`
- `UltraNet_CreateSession`, `UltraNet_SessionHttpGet`, `UltraNet_SessionHttpPost`
- `UltraNet_ParseUrl`, `UltraNet_BuildUrl`, `UltraNet_ResolveUrl` (RFC 3986
  reference resolution), `UltraNet_UrlEncode`, `UltraNet_UrlDecode`
- `UltraNet_ConvertToUtf8` (bytes in a named charset to UTF-8, through iconv
  where the build has it; what mail bodies and web pages are read with)
- `UltraNet_CancelRequest`, `UltraNet_GetTransferStats`,
  `UltraNet_PauseRequest`, `UltraNet_ResumeRequest`, `UltraNet_IsRequestPaused`
- `UltraNet_RegisterPlugin`, `UltraNet_GetSupportedSchemes`

**Plugin Categories (Tier 2 / Tier 3, located under `Plugins/UltraNet/`):**
- Mail: SMTP, IMAP, POP3
- Messaging: MQTT, AMQP
- Remote Access: SSH (shell, commands, and local port forwarding -
  `UltraNet_OpenSshTunnel` in `UltraNetSsh.h`, the host key checked against
  known_hosts or a trusted fingerprint), Telnet
- Directory: LDAP, LDAPS
- Streaming: RTSP, RTMP, RTP, SIP
- IoT: CoAP, MQTT-SN, SNMP
- Discovery: mDNS / Bonjour / Zeroconf
- Web Modern: gRPC, HTTP/3 (QUIC), WebDAV

UltraNet is the recommended communication module for ULTRA Store,
UltraTexter, UltraFiler, and any other UltraCanvas-based application that
requires network connectivity. FileLoader uses UltraNet internally when
loading files from `http://`, `https://`, `ftp://`, etc. URLs.

**Implementation status (this branch):** Stage 2/3 — the synchronous HTTP
verbs, `UltraNet_HttpRequest`, download/upload, async via a curl_multi
worker (`UltraNet_HttpRequestAsync` with chunked `onDataChunk` streaming,
`UltraNet_CancelRequest` / `UltraNet_IsRequestActive` /
`UltraNet_GetTransferStats`, `UltraNet_PauseRequest` /
`UltraNet_ResumeRequest`), SSE (`UltraNet_SseStream[Async]` +
`UltraNetSseParser`), WebSocket (on libcurl ≥ 7.86 with ws support),
sessions/cookies, TLS layering, DNS, and the URL utilities are implemented
on libcurl. `UltraNetCookieJar` (`UltraNet/UltraNetCookieJar.h`) is a
browser's cookie jar with the rules in the open (RFC 6265bis: `Store`,
`HeaderFor`, `Classify`, `SiteOf`, `ParseCookieDate`, kept in a text file),
for a client that follows redirects itself; UltraWeb uses it. Remaining gaps are per-function and environment-dependent —
build and run the `UltraNetApiStatus` probe tool for ground truth on a
given machine. See `Docs/Modules/UltraNet/README.md`.

### **5. UltraDatabase**

Unified database access layer. Central registry of **named connections**
that apps define once and reference everywhere; the backing engine is a
configuration detail. Bundles **SQLite** for zero-config embedded storage
and adds other engines (PostgreSQL, MySQL/MariaDB, Microsoft SQL Server and
MongoDB built in where their client library is found; DuckDB, whose library is
loaded at run time; Redis planned) as drivers behind the `IUltraDbDriverPlugin` interface
(`UltraDatabase/UltraDatabasePlugins.h`), registered with
`UltraDb_RegisterDriver` — no caller changes to add an engine. Today every
driver is compiled into the module from `UltraCanvas/core/UltraDatabase/`
(`UltraDatabase<Engine>Driver.cpp`) wherever its client library is found
(DuckDB's always: it needs none to build);
drivers as loadable plug-in libraries under `Plugins/UltraDatabase/` are
planned, and that directory does not exist yet.

UltraDatabase elements must comply with the same rules as UltraNet:
- Clear structure; call names understandable by their names
- New drivers use the same function and callback naming patterns
- **Parameter binding always** — SQL text and values travel separately, so
  injection is not possible through the public API (no string-built SQL)
- TLS verification ON by default for networked engines; credentials come
  from UltraVault, never from app code or config files
- All blocking operations return `UltraDbResult`; all statement /
  transaction / cursor / async operations return `UltraDbHandle`

Like UltraNet, it encapsulates open-source libraries (bundled SQLite,
`libpq`, `libmariadb`, ODBC, `libmongoc`, `libduckdb`, `hiredis`) so a backing library can be
extended or replaced without changing callers.

**Available Functions (Core, Tier 1):**
- `UltraDb_RegisterConnection`, `UltraDb_CloseConnection`,
  `UltraDb_GetConnectionInfo`
- `UltraDb_Query`, `UltraDb_Exec`
- `UltraDb_QueryAsync`, `UltraDb_RunAsync`, `UltraDb_CancelAsync`,
  `UltraDb_WaitAsync` (a query - or any work, `RunAsync` - run on
  UltraDatabase's worker pool, its result handed to a callback there; a
  connection's calls in the order started); `UltraDb_DocFindAsync`,
  `UltraDb_DocAggregateAsync`, `UltraDb_DocCountAsync` (MongoDB's reads)
- `UltraDb_Prepare`, `UltraDb_ExecPrepared`, `UltraDb_Finalize`
- `UltraDb_Begin`, `UltraDb_ExecInTx`, `UltraDb_Commit`, `UltraDb_Rollback`
- `UltraDb_OpenCursor`, `UltraDb_FetchRows`, `UltraDb_CloseCursor` (page at
  a time; server-side cursors on PostgreSQL)
- `UltraDb_ExecBatch` (every statement of a script with its own result)
- `UltraDb_Migrate`, `UltraDb_CancelQuery(connection)` (from any thread)
- `UltraDb_AddStatementObserver`, `UltraDb_RemoveStatementObserver` (every
  statement reported as it ends: text, bound-value count, rows, time, outcome)
- `UltraDb_RegisterDriver`, `UltraDb_GetSupportedDrivers`
- `UltraDb_ListConnections`, `UltraDb_ListSchemas`, `UltraDb_ListObjects`,
  `UltraDb_DescribeTable` (`UltraDatabaseSchema.h`: tables, columns, keys,
  indexes, triggers), `UltraDb_QuoteIdentifier`, `UltraDb_QuoteQualifiedName`
  (the one way a name goes into SQL text), `UltraDbResultSet::ColumnInfo`
  (declared type and source table / column per result column)
- `UltraDb_SetTunnelOpener`, `UltraDb_UsesTunnel` (`UltraDatabaseTunnel.h`: a
  server reached through an SSH bastion, named by the connection's `ssh_*`
  options; `UltraDb_UseUltraNetSshTunnels()` in `UltraDatabaseSshTunnel.h`
  opens the tunnels through UltraNet's SSH plug-in)
- The `relay` driver, `UltraDb_SetRelayConnector`, `UltraDb_RelayConnections`,
  `UltraDbRelayServer` (`UltraDatabaseRelay.h`: a connection whose every call
  goes as JSON to a relay on the database's side, which offers connections by
  name to users known by their tokens' hashes - or by a sign-in of the
  program's own (`SetSignIn`, `UltraDb_RelaySignInOffer`) - read or write
  each, within its limits and a statement time-out, every statement audited; `UltraDb_UseUltraNetRelay()` in
  `UltraDatabaseRelayUltraNet.h` is a transport over UltraNet's WebSocket -
  how UltraDBAdmin's browser build reaches its databases)
- `UltraDb_DocInsert`, `UltraDb_DocInsertMany`, `UltraDb_DocInsertBatch`
  (different documents in one call, each one refused reported), `UltraDb_DocFind`,
  `UltraDb_DocCount`, `UltraDb_DocUpdate`, `UltraDb_DocDelete`,
  `UltraDb_DocAggregate`, `UltraDb_DocCommand`, `UltraDb_DocListCollections`,
  `UltraDb_DocDropCollection`, `UltraDb_DocCreateIndex`,
  `UltraDb_DocOpenCursor` / `UltraDb_DocFetch` / `UltraDb_DocCloseCursor`,
  `UltraDb_DocBindJson` (`UltraDatabaseDocument.h`: a document store's verbs,
  values bound into the JSON as `?` - MongoDB)
- `UltraDb_SetDuckdbLibrary`, `UltraDb_LoadDuckdb`, `UltraDb_DuckdbVersion`
  (`UltraDatabaseDuckdb.h`: naming the library the `duckdb` driver loads,
  asking whether there is one)

**Driver Categories (Tier 2 / Tier 3; built-in drivers in `UltraCanvas/core/UltraDatabase/`):**
- Relational (SQL): PostgreSQL, MySQL / MariaDB, Microsoft SQL Server
- Embedded: SQLite (core, bundled), DuckDB (analytics)
- Key-value: Redis / Valkey
- Document: MongoDB

UltraDatabase is the recommended persistence module for UltraMail, ULTRA
Store, and any other UltraCanvas-based application that needs local or
networked storage. It depends on UltraVault for credentials and,
optionally, on UltraNet for TLS transport to networked engines.

**Implementation status (this branch):** Stage 1 implemented, the
PostgreSQL and MySQL / MariaDB drivers from Stage 2, and the Microsoft SQL
Server driver (`UltraDatabaseMssqlDriver.cpp`, over ODBC with Microsoft's
ODBC Driver 18 / 17 or FreeTDS, built wherever an ODBC driver manager is
found), the MongoDB driver (`UltraDatabaseMongoDriver.cpp`, over
libmongoc, built wherever it is found) and the DuckDB driver
(`UltraDatabaseDuckdbDriver.cpp`: analytics on local data; always built,
`libduckdb` 1.4 or later loaded at run time, not bundled; SQL kept to the
connection's own database unless its options say otherwise) from Stage 3. The SQLite core, the
connection registry, parameterized queries, prepared statements,
transactions and versioned migrations are built and tested
(`UltraCanvas/{include,core}/UltraDatabase/`, `Tests/UltraDatabase`); the
PostgreSQL driver (`UltraDatabasePostgresDriver.cpp`, over libpq) is built
wherever libpq is found, the MySQL / MariaDB driver
(`UltraDatabaseMysqlDriver.cpp`, over MariaDB Connector/C, LGPL-2.1, linked
dynamically) wherever libmariadb is; both verify TLS by default and read
their password from UltraVault, and UltraFIBU's multi-user mode runs on
PostgreSQL. Also built: schema introspection, server administration
(`UltraDatabaseServer.h`: sessions, settings, sizes, stopping a session,
the status a monitor samples), SSH tunnels, the relay,
streaming cursors, per-statement scripts, cancelling, and asynchronous
queries (`UltraDb_QueryAsync`, on a worker pool of the module's own). Still
the Stage 2/3 plan: the other driver (Redis), connection pooling,
and drivers as loadable plug-ins. Details in
`Docs/Modules/UltraDatabase/README.md`.

### **6. UltraWin**

The UltraWin module runs Windows applications on Linux / ULTRA OS as single
native windows — never a Windows desktop — with the user's own folders
visible to the applications under a unified drive letter.

UltraWin elements must comply with the following rules:
- Clear structure; function and call names must be easily understandable
- Blocking operations return `UltraWinResult`; application instances are
  opaque `UltraWinHandle`s
- No Windows desktop is ever displayed; no full-desktop viewer paths
- Engines are never linked: Wine (and later QEMU) run as spawned child
  processes, keeping LGPL/GPL licensing outside the framework binaries
- Wine's default `Z:` → `/` host-root exposure is off by default; the
  user's home is mapped as `U:` in every environment

UltraWin uses open-source engines (Wine for the API-translation tier;
QEMU/KVM + FreeRDP RemoteApp planned for the full-virtualisation tier) and
encapsulates them so backings can be swapped — see
`Docs/Research/UltraWinDesignProposal.md`.

**Available Functions (Stage 1, Wine tier):**
- `UltraWin_Initialize`, `UltraWin_Shutdown`, `UltraWin_IsInitialized`,
  `UltraWin_GetConfig`, `UltraWin_SetConfig`, `UltraWin_GetCapabilities`,
  `UltraWin_GetVersion`
- `UltraWin_CreateEnvironment`, `UltraWin_DeleteEnvironment`,
  `UltraWin_ListEnvironments`, `UltraWin_EnvironmentExists`
- `UltraWin_MapFolder`, `UltraWin_UnmapFolder`, `UltraWin_ListMappings`
- `UltraWin_EnvironmentForPath`, `UltraWin_GetAssociation`,
  `UltraWin_SetAssociation`, `UltraWin_RemoveAssociation`,
  `UltraWin_SuggestEnvironment` (program→environment linkage: owning
  prefix, remembered picker choices, and picker defaults)
- `UltraWin_InstallComponent`, `UltraWin_ListComponents` (winetricks-verb
  components: VC++ runtimes, fonts, .NET, DXVK, … — spawned winetricks)
- `UltraWin_RunApp` (extension-routed: `.exe` direct, `.msi` via msiexec,
  `.lnk` via `start /wait`), `UltraWin_CloseApp`, `UltraWin_KillApp`,
  `UltraWin_GetAppInfo`, `UltraWin_GetAppState`, `UltraWin_ListApps`,
  `UltraWin_WaitApp`, `UltraWin_ReleaseApp`
- `UltraWin_ListPrograms` (Start-Menu shortcuts an installer created — what
  an ULTRA OS launcher shows; entries are launchable via `UltraWin_RunApp`)

- `UltraWin_VmProvision`, `UltraWin_VmStart`, `UltraWin_VmStop`,
  `UltraWin_VmKill`, `UltraWin_VmSuspend`, `UltraWin_VmResume`,
  `UltraWin_VmGetState`, `UltraWin_VmGetInfo` (Stage 2a machine backbone:
  the single shared headless QEMU/KVM guest — spawned, never linked —
  controlled over QMP; RDP port forwarded for the RemoteApp integration)

- `UltraWin_RunApp(forceTier = Vm)` — RemoteApp (RAIL) launches into the
  running guest over FreeRDP (the one linked engine, Apache 2, optional;
  guest paths, `||aliases`, and host paths under the shared home)
- virtiofs home share: `UltraWin_VmStart` exports `$HOME` into the guest
  (spawned virtiofsd + vhost-user-fs, tag `ultrawin_home`) so both tiers
  present the user's files under the same unified drive letter

**Planned (Stage 2b-ii/2c, 3):** the `UltraCanvasRemoteAppView` element
rendering RAIL window surfaces, guest provisioning validated against real
install media (incl. the guest-side virtiofs mount service), and
`UltraWin_QueryCompatibility` tier routing.

UltraWin is the recommended way for UltraFiler and any UltraCanvas-based
application to launch Windows executables. Linux / ULTRA OS only.

**Implementation status (this branch):** Stage 1 of the rollout — module
lifecycle, capability probing, environments (isolated Wine prefixes with
persisted drive mappings), application launch/supervision, and the
component installer (winetricks wrapper) are implemented; the VM tier and
compatibility routing are planned for Stages 2-3. See
`Docs/Modules/UltraWin/README.md`.

### **7. UltraCrypt**

Cryptographic services — the single place where hashing, message
authentication, authenticated encryption, digital signatures, key derivation
and secure random generation are implemented, so no application, plugin or
sibling module has to write its own. Sources under `UltraCanvas/{include,core}/UltraCrypt/`;
see `Docs/Modules/UltraCrypt/README.md`.

Scope is **data at rest and data integrity**, and the **X.509 certificates
and CMS** of formats the world defined (S/MIME: `UltraCryptX509.h`, on a
second, optional backend, OpenSSL 3, since libsodium has no public-key
infrastructure). Transport security stays in UltraNet (per-platform and
OS-native); credential *storage and policy* stay in UltraVault, which
consumes UltraCrypt for its file-backed fallback backend.

UltraCrypt elements must comply with the same rules as UltraNet and
UltraDatabase:
- Clear structure; call names understandable by their names
- New algorithms use the same function and type naming patterns
- **AEAD for everything UltraCanvas defines** — no raw block-cipher surface;
  the one unauthenticated mode, AES-CBC, is interop-only, for formats defined
  elsewhere that require it
- Nonces are generated by the module by default; reuse must be opted into
- The CSPRNG never falls back to a PRNG — entropy failure is an error
- Secrets travel in `UltraCryptSecureBuffer` (move-only, zeroized on
  destruction, page-locked where the OS permits), never in `std::string`
- All blocking operations return `UltraCryptResult`

Like UltraNet and UltraDatabase, it encapsulates an open-source library so
the backing implementation can be replaced without affecting callers; the
backing library is never visible in a public header.

**Available Functions (Core, Tier 1):**
- `UltraCrypt_Initialize`, `UltraCrypt_Shutdown`, `UltraCrypt_IsAvailable`,
  `UltraCrypt_GetBackendName`
- `UltraCrypt_Hash`, `UltraCrypt_HashFile`, `UltraCrypt_GetDigestSize`,
  `UltraCrypt_IsHashAvailable`
- `UltraCrypt_Hmac`
- `UltraCrypt_AeadSeal`, `UltraCrypt_AeadOpen`, `UltraCrypt_GetKeySize`,
  `UltraCrypt_GetNonceSize`, `UltraCrypt_GetTagSize`,
  `UltraCrypt_IsAeadAvailable`
- `UltraCrypt_AesCbcEncrypt`, `UltraCrypt_AesCbcDecrypt`,
  `UltraCrypt_GetAesBlockSize` (AES-128/192/256-CBC, interop only;
  constant-time portable software, independent of libsodium)
- `UltraCrypt_AesCtrEncrypt`, `UltraCrypt_AesCtrDecrypt` (AES-CTR, interop
  only - Matrix key exports and attachments, WebCrypto)
- `UltraCrypt_AesGcmDecrypt` (AES-GCM, interop only: portable, every CPU)
- `UltraCrypt_DeriveKeyFromPassword` (Argon2id; `parallelism` above 1 through
  the module's own RFC 9106 lanes), `UltraCrypt_DeriveKeyHkdf`,
  `UltraCrypt_RecommendedKdfParams`, `UltraCrypt_DeriveKeyPbkdf2`
  (PBKDF2-HMAC-SHA-256/512, and -SHA-1 with `allowLegacy` for OpenDocument;
  interop only)
- `UltraCrypt_Sign`, `UltraCrypt_Verify`, `UltraCrypt_SignFile`,
  `UltraCrypt_VerifyFile`, `UltraCrypt_GenerateSignatureKeyPair`,
  `UltraCrypt_SignatureKeyPairFromSeed`, `UltraCrypt_GetSignaturePublicKey`
  and the `UltraCrypt_GetSignature*Size` family (Ed25519, RFC 8032)
- `UltraCrypt_KeyExchange`, `UltraCrypt_GenerateKeyExchangeKeyPair`,
  `UltraCrypt_SignaturePublicKeyToKeyExchange`,
  `UltraCrypt_SignatureSecretKeyToKeyExchange`,
  `UltraCrypt_GetKeyExchangeKeySize` / `…SecretSize` (X25519, RFC 7748)
- `UltraCrypt_KemEncapsulate`, `UltraCrypt_KemDecapsulate`,
  `UltraCrypt_GenerateKemKeyPair`, `UltraCrypt_KemKeyPairFromSeed` and the
  `UltraCrypt_GetKem*Size` family (ML-KEM-768, FIPS 203: what a quantum
  computer does not break, used together with X25519; the vendored
  mlkem-native)
- `UltraCrypt_RandomBytes`, `UltraCrypt_RandomSecureBuffer`,
  `UltraCrypt_RandomUInt32`, `UltraCrypt_GenerateUuidV4`
- `UltraCrypt_SecureZero`, `UltraCrypt_ConstantTimeEquals`
- `UltraCrypt_ToHex`, `UltraCrypt_FromHex`, `UltraCrypt_Base32Decode` (into a
  secure buffer). The general RFC 4648 codecs — `Base32Encode`, `Base32Decode`,
  `Base64Encode`, `Base64Decode` — live in UltraCanvasUtils
  (`UltraCanvasTextUtils.h`, the platform-free text helpers compiled into the
  `UltraCanvasTextUtils` library that both the framework and UltraCrypt link;
  it also holds `DecodeWindowsCodePage`, the Windows code pages 1250 / 1251 /
  1252 / UTF-8 as UTF-8, for the `.xls` and `.msg` readers);
  UltraCrypt's former copies were removed.

- One-time passwords (`UltraCrypt/UltraOtp.h`, `UltraCrypt/OtpAuthUri.h`,
  namespace `UltraCanvas::Otp`): `GenerateHotp`, `GenerateTotp`,
  `VerifyTotp` (a step either side, each code once, constant-time),
  `NewTotpSecret`, `TimeStepCounter`, `SecondsRemaining`,
  `ParseOtpAuthUri`, `BuildOtpAuthUri` - UltraAuthenticator shows the
  codes, ChatCube Direct's sign-in checks them (until 2026-11 in
  `Apps/UltraAuthenticator/otp/`)

Streaming class: `UltraCryptHasher` (SHA-1 as a plain digest only with
`UltraCryptHashOptions::allowLegacy`, as in `UltraCrypt_Hash` and
`UltraCrypt_HashFile`; HMAC is the one call
`UltraCrypt_Hmac`; a streaming `UltraCryptHmacHasher` was proposed and not
built).

UltraCrypt is the required cryptographic module for the UCD v2 file format,
UltraVault, UltraDatabase at-rest encryption, UltraAuthenticator and any
other UltraCanvas-based code that hashes, signs or encrypts stored data.
Hand-rolled crypto and direct calls into a vendored crypto library are
defects, not shortcuts.

**One cipher, one KDF.** Everything UltraCanvas writes is encrypted with
**XChaCha20-Poly1305** and keyed with **Argon2id**; no algorithm menu is
offered, because the formats are ours and a second choice would only be a
second code path in every reader. AES-256-GCM is present solely for reading
foreign data and is hardware-gated; AES-CBC, AES-CTR and PBKDF2 solely for
formats defined elsewhere. Algorithm agility lives in format
version numbers, not in per-file algorithm identifiers.

**Implementation status (this branch):** Implemented on libsodium
(`UltraCanvas/{include,core}/UltraCrypt/`, target `UltraCrypt`): secure
buffers, secure zero, constant-time compare, CSPRNG, SHA-1/SHA-2 (one-shot,
streaming, file), HMAC, XChaCha20-Poly1305 AEAD, Argon2id, HKDF, and the
RFC 4648 Base16/32/64 companions — with published-vector unit tests
(`Tests/UltraCryptTests.cpp`). Built without libsodium every operation
fails closed with `BackendUnavailable`. First consumers: the UCD document
envelope and UltraVault's encrypted-file backend.

### **8. UltraVault**

Credential and secret storage — the single system-level home for API keys,
tokens and passphrases, so no application or module rolls its own
(`UltraAI/Docs/UltraVault.md` is the design document). Sources under
`UltraCanvas/{include,core}/UltraVault/`, target `UltraVault`, header
`<UltraVault/UltraVault.h>`, `namespace UltraVault`.

Public surface: `Result`/`ResultCode`, `SecretValue` (bytes + MIME type),
`SecretAcl`, `Initialize`/`Shutdown`/`IsAvailable`/`GetBackendName`,
`Put`/`Get`/`Delete`/`List(prefix)`, and namespaced keys
(`<vendor>.<app>.<purpose>`, e.g. `ai.anthropic.api_key`). UltraAI resolves
`ProviderConfig::apiKeyVaultRef` through `UltraVault::Get` when built with
`ULTRAAI_USE_ULTRAVAULT` (on by default in-tree).

`DeviceKeyVault` (`<UltraVault/UltraVaultDeviceKeyVault.h>`, same target) is
the per-application vault on top of that: one encrypted vault file in the
application's directory, unlocked without a prompt by an owner-only
`device.key` beside it (`TryAutoUnlock`, with `GetLastUnlockStatus` /
`DescribeUnlockStatus` saying why it stayed closed) or by a master password
(`Unlock` -> `UnlockStatus`, `PersistDeviceKey`), a Primary Password
(`ChangePassphrase`, `NeedsPassphrase`, `ForgetDeviceKey`, and
`UseWithPassphrase` - one turn of the process lock with a typed one), per-account
`Store`/`Retrieve`/`Has`/`Remove`, an OAuth2 token set beside the password
slot (`StoreOAuthTokens`…, `MethodFor` -> `SignInMethod`), and migration of
the 0.1 XOR-sidecar format on the first unlock. A `DeviceKeyVaultProfile`
(vault file name + key prefix) tells one application's vault from another's;
UltraMail (`mail.ultramail.`) and UltraSocial (`social.ultrasocial.`) are
one-line profiles of it in `Apps/*/engine/*CredentialVault.h` — no
application carries a vault implementation of its own.

**Implementation status (this branch):** v0.1 — memory backend (CI /
ephemeral) and encrypted-file backend (Argon2id-derived key, stored cost
parameters, XChaCha20-Poly1305 with the header as associated data; wrong
passphrase and file tampering are deliberately indistinguishable). Unit
tests in `Tests/UltraVaultTests.cpp` (the device-key vault included); the
UltraAI resolution path is covered by `Tests/UltraAIVaultIntegrationTests.cpp`. Platform-native
backends (libsecret / Keychain / Credential Manager) and
`Import`/`PromptUserForSecret` are planned.
persisted drive mappings), application launch/supervision, and the
component installer (winetricks wrapper) are implemented; the VM tier and
compatibility routing are planned for Stages 2-3. See
`Docs/Modules/UltraWin/README.md`.

---

### **9. VirtualFS**

Virtual file system — the single place where archive traversal, format
detection, decompression, entry caching, password handling and RAM disc
provisioning are implemented, so no application, plugin or sibling module
opens a ZIP by hand. Files inside an archive are reached as if they were
regular folders, including archives nested inside archives. Sources under
`VirtualFS/{include,core,providers,OS/<Platform>}`, target `VirtualFS`,
header `<VirtualFS/VirtualFS.h>`, `namespace VirtualFS`; see
`Docs/Modules/VirtualFS/README.md` and the full function list in
`VirtualFS/VirtualFS_Master_Registry_V1.md`.

Scope is **archives and scratch storage**. Loading and converting a file
once it has been reached stays in FileLoader; the UltraCanvas-facing
compression shims live in `UltraCanvasVirtualFSBridge`.

VirtualFS elements must comply with the same rules as UltraNet, UltraCrypt
and UltraDatabase:
- Clear structure; call names understandable by their names
- New formats arrive as an `IVirtualFSProvider`, never as a special case
  inside the manager
- Every call returns `VirtualFSResult` (`operator bool` for quick checks,
  `VirtualFSResultToString()` for messages)
- Paths use forward slashes and are normalized automatically; archive
  boundaries are detected by extension against 40+ known formats
- **Never** write `ZipFile`, `TarArchive` or `Uncompress()` at module level
  — go through `VirtualFS_*` or `UCVFSBridge::*`
- A RAM disc always reports its backing; the Windows disk fallback is never
  presented as memory (see `VirtualFSRamDisk::IsTrueRam()`)

Like UltraNet and UltraCrypt, it encapsulates an open-source library
(libarchive) so the backing implementation can be replaced without
affecting callers; the backing library is never visible in a public header.

**Available Functions (Core, Tier 1):**
- Lifecycle: `VirtualFS_Initialize`, `VirtualFS_Shutdown`,
  `VirtualFS_IsInitialized`, `VirtualFS_GetVersion`
- Reading: `VirtualFS_ReadFile`, `VirtualFS_ReadFileString`,
  `VirtualFS_ReadFilePartial`, `VirtualFS_OpenStream`,
  `VirtualFS_ExtractToMemory`
- Listing: `VirtualFS_ListDirectory`, `VirtualFS_ListDirectoryFiltered`,
  `VirtualFS_ListDirectoryRecursive`, `VirtualFS_EnumerateDirectory`
- Queries: `VirtualFS_Exists`, `VirtualFS_IsFile`, `VirtualFS_IsDirectory`,
  `VirtualFS_IsArchive`, `VirtualFS_IsInsideArchive`, `VirtualFS_GetInfo`,
  `VirtualFS_GetSize`, `VirtualFS_GetType`, `VirtualFS_GetMimeType`,
  `VirtualFS_DetectFormat`, `VirtualFS_GetArchiveInfo`
- Extraction: `VirtualFS_ExtractFile`, `VirtualFS_ExtractAll`,
  `VirtualFS_ExtractFiltered`
- Writing: `VirtualFS_CreateArchive`, `VirtualFS_AddToArchive`,
  `VirtualFS_DeleteFromArchive`
- Validation: `VirtualFS_ValidateArchive`, `VirtualFS_TestArchive`
- Paths: `VirtualFS_NormalizePath`, `VirtualFS_ResolvePath`,
  `VirtualFS_JoinPath`, `VirtualFS_GetParentPath`,
  `VirtualFS_GetFileName`, `VirtualFS_GetExtension`
- Providers: `VirtualFS_RegisterProvider`, `VirtualFS_UnregisterProvider`,
  `VirtualFS_GetProviderForPath`, `VirtualFS_GetRegisteredProviders`,
  `VirtualFS_GetSupportedExtensions`
- Configuration: `VirtualFS_SetPasswordCallback`,
  `VirtualFS_SetErrorCallback`, `VirtualFS_GetErrorMessage`,
  `VirtualFS_SetTempDirectory`, `VirtualFS_GetTempDirectory`,
  `VirtualFS_SetDefaultEncoding`
- Cache: `VirtualFS_SetCacheEnabled`, `VirtualFS_SetMaxCacheSize`,
  `VirtualFS_GetCacheSize`, `VirtualFS_ClearCache`,
  `VirtualFS_ClearCacheForPath`

**Raw buffer compression** (`VirtualFSCompression.h`) — the compression
codecs without an archive container, for callers such as the UltraWeb
bundler and FileLoader: `VirtualFS_CompressBuffer`,
`VirtualFS_DecompressBuffer`, `VirtualFS_DetectCompressionMethod`,
`VirtualFS_IsCompressionMethodAvailable`. Methods: `Store`, `Deflate`,
`Zstd`, `LZ4` (frame format), `Brotli`, each subject to its
`VIRTUALFS_USE_*` build option. A decompressed buffer, and an archive
entry read into memory, grows with the bytes that arrive - not to the size
its header announces - and stops at `VirtualFS_GetMaxDecompressedSize()`
(`VirtualFS_SetMaxDecompressedSize`; 2 GiB by default) with `TooLarge`.

**RAM discs** (`VirtualFSRamDisk.h`) — OS-visible scratch volumes, backed by
each platform's own facility (`/dev/shm` tmpfs on Linux, `hdiutil
attach ram://` on macOS, the ImDisk driver on Windows when installed, an
overwritten `%TEMP%` directory otherwise): `VirtualFS_CreateRamDisk`,
`VirtualFS_DestroyRamDisk`, `VirtualFS_ListRamDisks`,
`VirtualFS_UseRamDiskForTemp`, `VirtualFS_IsTrueRamDiskAvailable`,
`VirtualFS_GetPreferredRamDiskBacking`, `VirtualFS_GetMaxRamDiskNameLength`
(names are at most 23 characters on Windows, where they live in the NTFS
volume label; 64 elsewhere). Discs are private to the calling user and do
not survive a reboot.

**Provider interface** (`IVirtualFSProvider`) — one implementation per
format family. `LibArchive` covers 40+ formats (ZIP, 7z, TAR family, RAR
read-only, ISO/UDF, CAB, CPIO, DEB, RPM, and the ZIP-derived app bundles);
CHM (libmspack) and WIM (wimlib) providers are planned. Optional
`OpenFromMemory()` lets a provider open an archive from a buffer, which is
how nested archives are traversed without writing a temp file; providers
that implement it advertise `VirtualFSCapability::MemoryOpen`.

**Implementation status (this branch):** VirtualFSManager, VirtualFSPath,
the LibArchive provider and the UltraCanvas bridge are complete;
memory-backed nested archives and the Linux and macOS RAM disc back ends
are complete. On Windows a true RAM disc requires an ImDisk installation —
the driver is detected, never bundled — and without it the disc degrades to
storage-backed and reports itself as such. Regression tests:
`Tests/VirtualFSPathTest.cpp`, `Tests/VirtualFSDeleteTest.cpp`,
`Tests/VirtualFSNestedMemoryTest.cpp`, `Tests/VirtualFSRamDiskTest.cpp`.

---

### **10. UltraCloud**

Cloud storage — the single home for cloud accounts, the default account, and
"upload this and give me a share link", so no application talks to a cloud
provider on its own. Providers are stateless plug-ins behind `ICloudProvider`
(Verify / List / MakeDirectory / Upload / Download / CreateShareLink /
SignIn / RefreshCredentials / AccountInfo, plus the optional Delete / Rename a
provider carried as a drive implements); v0.2 ships Nextcloud / ownCloud
(WebDAV + OCS share API, password and expiry on links), generic WebDAV (links
through a public web-folder URL), Dropbox, OneDrive and Google Drive (OAuth2 +
PKCE through the system browser via UltraNet, tokens refreshed automatically;
the OAuth client id is configuration in UltraNet's shared app registry —
`SetOAuthApp`, `ULTRACLOUD_<PROVIDER>_CLIENT_ID`, or the client UltraMail
registered, since `googledrive` falls back to `google` and `onedrive` to
`microsoft`), Cloudflare R2 (`R2Provider`: one bucket, Standard storage
class, over the S3 API with AWS Signature Version 4; links through the
bucket's public address or signed for up to 7 days), FTP / FTPS / SFTP over
UltraNet's FTP
surface (delete and rename too, so a file manager can carry an FTP server
as a drive; no share links; SFTP signs in with a password or a private
key), WebDAV and Nextcloud delete and rename as well (DELETE, MOVE), and an
in-memory demo provider. Providers
can also ship as plug-in libraries (`UltraCloud_PluginInit`,
`LoadProviderPlugins`).
Accounts persist on UltraDatabase (`AccountStore`), secrets go to the
application's UltraVault (`VaultSecretStore`; `MemorySecretStore` for tests,
and `MigrateLegacyFileSecrets` carries the obfuscated files of earlier builds
across once), HTTP goes through UltraNet. `CloudService` is the app-facing facade;
`UltraCloudUI` holds the shared add-account and link-picker dialogs.
Sources under `UltraCloud/{include,core,providers,ui}`, targets `UltraCloud`
and `UltraCloudUI`, header `<UltraCloud/UltraCloud.h>`, `namespace UltraCloud`;
see `Docs/Modules/UltraCloud/README.md`.

---

### **11. UltraAndroid**

The UltraAndroid module runs Android applications on Linux / ULTRA OS as
single native windows — never an Android home screen — with the user's own
folders visible to the applications at one fixed mount point.

**Not to be confused with `UltraCanvas/OS/Android/`**, which is the opposite
direction: that backend runs *our* apps *on* Android. UltraAndroid runs *other
people's* Android apps *on Linux*. No shared code; they meet only in that the
runtimes UltraAndroid provisions are also the test beds that backend needs.

UltraAndroid elements must comply with the following rules:
- Clear structure; function and call names must be easily understandable
- Blocking operations return `UltraAndroidResult`; runtime, application and
  share instances are opaque `UltraAndroidHandle`s
- No Android home screen, launcher or notification shade is ever displayed;
  every Android app window is a native ULTRA OS window
- Engines are never linked: the container manager, LXC, `adb` and QEMU run as
  spawned child processes, keeping GPL licensing outside the framework
  binaries
- Google Play / GMS is never bundled, and ARM translation layers
  (libndk/libhoudini) are never redistributed — both are detected and
  reported, never shipped
- The user's folders are shared, not copied, and appear at the same guest
  path in both tiers

UltraAndroid uses open-source runtimes (a Waydroid-class LXC container on the
host kernel for the default tier; Cuttlefish or the AOSP emulator under KVM
for the fallback tier) and encapsulates them so backings can be swapped — see
`Docs/Research/UltraAndroidDesignProposal.md`, and
`Docs/UltraCanvas/AndroidOnLinuxInvestigation.md` for the survey that selected
them.

**Proposed Functions (Stage 1 — host-side, no runtime required):**
- `UltraAndroid_Initialize`, `UltraAndroid_Shutdown`,
  `UltraAndroid_IsInitialized`, `UltraAndroid_GetConfig`,
  `UltraAndroid_SetConfig`, `UltraAndroid_GetCapabilities`,
  `UltraAndroid_GetVersion`
- `UltraAndroid_InspectApk` (package, label, icon, minSdk/targetSdk and native
  ABIs, read straight out of the APK — zip via VirtualFS plus an AXML
  decoder), `UltraAndroid_QueryCompatibility` (runs natively / needs
  translation / needs the other tier / cannot run)

**Proposed Functions (Stage 2 — container tier):**
- `UltraAndroid_ListImages`, `UltraAndroid_InstallImage`,
  `UltraAndroid_RemoveImage`, `UltraAndroid_GetImageInfo`
- `UltraAndroid_StartRuntime`, `UltraAndroid_StopRuntime`,
  `UltraAndroid_GetRuntimeState`, `UltraAndroid_GetRuntimeInfo`
- `UltraAndroid_ShareFolder`, `UltraAndroid_UnshareFolder`,
  `UltraAndroid_ListShares`
- `UltraAndroid_InstallApk`, `UltraAndroid_UninstallApp`,
  `UltraAndroid_ListApps`, `UltraAndroid_GetAppInfo`, `UltraAndroid_RunApp`,
  `UltraAndroid_CloseApp`, `UltraAndroid_KillApp`, `UltraAndroid_GetAppState`,
  `UltraAndroid_WaitApp`, `UltraAndroid_ReleaseApp`

**Planned (Stage 3):** the VM tier behind the same API for hosts whose kernel
has no binder, ULTRA OS launcher entries, audio routing per app window, and
host↔guest clipboard.

UltraAndroid is intended to be the recommended way for UltraFiler and any
UltraCanvas-based application to describe and launch `.apk` files.
Linux / ULTRA OS only.

**Implementation status:** none — named and specified only. The design
proposal is written; no code, no `Docs/Modules/UltraAndroid/README.md` and no
demo entry exist yet, and those land with Stage 1 rather than before it.

---

### **12. UltraMessage**

The UltraMessage module is the message channel of the ULTRA OS stack: one
API through which applications send structured messages to each other,
receive what other applications and the platform publish, and expose
commands that other programs, scripts and AI agents may invoke — on Linux /
ULTRA OS, Windows and macOS from one codebase, WebAssembly and Android later.
The model is the RISC OS Wimp (`Wimp_SendMessage`: broadcast or targeted,
recorded delivery that bounces when unacknowledged, reply by return); the
first consumer is the ULTRA OS desktop message centre, which shows every
messenger's and mail client's messages in one structured feed.

UltraMessage elements must comply with the following rules:
- Clear structure; function and call names must be easily understandable
- Blocking operations return `UltraMsgResult`; endpoints, subscriptions and
  registered commands are opaque `UltraMsgHandle`s
- One broker per user session and one wire protocol (length-prefixed JSON
  frames over a local socket / named pipe) on every platform; platform buses
  (D-Bus, `WM_COPYDATA`, Apple Events, notification listeners) are reached
  only through adapters at the edges, never as the core transport
- Well-known topics (`messaging.message`, `mail.message`,
  `system.notification`, `app.command.*`, …) carry versioned schemas;
  payloads are `JSONValue` (UltraCanvasJSON), never a third-party type
- Callbacks are delivered on the UI thread through
  `UltraCanvasApplication::PostToUIThread` unless a subscription opts out
- Invoking another application's command requires the user's consent once
  per caller / target; subscribing to the feed does not
- No credentials travel on the bus; adapters resolve tokens through
  UltraVault. The journal is owner-only and retention-limited
- Networking stays in UltraNet: UltraMessage only redistributes locally what
  UltraNet-based engines (UltraMail, UltraSocial connectors, MQTT) fetched

Design: `Docs/Research/UltraMessageDesignProposal.md` (platform survey,
data model, API, broker, adapters, security, delivery plan; §12 draws the
boundary to UltraScript, §13 below).

**Proposed Functions (Phase 1 — channel and journal):**
- `UltraMsg_Initialize`, `UltraMsg_Shutdown`, `UltraMsg_IsAvailable`,
  `UltraMsg_GetBrokerInfo`
- `UltraMsg_Connect`, `UltraMsg_Disconnect`, `UltraMsg_ListEndpoints`,
  `UltraMsg_ResolveApp`
- `UltraMsg_Post`, `UltraMsg_PostRecorded`, `UltraMsg_Request`,
  `UltraMsg_RequestAsync`, `UltraMsg_Reply`, `UltraMsg_ReplyError`,
  `UltraMsg_Acknowledge`, `UltraMsg_Attach`, `UltraMsg_AttachFile`
- `UltraMsg_Subscribe`, `UltraMsg_Unsubscribe`, `UltraMsg_ProcessPending`
- `UltraMsg_Query`, `UltraMsg_Count`, `UltraMsg_MarkRead`,
  `UltraMsg_MarkUnread`, `UltraMsg_Dismiss`, `UltraMsg_Delete`,
  `UltraMsg_ListConversations`, `UltraMsg_SetRetention`, `UltraMsg_Export`
- `UltraMsg_RegisterSchema`, `UltraMsg_GetSchema`, `UltraMsg_Validate`
- `ultramsg` command-line tool (`post`, `invoke`, `query`, `tail`)

**Proposed Functions (Phase 2 — feed adapters):**
- `UltraMsg_ListAdapters`, `UltraMsg_EnableAdapter`,
  `UltraMsg_GetAdapterState`
- Adapters: `freedesktop-notifications` (the shell owns
  `org.freedesktop.Notifications` on ULTRA OS; monitor mode elsewhere),
  `windows-notification-listener`, `apple-mail` (Apple Events),
  `ultramail` (the app publishes), `telegram`
- `UltraCanvasMessageCenter` composite element (`Plugins/`)

**Proposed Functions (Phase 3 — commands, the AppleScript-class surface):**
- `UltraMsg_RegisterCommand`, `UltraMsg_UnregisterCommand`,
  `UltraMsg_ListCommands`, `UltraMsg_Invoke`, `UltraMsg_InvokeAsync`,
  `UltraMsg_InvokeNative`
- Adapters: `dbus-export` / `dbus-invoke`, `apple-events-invoke` /
  `apple-events-export` (generated `sdef`), `copydata`
- App manifests (`X-UltraMessage-AppId`, `ultramessage.json`) and the
  consent store

**Planned (Phase 4):** Android `NotificationListenerService`, WebAssembly
`BroadcastChannel` transport, `apple-messages`, `matrix`, `imap-idle`,
`com-automation`, at-rest journal encryption via UltraCrypt.

UltraMessage holds no language feature: the command surface is register,
list, invoke and consent, plus the `app.command.echo` topic. UltraScript
(§13) is a client of it and links it; UltraMessage never links UltraScript.

UltraMessage is intended to be the recommended way for UltraFiler,
UltraViewer, UltraMail, UltraSocial and the ULTRA OS desktop to talk to one
another and for the desktop to collect messages from every source.

**Implementation status:** Phase 1 implemented, Phase 2 started — library
target `UltraMessage` (`UltraCanvas/{include,core}/UltraMessage/`, header
`<UltraMessage/UltraMessage.h>`, C++ layer `<UltraMessage/UltraMessageEndpoint.h>`,
UI bridge `<UltraMessage/UltraMessageUltraCanvas.h>`): the broker with
in-process hosting and lock-file election, the Unix-socket / named-pipe
transport, `Connect` / `Post` / `PostRecorded` / `Request` / `Reply` /
`Subscribe`, UI-thread delivery through an installable dispatcher, the journal
on UltraDatabase with the `Query` / `MarkRead` / `Dismiss` / `Delete` /
`ListConversations` / `SetRetention` / `Export` calls, the schema registry with
the well-known topics, and the `ultramsg` command line. Of Phase 2: the
adapter framework (`UltraMsg_ListAdapters` / `EnableAdapter` /
`GetAdapterState`, switches persisted in the journal, `ultramsg adapters`),
the Linux `freedesktop-notifications` adapter
(`UltraCanvas/OS/Linux/UltraMessage/`, GDBus: serves
`org.freedesktop.Notifications` or reads it in monitor mode), the
`windows-notification-listener` adapter (`UltraCanvas/OS/MSWindows/UltraMessage/`,
C++/WinRT `UserNotificationListener`: polls the Action Center, read-only),
the shared chat / mail mirrors with category guessing from the application's
identity, the presenters that put an application's `system.notification` on
screen through the platform's own notification service and report its click
back (`freedesktop-presenter`: `Notify` to the desktop's server;
`windows-presenter`: toasts under the posting application's own AppUserModelID, balloons before Windows 10 1903;
`macos-presenter`: Notification Center from an application bundle, osascript
outside one), the toast
host that draws the notifications nothing else draws - where UltraMessage
itself serves `org.freedesktop.Notifications`, as on ULTRA OS - in
`WindowType::Notification` windows (`UltraCanvasNotificationToast` /
`UltraCanvasNotificationToastHost`, `include/Plugins/UltraMessage/`, hosted by
the ULTRA OS desktop; every notification says what shows it in `displayed`), UltraMail
publishing new mail as `mail.message` and notifying of it on screen
(`Apps/UltraMail/engine/UltraMailFeedPublisher`, `UltraMailNewMail`), and the desktop message
centre as one element (`UltraCanvasMessageCenter`, target `UltraMessageCenter`,
`UltraCanvas/include/Plugins/UltraMessage/`: sections, sources, filters,
search, detail and actions on the feed; `Docs/UltraCanvas/UltraCanvasMessageCenter.md`,
a DemoApp page), and the permissions of one application to control another
(`UltraMsg_CheckPermission` / `GrantPermission` / `ListPermissions` /
`RevokePermission`, kept in the journal). Tests in `Tests/UltraMessage` (56 cases, in-tree and
standalone, the adapter and presenter ones on a private D-Bus session; 11 for
the message centre and the toasts in-tree). Not yet: the `AddFdWatch` event-loop path (a reader
thread serves every endpoint), an FTS5 index (text search is a LIKE),
automatic reconnection after the hosting broker exits, and the macOS and
Telegram adapters. See
`Docs/Modules/UltraMessage/README.md`.

---

### **13. UltraScript**

The UltraScript module is the scripting language of the ULTRA OS stack: the
cross-platform answer to AppleScript for automating UltraCanvas applications
and repeating tasks across them. Three syntax styles (Modern, Natural,
Classic), an automatic recorder that turns user actions into script code, an
SDEF-compatible scripting dictionary generated from element metadata, a
parser and executor, and a Script Editor application with a dictionary
browser. Specification: `Docs/Research/UltraScriptSpecification.md`.

UltraScript elements must comply with the following rules:
- Clear structure; identifiers PascalCase, script property names lowercase
  nouns, script command names verbs, script classes PascalCase types
- Every UltraCanvas element is scriptable with no more than a script name
  and a script class (`IUltraScriptable`); properties and commands are
  registered once and appear in the dictionary automatically
- Recording happens in exactly one place, before element handling, and only
  for user-initiated actions; hover, focus and repaint events are never
  recorded
- Scripts never execute arbitrary native code; execution is validated
  against the dictionary and type-checked
- Crossing a process boundary — `tell application "X"` aimed at another
  application, cross-application recording, message triggers, schedules —
  goes through **UltraMessage** (§12) and nothing else; UltraScript links
  UltraMessage, never the reverse, and answers its `script.*` verbs on an
  ordinary endpoint (specification §17)
- Acting on another application requires the user's consent, held in
  UltraMessage's consent store; acting inside the script's own process does
  not
- No messenger- or mail-specific verbs in the language: those are
  notification actions owned by UltraMessage's adapters

**Proposed Surface (Phase 1 — in-process):**
- `IUltraScriptable` — `GetScriptName`, `GetScriptClass`,
  `GetScriptPropertyNames` / `GetScriptPropertyValue` /
  `SetScriptPropertyValue`, `GetScriptCommandNames` /
  `ExecuteScriptCommand`; `RegisterScriptProperty`, `RegisterScriptCommand`
- `UltraScriptRecorder` — `StartRecording`, `StopRecording`,
  `PauseRecording`, `ResumeRecording`, `IsRecording`, `ClearRecording`,
  `RecordEventIfEnabled`, `GenerateScript`, `GetActions`, `OptimizeActions`,
  `SetLiveCallback`, `SaveRecording` / `LoadRecording`
- `UltraScriptParser` — `Parse`, `ParseFile`, `Validate`, `CheckSyntax`,
  `DetectSyntaxStyle`, `ConvertSyntax`
- `UltraScriptExecutor` — `Execute`, `ExecuteScript`, `ExecuteFile`,
  step / breakpoint / variable inspection, `SetExecutionContext`
- `UltraScriptDictionary` — `GenerateScriptingDictionary` (SDEF XML)
- `UltraScriptStandardLibrary` — built-in functions, `RegisterCommand`
- The Script Editor application (`Apps/ScriptEditor/`)

**Phase 3 — cross-application, on UltraMessage:**
- Done: `application("X")` / `tell application "X"` with launch and the user's
  permission, over the `script.*` verbs; every application's windows, elements
  and menus as objects
- Cross-application recording via `app.command.echo`
- `on message <topic>` handlers and scheduled scripts

**Implementation status:** scripting inside one application, and of others from it. In the shared core (`UltraCanvas/{include,core}/UltraScript/`):
`UltraScriptValue`, `UltraScriptParser` (all three syntaxes, and which one a
script is in), `UltraScriptWriter` (a script written in another syntax),
`UltraScriptClassOf<T>` /
`UltraScriptEnvironment` (the objects and names an application offers, their
reference and dictionary XML), `UltraScriptExecutor` with limits on time,
depth, text and output, the standard library, and `UltraScriptRecorder` (what
a person does as a script: the application says what each action came to, not
the event dispatcher), `UltraScriptApplications` (`application()`, and what an
application gives scripts of others), `UltraScriptInterface` (the windows,
elements and menus of any application) and `UltraScriptExchange` (objects over
JSON). The transport, `UltraCanvasScriptBridge`, comes with
`ultracanvas_single_instance()` into every application with one copy per user.
**ArtCreator** is the first
application with it (*Script* menu, `Docs/ArtCreator/Scripting.md`). The
class and method names differ from the proposed surface above where
`Docs/Modules/UltraScript/README.md` says so. The Script Editor an application opens is
`UltraCanvasScriptWindow`. Not yet: a Script Editor that is an application of
its own, recording across applications, message
handlers and schedules. Tests:
`Tests/UltraScriptTest.cpp`, `Tests/UltraScriptSyntaxTest.cpp`,
`Tests/UltraScriptExchangeTest.cpp`, `Tests/UltraScriptApplicationsTest.cpp`,
`Tests/ArtCreatorScriptTest.cpp`.

### **14. VideoFX**

Video editing and conversion — probing media, pulling frames, and a timeline
of segments that is trimmed, sped up, filtered, fitted to one size and rate,
joined and encoded to a file. Sources under `VideoFX/{include,core,tools}`,
target `VideoFX`, header `<VideoFX/VideoFX.h>`, `namespace VideoFX`; see
`Docs/Modules/VideoFX/README.md`.

**Not the player.** Playback, recording and thumbnails for the UI stay in the
core (`UltraCanvasVideoPlayer`, `UltraCanvasVideoRecorder`,
`UltraCanvasVideoThumbnail`, on the platform media frameworks), and so does
reading a clip's technical facts for display: `ReadVideoFileInfo` /
`VideoFileInfo` (`UltraCanvasVideoFileInfo.h`) parse MP4 / MOV, Matroska /
WebM and AVI headers without FFmpeg. VideoFX is
headless and has no UltraCanvas UI dependency; applications call it from a
worker thread or through `VideoFXExportJob`. It is a shared library of its
own (`libVideoFX.so` / `.dylib` / `.dll`, `VIDEOFX_BUILD_SHARED`, default ON
except on Android), not absorbed into the UltraCanvas core, so FFmpeg is
loaded only by applications that do video.

Like UltraNet and VirtualFS it encapsulates an open-source engine (FFmpeg:
libavformat, libavcodec, libavfilter, libswscale) behind its own types; no
FFmpeg header or type appears in a public header. FFmpeg is optional at build
time: without it the same API links from a stub whose calls return
`VideoFXResult::NotAvailable`. Supported FFmpeg range: 4.4 to 9.x.

**Implementation status:** Stages 1 and 2 — probe, frames, the segment
timeline with 26 effect types, speed, joins, 30 transitions between segments
(picture via xfade, sound cross-faded), text, image and video overlays
(picture-in-picture) on the output frame, still images with sub-pixel pan and zoom (keeping faces in shot -
given, or found by the built-in detector) and one-call slideshows,
background music (fades, looping, ducking under the segments' own sound,
song lists crossfading into each other), beat detection and slideshows
changing on the beat, project files (`.vfxproj`, JSON, media paths relative
to the project, missing media reported), waveforms (loudness envelopes
for timelines and players), a preview (any frame of a timeline rendered
as the export would make it, for an editor's viewer), proxy media (small
stand-ins for large clips, made once into a cache folder and switched in
for previews and drafts), hardware encoders by choice (software, any that
works, or NVENC / Quick Sync / VA-API / AMF / VideoToolbox / Media
Foundation, each tried on the machine before it is used), free audio clips
(voice-overs and sound effects at given times, the music ducking under
voice-overs),
GIF / audio-only outputs, lossless cut, background job, `videofx`
command-line tool. Planned: keyframed parameters.

- Types: `VideoFXResult`, `VideoFXMediaInfo`, `VideoFXStreamInfo`,
  `VideoFXStreamKind`, `VideoFXFrame`, `VideoFXEffect`, `VideoFXEffectType`,
  `VideoFXSegment`, `VideoFXSourceKind`, `VideoFXExportSettings`,
  `VideoFXContainer`, `VideoFXVideoCodec`, `VideoFXAudioCodec`,
  `VideoFXFitMode`, `VideoFXProgressCallback`, `VideoFXExportJob`,
  `VideoFXTransition`, `VideoFXTransitionType`, `VideoFXOverlay` (an image
  or video overlay's own colour and detail `effects`),
  `VideoFXOverlayKind`, `VideoFXAnchor`, `VideoFXImageMotion`,
  `VideoFXMotionStyle`, `VideoFXImageFit`, `VideoFXSlideshowOptions`,
  `VideoFXMusic` (`VideoFXExportSettings::music`), `VideoFXDuckingPreset`,
  `VideoFXAudioClip` (`VideoFXExportSettings::audioClips`; `Sound`, `VoiceOver`),
  `VideoFXBeatInfo`, `VideoFXWaveform`, `VideoFXPreview`, `VideoFXRect` (`VideoFXSegment::keepInView`,
  `VideoFXSlideshowOptions::keepInView` / `findKeepInView`),
  `VideoFXProject`, `VideoFXProjectKind`, `VideoFXProxySettings`,
  `VideoFXAcceleration` (`VideoFXExportSettings::acceleration`), `VideoFXEncoderInfo`
  (`VideoFXExportSettings::keyframeInterval`), `VideoFXFileFormat`, `VideoFXFileKind`,
  `VideoFXPictureReader`, `VideoFXRecorderSettings`, `VideoFXPixelLayout`
- Module: `VideoFX_GetVersion`, `VideoFX_GetBackendVersion`,
  `VideoFX_IsAvailable`, `VideoFX_GetLastError`, `VideoFX_ResultToString`,
  `VideoFX_IsVideoEncoderAvailable`, `VideoFX_IsAudioEncoderAvailable`,
  `VideoFX_IsTextOverlayAvailable`, `VideoFX_SetDefaultFontPath`,
  `VideoFX_GetDefaultFontPath`, `VideoFX_SetVerboseLogging`,
  `VideoFX_GetFileFormats` (the films, sound and pictures the linked FFmpeg
  reads, and the ones an export writes), `VideoFX_SetPictureReader` (picture
  types the host application reads for the engine), `VideoFX_SetTextRenderer` /
  `VideoFX_HasTextRenderer` / `VideoFX_DrawTextOverlays` (text overlays with a
  font by name, styled words, alignment and spacing drawn by the host -
  `VideoFX_UseUltraCanvasText` in `VideoFX/ultracanvas/VideoFXUltraCanvasText.h`
  installs UltraCanvas's, as UltraVideo and the `videofx` tool do),
  `VideoFX_RegisterWithFileLoader` / `VideoFX_ConvertVideoFile` in
  `VideoFX/ultracanvas/VideoFXUltraCanvasFormats.h` (library
  `VideoFXUltraCanvasFormats`): VideoFX as FileLoader's video converter -
  every container it writes registered with `convertVideo`, so
  `UltraCanvasFileLoader::ConvertVideoFile` and the media viewer's Save as
  write it
- Inspection: `VideoFX_Probe`, `VideoFX_ExtractFrame`,
  `VideoFX_ExtractThumbnails`, `VideoFX_SaveFrameImage`,
  `VideoFX_ExtractWaveform` (the loudness envelope a timeline draws, in
  the shape `UltraCanvasWaveformElement` takes)
- Preview: `VideoFXPreview` (`Open`, `Close`, `IsOpen`, `GetDuration`,
  `GetWidth`, `GetHeight`, `GetFrameRate`, `SegmentAt`, `RenderFrame`: the
  output frame at a timeline time, with the segment's effects, overlays
  and, inside an overlap, the transition), `VideoFX_RenderFrame` (one frame
  in one call), `VideoFX_PlanSlideshow` (a slideshow's segments and
  settings before it is rendered)
- Recording: `VideoFXFrameRecorder` (`Open`, `PushFrame` - pixels with
  their stride and layout, RGBA or BGRA, and the frame's time - `Close`,
  `IsOpen`, `GetFrameCount`, `GetDuration`, `GetWidth` / `GetHeight`,
  `GetEncoderName`): a live source's frames, pushed one by one as they
  happen, encoded into a file as they come - what UltraSnip records the
  screen with. No timeline, no sound, the fastest preset, fragmented MP4.
- Editing and export: `VideoFX_Export` (the general call), `VideoFX_Transcode`,
  `VideoFX_Trim`, `VideoFX_ApplyEffects`, `VideoFX_Concatenate`,
  `VideoFX_ExtractAudio`, `VideoFX_TrimLossless`, `VideoFX_CreateSlideshow`,
  `VideoFX_DetectBeats`, `VideoFX_DetectFaces`, `VideoFX_GenerateTestClip`
- Project files: `VideoFX_SaveProject`, `VideoFX_LoadProject`,
  `VideoFX_ProjectToJson`, `VideoFX_ProjectFromJson`,
  `VideoFX_RenderProject`, `kVideoFXProjectFormatVersion`
- Proxy media: `VideoFX_GetDefaultProxyDirectory`, `VideoFX_ProxyPath`,
  `VideoFX_HasProxy`, `VideoFX_CreateProxy`, `VideoFX_CreateProxies`,
  `VideoFX_UseProxies`, `VideoFX_ClearProxies`
- Encoders: `VideoFX_IsVideoEncoderAvailable(codec, acceleration)`,
  `VideoFX_ListVideoEncoders`, `VideoFX_ChooseVideoEncoder`,
  `VideoFX_AccelerationName`
- Effects (`VideoFXEffect::`): `Brightness`, `Contrast`, `Saturation`,
  `Gamma`, `Exposure`, `Hue`, `Temperature`, `Grayscale`, `Sepia`, `Invert`,
  `LUT`, `Blur`, `Sharpen`, `Denoise`, `Vignette`, `Rotate90`, `Rotate180`,
  `Rotate270`, `Rotate`, `FlipHorizontal`, `FlipVertical`, `Crop`, `FadeIn`,
  `FadeOut`, `Volume`, `NormalizeAudio`
- Segments (`VideoFXSegment::`): `FromFile`, `FromImage`, `FromImageFrame`,
  `SolidColor`, `TestPattern`; fields `effects`, `overlays`, `transitionIn`,
  `motion`, `imageFit`, `image`
- Image motion (`VideoFXImageMotion::`): `Make`, `Custom`
- Transitions (`VideoFXTransition::`): `Make`, `Crossfade`; 30
  `VideoFXTransitionType`s (blends, wipes, pushes, shapes)
- Overlays (`VideoFXOverlay::`): `Text`, `Image`, `ImageFromFrame`
- Presets (`VideoFXExportSettings::`): `WebMP4`, `WebM`, `AnimatedGif`,
  `MasterProRes`, `AudioOnlyMP3`, `AudioOnlyWAV`
- Internal: `VideoFX::Internal::{FormatNumber, EscapeFilterValue,
  AutoRotateChain, AtempoChain, BuildVideoEffectChain, BuildAudioEffectChain,
  TransitionName, ValidateOverlay, OverlayEnableExpr, OverlayAlphaExpr,
  OverlayPosition, BuildTextOverlayFilter, BuildImageOverlayFilters,
  ResolveDefaultFont, FontconfigCanDrawText, ExecutableDir, GetFrameRotation,
  FindVideoEncoder, VideoEncoderCandidates, AccelerationOfEncoder,
  EncoderWorks, NeedsHardwareFrames, SetUpHardwareFrames,
  ValidateMotion, ResolveMotion, ViewAt, ViewRect, ResolveImageFit,
  ContainViewRect, MakeBlurredBackdrop, RenderView, ValidateMusic,
  MusicEnvelope, MusicDucker, CrossfadeSeconds, PlaylistSeconds,
  CrossfadeGains, ValidateAudioClip, AudioClipGain, AudioClipSeconds, SlideshowSecondsForMusic, OnsetEnvelope, EstimateTempo,
  TrackBeats, AnalyseBeats, BeatAlignedChanges, ValidateKeepInView,
  FocusBounds, FitMotionToFocus, KeepFocusInView, DetectFacesGray,
  DetectFaces, ProjectToJsonText, ProjectFromJsonText, SaveProjectFile,
  LoadProjectFile, ProjectMedia, UserCacheDir, DefaultProxyDirectory,
  ProxyDirectory, ValidateProxySettings, ProxyFileName, ProxyPathFor,
  IsProxyFileName, ProxyableClips, ScaleCrop, CreateProxy, CreateProxies,
  UseProxies, ClearProxies}` (`core/VideoFXProxy.h` - no FFmpeg dependency of
  its own, it makes proxies through the public API;
  `core/VideoFXProject.h` - on the vendored
  nlohmann/json, no FFmpeg dependency; `core/VideoFXFaces.h` - the cascade compiled in as
  `core/VideoFXFaceCascade.inc`, generated by `scripts/generate_face_cascade.py`
  from `UltraCanvas/third_party/opencv_haarcascade/`)
  (`core/VideoFXKenBurns.h`, `core/VideoFXMusic.h` and `core/VideoFXBeats.h`
  have no FFmpeg dependency)
  (`core/VideoFXFilterBuilder.h`, no FFmpeg dependency); the FFmpeg version
  shims in `core/VideoFXBackend.h`

Rules: every blocking call returns `VideoFXResult`, with the reason in
`VideoFX_GetLastError()`; effects are typed values, never filter strings from
the caller; numbers in filter text are dot-decimal whatever the locale; paths
are UTF-8; a failed or cancelled export leaves no partial file behind.

---

### **15. WasmHost**

Runs WebAssembly modules for UltraCanvas applications: compile (binary or
WebAssembly text), link the host functions an application offers,
instantiate with WASI preview 1 and nothing granted, call exports - with a
memory cap per instance and a time limit per call. Sources under
`UltraCanvas/{include,core}/WasmHost/`, target `WasmHost`, header
`<WasmHost/UltraCanvasWasmHost.h>`, `namespace UltraCanvas`. First user:
UltraWeb (`Docs/UltraWeb/UltraWeb.md`, plan in
`Docs/UltraWeb/UltraWebProposal.md`).

**A wrapped engine.** The engine is wasmtime 49.0.2 through its prebuilt C
API (`cmake/UltraCanvasWasmtime.cmake` downloads and hash-checks it, or takes
`ULTRACANVAS_WASMTIME_DIR`), linked privately: no wasmtime header or type
reaches a caller, so the engine can be replaced (WAMR is the measured
fallback). UI-free and thread-agnostic; an instance belongs to the thread
that created it. **In a browser** (Emscripten) the engine is the browser's
own WebAssembly, through `UltraCanvas/OS/WASM/UltraCanvasWASMWasmHost.cpp`:
the same header and rules, minus the per-call time limit (a browser cannot
interrupt a call) and WebAssembly text. It is what runs UltraWeb apps in
Chrome (`Docs/UltraWeb/UltraWebInTheBrowser.md`).

**Implementation status:** Phase 1 started. On by default on Linux and on
Windows (`ULTRACANVAS_ENABLE_WASM_HOST`). The MSYS2 CLANG64 / CLANGARM64
builds (the `gnullvm` ABI), for which wasmtime publishes no library, compile
its C API from the source release with Cargo (the native
`mingw-w64-clang-*-rust`; `ULTRACANVAS_WASMTIME_FROM_SOURCE=ON` forces that
path anywhere). Off, or without a library and a Rust toolchain, the library
builds without an engine and every call says so.

- Types: `UltraCanvasWasmInstance`, `WasmImport`, `WasmHostFunction`,
  `WasmCaller` (guest memory, `Trap`), `WasmValue`, `WasmValueType`,
  `WasmLimits` (`memoryBytes`, `callTimeoutMs`), `WasmStatus`
  (`ok`, `trapped`, `interrupted`, `message`)
- `UltraCanvasWasmInstance::Create`, `HasFunction`, `Call`, `IsUsable`
- `UltraCanvasWasm_IsAvailable`, `UltraCanvasWasm_EngineDescription`,
  `UltraCanvasWasm_WatToWasm`
- Helpers: `WasmI32`, `WasmF64`

Rules: every failure - a trap, a C++ exception thrown by a host function, a
call running past its limit, malformed input - ends in a `WasmStatus`, never
a crash or a hang of the host; after a trap or an interruption an instance
refuses further calls; host functions are registered through the unchecked
host-function API (measured at 7 ns per empty call against 82 ns for the
checked one). Tests: `Tests/WasmHostTest.cpp`, `Tests/UltraWebGuestTest.cpp`;
the browser engine: `Apps/UltraWeb/browser/test/wasmhost-browser-test.cpp`
(under Node).

---

### **16. UltraIM**

The instant-messaging framework: one UI-free API through which an
application signs in to messengers, lists conversations, sends and receives
messages and places calls, whatever the network. Every network is a provider
plug-in — ChatCube Direct (the ULTRA OS native peer-to-peer messenger) first,
then Matrix, Telegram, XMPP and other services with an open API. The first
consumer is the ChatCube application (`Apps/ChatCube/`). Plan:
`Docs/Research/ChatCubeDirectPlan.md`.

UltraIM elements must comply with the following rules:
- Clear structure; function and call names must be easily understandable
- No UltraCanvas UI dependency: no element, window, list model or render
  context in the module or its plug-ins
- Networking only through UltraNet and UltraRTC; no socket, no libcurl call
- Synchronous rejections (not connected, capability missing, bad argument)
  return `UltraIMResult`; network outcomes arrive as `UltraIMEvent`s
- Every event and every result callback is delivered through the dispatcher
  the application installs (`UltraIM_SetEventDispatcher`); without one they
  run on the calling thread
- Providers are loadable modules exporting `UltraIM_PluginInit` and checked
  against `ULTRAIM_PLUGIN_HOST_ABI_VERSION`
- Credentials and private keys at rest go through UltraVault

**Proposed Functions (Phase 1):**
- `UltraIM_Initialize`, `UltraIM_Shutdown`
- `UltraIM_RegisterProvider`, `UltraIM_UnregisterProvider`,
  `UltraIM_RefreshProviders`, `UltraIM_ListProviders`
- `UltraIM_SetEventDispatcher`, `UltraIM_Subscribe`, `UltraIM_Unsubscribe`
- `UltraIM_SignIn`, `UltraIM_SignOut`, `UltraIM_GetConnectionState`
- `UltraIM_FetchConversations`, `UltraIM_FetchMessages`
- `UltraIM_GetDeleteChoices` (what `UltraIM_DeleteMessage` can do to one
  message now - for oneself, for everyone - by its messenger's own rules)
- `UltraIM_SearchMessages` (words, or everything of one kind - pictures,
  videos, files, links - in a provider's history, a page at a time),
  `UltraIM_MessageMatchesSearch`, `UltraIM_ExtractLinks`, `UltraIM_FoldCase`
  (the matcher, the links in a text and the case folding it uses),
  `UltraIM_SearchByFetching` (for providers: a search answered by reading
  history through `FetchMessages`)
- `UltraIM_SendText`, `UltraIM_SendFile`, `UltraIM_SendImage`,
  `UltraIM_SendVideo`, `UltraIM_SendSticker`, `UltraIM_SendVoiceNote`,
  `UltraIM_DeleteMessage`, `UltraIM_EditMessage`, `UltraIM_MarkRead`,
  `UltraIM_SetTyping`
- `UltraIM_CanEditMessage` (whether a message's words can be changed now),
  `UltraIM_AnnounceMessage` (a message shown and not handed over yet: it can
  be changed from then on), `UltraIM_WordsToSend` (for providers: the words
  of a message as they are when its file was uploaded)
- `UltraIM_DownloadAttachment` (a video, a file or a voice note fetched to
  disk when asked for; pictures the provider fetches by itself)
- `UltraIM_SetPreviewMaker`, `UltraIM_MakePreview` (the application's way
  of making the preview picture a provider sends with a file)
- `UltraIM_CanCall`, `UltraIM_StartCall`, `UltraIM_AcceptCall`,
  `UltraIM_EndCall`, `UltraIM_SetCallMuted`, `UltraIM_SetCallCamera`,
  `UltraIM_SetCallVideoSinks`
- `UltraIM_FetchNearbyContacts` (people on the local network)
- `UltraIM_RenameGroup`, `UltraIM_AddGroupMembers`,
  `UltraIM_RemoveGroupMember` (a group after it is made: `ManageGroups`),
  `UltraIM_LeaveConversation` (out of a group, or a 1:1 conversation
  deleted on this device: `LeaveConversation`)
- `UltraIM_ExportEncryptionKeys`, `UltraIM_ImportEncryptionKeys` (the keys
  to encrypted conversations as a passphrase-protected file)
- `UltraIM_FetchAccountProfile`, `UltraIM_UpdateAccountProfile` (the
  account's name, and the e-mail and phone kept for its owner alone to
  recover it), `UltraIM_GetSignInProtection`,
  `UltraIM_StartAuthenticatorSetup`, `UltraIM_SetSignInProtection` (a
  password and/or an authenticator code to sign in on the device)
- `UltraIM_VerifyContact`, `UltraIM_ResendContactCode` (the e-mail confirmed
  by a link the service e-mails, the phone by a code it texts),
  `UltraIM_SetRecoveryEnabled`, `UltraIM_StartRecovery`,
  `UltraIM_FinishRecovery` (the account back on a new computer once the
  owner approves the link e-mailed to them; NeedsInput until then)
- `UltraIM_ShowPlanPass` (a phone number is confirmed only for an account
  with a paid plan, which a pass says), `UltraIM_StopRecovery`,
  `UltraIM_GetPendingRecovery` (the account back by a link texted to its
  confirmed number: handed over after a wait, which its owner can stop)

**Implementation status:** Phase 1 core implemented — target `UltraIM`
(`UltraCanvas/{include,core}/UltraIM/`, umbrella `<UltraIM/UltraIM.h>`): the
provider registry, the module loader (`UltraIM_PluginInit`, ABI 1), the event
bus with the injected dispatcher, the merged conversation fetch and every
forwarding call above. Provider: ChatCube Direct
(`UltraCanvas/Plugins/UltraIM/direct/`, module `ultraim_direct`): key-pair
identity, end-to-end encrypted messages peer to peer over UltraRTC data
channels, the relay (`Server/ChatCubeRelay`) for rendezvous, the offline
queue and groups, delivery and read receipts, local history, and 1:1 voice
and video calls (signed invite / accept / reject / camera / hang-up over the
relay, Opus and VP8 over an UltraRTC peer per call), and the local network
with or without a relay (mDNS announcement and discovery, a TCP connection
both ends authenticate with their identity keys carrying the signalling).
Provider: Matrix (`UltraCanvas/Plugins/UltraIM/matrix/`, module
`ultraim_matrix`): password or token sign-in with .well-known discovery,
`/sync`, direct chats and groups, invitations, replies, edits, redactions,
receipts, typing, presence, paged history, and end-to-end encryption -
Olm and Megolm through vodozemac (Rust, behind a C ABI shim built with
Corrosion), device keys trusted on first use, room keys shared per device,
new rooms created encrypted, Element-compatible key export. Provider:
Telegram (`UltraCanvas/Plugins/UltraIM/telegram/`, module `ultraim_telegram`)
on TDLib's JSON interface, loaded at run time (not linked): sign-in in steps
(`UltraIMAuthStep`, result `NeedsInput`), the main chat list, private chats
and groups, replies, edits, deletion, read marks, typing, presence, history,
people by username or phone number; TDLib connects by itself, so the
provider tells it the proxy the applications share (`addProxy` /
`disableProxy` before its parameters, and again when the setting changes).
Provider: Mastodon
(`UltraCanvas/Plugins/UltraIM/mastodon/`, module `ultraim_mastodon`): the
direct messages of a Mastodon server over its REST API - browser sign-in
(OAuth with PKCE, `UltraIMAuthStep::Browser`), a chat per set of people
over all their threads, polled; replies, edits, deletes, read marks,
pictures, videos and sound. Provider: Mattermost
(`UltraCanvas/Plugins/UltraIM/mattermost/`, module `ultraim_mattermost`):
channels, direct and group messages of a Mattermost server over its REST
API - password with an MFA code, or a personal access token; polled;
thread replies, files, edits, deletes. Provider: Zulip
(`UltraCanvas/Plugins/UltraIM/zulip/`, module `ultraim_zulip`): direct and
group messages and stream topics of a Zulip organization - password or API
key; the event queue; uploads, edits, deletes. Provider: Signal
(`UltraCanvas/Plugins/UltraIM/signal/`, module `ultraim_signal`): through a
signal-cli daemon (the user's, or one it starts - for the proxy the
applications share, as Java's proxy options, and again when the setting
changes) - linked to the phone by
QR code; 1:1 chats and groups, quotes, edits, deletes, receipts, typing,
attachments. Provider: XMPP (`UltraCanvas/Plugins/UltraIM/xmpp/`, module
`ultraim_xmpp`): any XMPP server over TCP (STARTTLS or direct TLS, found by
SRV) or WebSocket (RFC 7395) - SCRAM sign-in
with the keys kept, not the password; roster, rooms, the archive, receipts,
markers, edits, retractions, replies, carbons, HTTP upload. Provider: IRC
(`UltraCanvas/Plugins/UltraIM/irc/`, module `ultraim_irc`): IRC with IRCv3
over TCP and TLS - SASL, channels and private chats, CHATHISTORY, a server
conversation for raw commands. Tests in `Tests/UltraIM`.
See `Docs/Modules/UltraIM/README.md`.

---

### **17. UltraRTC**

Real-time communication: WebRTC peer connections, data channels, and audio
and video calls behind one UltraCanvas-owned API, `UltraRtc_*` free
functions with opaque `UltraRtcHandle`s and `UltraRtcResult` from every
blocking call. Design: `Docs/Research/UltraRTCDesignProposal.md`.

**A wrapped engine.** libdatachannel (with libjuice, usrsctp, libsrtp),
vendored under `UltraCanvas/third_party/libdatachannel/`, linked privately: no
engine type reaches a caller. SDP passes through untouched; DTLS is
mandatory. Built when OpenSSL is found; otherwise every call answers
`Unsupported`.

**Proposed Functions (Phase 1 — peers and data channels):**
- `UltraRtc_Initialize`, `UltraRtc_Shutdown`, `UltraRtc_GetCapabilities`,
  `UltraRtc_SetEventDispatcher`
- `UltraRtc_CreatePeer`, `UltraRtc_ClosePeer`, `UltraRtc_SetPeerEventCallback`
- `UltraRtc_CreateOffer`, `UltraRtc_CreateAnswer`,
  `UltraRtc_SetLocalDescription`, `UltraRtc_SetRemoteDescription`,
  `UltraRtc_AddIceCandidate`, `UltraRtc_GetConnectionState`
- `UltraRtc_CreateDataChannel`, `UltraRtc_DataChannelClose`, `UltraRtc_GetDataChannelState`

Also: `UltraRtc_IsAvailable`, `UltraRtc_GetVersion`, `UltraRtc_GetLocalDescription`,
`UltraRtc_GetRemoteDescription`, `UltraRtc_GetIceGatheringState`,
`UltraRtc_GetSignalingState`, `UltraRtc_DataChannelSendText` /
`UltraRtc_DataChannelSendBinary`, `UltraRtc_GetDataChannelLabel`,
`UltraRtc_GetDataChannelPeer`, `UltraRtc_GetDataChannelBufferedAmount`.

**Phase 2 — audio:** `UltraRtc_AddAudioTrack`, `UltraRtc_SendAudioFrame`,
`UltraRtc_SetAudioFrameCallback`, `UltraRtc_SetTrackEnabled`,
`UltraRtc_IsTrackOpen`, `UltraRtc_StartMicrophone` / `UltraRtc_StopMicrophone`,
`UltraRtc_StartPlayback` / `UltraRtc_StopPlayback`;
`UltraRtc_SetPreferredDevices` / `UltraRtc_GetPreferredDevices` (the
microphone, speaker and camera an application chose: what a Start call
opens when it names none - by id, then by name - moved during a call too,
with what became of each answered); `UltraRtc_GetSilentDevices` (a
microphone or speaker of a call that was unplugged).

**Phase 3 — video:** `UltraRtc_AddVideoTrack`, `UltraRtc_SendVideoFrame`,
`UltraRtc_SetVideoConfig` (another size mid-call: a shared screen),
`UltraRtc_SetVideoFrameCallback`, `UltraRtc_RequestKeyFrame`,
`UltraRtc_StartCamera` / `UltraRtc_StopCamera`; pictures shown with the
`UltraCanvasVideoTile` element.

**Implementation status:** Phases 1 to 3 implemented — target `UltraRTC`
(`UltraCanvas/{include,core}/UltraRTC/`, umbrella `<UltraRTC/UltraRTC.h>`):
peers, ICE configuration, events through an injectable dispatcher, data
channels with text and binary messages; Opus audio tracks (48 kHz mono,
in-band FEC, loss concealment) with the microphone and speaker through
`UltraCanvasAudioRecorder` (live mode) and `UltraCanvasAudioPlayer` (push
sink); VP8 video tracks (libvpx through FFmpeg's libavcodec, our own RFC 7741
payload handlers, key-frame recovery by PLI) with the camera through
`UltraCanvasVideoRecorder`'s live preview. Opus needs libopus (pkg-config
`opus`), VP8 FFmpeg; without them `caps.audio` / `caps.video` are false.
Tests in `Tests/UltraRTC`; `UltraRtcApiStatus` there probes every function
and reports WORKING / IMPLEMENTED / NOT IMPLEMENTED / BROKEN for the build and
the machine it runs on (`Docs/Modules/UltraRTC/ApiStatus.md`). See
`Docs/Modules/UltraRTC/README.md`.

---

### **18. UltraLocalisation**

The text of every application in the person's language. `Tr("Save")`
gives the translation of the English text written at the site from three
layers of JSON catalogues - the application's own set
(`media/locale/<lang>/<App>.json`), the base sets of its kind
(`media/locale/<lang>/base/<Base>.json`: video editing, banking, shopping,
...) and the standard set (`media/locale/<lang>/Standard.json`) - looked
up in that order, the English itself when none has it; a file of the same
name under the UltraCanvas settings folder's `locale/` is read first; a
regional tag walks down (`zh-Hant-TW` → `zh-Hant` → `zh`). UI-free and
free of the core (the vendored yyjson engine and the header-only path
helpers only), built as the `uc-localisation` archive and absorbed whole
into the shared core; linked by the public name `UltraLocalisation`.
Sources `UltraCanvas/{include,core}/UltraLocalisation/`; wired into
`UltraCanvasApplicationBase::Initialize`. The design is
`Docs/UltraCanvas/UltraCanvasLocalisationProposal.md`; this is its phase
L1. Public surface:

- `Tr`, `TrC` (a context: `"button|Open"`), `TrN` (plural by the
  language's CLDR rule, `{n}` the count), `TrF` (`{0}`, `{1}`, ... filled).
- `LocalisationCatalogue` - the file: `Parse` / `Serialize`, entries,
  plural forms, and the metadata `@language`, `@name`, `@source-language`,
  `@translated-by`, `@bases`, `@inherited`.
- `LanguageSettings` - `Language.conf` in the settings folder
  (`language=de` or `system`, `translator=`): `Parse` / `Serialize` /
  `FilePath` / `Load` / `Save`.
- `UltraLocalisation` - `SetFolders` (the shipped tree and the settings
  folder, handed in because the module knows neither), `SetLanguageOverride`
  (`--lang`), `ChooseLanguage` (override, `ULTRACANVAS_LANG`, `Language.conf`,
  the first desktop language with a catalogue, `en`), `Initialize`, `Load`,
  `SetLanguage` with `AddChangeHandler` / `RemoveChangeHandler`,
  `CurrentLanguage`, `CurrentApplication`, `AvailableLanguages`, `NativeName`,
  `UseBaseSets` / `BaseSets`, `AddSet` / `LibrarySets` (a plugin's own set),
  `CompareText` / `CompareNatural` (the order of names in the language, for
  every list a person reads; `UltraLocalisationOrder.cpp`), `ContainsText` /
  `StartsWithText` (a filter's or search field's text in another, capitals
  alike in every script, an accent may be left out),
  `OriginOf` / `StandardKeys` / `EntryCount` (which layer answered),
  `PluralCategory` (pure), `ReadCatalogue`, `Reset` (for tests).

The English catalogues are `media/locale/en/Standard.json` (the
framework's `Tr` keys and the curated application vocabulary) and
`media/locale/en/base/<Base>.json` (the sixteen base sets);
`scripts/extract_ui_strings.py` rewrites them from the sources,
`scripts/check_locale_catalogues.py` is the CI gate over every
translation (`source-checks.yml`, `scripts/locale_catalogues_baseline.txt`),
and `scripts/wrap_ui_strings.py` wraps a file's interface strings in
`Tr` for review. `ultralocalisation-draft` (`Apps/UltraLocalisationDraft`,
on UltraAI's translator) drafts a language's catalogue, driven per set by
`scripts/translate_catalogue.py`; machine drafts ship in thirty
languages under `media/locale/<lang>/`. The localisation editor
`UltraCanvasLocalisationEditor` (`include/UltraCanvasLocalisationEditor.h`,
in the core, with `LocalisationWorkspace` as its model) shows every set an
application's texts come from in one grid and merges them, in a Compact
arrangement for a page or a dialog and a Window one with a row panel;
UOS-Localisation (`Apps/UOSLocalisation`) is it in a window of its own,
`ShowLocalisationEditorDialog` opens it on the running application. The DemoApp page *ULTRA OS modules >
Localisation* (`Apps/DemoApp/UltraCanvasLocalisationExamples.cpp`) shows
the four calls live in a picked language, with the layer that answered
each, and the catalogue files of the three layers. See
`Docs/Modules/UltraLocalisation/README.md` and
`Docs/UltraCanvas/UltraCanvasLocalisationEditor.md`.


---

### **19. UltraSite**

The HTML + JavaScript output of a website: a list of routes in, a folder
any static host serves out, written the way Docusaurus writes a site. Every
route becomes a complete, styled HTML page (head, skip link, navbar, the
route's layout - `page`, `post` or one an app adds - and footer); one
stylesheet (the base, the site's design tokens as `--us-*` custom
properties in a light and an optional dark look, the app's own rules) and
the script modules are written under their content hash and cached for a
year. `core.js` (prefetch on intent, the theme toggle) is on every page; a
behaviour module an app registers (`Builder::AddScript`) is loaded only by
the pages whose body asks for it with `data-us="<behaviour>"`. Beside the
pages: sitemap.xml, robots.txt, 404.html, `.htaccess` and `_headers` with
the cache rules and a Content-Security-Policy that admits no script from
another origin, plus speculation rules that let Chromium prerender the next
page. The build reads every page back through the HTMLReader and fails on
a broken internal link or anchor, an unknown behaviour, or a page, the
stylesheet or a script over its compressed-size budget; it removes what an
earlier build wrote and this one did not. The site works with JavaScript
off. Documentation sites too: `AddDocs` reads a Markdown folder as
Docusaurus reads its `docs/` (front matter, `_category_.json`, links
between the files, translations), into the `doc` layout (sidebar, table
of contents, breadcrumbs, previous / next), with code highlighted at build
time, admonitions and tabs (`UltraSiteMarkdown.h`), a search index per
language, a search page and the `search`, `toc`, `tabs` and `copy`
modules. UltraPress publishes its HTML + JavaScript output, a site's
`docs/` and `ultrapress docs` through it
(`Apps/UltraPress/engine/UltraPressSite.h`); the UltraStore admin backend
writes the web store through it (`Apps/UltraStoreAdmin/core/WebStoreHtml.h`),
under the catalog's path (a site's `url` with a path is served from it:
`Builder::Url`) and in every catalog language (`SiteConfig::frames`).
Responsive pictures (`Builder::Picture`: AVIF / WebP variants by content
hash), `.gz` / `.br` copies (`BuildOptions::precompress`; Brotli
optional), versioned docs (`DocsOptions::versions`), and a loopback preview
server over UltraNet (`UltraSiteServer.h`: `Respond`, `Serve`) behind
`ultrapress serve`. Headless: links the core library (JSON, HTMLReader, UltraCrypt) and
zlib. Sources under `UltraSite/{include,core,resources}`, target
`UltraSite`, header `<UltraSite/UltraSite.h>`, `namespace UltraSite`;
see `Docs/Modules/UltraSite/README.md` and
`Docs/Research/UltraSiteStaticSitesProposal.md`.


---

### **20. AudioFX**

Effects on decoded sound: a buffer of float samples (`AudioFXBuffer`, the
channels interleaved), one function per effect that changes it in place, a
chain that runs several in a row, and the envelope a waveform display draws.
Whole buffers in memory; no live processing and no streaming yet. UI-free,
KissFFT compiled in and no library to link: the archive `uc-audiofx` under the home `AudioFX`,
absorbed into the shared core, so an application that links UltraCanvas has
it on every platform. Sources under `UltraCanvas/{include,core}/AudioFX`,
header `<AudioFX/AudioFX.h>`; see `Docs/Modules/AudioFX/README.md`, which
also lists what is planned and has no code.

- Every function returns an `AudioFXResult` (`operator bool`, a code and an
  English message for a log); a refused call leaves the buffer as it was
- A sample that is not a number counts as silence
- Files are not the module's business: `UltraCanvasAudioFXBridge.h` in the
  core connects it to `UCAudio` and FileLoader

**Available Functions:**
- Volume and dynamics: `AudioFX_Gain`, `AudioFX_Normalize`,
  `AudioFX_Compress` (`AudioFXCompressorParams`, presets `Vocal`, `Music`),
  `AudioFX_Limit` (`AudioFXLimiterParams`; looks ahead, nothing above the
  ceiling), `AudioFX_NormalizeLoudness` (to a loudness in LUFS, no true
  peak above a limit), `AudioFX_Gate` (`AudioFXGateParams`; turns the pauses
  down, opens ahead of a sound), `AudioFX_FadeIn`, `AudioFX_FadeOut`
- Filters: `AudioFX_LowPass`, `AudioFX_HighPass`, `AudioFX_BandPass`,
  `AudioFX_LowShelf`, `AudioFX_HighShelf`
- Equalisers: `AudioFX_Equalize` (any number of `AudioFXEqualizerBand`: peak,
  shelves, passes, notch), `AudioFX_GetEqualizerCurve` (what they do, for the
  curve on the screen), `AudioFX_GraphicEqualizer` (ten bands,
  `AudioFXGraphicBandsHz`, each at the gain it says)
- Clean-up: `AudioFX_ReduceNoise` (`AudioFXNoiseReductionParams`; steady
  noise), with an `AudioFXNoiseProfile` from `AudioFX_LearnNoise` or by itself
- Delay and reverb: `AudioFX_Delay` (`AudioFXDelayParams`),
  `AudioFX_Reverb` (`AudioFXReverbParams`, presets `Room`, `Hall`), each
  with a tail on request
- Modulation: `AudioFX_Tremolo`, `AudioFX_Flanger`, `AudioFX_Vibrato`
- Distortion: `AudioFX_Saturation`, `AudioFX_BitCrush`
- Time: `AudioFX_ChangeSpeed` (tempo and pitch together, band-limited),
  `AudioFX_ChangeTempo` (time stretch: the pitch stays), `AudioFX_Reverse`
- Measuring: `AudioFX_MeasureLoudness` (`AudioFXLoudness`: LUFS, range, true
  peak, as ITU-R BS.1770 and EBU R 128 say), `AudioFX_GetPeak`, `AudioFX_GetWaveform`
  (`AudioFXWaveformData`, taken by `UltraCanvasWaveformElement::SetFromAudioFX`)
- Chain: `AudioFXEffectChain` (`AddEffect`, `Clear`, `GetEffectCount`,
  `Process`; all or nothing)
- Bridge (`UltraCanvasAudioFXBridge.h`): `AudioFX_Load`, `AudioFX_Save`,
  `AudioFX_FromAudio`, `AudioFX_ToAudio`

---

### **21. PixelFX**

Bitmap processing and analysis: the framework's one engine for operating on
pictures - arithmetic, colour spaces, conversion between formats and bit
depths, filtering and convolution, morphology, the frequency domain,
geometry, drawing, colour keying, statistics - plus loading, saving
and reading a picture's metadata. `PFXImage` (a `vips::VImage`) is the image
every operation takes and returns; the operations are free functions in
namespaces by subject. Sources `UltraCanvas/PixelFX/` and
`UltraCanvas/include/PixelFX/` (`<PixelFX/PixelFX.h>`, `namespace PixelFX`),
compiled into the shared core wherever libvips is found
(`ULTRACANVAS_HAS_VIPS`). See `Docs/Modules/PixelFX/README.md`.

**A wrapped engine.** libvips (demand-driven, multi-threaded, streaming:
pictures larger than memory are processed in tiles). Errors are reported as
`PixelFXException`.

**Available Functions (by namespace):**
- `FileIO` — load and save in every picture type FileLoader reads and writes
  (`GetSupportedLoadFormats` / `GetSupportedSaveFormats` are FileLoader's
  lists), `LoadPdf` (a page of a protected PDF through poppler-glib),
  `ReleaseCachedFiles` (lets libvips' operation cache close the files it
  keeps open - before writing over a file read earlier)
- `Arithmetic` — pixel arithmetic, trigonometry, statistics (`Stats`),
  complex numbers, `Blend` / `Composite` (`BlendMode`)
- `Colour` — colour-space conversion (RGB, sRGB, HSV, Lab, CMYK, XYZ, ...),
  `ColourToAlpha` (a colour turned into transparency with tolerance, soft
  edge, strength and fringe removal), `Tint` (the hue of one colour over the
  picture's own lightness, at any strength)
- `Conversion` — `Cast*`, `Scale`, `Copy`, `Crop`, `SmartCrop`, `Embed`,
  `ExtractArea`, `Insert`, `Join` / `Arrayjoin`, `Zoom`, `Subsample`,
  `FromMemory` / `CopyMemory`
- `Convolution` — convolution, blur, sharpen, edge detection, custom kernels
- `Resample` — `Resize` / `ResizeTo`, `Thumbnail` / `ThumbnailFile`,
  `Shrink` / `Reduce`, `Rotate` / `Rot` / `Autorot`, `Flip*`, `Affine`,
  `Similarity`, `Quadratic`, `Mapim`, `Deskew` / `FindAngle`
- `Page` — a scanned page: `FindSkew` / `Straighten` (how far it is turned,
  with a confidence, and back), `FindBounds` / `CropToBounds` (the sheet,
  receipt or photo on a plain background, cut out upright)
- `Morphology` — `Erode`, `Dilate`, `Open`, `Close`, `Rank`, `Median`,
  `Countlines`, structuring elements (`CreateDisk`, `CreateCross`, ...)
- `Fourier` — `Fft` / `Invfft`, `Freqmult`, `Spectrum`, `Phase`
- `Draw` — `Point`, `Line`, `Rect`, `Circle`, `Mask`, `Insert`, `Smudge`,
  `FloodFill*` (`FloodMatch`), `MagicWandMask`
- `Generate` — `Solid`, `Black` / `White` / `Grey`, gradients, noise
  (`Gaussnoise`, `Perlin`, `Worley`), `Text`, frequency masks (`Mask*`),
  test patterns (`Eye`, `Zone`, `Sines`)
- `Header` — `HasMetadata`, `ReadMetadata` (`MetadataEntry`),
  `MetadataToText` (EXIF, IPTC, XMP, ICC and geometry, tidied for a person)

PixelFX is the recommended way for UltraPaint, UltraViewer and any
UltraCanvas-based application to process a whole picture; the editable
raster layer (*Raster editing section*, §1) applies PixelFX operations to
layers and selections.

---

### **22. IODeviceManager**

The peripherals an application operates: it discovers scanners, cameras and
printers (audio, storage and GPIO planned), opens a session with one and
does work with it - scanning a page, capturing a frame, printing a document.
The counterpart to **UltraCanvasHardwareInfo** (§1), which only *describes*
the host. Header `<IODeviceManager/UltraCanvasIODeviceManager.h>`, headers in
`UltraCanvas/include/IODeviceManager/`, platform-neutral implementation in
`UltraCanvas/core/IODeviceManager/`, backends as flat files under
`UltraCanvas/OS/<Platform>/`; part of the shared core. See
`Docs/Modules/IODeviceManager/README.md`.

**Implementation status:** printers on Linux (CUPS), macOS and Windows and
driverless network printers (IPP) everywhere; scanners on Linux (SANE) and
driverless network scanners (eSCL) everywhere; webcams on Linux. The other
categories and platform backends are planned -
`Docs/Modules/IODeviceManager/Gaps.md` says which.

**Available Functions:**
- `IODeviceManager::GetInstance()` — `Initialize` / `Shutdown`,
  `EnumerateDevices(category)` / `EnumerateAllDevices`, `RegisterDevice`,
  `UnregisterDevice`, `GetDevices` / `GetDeviceInfos` / `GetDeviceById` /
  `GetDevice(category, index)` / `GetDeviceCount`,
  `SetDeviceChangeCallback` for hot-plug, `SetDuplicateFilter` (one device
  that two backends find is listed once).
- `ScannerDevice` — `GetCapabilities`, `SetConfiguration` (resolution, colour,
  source, area, brightness, contrast, threshold), `Scan`, `ScanPages`,
  `CancelScan`, `GetLastScanProblem` (empty feeder, jam, open cover, busy);
  `ScannedImageToPixmap` / `ScannedImageToPixelFX` make a picture of a page.
- Its user interface is the **DeviceExplorer** application
  (`Apps/DeviceExplorer`, `Docs/DeviceExplorer/README.md`): the registered
  devices as a tree grouped by category, connection or backend, with the
  selected device's `IODeviceInfo` on the right. Read-only; its
  `DeviceExplorerModel` (snapshot, grouping, property sections) has no UI
  dependency and is what `--list` and `Tests/DeviceExplorerModelTest` use.
- `IODevice` — the base every category derives from (`ScannerDevice`,
  `CameraDevice`, `PrinterDevice`): identity, `Connect` / `Disconnect` /
  `IsConnected` / `GetState`, `GetLastDeviceError`. Lifecycle is non-virtual
  public, virtual protected: backends implement `DoConnect` / `DoDisconnect`
  and the base owns the state machine, the error slot and the locking.
- Backends attach as **enumerators**, one per (category, backend) pair, not
  as one manager method per category — a category is routinely served by two
  backends on one platform (V4L2 webcams *and* gphoto2 DSLRs are both
  cameras), and a method-per-category forces them to collide at link time.
  `EnumerateDevices` merges every enumerator's results, keeps the existing
  object for a device that is still present so an open session survives a
  rescan, and contains a throwing backend instead of losing the others.
- `IODeviceResult` — `Ok` / `Error(code, msg)`, `explicit operator bool`,
  typed `IODeviceResultCode`, plus `backendCode` carrying the backend's own
  status verbatim for the log. Same shape as `UltraNetResult`/`UltraDbResult`.
- Printer backends separate the **renderer** (who turns the page into
  printer bytes: `Native`, `GutenPrint`, `IPP`) from the **transport** (how
  those bytes reach the device: a CUPS raw job, or `StartDocPrinter` with
  datatype `RAW`), which is what lets GutenPrint be selectable on Windows as
  well as Linux and macOS. GutenPrint is **run, not linked** — it is
  GPL-2.0-or-later and this framework is MIT — so the renderer pipes a
  rasterised page through GutenPrint's own `rastertogutenprint` program and
  sends back what it gets, the same way UltraWin runs QEMU and Wine.
- **Driverless network devices** need no driver and no platform code, so
  each is one file in `core/IODeviceManager/` serving Linux, macOS and
  Windows: **eSCL** scanners (`...ScannerESCL.cpp`) and **IPP** printers -
  IPP Everywhere, AirPrint, Mopria (`...PrinterIPP.cpp`). Both are found
  over DNS-SD through UltraNet's mDNS plugin, or named in
  `ULTRACANVAS_ESCL_SCANNERS` / `ULTRACANVAS_IPP_PRINTERS`. The IPP renderer
  sends a document the printer renders as it is and draws text and images
  as PWG raster otherwise; the encoding (`...PrinterIPPProtocol.h`) and the
  page format (`...PrinterPwgRaster.h`) are pure and unit-tested. Both
  backends take a device's display name out of its DNS-SD service name
  through `...DnsSd.h`, and trust a device's self-signed HTTPS certificate
  on first use - its public key remembered, every later connection pinned
  to it - through `...TlsTrust.h`.
See `Docs/Modules/IODeviceManager/Architecture.md`.

---

### **23. SmartHome**

The smart home: one API (`SmartHomeAPI`) through which an application finds,
pairs and controls lights, switches, thermostats, locks, blinds and sensors,
whatever radio or bus they are on, with rooms, scenes, automations and
presence. Every protocol is a backend behind `ISmartHomeProtocol` - Matter,
Thread, Zigbee (ASH / EZSP), Z-Wave (Serial API) and KNX, each written
in-tree with no third-party stack, plus a simulated home for demos and
tests. Sources under `SmartHome/{include,core,protocols,ui}`, targets
`SmartHome` (engine and facade) and `SmartHomeUI` (the widgets), header
`<UltraCanvasSmartHome.h>`; option `BUILD_SMARTHOME` (ON by default), one
option per protocol backend. See `Docs/Modules/Smarthome/README.md` and
`SmartHome/STATUS.md`.

Two layers: `SmartHomeAPI` (public, `include/`) is the facade applications
call; `SmartHomeManager` (`core/`) is the engine behind it - the device
registry, the command queue and the protocol threads.

**Available Functions (`SmartHomeAPI`):**
- Lifecycle: `Instance`, `Initialize`, `Shutdown`, `IsInitialized`
- Protocols: `GetAvailableProtocols` / `GetEnabledProtocols`,
  `EnableProtocol` / `DisableProtocol`, `IsProtocolAvailable`,
  `GetProtocolAdapters` / `SelectProtocolAdapter`, `RegisterProtocol`,
  `RegisterProtocolFactory`, `ImportProtocolSetup`, `GetNetworks`,
  `GetRadioLinks` / `RefreshRadioLinks`
- Discovery and pairing: `StartDiscovery` / `StopDiscovery`,
  `GetDiscoveredDevices`, `StartPairing` / `StopPairing`,
  `ProvidePairingInput`, `CommissionDevice`, `RemoveDevice`,
  `ReplaceFailedDevice`, `RenameDevice`
- Devices: `GetDevices` / `GetDevicesByCategory` / `GetDevicesByProtocol` /
  `GetDevice`, `SendCommand`, typed state (`Get/SetLightState`,
  `Get/SetSwitchState`, `GetThermostatState` and `SetThermostat*`,
  `Get/SetLockState`, `Get/SetBlindPosition`), `GetSensorReading` /
  `GetSensorHistory`, `GetBatteryLevel`, `GetPowerUsage` / `GetEnergyUsage`,
  device parameters, bindings and controllers
- Rooms, scenes and automations: `CreateRoom` / `UpdateRoom` / `DeleteRoom` /
  `AssignDeviceToRoom`; `CreateScene` / `ActivateScene` / ...;
  `CreateAutomation` / `EnableAutomation` / `RunAutomation` / ...
- Presence: `GetPresence`, `IsAnyoneHome`, `SetPersonPresence` /
  `SetPersonLocation`, home location and radius, sun times, the presence
  hook (`StartPresenceHook`, `NewPresenceToken`)
- Store: `OpenStore` / `CloseStore` / `ExportStore` - `smarthome.db` on
  UltraDatabase (SQLite): settings, rooms, scenes, automations, the event log
  (`GetEventLog`)
- Events: `AddListener` / `RemoveListener` and the `SetOn*` callbacks
  (device discovered, state changed, pairing progress, sensor read,
  automation triggered, errors)

**Widgets (`SmartHomeUI`):** the dashboard panel (`SmartHomePanel`: device
grid, rooms, list, scenes, automations and the network as a topology graph),
device cards, per-device controls, dialogs, editors and advanced widgets -
all built from UltraCanvas elements. The SmartHome Center application
(`Apps/SmartHomeCenter`) is the module in a window of its own.

**Implementation status:** partly implemented. The engine, the facade, the
store, the automation engine, rooms, the simulated home and the widgets are
built and tested; the radio backends build but have not yet been tested on
hardware. Details in `SmartHome/STATUS.md`.
