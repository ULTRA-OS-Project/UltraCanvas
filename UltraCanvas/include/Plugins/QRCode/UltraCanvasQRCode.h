// include/Plugins/QRCode/UltraCanvasQRCode.h
// A QR code drawn from its content, and read back from a picture or a camera frame
// Version: 1.1.0 - ScanQRCodePicture: a still picture read thoroughly (small, large, unevenly lit,
//                  low in contrast, light on dark, transparent)
// Version: 1.0.0 - the history starts here; earlier changes are in the framework changelog
// Last Modified: 2026-12-27
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasVideo.h"   // UCVideoFrame, for the camera scan overload
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

    enum class QRErrorCorrection {
        Low      = 0,
        Medium   = 1,
        Quartile = 2,
        High     = 3
    };

    enum class QREncodingMode {
        Auto = 0,
        Numeric,
        Alphanumeric,
        Byte
    };

    enum class QRPointStyle {
        Square = 0,
        RoundedSquare,
        Circle,
        Diamond,
        Hexagon,
        VerticalBars,
        HorizontalBars,
        Dots
    };

    enum class QRFinderStyle {
        Standard = 0,
        Rounded,
        Circle,
        RoundedCircle,
        Diamond
    };

    enum class QRLogoStyle {
        NoLogo = 0,
        Center,
        CenterWithBorder,
        CenterRounded,
        CenterCircle
    };

    enum class QRGradientType {
        NoGradient = 0,
        Linear,
        Radial,
        Diagonal
    };

    struct QRStyleConfig {
        QRPointStyle  pointStyle    = QRPointStyle::Square;
        QRFinderStyle finderStyle   = QRFinderStyle::Standard;
        float moduleRoundness = 0.35f;
        float moduleScale     = 0.92f;

        Color foregroundColor = Colors::Black;
        Color backgroundColor = Colors::White;
        Color finderColor     = Color(0, 0, 0, 0);

        QRGradientType gradientType       = QRGradientType::NoGradient;
        Color          gradientStartColor = Colors::Black;
        Color          gradientEndColor   = Color(0, 102, 204);

        QRLogoStyle              logoStyle        = QRLogoStyle::NoLogo;
        std::shared_ptr<UCImage> logoImage;
        float                    logoScale        = 0.20f;
        float                    logoBorderWidth  = 4.0f;
        float                    logoCornerRadius = 6.0f;
        Color                    logoBorderColor  = Colors::White;

        int quietZoneModules = 4;
    };

    struct QRGeneratorConfig {
        QRErrorCorrection errorCorrection = QRErrorCorrection::Medium;
        QREncodingMode    encodingMode    = QREncodingMode::Auto;
        int               minVersion      = 1;
        int               maxVersion      = 40;
        int               mask            = -1;
        bool              boostEcl        = true;
        QRStyleConfig     style;
    };

    struct QRCodeData {
        std::string                content;
        QREncodingMode             mode             = QREncodingMode::Auto;
        QRErrorCorrection          errorCorrection  = QRErrorCorrection::Medium;
        int                        version          = 0;
        int                        size             = 0;
        int                        mask             = -1;
        bool                       valid            = false;
        std::string                errorMessage;
        std::vector<std::uint8_t>  matrix;

        bool IsDark(int x, int y) const {
            if (x < 0 || y < 0 || x >= size || y >= size) return false;
            return matrix[y * size + x] != 0;
        }
    };

    struct QRScanResult {
        std::string         data;
        std::string         type;
        std::vector<Point2Df> polygon;
        bool                valid = false;
    };

    enum class QRImageFormat {
        PNG = 0,
        JPEG,
        QOI,
        WebP,
        AVIF
    };

    namespace QRCodeUtils {

        QRCodeData GenerateQRCode(const std::string& text,
                                  QRErrorCorrection ecl = QRErrorCorrection::Medium);

        QRCodeData GenerateQRCode(const std::string& text,
                                  const QRGeneratorConfig& config);

        bool ExportToSVG(const QRCodeData& data,
                         const std::string& filename,
                         int moduleSize = 10,
                         const Color& foreground = Colors::Black,
                         const Color& background = Colors::White);

        // Decodes every QR code in an image file.
        //
        // The two ways to come back empty are distinct. No code in the image:
        // an empty vector and `errorMessage` left untouched. The scan could
        // not run at all (unreadable file, no decoder built in, bad
        // arguments): an empty vector and the reason in `errorMessage`. Test
        // the string to report a failure, never to detect "nothing found".
        std::vector<QRScanResult> ScanQRCodeFile(const std::string& imagePath,
                                                 std::string* errorMessage = nullptr);

        // Layout of a pixel buffer handed to ScanQRCodeImage.
        enum class QRPixelFormat {
            Grayscale8,   // 1 byte per pixel
            RGB24,        // 3 bytes, R G B
            RGBA32,       // 4 bytes, R G B A  (what UCVideoFrame carries)
            BGRA32        // 4 bytes, B G R A
        };

        // Decodes QR codes from pixels **already in memory**.
        //
        // This exists because the file-based scanner above cannot be used for
        // camera scanning: feeding it preview frames would mean writing every
        // frame to disk, and for an authenticator those frames contain the
        // secret. Enrolling an account must not leave the seed sitting in a
        // temp file or a thumbnail cache
        // (Docs/UltraAuthenticator/UltraAuthenticator-Investigation.md §2.2c).
        //
        // `stride` is the byte offset between row starts; pass 0 for tightly
        // packed rows. Rows are top-to-bottom. The buffer is only read.
        // Empty result and empty `errorMessage` when the pixels hold no code;
        // the reason in `errorMessage` only when the scan could not run
        // (see ScanQRCodeFile).
        //
        // Note this takes raw pixels rather than a UCImage: UCImageRaster is
        // declared in a backend-specific header (libspecific/Cairo), so a
        // public plugin API cannot name it without pulling a backend type into
        // its surface and breaking the non-Cairo platforms.
        std::vector<QRScanResult> ScanQRCodeImage(const std::uint8_t* pixels,
                                                  int width, int height,
                                                  int stride,
                                                  QRPixelFormat format,
                                                  std::string* errorMessage = nullptr);

        // Convenience for the camera path: UCVideoFrame is RGBA32 with its own
        // stride, which is exactly what the preview callback delivers.
        std::vector<QRScanResult> ScanQRCodeImage(const UCVideoFrame& frame,
                                                  std::string* errorMessage = nullptr);

        // Decodes the QR codes of a still picture - one a person opened,
        // dropped or pasted - trying harder than the scans above, which are
        // made for a camera that hands over the next frame a moment later.
        // A small picture is enlarged and a large photo brought down (and
        // read again larger when that finds nothing); each size is read
        // against its local brightness, so uneven light and a grey print do
        // not matter, then as light on dark, then in the other ways that
        // cost more than they find. What is transparent is read as paper.
        //
        // QR codes only: `type` is always "QR-Code". The polygons are in the
        // picture's own pixels. A picture of 12 megapixels with no code in
        // it takes up to a second, so call this off the UI thread; it draws
        // the picture itself, which must not be loading or changing
        // meanwhile. Empty result and `errorMessage` as ScanQRCodeFile.
        std::vector<QRScanResult> ScanQRCodePicture(UCImage& picture,
                                                    std::string* errorMessage = nullptr);

        bool IsDecoderAvailable();

        std::string CreateURLContent(const std::string& url);
        std::string CreateEmailContent(const std::string& email,
                                       const std::string& subject = "",
                                       const std::string& body    = "");
        std::string CreateSMSContent(const std::string& phone,
                                     const std::string& message = "");
        std::string CreateTelContent(const std::string& phone);
        std::string CreateWiFiContent(const std::string& ssid,
                                      const std::string& password,
                                      const std::string& security = "WPA",
                                      bool hidden = false);
        std::string CreateVCardContent(const std::string& name,
                                       const std::string& phone,
                                       const std::string& email = "");
        std::string CreateGeoContent(double latitude, double longitude);

        bool IsNumeric(const std::string& text);
        bool IsAlphanumeric(const std::string& text);
    }

    class UltraCanvasQRCode : public UltraCanvasUIElement {
    public:
        UltraCanvasQRCode(const std::string& identifier = "QRCode",
                          int x = 0, int y = 0, int w = 200, int h = 200);
        ~UltraCanvasQRCode() override = default;

        void SetContent(const std::string& text);
        const std::string& GetContent() const { return content_; }

        void SetGeneratorConfig(const QRGeneratorConfig& cfg);
        const QRGeneratorConfig& GetGeneratorConfig() const { return config_; }

        void SetStyleConfig(const QRStyleConfig& style);
        const QRStyleConfig& GetStyleConfig() const { return config_.style; }

        void SetErrorCorrection(QRErrorCorrection level);
        void SetEncodingMode(QREncodingMode mode);
        void SetMinMaxVersion(int minVer, int maxVer);

        void SetPointStyle(QRPointStyle s);
        void SetFinderStyle(QRFinderStyle s);
        void SetModuleRoundness(float r);
        void SetModuleScale(float s);
        void SetQuietZoneModules(int modules);

        void SetForegroundColor(const Color& c);
        void SetBackgroundColor(const Color& c);
        void SetFinderColor(const Color& c);
        void SetGradient(QRGradientType type, const Color& start, const Color& end);
        void ClearGradient();

        void SetLogo(std::shared_ptr<UCImage> logo, float scale = 0.20f);
        void SetLogoStyle(QRLogoStyle s);
        void ClearLogo();

        const QRCodeData& GetQRData() const { return data_; }
        bool IsValid() const { return data_.valid; }
        int  GetVersion() const { return data_.version; }
        int  GetModuleCount() const { return data_.size; }
        const std::string& GetErrorMessage() const { return data_.errorMessage; }

        bool ExportToSVG(const std::string& filename, int moduleSize = 10);
        bool ExportToImage(const std::string& filename,
                           QRImageFormat format,
                           int moduleSize = 10,
                           std::string* errorMessage = nullptr);
        // Written as the picture type the name ends in - any type
        // UltraCanvasFileLoader writes (CanSaveImage: PNG, JPEG, WebP, QOI,
        // ICO, TIFF ...), scan-friendly black on white. An application's Save
        // dialog offers them with UltraCanvasFileLoader::AddImageSaveTypes.
        bool ExportToImage(const std::string& filename,
                           int moduleSize = 10,
                           std::string* errorMessage = nullptr);

        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

    private:
        void Regenerate();
        void EnsureFresh();
        bool WriteImage(const std::string& outPath, int moduleSize, std::string* errorMessage);

        void   ApplyDataPaint(IRenderContext* ctx, const Rect2Df& qrRect);
        void   ApplyFinderPaint(IRenderContext* ctx);
        Color  ResolveFinderColor() const;

        void   DrawModule(IRenderContext* ctx,
                          const Rect2Df& cell,
                          QRPointStyle style) const;
        void   DrawFinder(IRenderContext* ctx,
                          const Rect2Df& rect,
                          QRFinderStyle style) const;
        void   DrawLogo(IRenderContext* ctx, const Rect2Df& qrRect) const;

        static bool IsFinderCell(int x, int y, int size);

    private:
        std::string        content_;
        QRGeneratorConfig  config_;
        QRCodeData         data_;
        bool               dirty_ = true;
    };

} // namespace UltraCanvas
