// core/UltraCanvasPasswordRuleLegend.cpp
// Interactive password requirements checklist component
// Version: 1.4.0 - the legend follows the theme
// Version: 1.3.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#include "UltraCanvasPasswordRuleLegend.h"
#include "UltraCanvasDrawnMarks.h"
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <chrono>

namespace UltraCanvas {

    namespace {
        // A rule's icon in a `size` box whose left edge is `left`, centred
        // on the capitals of the 12 px rule text drawn at `textTop`. The
        // ticks, crosses and circles a legend is given (its defaults "✓" and
        // "✗" among them) are drawn: the bundled UI font has none of them,
        // and where no fallback font has one either it shows as a hex box.
        // Any other string is drawn as text.
        void DrawRuleIcon(IRenderContext* ctx, const std::string& icon, double left, double textTop,
                          int size, const Color& color) {
            FontStyle ruleFont;
            ruleFont.fontSize = 12;
            const Point2Dd centre(left + size / 2.0, textTop + ctx->GetCapCentreOffset(ruleFont));
            if (icon == "\xE2\x9C\x93" || icon == "\xE2\x9C\x94") {             // ✓ ✔
                DrawTickMark(ctx, centre, size, color);
            } else if (icon == "\xE2\x9C\x97" || icon == "\xE2\x9C\x98" ||      // ✗ ✘
                       icon == "\xE2\x9C\x95" || icon == "\xC3\x97") {           // ✕ ×
                DrawCrossMark(ctx, centre, size, color);
            } else if (icon == "\xE2\x97\x8B") {                                  // ○
                ctx->PushState();
                ctx->SetStrokePaint(color);
                ctx->SetStrokeWidth(1.5);
                ctx->DrawCircle(centre, size * 0.3);
                ctx->PopState();
            } else if (icon == "\xE2\x97\x8F") {                                  // ●
                ctx->PushState();
                ctx->SetFillPaint(color);
                ctx->FillCircle(centre, size * 0.3);
                ctx->PopState();
            } else {
                ctx->SetTextPaint(color);
                ctx->SetFontSize(size);
                ctx->DrawText(icon, Point2Dd(left, textTop - (size - 12)));
            }
        }
    }

    PasswordRuleLegendConfig PasswordRuleLegendConfig::FromTheme(const UltraCanvasTheme& theme,
                                                                 const PasswordRuleLegendConfig& base) {
        PasswordRuleLegendConfig c = base;
        const ThemeRoles& r = theme.roles;
        c.textColor = r.ink;
        c.metColor = theme.Role("password-rule.met", base.metColor);
        c.unmetColor = theme.Role("password-rule.unmet", r.danger);
        return c;
    }

    UltraCanvasPasswordRuleLegend::UltraCanvasPasswordRuleLegend(const std::string &id, float x, float y, float w,
                                                                 float h)
            : UltraCanvasUIElement(id, x, y, w, h) {
        lastUpdateTime = std::chrono::steady_clock::now();
        SetupDefaultRules();
        ApplyThemeIfFollowing();
    }

    void UltraCanvasPasswordRuleLegend::SetConfig(const PasswordRuleLegendConfig &newConfig) {
        const bool byHand = !IsApplyingTheme();
        if (byHand) {
            // Whether a colour the theme sets was chosen: neither the struct's
            // default (a config made to set the style) nor the one in use (a
            // config read with GetConfig and changed elsewhere).
            const PasswordRuleLegendConfig stock;
            auto chosen = [](const Color& given, const Color& inUse, const Color& byDefault) {
                return given != inUse && given != byDefault;
            };
            if (chosen(newConfig.textColor, config.textColor, stock.textColor) ||
                chosen(newConfig.unmetColor, config.unmetColor, stock.unmetColor)) {
                StyleSetByHand();
            }
        }
        config = newConfig;
        if (byHand) ApplyThemeIfFollowing();   // the theme's colours over the new config's defaults
        RequestRedraw();
    }

    void UltraCanvasPasswordRuleLegend::SetStyle(LegendStyle style) {
        config.style = style;
        RequestRedraw();
    }

