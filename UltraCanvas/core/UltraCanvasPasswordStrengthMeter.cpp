// core/UltraCanvasPasswordStrengthMeter.cpp
// Visual password strength indicator component
// Version: 1.3.0 - the text of the bar and of the ring is drawn inside the element, in the person's language
// Version: 1.2.0 - the meter follows the theme
// Version: 1.1.1 - the circle's percentage is centred on its capitals, not its line box
// Version: 1.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraCanvasPasswordStrengthMeter.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>
#include <string>
#include <memory>
#include <functional>

namespace UltraCanvas {
    namespace {
        constexpr double kBarFontSize = 11.0;      // the text of the bar
        constexpr double kRingFontSize = 10.0;     // the word under the ring
        constexpr int kTextGapBelow = 4;           // bar or ring to the text under it
        constexpr int kTextGapBeside = 8;          // bar to the text beside it
        constexpr int kShortestBar = 40;           // a bar shorter than this shows no strength
        constexpr float kRingStroke = 8.0f;

        // The height of a line of the bundled font, before a render context
        // can measure one (GetContentHeight).
        int LineHeightOf(double fontSize) { return static_cast<int>(std::ceil(fontSize * 1.4)); }

        // Every level the meter can be at, as GetStrengthLabel gives it.
        const char* const kLevels[] = {"No Password", "Very Weak", "Weak", "Fair", "Good", "Strong", "Very Strong"};

        // A level in the person's language: the English is what the getter,
        // the callback and the code that compares them hold.
        std::string LocalLevel(const std::string& level) {
            if (level == "No Password") return TrC("password strength", "No Password");
            if (level == "Very Weak") return TrC("password strength", "Very Weak");
            if (level == "Weak") return TrC("password strength", "Weak");
            if (level == "Fair") return TrC("password strength", "Fair");
            if (level == "Good") return TrC("password strength", "Good");
            if (level == "Strong") return TrC("password strength", "Strong");
            if (level == "Very Strong") return TrC("password strength", "Very Strong");
            return level;
        }
    }

    StrengthMeterConfig StrengthMeterConfig::FromTheme(const UltraCanvasTheme& theme, const StrengthMeterConfig& base) {
        StrengthMeterConfig c = base;
        c.textColor = theme.roles.ink;
        // From the default, not from the base: a base that already took a
        // dark theme's track would be turned over a second time.
        c.backgroundColor = theme.Role("password-strength.track", theme.ForThisLook(StrengthMeterConfig().backgroundColor));
        return c;
    }

    UltraCanvasPasswordStrengthMeter::UltraCanvasPasswordStrengthMeter(const std::string &id, float x, float y,
                                                                       float w, float h)
            : UltraCanvasUIElement(id, x, y, w, h) {
        animationStartTime = std::chrono::steady_clock::now();
        ApplyThemeIfFollowing();
    }

    void UltraCanvasPasswordStrengthMeter::SetConfig(const StrengthMeterConfig &newConfig) {
        const bool byHand = !IsApplyingTheme();
        if (byHand) {
            // Whether a colour the theme sets was chosen: neither the struct's
            // default (a config made to set the style) nor the one in use (a
            // config read with GetConfig and changed elsewhere).
            const StrengthMeterConfig stock;
            auto chosen = [](const Color& given, const Color& inUse, const Color& byDefault) {
                return given != inUse && given != byDefault;
            };
            if (chosen(newConfig.textColor, config.textColor, stock.textColor) ||
                chosen(newConfig.backgroundColor, config.backgroundColor, stock.backgroundColor)) {
                StyleSetByHand();
            }
        }
        config = newConfig;
        if (byHand) ApplyThemeIfFollowing();   // the theme's colours over the new config's defaults
        RequestRedraw();
    }

    void UltraCanvasPasswordStrengthMeter::SetStyle(StrengthMeterStyle style) {
        config.style = style;
        RequestRedraw();
    }

    void UltraCanvasPasswordStrengthMeter::SetShowLabel(bool show) {
        config.showLabel = show;
        RequestRedraw();
    }

