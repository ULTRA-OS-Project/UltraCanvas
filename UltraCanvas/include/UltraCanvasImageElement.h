// include/UltraCanvasImageElement.h
// Image display component with loading, caching, and transformation support
// Version: 1.13.0 - a press the image does not use (not clickable, not draggable, no
//                  context menu) goes on to its parent: a picture inside a card or a row
//                  no longer swallows the click meant for it
// Version: 1.12.0 - SetMaskColor: the picture drawn as a mask in one colour (its alpha kept), so a black
//                  line icon can be shown in the theme's ink; SetTintColor keeps its multiply
// Version: 1.11.0 - LoadFromPixmap: a picture already made (a file's icon or thumbnail)
// Version: 1.10.0 - onContextMenu: a right-click on the image (it no longer counts as a click)
// Version: 1.9.0 - SetBoxAspectRatio: the shape the box keeps when its height
//                  follows its width (an <img> with width and height)
// Version: 1.8.0 - an image to screen readers (name it with SetAccessibleName)
// Version: 1.6.0 - onHoverEnter / onHoverLeave
// Version: 1.5.0 - SetHeightFollowsWidth: a set width scales the height both ways
// Version: 1.4.0 - ImagePosition moved to UltraCanvasCommonTypes.h (FitImageRect)
// Version: 1.3.0 - SetImageRepeat: the image tiles across the element (either axis)
// Version: 1.2.0 - SetImagePosition: where the fitted image sits in the element
// Last Modified: 2026-12-13
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasImageAnimation.h"
#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <fstream>
#include <iostream>

namespace UltraCanvas {

// ===== IMAGE SCALING MODES =====
//enum class ImageScaleMode {
//    NoScale,           // No scaling - original size
//    Stretch,        // Stretch to fit bounds (may distort)
//    Uniform,        // Scale uniformly to fit (maintain aspect ratio)
//    UniformToFill,  // Scale uniformly to fill (may crop)
//    Center,         // Center image without scaling
//    Tile            // Tile image to fill bounds
//};

// ===== IMAGE LOADING STATE =====
enum class ImageLoadState {
    NotLoaded,
    Loading,
    Loaded,
    Failed
};

// ImagePosition / ImageAxisPosition and FitImageRect live in
// UltraCanvasCommonTypes.h (the label's in-text images use them too).

// ===== IMAGE ELEMENT COMPONENT =====
class UltraCanvasImageElement : public UltraCanvasUIElement {
private:
    // Image source
    std::shared_ptr<UCImage> loadedImage;
    // A picture handed over already drawn (LoadFromPixmap): shown in place
    // of loadedImage, scaled to the box like it.
    std::shared_ptr<UCPixmap> pixmapSource;
    ImageLoadState loadState = ImageLoadState::NotLoaded;
    
    // Display properties
    ImageFitMode fitMode = ImageFitMode::Contain;
    ImagePosition imagePosition;   // centred unless set
    bool heightFollowsWidth = false;  // see SetHeightFollowsWidth
    float boxAspectRatio = 0.f;       // see SetBoxAspectRatio (0: the picture's)
    bool hoverNotified = false;       // onHoverEnter sent, onHoverLeave not yet
    bool repeatX = false;           // tile across / down the element
    bool repeatY = false;
    Color tintColor = Colors::White;
    Color maskColor = Colors::Transparent;   // see SetMaskColor
    float opacity = 1.0f;
    bool smoothScaling = true;
    
    // Transform properties
    float rotation = 0.0f;
    Point2Dd scale = Point2Dd(1.0f, 1.0f);
    Point2Dd offset = Point2Dd(0.0f, 0.0f);
    
    // Interaction
    bool clickable = false;
    bool draggable = false;
    Point2Di dragStartPos;
    bool isDragging = false;
    bool pressTaken = false;   // this image used the press, so the release is its own too
    
    // Error handling
    std::string errorMessage;
    bool showErrorPlaceholder = true;
    Color errorColor = Color(200, 200, 200);
    