    void UltraCanvasPasswordRuleLegend::SetShowMetRules(bool show) {
        config.showMetRules = show;
        RequestRedraw();
    }

    void UltraCanvasPasswordRuleLegend::SetAnimationEnabled(bool enabled) {
        config.animateChanges = enabled;
    }

    void UltraCanvasPasswordRuleLegend::ClearRules() {
        rules.clear();
        RequestRedraw();
    }

    void UltraCanvasPasswordRuleLegend::AddRule(const std::string &name, const std::string &displayText,
                                                std::function<bool(const std::string &)> validator) {
        rules.emplace_back(name, displayText, validator);
        RequestRedraw();
    }

    void UltraCanvasPasswordRuleLegend::AddRule(const ValidationRule &validationRule) {
        rules.emplace_back(validationRule.name, validationRule.errorMessage, validationRule.validator);
        RequestRedraw();
    }

    void UltraCanvasPasswordRuleLegend::SetupDefaultRules() {
        ClearRules();
        AddRule(ValidationRule::MinLength(8, "At least 8 characters"));
        AddRule(ValidationRule::RequireUppercase(1, "At least 1 uppercase letter"));
        AddRule(ValidationRule::RequireLowercase(1, "At least 1 lowercase letter"));
        AddRule(ValidationRule::RequireDigit(1, "At least 1 number"));
        AddRule(ValidationRule::RequireSpecialChar(1, "At least 1 special character"));
    }

    void UltraCanvasPasswordRuleLegend::SetupStrictRules() {
        ClearRules();
        AddRule(ValidationRule::MinLength(12, "At least 12 characters"));
        AddRule(ValidationRule::RequireUppercase(2, "At least 2 uppercase letters"));
        AddRule(ValidationRule::RequireLowercase(2, "At least 2 lowercase letters"));
        AddRule(ValidationRule::RequireDigit(2, "At least 2 numbers"));
        AddRule(ValidationRule::RequireSpecialChar(1, "At least 1 special character"));
        AddRule(ValidationRule::NoRepeatingChars(2, "No more than 2 repeating characters"));
        AddRule(ValidationRule::NoSequentialChars(3, "No more than 3 sequential characters"));
    }

    void UltraCanvasPasswordRuleLegend::SetupBasicRules() {
        ClearRules();
        AddRule(ValidationRule::MinLength(6, "At least 6 characters"));
        AddRule(ValidationRule::RequireUppercase(1, "At least 1 uppercase letter"));
        AddRule(ValidationRule::RequireLowercase(1, "At least 1 lowercase letter"));
    }

    void UltraCanvasPasswordRuleLegend::LinkToInput(UltraCanvasTextInput *input) {
        linkedInput = input;
        if (linkedInput) {
            UpdateRules(linkedInput->GetText());
            // Refresh live as the user types. The input only redraws itself on edit,
            // so hook its text-changed callback to update (and redraw) this legend too.
            // Chain any existing callback so we don't clobber it.
            auto prev = linkedInput->onTextChanged;
            linkedInput->onTextChanged = [this, prev](const std::string &password) {
                if (prev) prev(password);
                UpdateFromPassword(password);
            };
        }
    }

    void UltraCanvasPasswordRuleLegend::UnlinkInput() {
        linkedInput = nullptr;
    }

    void UltraCanvasPasswordRuleLegend::UpdateFromPassword(const std::string &password) {
        UpdateRules(password);
    }

    bool UltraCanvasPasswordRuleLegend::AreAllRulesMet() const {
        for (const auto& rule : rules) {
            if (!rule.isMet) return false;
        }
        return true;
    }

    int UltraCanvasPasswordRuleLegend::GetMetRulesCount() const {
        int count = 0;
        for (const auto& rule : rules) {
            if (rule.isMet) count++;
        }
        return count;
    }

    int UltraCanvasPasswordRuleLegend::GetTotalRulesCount() const {
        return rules.size();
    }

