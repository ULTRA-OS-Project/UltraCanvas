# UltraCanvas/include/UltraCanvasElementPlugins.h

- **1.0.3** (2026-11-09) UltraCanvas_RegisterSelectedWidgets: the widgets compiled in (ULTRACANVAS_WIDGETS)
- **1.0.2** a plugin exports the id of the framework headers it was compiled against (UltraCanvas_PluginHeadersId) and the loader refuses another: the classes a plugin derives from UltraCanvasUIElement are laid out by those headers
- **1.0.1** a plugin requires a host table at least as new as the one it was built for (it asked for version 1 whatever it was built for); scripts/check_plugin_abi.py fails a change to this header that moves neither the table's version nor "ucN"
- **1.0.0**
