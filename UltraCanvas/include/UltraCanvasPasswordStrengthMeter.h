// include/UltraCanvasPasswordStrengthMeter.h
// Visual password strength indicator component
// Version: 1.3.0 - the text shows: LayoutBar puts it under the bar where the element is tall enough and
//                  beside the bar where it is not (it was drawn below the element's edge and cut away),
//                  the ring leaves room for the word under it; GetContentHeight; the words in the
//                  person's language; SetStrength sets the word and the colour too
// Version: 1.2.0 - StrengthMeterConfig::FromTheme, ApplyTheme: the meter follows the theme (its track was
//                  near white and its text dark grey under a dark look too)
// Version: 1.1.1 - the usage notes drop the numeric id the factories do not take
// Version: 1.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include <string>
#include <memory>
#include <functional>
#include "UltraCanvasDebug.h"

namespace UltraCanvas {

// ===== STRENGTH METER DISPLAY STYLES =====
    enum class StrengthMeterStyle {
        Bar,            // Horizontal progress bar
        Circular,       // Circular progress indicator
    };

// ===== STRENGTH METER CONFIGURATION =====
    struct StrengthMeterConfig {
        StrengthMeterStyle style = StrengthMeterStyle::Bar;
        bool showLabel = true;                  // Show "Weak", "Strong", etc.
        bool showPercentage = false;            // Show "45%" text
        bool animateTransitions = false;         // Smooth color transitions
        float animationDuration = 0.3f;         // Animation duration in seconds
        int borderRadius = 4;                   // Own corners: the bar's round ends, in pixels
        int height = 8;                         // Height for bar styles

        // Thresholds for strength levels (0-100)
        float veryWeakThreshold = 20.0f;
        float weakThreshold = 40.0f;
        float fairThreshold = 60.0f;
        float goodThreshold = 80.0f;
        float strongThreshold = 95.0f;

        // Custom colors (optional - defaults use ValidationRule::GetPasswordStrengthColor)
        Color veryWeakColor = Color(220, 53, 69);    // Red
        Color weakColor = Color(255, 107, 0);        // Orange
        Color fairColor = Color(255, 193, 7);        // Yellow
        Color goodColor = Color(163, 203, 56);       // Lime
        Color strongColor = Color(40, 167, 69);      // Green
        Color veryStrongColor = Color(25, 135, 84);  // Dark Green
        Color backgroundColor = Color(240, 240, 240); // Empty segment color
        Color textColor = Color(60, 60, 60);         // Label text color

        // The theme's roles: ink for the text; the empty track the default
        // pale grey, turned over to a dark grey under a dark theme, unless
        // the theme names its own ("password-strength.track"). The colours of
        // the strength levels say something and stay. Style, sizes and
        // thresholds are the base's.
        static StrengthMeterConfig FromTheme(const UltraCanvasTheme& theme, const StrengthMeterConfig& base);
        static StrengthMeterConfig FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, StrengthMeterConfig()); }
        static StrengthMeterConfig FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

// ===== WHERE THE BAR AND ITS TEXT GO =====
    // In the element's own coordinates. The label's rectangle is empty when
    // there is no text to show, or no room for it.
    struct StrengthMeterBarLayout {
        Rect2Di bar;
        Rect2Di label;
        bool labelBeside = false;   // right of the bar, not under it
    };

