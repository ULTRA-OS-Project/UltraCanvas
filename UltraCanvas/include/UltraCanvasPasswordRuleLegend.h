// include/UltraCanvasPasswordRuleLegend.h
// Interactive password requirements checklist component
// Version: 1.4.0 - PasswordRuleLegendConfig::FromTheme, ApplyTheme: the legend follows the theme (its
//                  text was dark grey under a dark look too)
// Version: 1.3.0
// Last Modified: 2026-12-29
// V1.3.0: tick, cross and circle icons are drawn as shapes, not typed; the
//   bundled UI font has no "✓" or "✗", which showed as hex boxes on Windows.
// V1.2.0: GetContentHeight() reports the height the rule list actually paints, so
//   callers can size the element instead of guessing (a too-short box used to let
//   the last rules spill over whatever was placed underneath).
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <chrono>

namespace UltraCanvas {

// ===== PASSWORD RULE ITEM =====
    struct PasswordRule {
        std::string ruleName;
        std::string displayText;
        std::function<bool(const std::string&)> validator;
        bool isMet = false;
        float animationProgress = 0.0f;  // For fade-in animation (0.0 to 1.0)

        PasswordRule(const std::string& name, const std::string& text,
                     std::function<bool(const std::string&)> validatorFunc)
                : ruleName(name), displayText(text), validator(validatorFunc) {}
    };

// ===== LEGEND DISPLAY STYLE =====
    enum class LegendStyle {
        Checklist,      // Checkbox-style ✓/✗
        Bullets,        // Bullet points with color
        Detailed        // Full descriptions with icons
    };

// ===== LEGEND CONFIGURATION =====
    struct PasswordRuleLegendConfig {
        LegendStyle style = LegendStyle::Checklist;
        bool showMetRules = true;           // Show rules that are already met
        bool animateChanges = false;         // Animate when rules change state
        float animationDuration = 0.3f;     // Animation duration in seconds
        int itemSpacing = 8;                // Spacing between items
        int iconSize = 16;                  // Size of checkmark/cross icons

        // Colors
        Color metColor = Color(40, 167, 69);        // Green for met rules
        Color unmetColor = Color(220, 53, 69);      // Red for unmet rules
        Color textColor = Color(60, 60, 60);        // Normal text color

        // Icons. A tick, cross or circle (✓ ✔ ✗ ✘ ✕ × ○ ●) is drawn as a
        // shape iconSize wide, since the bundled UI font has none of them;
        // any other string is drawn as text.
        std::string metIcon = "✓";          // Checkmark
        std::string unmetIcon = "✗";        // Cross
        std::string bulletIcon = "•";       // Bullet point

        // The theme's roles: ink for the text, danger for an unmet rule; the
        // green of a met rule stays unless the theme names its own
        // ("password-rule.met", and "password-rule.unmet" for the other).
        // Style, icons, spacing and animation are the base's.
        static PasswordRuleLegendConfig FromTheme(const UltraCanvasTheme& theme, const PasswordRuleLegendConfig& base);
        static PasswordRuleLegendConfig FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, PasswordRuleLegendConfig()); }
        static PasswordRuleLegendConfig FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

// ===== PASSWORD RULE LEGEND COMPONENT =====
    class UltraCanvasPasswordRuleLegend : public UltraCanvasUIElement {
    private:
        // Linked input field
        UltraCanvasTextInput* linkedInput = nullptr;
        std::string lastPassword = "xxxxxxxxxxxxxxxxxxxxxxxxxx";

        // Rules
        std::vector<PasswordRule> rules;

        // Configuration
        PasswordRuleLegendConfig config;

        // Animation tracking
        std::chrono::steady_clock::time_point lastUpdateTime;
        bool needsAnimation = false;

    public:
        // ===== CONSTRUCTOR =====
        UltraCanvasPasswordRuleLegend(const std::string& id, float x, float y, float w, float h);

        UltraCanvasPasswordRuleLegend(const std::string& id, float w, float h)
            : UltraCanvasPasswordRuleLegend(id, -1, -1, w, h) {}

        explicit UltraCanvasPasswordRuleLegend(const std::string& id)
            : UltraCanvasPasswordRuleLegend(id, -1, -1, -1, -1) {}

        virtual ~UltraCanvasPasswordRuleLegend() = default;

        // ===== CONFIGURATION =====
        // A config that chooses a text or an unmet colour of its own stops
        // the legend following the theme; one that sets only the style, the
        // icons or the sizes (its colours the defaults, or the ones in use)
        // keeps it following, in the theme's colours.
        void SetConfig(const PasswordRuleLegendConfig& newConfig);
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetConfig(PasswordRuleLegendConfig::FromTheme(theme, config)); }

        PasswordRuleLegendConfig GetConfig() const { return config; }

        void SetStyle(LegendStyle style);

        void SetShowMetRules(bool show);

        void SetAnimationEnabled(bool enabled);

        // ===== RULES MANAGEMENT =====
        void ClearRules();

        void AddRule(const std::string& name, const std::string& displayText,
                     std::function<bool(const std::string&)> validator);

        void AddRule(const ValidationRule& validationRule);

        void SetupDefaultRules();
        void SetupStrictRules();
        void SetupBasicRules();

        // ===== LINK TO TEXT INPUT =====
        void LinkToInput(UltraCanvasTextInput* input);

        void UnlinkInput();

        // ===== MANUAL UPDATE =====
        void UpdateFromPassword(const std::string& password);

        // ===== STATUS =====
        bool AreAllRulesMet() const;

        int GetMetRulesCount() const;

        int GetTotalRulesCount() const;

        std::vector<std::string> GetUnmetRules() const;

        // ===== SIZING =====
        // Height needed to paint every rule in the current style (the element does
        // not clip, so a smaller height overflows onto the neighbouring widgets).
        float GetContentHeight() const;

        // ===== CALLBACKS =====
        std::function<void(bool)> onAllRulesMet;                    // Called when all rules met/unmet
        std::function<void(int, int)> onRuleStatusChanged;          // Called with (met count, total count)

    protected:
        // ===== CORE RENDERING =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

    private:
        // ===== RULES UPDATE =====
        void UpdateRules(const std::string& password);

        // ===== ANIMATION =====
        void UpdateAnimations();

        // ===== RENDERING STYLES =====
        void DrawChecklistStyle(IRenderContext* ctx, const Rect2Di& bounds);

        void DrawBulletsStyle(IRenderContext* ctx, const Rect2Di& bounds);

        void DrawDetailedStyle(IRenderContext* ctx, const Rect2Di& bounds);
    };

// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasPasswordRuleLegend> CreatePasswordRuleLegend(
            const std::string& id, float x, float y, float w, float h,
            LegendStyle style = LegendStyle::Checklist) {

        auto legend = std::make_shared<UltraCanvasPasswordRuleLegend>(id, x, y, w, h);
        legend->SetStyle(style);
        return legend;
    }

    inline std::shared_ptr<UltraCanvasPasswordRuleLegend> CreateChecklistLegend(
            const std::string& id, float x, float y, float w, float h) {
        return CreatePasswordRuleLegend(id, x, y, w, h, LegendStyle::Checklist);
    }

} // namespace UltraCanvas