    void UltraCanvasPasswordStrengthMeter::SetShowPercentage(bool show) {
        config.showPercentage = show;
        RequestRedraw();
    }

    void UltraCanvasPasswordStrengthMeter::SetAnimationEnabled(bool enabled) {
        config.animateTransitions = enabled;
    }

    void UltraCanvasPasswordStrengthMeter::LinkToInput(UltraCanvasTextInput *input) {
        linkedInput = input;
        if (linkedInput) {
            UpdateStrength(linkedInput->GetText());
            // Refresh live as the user types. The input only redraws itself on edit,
            // so hook its text-changed callback to update (and redraw) this meter too.
            // Chain any existing callback so we don't clobber it.
            auto prev = linkedInput->onTextChanged;
            linkedInput->onTextChanged = [this, prev](const std::string &password) {
                if (prev) prev(password);
                UpdateFromPassword(password);
            };
        }
    }

    void UltraCanvasPasswordStrengthMeter::SetStrength(float strength) {
        strength = std::clamp(strength, 0.0f, 100.0f);
        const std::string level = ValidationRule::GetPasswordStrengthLevel(strength);
        const bool levelChanged = level != strengthLabel;
        strengthLabel = level;
        currentColor = GetColorForStrength(strength);
        UpdateStrengthValue(strength);
        if (levelChanged) {
            RequestRedraw();   // the word can change while the value does not
            if (onStrengthLevelChanged) onStrengthLevelChanged(strengthLabel);
        }
    }

    void UltraCanvasPasswordStrengthMeter::UpdateFromPassword(const std::string &password) {
        UpdateStrength(password);
    }

    void UltraCanvasPasswordStrengthMeter::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        // Externally sized for now (explicit size or parent stretch); the base block
        // block measure sizes us. TODO: implement MeasureOwnContent for intrinsic sizing.
        Rect2Di bounds = GetLocalBounds();

        // Update animation
        if (isAnimating) {
            UpdateAnimation();
        }

        // Update from linked input if connected
        if (linkedInput) {
            std::string currentPassword = linkedInput->GetText();
            if (currentPassword != lastPassword) {
                UpdateStrength(currentPassword);
                lastPassword = currentPassword;
            }
        }

