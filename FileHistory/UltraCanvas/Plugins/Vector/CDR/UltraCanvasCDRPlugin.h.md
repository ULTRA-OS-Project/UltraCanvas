# UltraCanvas/Plugins/Vector/CDR/UltraCanvasCDRPlugin.h

- **1.3.0** (2026-10-27) UltraCanvasCDRElement::LoadFromFileAsync / IsLoading: the file is parsed on a worker thread, so a large drawing does not freeze the window; the element draws in its own coordinates (it clipped and placed the drawing by its position in the parent); an outline is at least one device pixel wide (hairlines faded to pale grey)
- **1.2.2** CDRDocument is not copyable (its draw commands point back at it)
- **1.2.1** ExportToXAR names the way to XAR (the Vector plugin's CDRConverter + XARConverter) instead of a reason that stopped being true
- **1.2.0**