    // Performance
    bool cacheEnabled = true;
    bool asyncLoading = false;

    // Animation (GIF / animated WebP). Frames come from the loaded image's
    // shared UCImageAnimation; the controller paces them on the app timer.
    UCImageAnimationController animator;
    bool animationEnabled = true;

public:
    // ===== ACCESSIBILITY =====
    // An image; describe it with SetAccessibleName() (its alt text).
    AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Image; }

    // ===== EVENTS =====
    std::function<void()> onImageLoaded;
    std::function<void(const std::string&)> onImageLoadFailed;
    std::function<void()> onClick;
    // The pointer came onto / left the image (a linked picture tells the
    // status line where it goes).
    std::function<void()> onHoverEnter;
    std::function<void()> onHoverLeave;
    // A right-click on the image: the host shows its menu (a linked picture's
    // Copy link). A right-click never runs onClick.
    std::function<void(const UCEvent&)> onContextMenu;
    std::function<void(const Point2Di&)> onImageDragged;
    
    // ===== CONSTRUCTOR =====
    UltraCanvasImageElement(const std::string& identifier,
                           float x, float y, float w, float h);

    UltraCanvasImageElement(const std::string& identifier,
                            float w, float h);

    UltraCanvasImageElement(const std::string& identifier = "ImageElement");

    // ===== IMAGE LOADING =====
    // Both return true when the element now shows a valid image, and fire
    // onImageLoaded (success) or onImageLoadFailed (failure) before returning.
    // LoadFromImage takes an already decoded image (UCImage::LoadFromMemory):
    // one whose decode failed counts as a failure; a null or empty image just
    // clears the element, firing neither callback.
    bool LoadFromFile(const std::string& filePath, bool forceLoad = false);
    bool LoadFromImage(std::shared_ptr<UCImage> img);
    // A picture already made - a file's icon or thumbnail
    // (LoadHostFileIconPixmap, RenderFileThumbnail) - shown as it is,
    // fitted to the box like a loaded image. Null clears the element.
    // Fires onImageLoaded for a picture, neither callback for null.
    bool LoadFromPixmap(std::shared_ptr<UCPixmap> pixmap);

    // Human-readable reason for the most recent failed load (e.g. the file was
    // locked, missing, or the format is unsupported). Empty on success.
    const std::string& GetLastError() const { return errorMessage; }

    // ===== IMAGE PROPERTIES =====
    void SetFitMode(ImageFitMode mode) { fitMode = mode; RequestRedraw(); }
    
