# PixelFX — Professional Bitmap Processing for UltraCanvas
-----------------------

**Transform pixels into perfection with industrial-strength image processing**

PixelFX is UltraCanvas's comprehensive bitmap manipulation and analytics engine, delivering professional-grade image processing capabilities to any application. Built on proven open-source foundations and wrapped in an intuitive API, PixelFX eliminates the complexity of bitmap operations while providing enterprise-level performance.

**Core Capabilities**

**300+ Operations Across 14 Categories:**
-   **Arithmetic & Mathematical** -- Pixel-perfect calculations, trigonometry, statistics, and complex number operations
-   **Color Space Mastery** -- Seamless conversions between RGB, sRGB, HSV, Lab, CMYK, XYZ, and specialized color spaces
-   **Format Flexibility** -- Cast, scale, and transform between any image format or bit depth
-   **Advanced Filtering** -- Convolution, edge detection, blur, sharpen, and custom kernel operations
-   **Histogram Intelligence** -- Analysis, equalization, matching, and adaptive processing
-   **Morphological Processing** -- Erosion, dilation, opening, closing, and rank filters
-   **Frequency Domain** -- FFT transforms and frequency-based filtering
-   **Geometric Transforms** -- Resize, rotate, affine, and perspective corrections
-   **Scanned Pages** -- `Page::FindSkew` measures how far a page is turned, to a few hundredths of a degree and up to 15 degrees either way (45 when asked), and how sure that is: a photo, which has no lines, is left alone. `Page::Straighten` turns it back at the same size, filling the corners with the colour of the paper, or leaving them transparent when asked to; `Page::FindBounds` finds the sheet, receipt or photo on a plain background and `Page::CropToBounds` cuts it out, upright. `Resample::Deskew` is both steps in one
-   **Drawing Operations** -- Shapes, lines, text, and flood fill with anti-aliasing
-   **Colour Keying** -- `Colour::ColourToAlpha` turns a chosen colour into transparency with a tolerance, a soft ramp that keeps anti-aliased edges clean, a strength so the colour can be faded rather than only removed, and fringe removal
-   **Tinting** -- `Colour::Tint(image, {40, 80, 220}, 0.5)` gives a picture the hue of one colour and keeps the lightness of every pixel (Rec. 601 luma) and its alpha: at strength 1 shades of that colour, below it a cast over the picture's own colours
-   **Statistical Analysis** -- Min/max detection, deviation, profiles, and measurements
-   **File handling** -- a finished load stays in libvips' operation cache, which keeps the source file open and, for JPEG, memory-mapped; `ReleaseCachedFiles()` lets go of them. Call it before writing over a file the application read earlier -- Windows refuses to truncate a file that has a mapping open in the process, so without it saving an edited image back over itself fails
-   **File types** -- `FileIO::GetSupportedLoadFormats` / `GetSupportedSaveFormats` are FileLoader's lists, as this build has them: every picture type `UltraCanvasFileLoader` reads (ICO and QOI through the framework's own loaders, HEIC only where libheif decodes it), the drawings and documents among its types that libvips opens (SVG, PDF), and every picture type it writes. `IsFormatSupported(".png")` asks the first list. An application's dialogs take their types from FileLoader itself (`AddLoadTypes` / `AddSaveTypes`, see [FileLoader](../FileLoader/README.md))
-   **Metadata** -- `Header::HasMetadata` / `ReadMetadata` / `MetadataToText` read what a file carries (EXIF, IPTC, XMP, ICC, the image's own geometry), tidy it for a person (tag names without their `exif-ifd0-` prefix, values without libvips' encoding suffix, IPTC and XMP decoded tag by tag, other binary blocks by size) and write it out as Markdown or plain text -- see [UltraCanvasMetadataDialog](../../UltraCanvas/UltraCanvasMetadataDialog.md)
----------------
### Why PixelFX?

**Powered by libvips** – Lightning-fast processing with minimal memory footprint. Where other libraries load entire images into RAM, PixelFX streams data intelligently, handling multi-gigabyte images on modest hardware.

**Multi-Format Excellence** – Native support for PNG, JPEG, WebP, AVIF, HEIC, TIFF, GIF, JPEG-XL, BMP, and more. Specialized formats like scientific FITS, medical DICOM, and RAW camera files are all handled seamlessly.

**Cross-Platform Power** – Identical API across Windows, Linux, macOS, and mobile platforms. Write once, process anywhere.

**Plugin Architecture** – Extend functionality without touching core code. Add custom filters, new formats, or specialized algorithms through clean plugin interfaces.

**Performance That Scales**
---------------------------

*   **Multi-threaded by design** – Automatic CPU utilization across all cores
    
*   **Demand-driven processing** – Only compute what's needed, when it's needed
    
*   **Memory efficient** – Process 10GB images on machines with 2GB RAM
    
*   **Hardware accelerated** – Leverage SIMD instructions (SSE, AVX, NEON) automatically
    
*   **2-3× faster** than traditional libraries for typical operations"