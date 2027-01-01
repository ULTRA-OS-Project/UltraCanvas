# Apps/DemoApp/UltraCanvasImagePerformanceTest.cpp

- **2.7.0** (2026-11-03) the shared page look (UltraCanvasDemoPageKit): the page fills the area, toolbar, chart and status in one card, every label sized to its text, the toolbar wraps
- **2.7.1** HEIF and AVIF are charted only where this build can encode them
- **2.6.1** JPEG XL is benchmarked again wherever libvips can write it
- **2.8.0** the formats come from FileLoader's inventory and are chosen in a Settings dialog (gear at the right of the toolbar); JP2K is off by default; a popup on opening asks for an image
- **2.9.0** QOI and BMP are written and read through FileLoader like every other format; the page's own encoders and decoders are gone
- **2.9.1** the format choice is kept between runs, in the demo's settings file (UltraCanvasAppSettings "UltraCanvasDemo")
- **2.9.2** JXL sits with JPG and JP2K, on the chart and in the settings