    ImageFitMode GetFitMode() const { return fitMode; }
    // Where the fitted image sits in the element (default: centred).
    void SetImagePosition(const ImagePosition& position) { imagePosition = position; RequestRedraw(); }
    const ImagePosition& GetImagePosition() const { return imagePosition; }
    // Tile the image across (x) and / or down (y) the element - CSS
    // background-repeat. The tiles line up on the one ImageDrawRect places,
    // at the fitted size; one pattern fill draws them all, so a 1-pixel strip
    // repeated across a large box costs the same as one picture.
    void SetImageRepeat(bool x, bool y) { repeatX = x; repeatY = y; RequestRedraw(); }
    // CSS replaced-element sizing: with a width and no height, the height is
    // the picture's at that width - larger as well as smaller (an HTML <img
    // width="800"> of a 400x200 picture is 800x400). Off by default: the
    // element then only shrinks its height with a narrower width and keeps
    // the picture's own height otherwise.
    void SetHeightFollowsWidth(bool follows) { heightFollowsWidth = follows; InvalidateLayout(); }
    bool GetHeightFollowsWidth() const { return heightFollowsWidth; }
    // The shape (width / height) the element keeps while its height follows
    // its width, instead of the picture's own; 0, the default, is the
    // picture's. An HTML <img width="101" height="37"> keeps 101:37 when a
    // narrower column shrinks it, rather than getting narrower at its full
    // height - which, drawn with ImageFitMode::Fill, squeezed the picture.
    void SetBoxAspectRatio(float widthOverHeight) {
        boxAspectRatio = widthOverHeight > 0.f ? widthOverHeight : 0.f;
        InvalidateLayout();
    }
    float GetBoxAspectRatio() const { return boxAspectRatio; }
    bool GetImageRepeatX() const { return repeatX; }
    bool GetImageRepeatY() const { return repeatY; }
    // The rectangle (element-local) the image is drawn into for the current
    // fit mode and position; it may reach past the content box (Cover,
    // NoScale), which clips it. Empty without an image.
    Rect2Df ImageDrawRect() const;
    // Multiplies the picture's colours by `color`: white, the default, leaves
    // it as it is, (255, 0, 0) keeps only its red. The colour's alpha sets the
    // strength. Drawn with render-context groups (the Cairo context has them);
    // a context without groups draws the picture untinted.
    void SetTintColor(const Color& color) { tintColor = color; RequestRedraw(); }
    // Draws the picture as a mask in `color`: every pixel takes the colour,
    // at the picture's own alpha (times the colour's), so a black line icon
    // shows in the theme's ink - lighter than it is, which a multiplying
    // tint cannot do. Colors::Transparent, the default, draws the picture in
    // its own colours. Wins over SetTintColor. Drawn with render-context
    // groups like the tint; a context without groups draws the picture as
    // it is.
    void SetMaskColor(const Color& color) { maskColor = color; RequestRedraw(); }
    const Color& GetMaskColor() const { return maskColor; }
    bool IsDrawnAsMask() const { return maskColor.a > 0; }
    void SetOpacity(float alpha) { opacity = std::max(0.0f, std::min(1.0f, alpha)); RequestRedraw(); }
    float GetOpacity() const { return opacity; }
    void SetRotation(float degrees) { rotation = degrees; RequestRedraw(); }
    void SetScale(float sx, float sy) {
        scale.x = sx;
        scale.y = sy;
    }
    
    void SetOffset(float ox, float oy) {
        offset.x = ox;
        offset.y = oy;
    }
    
    Point2Di GetImageSize() const {
        if (loadedImage && loadedImage->IsValid()) {
            return Point2Di(loadedImage->GetWidth(), loadedImage->GetHeight());
        }
        return Point2Di(0, 0);
    }
    
//    ImageFormat GetImageFormat() const { return loadedImage.format; }
    //const std::string& GetImagePath() const { return loadedImage.imagePath; }
    
    // ===== ANIMATION (GIF / animated WebP) =====
    // Animated images auto-play as soon as they are loaded. Call
    // SetAnimationEnabled(false) (before or after loading) to show only the
    // first frame instead.
    void SetAnimationEnabled(bool enable);
    bool IsAnimationEnabled() const { return animationEnabled; }
    // True when the loaded image has more than one animation frame.
    bool IsAnimatedImage() const { return loadedImage && loadedImage->IsAnimated(); }
    void PlayAnimation()  { animator.Play(); }
    void PauseAnimation() { animator.Pause(); }
    void StopAnimation()  { animator.Stop(); }     // rewinds to frame 0
    bool IsAnimationPlaying() const { return animator.IsPlaying(); }
    // Direct access for advanced control (frame stepping, loop override,
    // onEnded notification).
    UCImageAnimationController& GetAnimationController() { return animator; }

    // ===== INTERACTION =====
    void SetClickable(bool enable) {
        clickable = enable;
        SetMouseCursor(enable ? UCMouseCursor::Hand : UCMouseCursor::Default);
    }
    
    void SetDraggable(bool enable) { draggable = enable; }
    
