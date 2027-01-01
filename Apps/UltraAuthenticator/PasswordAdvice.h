// Apps/UltraAuthenticator/PasswordAdvice.h
// What makes a safe master password, ticked off live as it is typed.
//
// Advice, not a gate. The strength meter above it already follows the field;
// this says *why* the bar is short. None of the rules blocks Create or Change:
// a long passphrase of lower-case words is a good password that fails half of
// them, and the choice belongs to the person typing it. So an unmet rule is a
// grey circle, not a red cross, and the heading says the rules are optional.
//
// Built from the catalogue's UltraCanvasPasswordRuleLegend, in two columns so
// five rules take three rows - in one where a language's rules are longer.
//
// Version: 0.3.0 - a piece of a form (FormDialog.h); in the person's language, one column when two are too narrow
// Version: 0.2.0 - the colours follow the look
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef AUTHENTICATOR_PASSWORDADVICE_H
#define AUTHENTICATOR_PASSWORDADVICE_H

#include "FormDialog.h"

#include "UltraCanvasPasswordRuleLegend.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace Authenticator {

constexpr int kAdviceMinLength = 12;

// The heading and the rules, `width` wide, linked to `input`. The rules
// stand in two columns where every one of them fits, else in one: the legend
// draws each on one line, so a rule longer than its column ran into the next.
inline std::shared_ptr<UltraCanvasContainer> PasswordAdvice(UltraCanvasModalDialog& dialog, const std::string& idPrefix,
                                                            long width, UltraCanvasTextInput* input) {
    auto advice = Form::Column(idPrefix + "-advice", 4);
    advice->AddChild(Form::Text(idPrefix + "-advice-lbl", Tr("A safe password has (recommended, not required):"),
                                Theme::kSizeSmall, Theme::TextMuted));

    PasswordRuleLegendConfig cfg;
    cfg.style        = LegendStyle::Checklist;
    cfg.showMetRules = true;
    cfg.itemSpacing  = 4;
    cfg.iconSize     = 14;
    cfg.metIcon      = "✓";
    cfg.unmetIcon    = "○";

    const std::vector<ValidationRule> rules = {
        ValidationRule::MinLength(kAdviceMinLength, TrF("At least {0} characters", kAdviceMinLength)),
        ValidationRule::RequireUppercase(1, Tr("An uppercase letter")),
        ValidationRule::RequireLowercase(1, Tr("A lowercase letter")),
        ValidationRule::RequireDigit(1, Tr("A number")),
        ValidationRule::RequireSpecialChar(1, Tr("A symbol, such as ! # %")),
    };

    // The icon and the space before the text, and the size the legend draws
    // it at (UltraCanvasPasswordRuleLegend::DrawChecklistStyle).
    constexpr float kTextLeft = 30.0f;
    constexpr float kTextSize = 12.0f;
    auto probe = Form::Text(idPrefix + "-advice-probe", "", kTextSize, Theme::TextSecondary);
    dialog.AddChild(probe);   // measured with the dialog's own surface
    float widest = 0.0f;
    for (const ValidationRule& rule : rules) {
        probe->SetText(rule.errorMessage);
        widest = std::max(widest, probe->GetNaturalTextWidth());
    }
    dialog.RemoveChild(probe);

    const size_t columns  = kTextLeft + widest + 4.0f <= static_cast<float>(width / 2) ? 2 : 1;
    const size_t rows     = (rules.size() + columns - 1) / columns;
    const float  columnWidth = static_cast<float>(width / static_cast<long>(columns));
    auto lists = Form::Row(idPrefix + "-advice-rules", 0);
    lists->layout.SetFlexWrap(CSSLayout::FlexWrap::NoWrap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    for (size_t column = 0; column < columns; ++column) {
        auto legend = CreateChecklistLegend(idPrefix + "-advice-" + std::to_string(column), 0, 0, columnWidth, 70);
        legend->SetConfig(cfg);
        UltraCanvasThemeFollow::Style(legend, "colours",
            [](UltraCanvasPasswordRuleLegend& l, const UltraCanvasTheme&) {
                PasswordRuleLegendConfig colours = l.GetConfig();
                colours.metColor   = Theme::CountdownCalm();
                colours.unmetColor = Theme::TextMuted();
                colours.textColor  = Theme::TextSecondary();
                l.SetConfig(colours);
            });
        legend->ClearRules();
        for (size_t i = column * rows; i < std::min(rules.size(), (column + 1) * rows); ++i) legend->AddRule(rules[i]);
        legend->SetElementSize(Size2Df(columnWidth, legend->GetContentHeight()));
        legend->layoutItem.SetFlexShrink(0);
        legend->LinkToInput(input);
        lists->AddChild(legend);
    }
    advice->AddChild(lists);
    return advice;
}

} // namespace Authenticator
} // namespace UltraCanvas

#endif // AUTHENTICATOR_PASSWORDADVICE_H
