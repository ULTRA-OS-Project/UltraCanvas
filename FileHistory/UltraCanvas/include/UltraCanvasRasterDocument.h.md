# UltraCanvas/include/UltraCanvasRasterDocument.h

- **1.9.1** (2027-01-02) TakeUCDCopy: a copy of the image as it is now, written as a *.ucd by another thread
- **1.9.0** (2026-12-27) FlipSelection: the selected pixels mirrored in place, the selection with them
- **1.8.0** ExportToFile: a copy in another file, the document staying with its own
- **1.7.0** the default layer names (Background, Layer N, Flattened) and the load / save errors in the person's language (Tr)
- **1.6.0** the undo entries are named in the person's language (Tr); an empty label on AddLayer / CommitSelectionChange means "Add Layer" / "Selection"
- **1.5.0** ScaleImage takes UCScaleImageOptions: the resampling method (UCResampleMethod) and a sharpening pass after it
- **1.4.0** password-protected *.ucd: SetUCDPassword, LoadUCD with a password, IsPasswordProtected
- **1.3.0** layered UltraCanvas documents (*.ucd, UCD 2.1 UCBitmap): SaveUCD / LoadUCD, text layers kept as text frames
- **1.2.0** text layers: RasterizeLayer, public ReplaceLayer, SetInPlaceEditLayer; .ucraster keeps the text
- **1.1.0** AddListener / RemoveListener: several observers of one document
