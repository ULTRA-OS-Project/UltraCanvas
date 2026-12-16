- **A plugin's save-only type is of the plugin's family.** The format
  inventory filed a type a graphics plugin writes but nothing reads under
  what the format detector made of its extension, and the detector knows
  neither EPS's `.epsf` nor Xara's `.web` - so where no EPS or XAR reader
  had listed them first (the browser, Android), the Vector plugin's
  `.epsf` and `.web` were Bitmap types. `AddImageSaveTypes` offered them,
  and UltraPaint in a browser proposed `untitled.png.epsf`. An extension
  the detector does not know now takes the family of the plugin's other
  types (Vector here). `FileLoaderTypeListsTest` holds a drawing plugin's
  unknown save-only type out of the image types.
