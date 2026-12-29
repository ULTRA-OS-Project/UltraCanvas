// Plugins/Charts/UltraCanvasChartNumber.h
// The numbers a chart writes for a person - axis labels, value labels,
// legends, tooltips: in the person's regional format, "93,20" where the
// decimal mark is a comma.
//
// Not grouped: a tick reads "10000", or "10K" where the chart shortens it.
// For what a file holds use FormatFloatClassic (UltraCanvasTextUtils.h).
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include "UltraLocalisation/UltraLocalisation.h"

namespace UltraCanvas {

// `value` with this many decimals. A value that rounds to zero is "0.00",
// never "-0.00".
inline std::string ChartNumber(double value, int decimals) {
    return UltraLocalisation::FormatNumber(value, std::max(0, decimals), false);
}

// A text one printf-family call wrote, with the decimal mark of the number in
// it replaced by the person's: for a chart whose format string the
// application gives ("%.1f kg"). The mark is the "." - or the "," of a
// process that took LC_NUMERIC over - between two digits.
inline std::string ChartNumberText(std::string text) {
    const auto digit = [&](size_t i) { return i < text.size() && std::isdigit(static_cast<unsigned char>(text[i])) != 0; };
    for (size_t i = 1; i < text.size(); ++i) {
        if ((text[i] == '.' || text[i] == ',') && digit(i - 1) && digit(i + 1)) {
            text.replace(i, 1, UltraLocalisation::DecimalSeparator());
            break;
        }
    }
    return text;
}

// `value` with this many significant digits and no trailing zeros, as "%g"
// writes it: "0,25", "1234", "2,59e-06".
inline std::string ChartNumberShort(double value, int significant = 6) {
    char text[64];
    std::snprintf(text, sizeof(text), "%.*g", std::clamp(significant, 1, 17), value);   // locale-ok: the mark is replaced below
    return ChartNumberText(text);
}

} // namespace UltraCanvas