    std::vector<std::string> UltraCanvasPasswordRuleLegend::GetUnmetRules() const {
        std::vector<std::string> unmet;
        for (const auto& rule : rules) {
            if (!rule.isMet) {
                unmet.push_back(rule.displayText);
            }
        }
        return unmet;
    }

    float UltraCanvasPasswordRuleLegend::GetContentHeight() const {
        // Mirrors the row advances used by the Draw*Style() methods below. All rules
        // are counted (not just the currently visible ones) so the reported height
        // stays stable while the user types and rules flip state.
        int count = static_cast<int>(rules.size());
        if (count == 0) return 0.0f;

        switch (config.style) {
            case LegendStyle::Checklist:
                // Top inset 10, rows advance by spacing + 16, plus one row of text.
                return static_cast<float>(10 + (count - 1) * (config.itemSpacing + 16) + 16 + 4);
            case LegendStyle::Bullets:
                return static_cast<float>(10 + (count - 1) * (config.itemSpacing + 14) + 14 + 4);
            case LegendStyle::Detailed:
                // Rows are 30px background boxes starting 5px above the text baseline.
                return static_cast<float>(15 + (count - 1) * (config.itemSpacing + 35) + 25 + 5);
        }
        return 0.0f;
    }

    void UltraCanvasPasswordRuleLegend::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        // Externally sized for now (explicit size or parent stretch); the base block
        // block measure sizes us. TODO: implement MeasureOwnContent for intrinsic sizing.
        Rect2Di bounds = GetLocalBounds();

        // Update from linked input if connected
        if (linkedInput) {
            std::string currentPassword = linkedInput->GetText();
            if (currentPassword != lastPassword) {
                UpdateRules(currentPassword);
                lastPassword = currentPassword;
            }
        }

        // Update animations
        if (config.animateChanges && needsAnimation) {
            UpdateAnimations();
        }

        // Draw background
        UltraCanvasUIElement::Render(ctx, dirtyRect);