// ===== PASSWORD STRENGTH METER COMPONENT =====
    class UltraCanvasPasswordStrengthMeter : public UltraCanvasUIElement {
    private:
        // Linked input field
        UltraCanvasTextInput* linkedInput = nullptr;
        std::string lastPassword;

        // Strength data
        float currentStrength = 0.0f;
        float displayedStrength = 0.0f;  // For smooth animation
        std::string strengthLabel = "No Password";
        Color currentColor = Color(200, 200, 200);

        // Configuration
        StrengthMeterConfig config;

        // Animation
        std::chrono::steady_clock::time_point animationStartTime;
        float animationStartStrength = 0.0f;
        float animationTargetStrength = 0.0f;
        bool isAnimating = false;

    public:
        // ===== CONSTRUCTOR =====
        UltraCanvasPasswordStrengthMeter(const std::string& id, float x, float y, float w, float h);

        UltraCanvasPasswordStrengthMeter(const std::string& id, float w, float h)
            : UltraCanvasPasswordStrengthMeter(id, -1, -1, w, h) {}

        explicit UltraCanvasPasswordStrengthMeter(const std::string& id)
            : UltraCanvasPasswordStrengthMeter(id, -1, -1, -1, -1) {}

        virtual ~UltraCanvasPasswordStrengthMeter() = default;

        // ===== CONFIGURATION =====
        // A config that chooses a text or a track colour of its own stops the
        // meter following the theme; one that sets only the style, the sizes
        // or the level colours (those two the defaults, or the ones in use)
        // keeps it following, in the theme's colours.
        void SetConfig(const StrengthMeterConfig& newConfig);
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetConfig(StrengthMeterConfig::FromTheme(theme, config)); }

        StrengthMeterConfig GetConfig() const { return config; }

        void SetStyle(StrengthMeterStyle style);

        void SetShowLabel(bool show);

        void SetShowPercentage(bool show);

        void SetAnimationEnabled(bool enabled);

        // ===== SIZE =====
        // The height at which the text ("Weak (45%)") stands under the bar,
        // or under the ring at the element's width: what to give the element
        // where there is room. A lower bar shows its text beside the bar.
        float GetContentHeight() const;

        // The bar and its text in an element of `size`: the two as one block,
        // the text under the bar, where the height allows it; else the text
        // at the right end, `textSize.width` wide, and the bar in what is
        // left. An element too narrow for both keeps the bar alone.
        // `textSize` is the widest text the meter can show, so the bar keeps
        // its length as the word changes; a zero width means no text. Pure.
        static StrengthMeterBarLayout LayoutBar(const Size2Di& size, int barHeight, const Size2Di& textSize);

        // ===== LINK TO TEXT INPUT =====
        void LinkToInput(UltraCanvasTextInput* input);

        void UnlinkInput() {
            linkedInput = nullptr;
        }

        // ===== MANUAL STRENGTH UPDATE =====
        // 0 to 100, with the word and the colour of that strength
        void SetStrength(float strength);

        void UpdateFromPassword(const std::string& password);

        // ===== GETTERS =====
        float GetCurrentStrength() const { return currentStrength; }
        // The level in English ("Weak"), as onStrengthLevelChanged gives it;
        // what is drawn is in the person's language.
        std::string GetStrengthLabel() const { return strengthLabel; }
        Color GetStrengthColor() const { return currentColor; }

        // ===== CALLBACKS =====
        std::function<void(float)> onStrengthChanged;                    // Called when strength changes
        std::function<void(const std::string&)> onStrengthLevelChanged;  // Called when level changes

    protected:
        // ===== CORE RENDERING =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

    private:
        // ===== STRENGTH CALCULATION =====
        void UpdateStrength(const std::string& password);

        void UpdateStrengthValue(float newStrength);

        // ===== ANIMATION =====
        void UpdateAnimation();

        // ===== COLOR HELPER =====
        Color GetColorForStrength(float strength) const;

        // ===== RENDERING STYLES =====
        void DrawBarStyle(IRenderContext* ctx, const Rect2Di& bounds);

        void DrawCircularStyle(IRenderContext* ctx, const Rect2Di& bounds);

        // The text the meter shows for a level: the word, the percentage or both
        std::string DisplayText(const std::string& level, int percent) const;
        // The widest and tallest of the texts it can show, in the font set on ctx
        Size2Di WidestText(IRenderContext* ctx) const;
    };

// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasPasswordStrengthMeter> CreatePasswordStrengthMeter(
            const std::string& id, float x, float y, float w, float h,
            StrengthMeterStyle style = StrengthMeterStyle::Bar) {

        auto meter = std::make_shared<UltraCanvasPasswordStrengthMeter>(id, x, y, w, h);
        meter->SetStyle(style);
        return meter;
    }

    inline std::shared_ptr<UltraCanvasPasswordStrengthMeter> CreateBarStrengthMeter(
            const std::string& id, float x, float y, float w, float h = 20) {
        return CreatePasswordStrengthMeter(id, x, y, w, h, StrengthMeterStyle::Bar);
    }

    inline std::shared_ptr<UltraCanvasPasswordStrengthMeter> CreateCircularStrengthMeter(
            const std::string& id, float x, float y, float size = 80) {
        return CreatePasswordStrengthMeter(id, x, y, size, size, StrengthMeterStyle::Circular);
    }

} // namespace UltraCanvas

/*
=== USAGE EXAMPLES ===

// Create password input
auto passwordInput = CreatePasswordInput("password", 10, 10, 300, 30);

// Create bar-style strength meter: 30 high has the text under the bar, 20 beside it
auto strengthMeter = CreateBarStrengthMeter("strength", 10, 50, 300, 30);
strengthMeter->LinkToInput(passwordInput.get());
strengthMeter->SetShowLabel(true);

// Create circular strength meter
auto circularMeter = CreateCircularStrengthMeter("circular", 320, 10, 80);
circularMeter->LinkToInput(passwordInput.get());

// Custom configuration
StrengthMeterConfig config;
config.style = StrengthMeterStyle::Bar;
config.showLabel = true;
config.showPercentage = true;
config.animateTransitions = true;
strengthMeter->SetConfig(config);

// Callbacks
strengthMeter->onStrengthChanged = [](float strength) {
    debugOutput << "Strength: " << strength << "%" << std::endl;
};

strengthMeter->onStrengthLevelChanged = [](const std::string& level) {
    debugOutput << "Level: " << level << std::endl;
};

window->AddElement(passwordInput.get());
window->AddElement(strengthMeter.get());
*/