    // ===== LAYOUT (CSS Measure/Arrange) =====
    // Content box = the loaded image's natural pixel dimensions (Button pattern).
    // Explicit size / parent stretch still win. The image is drawn from
    // GetLocalBounds() + fitMode, so Arrange has no sub-rects to place.
    Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth,
                              const CSSLayout::LayoutContext& ctx) override;
    void ComputeIntrinsicSizes(const CSSLayout::LayoutContext& ctx) override;
    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

    // ===== RENDERING =====
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

    // ===== EVENT HANDLING =====
    bool OnEvent(const UCEvent& event) override;
    
private:
    // Natural (intrinsic) image size in pixels; {0,0} if no valid image is loaded.
    Size2Df NaturalImageSize() const;
    // The repeating (SetImageRepeat) draw path.
    void DrawRepeatedImage(IRenderContext* ctx, const Rect2Df& contentRect);

    void SetError(const std::string& message);

    // Decode + start (or clear) the frame animation for the loaded image.
    void SetupAnimation();

    void DrawLoadedImage(IRenderContext* ctx);
    // The picture itself (repeated, positioned or fitted), at the current alpha.
    void DrawImageContent(IRenderContext* ctx, const Rect2Df& contentRect);
    bool IsTinted() const;
    void DrawErrorPlaceholder(IRenderContext* ctx);
    void DrawLoadingPlaceholder(IRenderContext* ctx);
    void DrawImagePlaceholder(IRenderContext* ctx, const Rect2Di& rect, const std::string& text,
                              const Color& bgColor = Color(240, 240, 240));

    bool HandleMouseDown(const UCEvent& event);   // true when the press was used
    void HandleMouseMove(const UCEvent& event);
    void HandleMouseUp(const UCEvent& event);
};

// ===== FACTORY FUNCTIONS =====
inline std::shared_ptr<UltraCanvasImageElement> CreateImageElement(
    const std::string& identifier, float x, float y, float w, float h) {
    return UltraCanvasUIElementFactory::Create<UltraCanvasImageElement>(identifier, x, y, w, h);
}

inline std::shared_ptr<UltraCanvasImageElement> CreateImageElement(
        const std::string& identifier, float w = 0, float h = 0) {
    return UltraCanvasUIElementFactory::Create<UltraCanvasImageElement>(identifier, 0, 0, w, h);
}

inline std::shared_ptr<UltraCanvasImageElement> CreateImageFromFile(
    const std::string& identifier, float x, float y, float w, float h, const std::string& imagePath) {
    auto image = CreateImageElement(identifier, x, y, w, h);
    image->LoadFromFile(imagePath);
    return image;
}

// The loader always detects the format from the bytes and takes no hint, so
// `format` is not used; it stays for source compatibility. Bytes that do not
// decode leave the element showing the error placeholder, with the reason in
// GetLastError().
inline std::shared_ptr<UltraCanvasImageElement> CreateImageFromMemory(
    const std::string& identifier, float x, float y, float w, float h,
    const std::vector<uint8_t>& imageData,
    [[maybe_unused]] UCImageLoadFormat format = UCImageLoadFormat::Autodetect) {
    auto image = CreateImageElement(identifier, x, y, w, h);
    auto img = UCImageRaster::LoadFromMemory(imageData);
    image->LoadFromImage(img);
    return image;
}

// ===== CONVENIENCE FUNCTIONS =====
inline std::shared_ptr<UltraCanvasImageElement> CreateScaledImage(
    const std::string& identifier, float x, float y, float w, float h,
    const std::string& imagePath, ImageFitMode fitMode) {
    auto image = CreateImageFromFile(identifier, x, y, w, h, imagePath);
    image->SetFitMode(fitMode);
    return image;
}

inline std::shared_ptr<UltraCanvasImageElement> CreateClickableImage(
    const std::string& identifier, float x, float y, float w, float h,
    const std::string& imagePath, std::function<void()> clickCallback) {
    auto image = CreateImageFromFile(identifier, x, y, w, h, imagePath);
    image->SetClickable(true);
    image->onClick = clickCallback;
    return image;
}

} // namespace UltraCanvas