        // Render based on style
        switch (config.style) {
            case LegendStyle::Checklist:
                DrawChecklistStyle(ctx, bounds);
                break;
            case LegendStyle::Bullets:
                DrawBulletsStyle(ctx, bounds);
                break;
            case LegendStyle::Detailed:
                DrawDetailedStyle(ctx, bounds);
                break;
        }
    }

    void UltraCanvasPasswordRuleLegend::UpdateRules(const std::string &password) {
        bool statusChanged = false;
        int previousMetCount = GetMetRulesCount();

        for (auto& rule : rules) {
            bool previousState = rule.isMet;
            rule.isMet = rule.validator(password);

            if (previousState != rule.isMet) {
                statusChanged = true;
                if (config.animateChanges) {
                    rule.animationProgress = 0.0f;
                    needsAnimation = true;
                }
            }
        }

        if (statusChanged) {
            int currentMetCount = GetMetRulesCount();
            bool allMet = AreAllRulesMet();

            if (onRuleStatusChanged) {
                onRuleStatusChanged(currentMetCount, GetTotalRulesCount());
            }

            if (onAllRulesMet && (previousMetCount != currentMetCount)) {
                if (allMet) {
                    onAllRulesMet(true);
                } else if (previousMetCount == GetTotalRulesCount()) {
                    onAllRulesMet(false);
                }
            }
        }

        RequestRedraw();
    }

    void UltraCanvasPasswordRuleLegend::UpdateAnimations() {
        auto now = std::chrono::steady_clock::now();
        float deltaTime = std::chrono::duration<float>(now - lastUpdateTime).count();
        lastUpdateTime = now;

        bool stillAnimating = false;

        for (auto& rule : rules) {
            if (rule.animationProgress < 1.0f) {
                rule.animationProgress += deltaTime / config.animationDuration;
                if (rule.animationProgress > 1.0f) {
                    rule.animationProgress = 1.0f;
                } else {
                    stillAnimating = true;
                }
            }
        }

        if (!stillAnimating) {
            needsAnimation = false;
        } else {
            RequestRedraw();
        }
    }

    void UltraCanvasPasswordRuleLegend::DrawChecklistStyle(IRenderContext *ctx, const Rect2Di &bounds) {
        // Element-local coordinates: ctx is translated to our origin, draw against bounds.
        int currentY = bounds.y + 10;

        ctx->SetFontSize(12);

        for (const auto& rule : rules) {
            if (!config.showMetRules && rule.isMet) continue;

            // Calculate alpha for fade animation
            float alpha = config.animateChanges ? rule.animationProgress : 1.0f;

            // Draw icon
            Color iconColor = rule.isMet ? config.metColor : config.unmetColor;
            iconColor.a = static_cast<uint8_t>(255 * alpha);
            const std::string& icon = rule.isMet ? config.metIcon : config.unmetIcon;
            DrawRuleIcon(ctx, icon, bounds.x + 10, currentY, config.iconSize, iconColor);

            // Draw text
            Color textColor = config.textColor;
            textColor.a = static_cast<uint8_t>(255 * alpha);
            ctx->SetTextPaint(textColor);
            ctx->SetFontSize(12);
            ctx->DrawText(rule.displayText, Point2Dd(bounds.x + 30, currentY));

            currentY += config.itemSpacing + 16;
        }
    }

    void UltraCanvasPasswordRuleLegend::DrawBulletsStyle(IRenderContext *ctx, const Rect2Di &bounds) {
        // Element-local coordinates: ctx is translated to our origin, draw against bounds.
        int currentY = bounds.y + 10;

        ctx->SetFontSize(12);

        for (const auto& rule : rules) {
            if (!config.showMetRules && rule.isMet) continue;

            float alpha = config.animateChanges ? rule.animationProgress : 1.0f;

            // Draw colored bullet
            Color bulletColor = rule.isMet ? config.metColor : config.unmetColor;
            bulletColor.a = static_cast<uint8_t>(255 * alpha);
            ctx->SetTextPaint(bulletColor);
            ctx->DrawText(config.bulletIcon, Point2Dd(bounds.x + 10, currentY));

            // Draw text with color indicating status
            Color textColor = rule.isMet ? config.metColor : config.textColor;
            textColor.a = static_cast<uint8_t>(255 * alpha);
            ctx->SetTextPaint(textColor);
            ctx->DrawText(rule.displayText, Point2Dd(bounds.x + 25, currentY));

            currentY += config.itemSpacing + 14;
        }
    }

    void UltraCanvasPasswordRuleLegend::DrawDetailedStyle(IRenderContext *ctx, const Rect2Di &bounds) {
        // Element-local coordinates: ctx is translated to our origin, draw against bounds.
        int currentY = bounds.y + 15;

        ctx->SetFontSize(12);

        for (const auto& rule : rules) {
            if (!config.showMetRules && rule.isMet) continue;

            float alpha = config.animateChanges ? rule.animationProgress : 1.0f;

            // Draw background box
            Color bgColor = rule.isMet ?
                            Color(config.metColor.r, config.metColor.g, config.metColor.b, 20) :
                            Color(config.unmetColor.r, config.unmetColor.g, config.unmetColor.b, 20);
            bgColor.a = static_cast<uint8_t>(bgColor.a * alpha);
            ctx->SetFillPaint(bgColor);
            ctx->FillRoundedRectangle({bounds.x + 10, currentY - 5,
                                      bounds.width - 20, 30}, 4);

            // Draw icon
            Color iconColor = rule.isMet ? config.metColor : config.unmetColor;
            iconColor.a = static_cast<uint8_t>(255 * alpha);
            const std::string& icon = rule.isMet ? config.metIcon : config.unmetIcon;
            DrawRuleIcon(ctx, icon, bounds.x + 20, currentY, config.iconSize, iconColor);

            // Draw text
            Color textColor = config.textColor;
            textColor.a = static_cast<uint8_t>(255 * alpha);
            ctx->SetTextPaint(textColor);
            ctx->SetFontSize(12);
            ctx->DrawText(rule.displayText, Point2Dd(bounds.x + 45, currentY));

            currentY += config.itemSpacing + 35;
        }
    }
}
