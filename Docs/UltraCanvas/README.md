# UltraCanvas

**A Modern Cross-Platform C++20 UI & Rendering Framework**

UltraCanvas is a modular framework designed to simplify the development of rich graphical applications across Windows, Linux, macOS, and UltraOS. It provides a unified API for windowing, rendering, and event handling while keeping platform-specific code cleanly separated.

----------

## Core Features

**Unified Cross-Platform API**

-   Single codebase targeting multiple operating systems
-   Platform-specific implementations isolated in dedicated folders
-   Automatic handling of redraw events and system inputs

**Comprehensive UI Toolkit**

-   Buttons (standard, split buttons with 3-section support)
-   Text inputs, text areas, password fields with strength meter
-   Labels, checkboxes, radio buttons
-   Dropdown menus, combo boxes
-   Sliders, progress bars, spinners
-   Tree views, tabbed containers
-   Modal dialogs, tooltips, toasts
-   Color picker, date picker
-   Segmented controls, chips
-   Advanced layout containers (BoxLayout, GridLayout, FlexLayout)
-   Full Unicode support with styled text rendering

**Data Visualization**

-   Line, bar, area, and scatter charts
-   Financial charts with candlestick support
-   Waterfall and Sankey diagrams
-   Diverging bar charts
-   Population/demographic charts
-   Fully customizable styling

**Flexible Rendering Engine**

-   2D primitives: lines, circles, rectangles, polygons
-   Vector graphics with SVG parsing and transformations
-   Gradients (linear, radial, conic)
-   Path filling with multiple modes
-   Bitmap formats in every build: PNG, JPEG, BMP, TIFF, GIF, WebP, AVIF, HEIC, JPEG XL, QOI, icons
-   Double buffering for smooth rendering

**Extensible Plugin System**

-   Dynamic loading for file types and media renderers
-   CDR (CorelDRAW) format support via librevenge
-   XAR (XARA) vector format support
-   PDF support (poppler-based, optional)
-   SVG plugin
-   Open architecture for custom renderers and input backends

**Advanced Features**

-   Text editor with syntax highlighting tokenizer
-   Markdown rendering support
-   Audio/video element support
-   Cross-platform clipboard management
-   Mouse cursor customization
-   Event system with bubbling and capture phases

----------

## Project Structure

```
UltraCanvas/
├── Apps/                 # Demo applications and examples
├── Docs/                 # Component documentation
├── UltraCanvas/
│   ├── include/          # Public header declarations
│   ├── core/             # Platform-independent implementations
│   ├── OS/Linux/         # Linux-specific code (X11, Cairo; OS/Linux/Wayland/ the Wayland backend); also what CMake picks on a BSD
│   ├── OS/MSWindows/     # Windows-specific code (Win32, Direct2D)
│   ├── OS/MacOS/         # macOS-specific code (Cocoa, Core Graphics)
│   ├── OS/WASM/          # WebAssembly browser support
│   ├── Plugins/          # Extensible plugin modules
│   └── third_party/      # Vendored dependencies (licences: THIRD_PARTY_LICENSES.md)
└── media/                # Assets and resources
```

----------

## Technical Stack

-   **Language:** C++20 (with Objective-C++ for macOS)
-   **Build System:** CMake (3.16+)
-   **Graphics:** Cairo, OpenGL, Direct2D, Core Graphics
-   **Text Rendering:** FreeType, Pango, HarfBuzz
-   **Image Processing:** libvips
-   **Utilities:** glib-2.0, tinyxml2, fmt (JSON support is built in via the vendored yyjson engine behind UltraCanvasJSON)
-   **Vector Formats:** converters for SVG, XAR, EPS, CDR, PDF, EMF, WMF, AI and DXF are implemented in-tree; DWG conversion uses GNU LibreDWG's `dxf2dwg`/`dwg2dxf` command-line tools (optional, external processes — found on PATH or named by `ULTRACANVAS_DXF2DWG`/`ULTRACANVAS_DWG2DXF`)

----------

## Building

**Prerequisites**

Install the required dependencies for your platform:

```bash
# Ubuntu/Debian
sudo apt install build-essential cmake libcairo2-dev libpango1.0-dev \
    libfreetype6-dev libvips-dev libharfbuzz-dev \
    libheif-plugin-libde265 libheif-plugin-aomdec \
    libjxl-dev   # Ubuntu 24.04 on: HEIC and AVIF decoders, JPEG XL where libvips lacks it

# macOS
brew install cmake cairo pango freetype vips harfbuzz
```

**Build**

```bash
mkdir build && cd build
cmake ..
make
```

On Linux the default is the X11 backend. `cmake -DULTRACANVAS_WAYLAND=ON ..`
builds the Wayland backend in its place (`libwayland-dev`,
`wayland-protocols`, `libxkbcommon-dev`); one build speaks one display
protocol.

----------

## Design Principles

-   PascalCase naming convention for all identifiers
-   Clear separation between interface and platform implementations
-   GPU acceleration with double buffering and resource caching
-   Modular architecture enabling incremental feature adoption
-   Event bubbling with capture phases
-   Layout dirty flags for efficient rendering

----------

## Developer Guides

-   [Coordinate System & Positioning Guide](UltraCanvasCoordinateSystemGuide.md) -
    how local / parent / window frames work, the rules for drawing and
    hit‑testing in custom elements, and a "don't do" list (e.g. avoid
    `GetBounds()` in `Render()`).
-   [PDF Element Guide](UltraCanvasPDFExamples.md) - the `UltraCanvasPDFView`
    viewer widget and the headless `IPDFDocument` engine (rendering, search,
    text/image extraction, page ops, editing), with examples from the PDF demo.
-   [UltraCanvasJSON — General-Purpose JSON Support](UltraCanvasJSON.md) -
    the DataFormats section's JSON API (`JSONValue` DOM, strict/lenient
    parsing with error positions, compact/pretty serialization, framework
    type helpers), backed by the vendored yyjson engine.
-   [UltraCanvasHTMLReader — HTML, CSS and entities, once](UltraCanvasHTMLReader.md) -
    the HTMLReader module: parser and DOM, CSS parser with selector matching
    on any tree, the cascade, the DOM→element builder on CSSLayout, the
    HTML→`UCRichDocument` importer, `ExtractPlainText` and `DecodeEntities`.
    The one place HTML and CSS are read; see the reuse rule in AGENTS.md.
-   [Bitmap Handling Architecture](BitmapHandlingArchitecture.md)
-   [Animated Images (GIF / animated WebP)](UltraCanvasAnimatedImages.md) -
    how animated images decode and play in `UltraCanvasImageElement` and the
    media viewer, and the `UCImageAnimationController` playback API.

----------

## Planned Features

The following features are planned for future releases:

-   **UltraOS support** - Native support for UltraOS platform
-   **Vulkan backend** - Additional GPU rendering backend
-   **3D model support** - Loading and rendering .3ds, .3dm formats
-   **SmartHome drivers** - Device drivers for the protocols the module specifies:
    Matter, Thread, Zigbee, Z-Wave, WiFi and Bluetooth (see `Docs/Modules/Smarthome/README.md`)
-   **Wayland desktop shell** - the windowing backend is in (`-DULTRACANVAS_WAYLAND=ON`);
    the layer-shell, foreign-toplevel and portal pieces the desktop shell needs
    come next (see `Docs/UltraCanvas/WaylandDesktopShellProposal.md`)

----------

## License

MIT License - Copyright 2025 ULTRA OS Development GmbH (contributions welcome)

----------

_Developed by ULTRA OS Development GmbH_
