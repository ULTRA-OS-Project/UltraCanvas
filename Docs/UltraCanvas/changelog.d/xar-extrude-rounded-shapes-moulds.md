- **Xara drawings: rounded QuickShapes, the 3D extrude and perspective
  moulds now draw as Xara draws them.** A MAGIX Photo & Graphic Designer 16
  icon sheet in the Filer's preview pane had square buttons, its cube's camera
  and chat icons flat and out of place, and its stripes unwarped.
  - Rounded QuickShapes (`TAG_REGULAR_SHAPE` with the primary-curvature flag)
    keep their rounded corners in both the plugin's renderer and the
    converter's model (`XARPolygonNode::GenerateOutline`). Xara cuts each
    corner at `curvature` times the centre-to-corner distance and pulls the
    handles 0.552 of the way back to the corner, measured against Xara's PDF
    export of the file.
  - Designer's 3D extrude, which the specification does not have
    (`TAG_EXTRUDE` 4301 with its matrix, X / Y / Z turns 4143 - 4145 in whole
    degrees, the source under 4148), draws as its shape turned and seen
    straight on, lit from the viewer (`XARExtrudeNode`). The green camera
    comes out at Xara's own colour. The extrusion's side walls are not drawn.
  - Absolute path records (`TAG_PATH`, `TAG_MOULD_PATH`, ...) were read with
    the verbs padded to 4 bytes, which Xara never writes, so a perspective
    mould's five-corner outline was read three bytes off. The XAR writer
    padded the same way, so Xara would have misread such records in files
    saved from the framework. Both are fixed; a record whose size says it was
    padded is still read with the padding.
  - Unknown records no longer hand their children to the object before them.
    An unknown record the file lists in `TAG_ATOMICTAGS` keeps its subtree
    under a `Skipped` node that is read (its font and colour definitions
    still register) but not drawn. Any other unknown record leaves its
    children where they are.
  - `XARProbeTest --render` also writes `<stem>-model.png`: the converter's
    `VectorDocument` drawn by the vector renderer. That is what the Filer's
    preview pane shows.
  - The plugin's own renderer (`UltraCanvasXARElement`) draws a mould the file
    stored without its moulded result - Designer 16 stores only the sources -
    by warping the sources into the shape (`XARDocument::ResolveMould`,
    `XARMouldNode::warped`) through the vector model's mould,
    `VectorMould::Warp`. The cube's orange stripes lie on its top in both
    renderers, within one grey level of each other. The corner order the two
    share moved from the converter into `VectorMould::ShapeStartingNearest`.
