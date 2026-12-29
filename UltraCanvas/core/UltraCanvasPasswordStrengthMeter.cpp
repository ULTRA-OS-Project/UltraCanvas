// core/UltraCanvasPasswordStrengthMeter.cpp
// Visual password strength indicator component
// Version: 1.2.0 - the meter follows the theme
// Version: 1.1.1 - the circle's percentage is centred on its capitals, not its line box
// Version: 1.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraCanvasPasswordStrengthMeter.h"
#include <string>
#include <memory>
#include <functional>

namespace UltraCanvas {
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
        UpdateStrengthValue(strength);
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

    void UltraCanvasPasswordStrengthMeter::DrawBarStyle(IRenderContext *ctx, const Rect2Di &bounds) {
        // Element-local coordinates: the ctx is translated to our origin, so draw
        // against the passed-in local bounds (origin 0,0), not finalBounds.x/y.
        int barHeight = config.height;
        int barY = bounds.y + (bounds.height - barHeight) / 2;

        // Draw background bar
        ctx->SetFillPaint(config.backgroundColor);
        ctx->FillRoundedRectangle({bounds.x, barY, bounds.width, barHeight}, config.borderRadius);

        // Draw strength bar
        int fillWidth = static_cast<int>(bounds.width * (displayedStrength / 100.0f));
        if (fillWidth > 0) {
            ctx->SetFillPaint(currentColor);
            ctx->FillRoundedRectangle({bounds.x, barY, fillWidth, barHeight}, config.borderRadius);
        }

        // Draw label
        if (config.showLabel || config.showPercentage) {
            DrawLabel(ctx, bounds, barY + barHeight + 5);
        }
    }

    void UltraCanvasPasswordStrengthMeter::DrawCircularStyle(IRenderContext *ctx, const Rect2Di &bounds) {
        // Element-local coordinates (ctx is translated to our origin).
        double centerX = bounds.x + bounds.width / 2;
        double centerY = bounds.y + bounds.height / 2;
        double radius = std::min(bounds.width, bounds.height) / 2 - 5;

        // Draw background circle
        ctx->SetStrokePaint(config.backgroundColor);
        ctx->SetStrokeWidth(8.0f);
        ctx->DrawCircle({centerX, centerY}, radius);

        // Draw strength arc
        if (displayedStrength > 0) {
            ctx->SetStrokePaint(currentColor);
            double angle = (displayedStrength / 100.0f) * 360.0f;
            ctx->Arc(centerX, centerY, radius, (M_PI / 180) * -90.0f, M_PI / 180 * (-90.0f + angle));
            ctx->Stroke();
        }

        // Draw percentage in center
        if (config.showPercentage) {
            ctx->SetTextPaint(config.textColor);
            ctx->SetFontSize(14);
            ctx->SetFontWeight(FontWeight::Bold);
            std::string percentText = std::to_string(static_cast<int>(currentStrength)) + "%";
            Size2Di textSize = ctx->GetTextLineDimensions(percentText);
            // Centred on its capitals (digits stand as tall), not its line box.
            const int textY = ctx->TextTopCentredOnCaps(Rect2Dd(centerX - radius, centerY - radius, 2 * radius, 2 * radius));
            ctx->DrawText(percentText, Point2Dd(centerX - textSize.width / 2, textY));
        }

        // Draw label below
        if (config.showLabel) {
            ctx->SetFontSize(10);
            ctx->SetFontWeight(FontWeight::Normal);
            int labelWidth = ctx->GetTextLineWidth(strengthLabel);
            ctx->DrawText(strengthLabel, Point2Dd(centerX - labelWidth / 2, centerY + radius + 5));
        }
    }

    void UltraCanvasPasswordStrengthMeter::DrawLabel(IRenderContext *ctx, const Rect2Di &bounds, int y) {
        ctx->SetTextPaint(config.textColor);
        ctx->SetFontSize(11);

        std::string displayText;
        if (config.showLabel && config.showPercentage) {
            displayText = strengthLabel + " (" + std::to_string(static_cast<int>(currentStrength)) + "%)";
        } else if (config.showLabel) {
            displayText = strengthLabel;
        } else if (config.showPercentage) {
            displayText = std::to_string(static_cast<int>(currentStrength)) + "%";
        }

        if (!displayText.empty()) {
            int textWidth = ctx->GetTextLineWidth(displayText);
            ctx->DrawText(displayText, Point2Dd (bounds.x + static_cast<double>(bounds.width - textWidth) / 2.0, y));
        }
    }
}