        // Render based on style
        switch (config.style) {
            case StrengthMeterStyle::Bar:
                DrawBarStyle(ctx, bounds);
                break;
            case StrengthMeterStyle::Circular:
                DrawCircularStyle(ctx, bounds);
                break;
        }
    }

    void UltraCanvasPasswordStrengthMeter::UpdateStrength(const std::string &password) {
        if (password.empty()) {
            UpdateStrengthValue(0.0f);
            strengthLabel = "No Password";
            return;
        }

        // Calculate strength using ValidationRule helper
        float newStrength = ValidationRule::CalculatePasswordStrength(password);
        UpdateStrengthValue(newStrength);

        // Update label
        strengthLabel = ValidationRule::GetPasswordStrengthLevel(newStrength);

        // Get color
        currentColor = GetColorForStrength(newStrength);

        // Trigger callback
        if (onStrengthLevelChanged) {
            onStrengthLevelChanged(strengthLabel);
        }
    }

    void UltraCanvasPasswordStrengthMeter::UpdateStrengthValue(float newStrength) {
        if (currentStrength == newStrength) return;

        if (config.animateTransitions) {
            // Start animation
            animationStartStrength = displayedStrength;
            animationTargetStrength = newStrength;
            animationStartTime = std::chrono::steady_clock::now();
            isAnimating = true;
        } else {
            displayedStrength = newStrength;
        }

        currentStrength = newStrength;
        RequestRedraw();

        if (onStrengthChanged) {
            onStrengthChanged(newStrength);
        }
    }

    void UltraCanvasPasswordStrengthMeter::UpdateAnimation() {
        auto now = std::chrono::steady_clock::now();
        float elapsed = std::chrono::duration<float>(now - animationStartTime).count();
        float progress = elapsed / config.animationDuration;

        if (progress >= 1.0f) {
            displayedStrength = animationTargetStrength;
            isAnimating = false;
        } else {
            // Smooth easing function (ease-out)
            float eased = 1.0f - std::pow(1.0f - progress, 3.0f);
            displayedStrength = animationStartStrength +
                                (animationTargetStrength - animationStartStrength) * eased;
            RequestRedraw();
        }
    }

    Color UltraCanvasPasswordStrengthMeter::GetColorForStrength(float strength) const {
        if (strength < config.veryWeakThreshold) return config.veryWeakColor;
        if (strength < config.weakThreshold) return config.weakColor;
        if (strength < config.fairThreshold) return config.fairColor;
        if (strength < config.goodThreshold) return config.goodColor;
        if (strength < config.strongThreshold) return config.strongColor;
        return config.veryStrongColor;
    }

    std::string UltraCanvasPasswordStrengthMeter::DisplayText(const std::string& level, int percent) const {
        const std::string number = std::to_string(percent) + "%";
        if (config.showLabel && config.showPercentage) return LocalLevel(level) + " (" + number + ")";
        if (config.showLabel) return LocalLevel(level);
        return config.showPercentage ? number : std::string();
    }

    Size2Di UltraCanvasPasswordStrengthMeter::WidestText(IRenderContext* ctx) const {
        Size2Di widest{0, 0};
        if (!config.showLabel && !config.showPercentage) return widest;
        for (const char* level : kLevels) {
            const Size2Di size = ctx->GetTextLineDimensions(DisplayText(level, 100));
            widest.width = std::max(widest.width, size.width);
            widest.height = std::max(widest.height, size.height);
            if (!config.showLabel) break;   // the percentage alone: one text
        }
        return widest;
    }

    StrengthMeterBarLayout UltraCanvasPasswordStrengthMeter::LayoutBar(const Size2Di& size, int barHeight,
                                                                       const Size2Di& textSize) {
        StrengthMeterBarLayout layout;
        layout.bar = Rect2Di(0, (size.height - barHeight) / 2, size.width, barHeight);
        if (textSize.width <= 0) return layout;
        const int block = barHeight + kTextGapBelow + textSize.height;
        if (size.height >= block) {
            layout.bar.y = (size.height - block) / 2;
            layout.label = Rect2Di(0, layout.bar.y + barHeight + kTextGapBelow, size.width, textSize.height);
        } else if (size.width - textSize.width - kTextGapBeside >= kShortestBar) {
            layout.labelBeside = true;
            layout.bar.width = size.width - textSize.width - kTextGapBeside;
            layout.label = Rect2Di(size.width - textSize.width, 0, textSize.width, size.height);
        }
        return layout;
    }

    float UltraCanvasPasswordStrengthMeter::GetContentHeight() const {
        if (config.style == StrengthMeterStyle::Circular) {
            const float ring = GetBounds().width;
            return config.showLabel ? ring + kTextGapBelow + LineHeightOf(kRingFontSize) : ring;
        }
        if (!config.showLabel && !config.showPercentage) return static_cast<float>(config.height);
        return static_cast<float>(config.height + kTextGapBelow + LineHeightOf(kBarFontSize));
    }

    void UltraCanvasPasswordStrengthMeter::DrawBarStyle(IRenderContext *ctx, const Rect2Di &bounds) {
        // Element-local coordinates: the ctx is translated to our origin, so draw
        // against the passed-in local bounds (origin 0,0), not finalBounds.x/y.
        ctx->SetFontSize(kBarFontSize);
        ctx->SetFontWeight(FontWeight::Normal);
        const StrengthMeterBarLayout layout =
                LayoutBar(Size2Di(bounds.width, bounds.height), config.height, WidestText(ctx));
        const Rect2Di bar(bounds.x + layout.bar.x, bounds.y + layout.bar.y, layout.bar.width, layout.bar.height);

        // Draw background bar
        ctx->SetFillPaint(config.backgroundColor);
        ctx->FillRoundedRectangle(bar, config.borderRadius);

        // Draw strength bar
        int fillWidth = static_cast<int>(bar.width * (displayedStrength / 100.0f));
        if (fillWidth > 0) {
            ctx->SetFillPaint(currentColor);
            ctx->FillRoundedRectangle({bar.x, bar.y, fillWidth, bar.height}, config.borderRadius);
        }

        // Draw the text: under the bar centred on it, beside it from a fixed
        // left edge, so it does not move as the word changes
        if (layout.label.width <= 0) return;
        const std::string text = DisplayText(strengthLabel, static_cast<int>(currentStrength));
        const Rect2Dd label(bounds.x + layout.label.x, bounds.y + layout.label.y, layout.label.width, layout.label.height);
        ctx->SetTextPaint(config.textColor);
        if (layout.labelBeside) {
            ctx->DrawText(text, Point2Dd(label.x, ctx->TextTopCentredOnCaps(label)));
        } else {
            const int textWidth = ctx->GetTextLineWidth(text);
            ctx->DrawText(text, Point2Dd(label.x + (label.width - textWidth) / 2.0, label.y));
        }
    }

    void UltraCanvasPasswordStrengthMeter::DrawCircularStyle(IRenderContext *ctx, const Rect2Di &bounds) {
        // Element-local coordinates (ctx is translated to our origin). The
        // ring and the word under it are one block in the element: a square
        // element has a ring as much smaller as the word needs.
        ctx->SetFontSize(kRingFontSize);
        ctx->SetFontWeight(FontWeight::Normal);
        const std::string word = config.showLabel ? LocalLevel(strengthLabel) : std::string();
        Size2Di wordSize = word.empty() ? Size2Di(0, 0) : ctx->GetTextLineDimensions(word);
        double wordFont = kRingFontSize;
        if (wordSize.width > bounds.width && bounds.width > 0) {
            // A longer word than the ring is wide ("No Password" in some languages)
            wordFont = std::max(7.0, kRingFontSize * bounds.width / wordSize.width);
            ctx->SetFontSize(wordFont);
            wordSize = ctx->GetTextLineDimensions(word);
        }
        const int wordBlock = word.empty() ? 0 : kTextGapBelow + wordSize.height;
        const int ring = std::max(0, std::min(bounds.width, bounds.height - wordBlock));
        const double top = bounds.y + (bounds.height - ring - wordBlock) / 2;
        const double centerX = bounds.x + bounds.width / 2.0;
        const double centerY = top + ring / 2.0;
        const double radius = std::max(1.0, ring / 2.0 - kRingStroke / 2.0);

        // Draw background circle
        ctx->SetStrokePaint(config.backgroundColor);
        ctx->SetStrokeWidth(kRingStroke);
        ctx->DrawCircle({centerX, centerY}, radius);

        // Draw strength arc
        if (displayedStrength > 0) {
            ctx->SetStrokePaint(currentColor);
            double angle = (displayedStrength / 100.0f) * 360.0f;
            ctx->Arc(centerX, centerY, radius, (M_PI / 180) * -90.0f, M_PI / 180 * (-90.0f + angle));
            ctx->Stroke();
        }

        ctx->SetTextPaint(config.textColor);

        // Draw the word below
        if (!word.empty()) {
            ctx->SetFontSize(wordFont);
            ctx->DrawText(word, Point2Dd(centerX - wordSize.width / 2.0, top + ring + kTextGapBelow));
        }

        // Draw percentage in center, smaller where the ring is
        if (config.showPercentage) {
            ctx->SetFontSize(std::clamp(radius * 0.55, 8.0, 14.0));
            ctx->SetFontWeight(FontWeight::Bold);
            std::string percentText = std::to_string(static_cast<int>(currentStrength)) + "%";
            Size2Di textSize = ctx->GetTextLineDimensions(percentText);
            // Centred on its capitals (digits stand as tall), not its line box.
            const int textY = ctx->TextTopCentredOnCaps(Rect2Dd(centerX - radius, centerY - radius, 2 * radius, 2 * radius));
            ctx->DrawText(percentText, Point2Dd(centerX - textSize.width / 2.0, textY));
        }
    }
}
