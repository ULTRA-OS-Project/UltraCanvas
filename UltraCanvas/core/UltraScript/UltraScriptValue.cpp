// core/UltraScript/UltraScriptValue.cpp
// UltraScript values: see UltraScriptValue.h.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptValue.h"
#include "UltraScript/UltraScriptObject.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasUtils.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace UltraCanvas {

namespace {
    // Lists print and compare this deep; what is below shows as "...".
    constexpr int kMaxListDepth = 32;
    constexpr size_t kLongText = 256u * 1024u;      // characters a list writes before "..."
    constexpr int kMostComparisons = 4'000'000;     // of items, for one ==

    bool HasListsInside(const std::vector<UltraScriptValue>& items) {
        return std::any_of(items.begin(), items.end(), [](const UltraScriptValue& v) { return v.IsList(); });
    }

    std::string QuotedText(const std::string& text) {
        std::string out = "\"";
        for (char c : text) {
            if (c == '"' || c == '\\') out += '\\';
            if (c == '\n') { out += "\\n"; continue; }
            out += c;
        }
        return out + "\"";
    }

    // Appends the value to `out`. A list stops adding once the text is long:
    // lists that hold the same list twice, thirty deep, would write billions
    // of characters.
    void AddText(const UltraScriptValue& value, int depth, bool quoted, std::string& out) {
        switch (value.Type()) {
            case UltraScriptType::Void: out += "null"; break;
            case UltraScriptType::String: out += quoted ? QuotedText(value.Text()) : value.Text(); break;
            case UltraScriptType::Integer: out += std::to_string(value.Integer()); break;
            case UltraScriptType::Real: out += UltraScriptNumberText(value.Number()); break;
            case UltraScriptType::Boolean: out += value.Boolean() ? "true" : "false"; break;
            case UltraScriptType::Color: {
                const Color c = value.ColorValue();
                out += c.a == 255 ? c.ToHexString() : c.ToHexStringWithAlpha();
                break;
            }
            case UltraScriptType::Point: {
                const Point2Dd p = value.PointValue();
                out += "point(" + UltraScriptNumberText(p.x) + ", " + UltraScriptNumberText(p.y) + ")";
                break;
            }
            case UltraScriptType::Rect: {
                const Rect2Dd r = value.RectValue();
                out += "rect(" + UltraScriptNumberText(r.x) + ", " + UltraScriptNumberText(r.y) + ", " +
                       UltraScriptNumberText(r.width) + ", " + UltraScriptNumberText(r.height) + ")";
                break;
            }
            case UltraScriptType::Object: {
                const std::string name = value.ObjectValue()->GetScriptName();
                out += value.TypeName();
                if (!name.empty()) out += " " + QuotedText(name);
                break;
            }
            case UltraScriptType::List: {
                if (depth >= kMaxListDepth) { out += "[...]"; break; }
                const auto list = value.ListValue();
                out += "[";
                for (size_t i = 0; i < list->items.size(); ++i) {
                    if (i > 0) out += ", ";
                    if (out.size() > kLongText) { out += "..."; break; }
                    AddText(list->items[i], depth + 1, true, out);
                }
                out += "]";
                break;
            }
            case UltraScriptType::Any:
            case UltraScriptType::Number: break;
        }
    }

    bool SameValue(const UltraScriptValue& a, const UltraScriptValue& b, int depth, int& left) {
        if (--left < 0) return false;
        if (a.IsNumber() && b.IsNumber()) {
            if (a.Type() == UltraScriptType::Integer && b.Type() == UltraScriptType::Integer) return a.Integer() == b.Integer();
            return a.Number() == b.Number();
        }
        if (a.Type() != b.Type()) {
            // shape.fill == "red"
            const UltraScriptValue& text = a.IsString() ? a : b;
            const UltraScriptValue& other = a.IsString() ? b : a;
            Color c;
            return text.IsString() && other.Type() == UltraScriptType::Color &&
                   UltraScriptParseColor(text.Text(), c) && c == other.ColorValue();
        }
        switch (a.Type()) {
            case UltraScriptType::Void: return true;
            case UltraScriptType::String: return a.Text() == b.Text();
            case UltraScriptType::Boolean: return a.Boolean() == b.Boolean();
            case UltraScriptType::Color: return a.ColorValue() == b.ColorValue();
            case UltraScriptType::Point: return a.PointValue().x == b.PointValue().x && a.PointValue().y == b.PointValue().y;
            case UltraScriptType::Rect: return a.RectValue() == b.RectValue();
            case UltraScriptType::Object:
                return a.ObjectValue() == b.ObjectValue() || a.ObjectValue()->IsSameScriptObject(*b.ObjectValue());
            case UltraScriptType::List: {
                const auto x = a.ListValue(), y = b.ListValue();
                if (x == y) return true;
                if (x->items.size() != y->items.size() || depth >= kMaxListDepth) return false;
                for (size_t i = 0; i < x->items.size(); ++i)
                    if (!SameValue(x->items[i], y->items[i], depth + 1, left)) return false;
                return true;
            }
            default: return false;
        }
    }

    // The whole text as a number: "12", " -3.5 ", "1e3" - not "12px".
    bool WholeNumber(const std::string& text, double& out) {
        const size_t first = text.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return false;
        const size_t last = text.find_last_not_of(" \t\r\n");
        const char* begin = text.data() + first;
        const char* end = text.data() + last + 1;
        if (*begin == '+') ++begin;
        double v = 0;
        if (begin == end || ParseFloatClassic(begin, end, v) != end || !std::isfinite(v)) return false;
        out = v;
        return true;
    }

    UltraScriptValue NumberValue(double v) {
        // An integer stays one: "12" is 12, not 12.0.
        if (v == std::floor(v) && std::fabs(v) < 9.0e15) return UltraScriptValue(static_cast<int64_t>(v));
        return UltraScriptValue(v);
    }

    // The items of a list as `count` numbers.
    bool Numbers(const UltraScriptValue& value, size_t count, double* out) {
        if (!value.IsList() || value.ListValue()->items.size() != count) return false;
        for (size_t i = 0; i < count; ++i) {
            const UltraScriptValue& item = value.ListValue()->items[i];
            if (!item.IsNumber()) return false;
            out[i] = item.Number();
        }
        return true;
    }
}

const char* UltraScriptTypeName(UltraScriptType type) {
    switch (type) {
        case UltraScriptType::Void: return "null";
        case UltraScriptType::String: return "string";
        case UltraScriptType::Integer: return "integer";
        case UltraScriptType::Real: return "real";
        case UltraScriptType::Boolean: return "boolean";
        case UltraScriptType::Color: return "color";
        case UltraScriptType::Point: return "point";
        case UltraScriptType::Rect: return "rect";
        case UltraScriptType::Object: return "object";
        case UltraScriptType::List: return "list";
        case UltraScriptType::Any: return "any";
        case UltraScriptType::Number: return "number";
    }
    return "any";
}

// ===== LIST =====

UltraScriptList::UltraScriptList(std::vector<UltraScriptValue> from) : items(std::move(from)) {}

UltraScriptList::~UltraScriptList() {
    if (!HasListsInside(items)) return;
    std::vector<std::shared_ptr<UltraScriptList>> waiting;
    auto takeLists = [&waiting](std::vector<UltraScriptValue>& from) {
        for (auto& v : from) if (v.IsList()) waiting.push_back(v.ListValue());
        from.clear();
    };
    takeLists(items);
    while (!waiting.empty()) {
        std::shared_ptr<UltraScriptList> list = std::move(waiting.back());
        waiting.pop_back();
        // Held here alone: its own lists join the queue before it goes.
        if (list.use_count() == 1) takeLists(list->items);
    }
}

bool UltraScriptListIsIn(const UltraScriptList* list, const UltraScriptValue& value) {
    if (!value.IsList()) return false;
    std::set<const UltraScriptList*> seen;
    std::vector<UltraScriptValue::ListPtr> waiting{ value.ListValue() };
    while (!waiting.empty()) {
        const UltraScriptValue::ListPtr l = std::move(waiting.back());
        waiting.pop_back();
        if (l.get() == list) return true;
        if (!seen.insert(l.get()).second) continue;
        for (const auto& item : l->items) if (item.IsList()) waiting.push_back(item.ListValue());
    }
    return false;
}

// ===== VALUE =====

UltraScriptValue::UltraScriptValue(ObjectPtr v) { if (v) data = std::move(v); }
UltraScriptValue::UltraScriptValue(ListPtr v) { if (v) data = std::move(v); }

UltraScriptValue UltraScriptValue::List(std::vector<UltraScriptValue> items) {
    return UltraScriptValue(std::make_shared<UltraScriptList>(std::move(items)));
}

UltraScriptType UltraScriptValue::Type() const {
    switch (data.index()) {
        case 1: return UltraScriptType::String;
        case 2: return UltraScriptType::Integer;
        case 3: return UltraScriptType::Real;
        case 4: return UltraScriptType::Boolean;
        case 5: return UltraScriptType::Color;
        case 6: return UltraScriptType::Point;
        case 7: return UltraScriptType::Rect;
        case 8: return UltraScriptType::Object;
        case 9: return UltraScriptType::List;
        default: return UltraScriptType::Void;
    }
}

std::string UltraScriptValue::TypeName() const {
    if (const auto* object = std::get_if<ObjectPtr>(&data)) return (*object)->GetScriptClass().Name();
    return UltraScriptTypeName(Type());
}

const std::string& UltraScriptValue::Text() const {
    static const std::string empty;
    const auto* v = std::get_if<std::string>(&data);
    return v ? *v : empty;
}

int64_t UltraScriptValue::Integer() const {
    if (const auto* v = std::get_if<int64_t>(&data)) return *v;
    if (const auto* v = std::get_if<double>(&data))
        if (std::fabs(*v) < 9.2e18) return static_cast<int64_t>(*v);
    return 0;
}

double UltraScriptValue::Number() const {
    if (const auto* v = std::get_if<double>(&data)) return *v;
    if (const auto* v = std::get_if<int64_t>(&data)) return static_cast<double>(*v);
    return 0.0;
}

bool UltraScriptValue::Boolean() const {
    const auto* v = std::get_if<bool>(&data);
    return v && *v;
}

UltraCanvas::Color UltraScriptValue::ColorValue() const {
    const auto* v = std::get_if<UltraCanvas::Color>(&data);
    return v ? *v : UltraCanvas::Color(0, 0, 0, 255);
}

Point2Dd UltraScriptValue::PointValue() const {
    const auto* v = std::get_if<Point2Dd>(&data);
    return v ? *v : Point2Dd(0, 0);
}

Rect2Dd UltraScriptValue::RectValue() const {
    const auto* v = std::get_if<Rect2Dd>(&data);
    return v ? *v : Rect2Dd(0, 0, 0, 0);
}

UltraScriptValue::ListPtr UltraScriptValue::ListValue() const {
    const auto* v = std::get_if<ListPtr>(&data);
    return v ? *v : nullptr;
}

UltraScriptValue::ObjectPtr UltraScriptValue::ObjectValue() const {
    const auto* v = std::get_if<ObjectPtr>(&data);
    return v ? *v : nullptr;
}

bool UltraScriptValue::IsTrue() const {
    switch (Type()) {
        case UltraScriptType::Void: return false;
        case UltraScriptType::String: return !Text().empty();
        case UltraScriptType::Integer: return Integer() != 0;
        case UltraScriptType::Real: return Number() != 0.0 && !std::isnan(Number());
        case UltraScriptType::Boolean: return Boolean();
        default: return true;
    }
}

std::string UltraScriptValue::ToText() const {
    std::string out;
    AddText(*this, 0, false, out);
    return out;
}

bool UltraScriptValue::Equals(const UltraScriptValue& other) const {
    int left = kMostComparisons;
    return SameValue(*this, other, 0, left);
}

// ===== CONVERSION =====

bool UltraScriptParseColor(const std::string& text, Color& out) {
    const std::string lower = ToLowerCase(Trim(text));
    if (lower.empty()) return false;
    if (lower[0] == '#') {
        const size_t digits = lower.size() - 1;
        if (digits != 3 && digits != 6 && digits != 8) return false;
        if (lower.find_first_not_of("0123456789abcdef", 1) != std::string::npos) return false;
        out = ParseColor(lower);
        return true;
    }
    const size_t open = lower.find('(');
    if (open != std::string::npos) {
        const std::string name = Trim(lower.substr(0, open));
        if (name != "rgb" && name != "rgba" && name != "hsl" && name != "hsla") return false;
        if (lower.back() != ')') return false;
        const std::string inside = lower.substr(open + 1, lower.size() - open - 2);
        if (inside.find_first_not_of("0123456789.,% \t") != std::string::npos ||
            inside.find_first_of("0123456789") == std::string::npos) return false;
        out = ParseColor(name + "(" + inside + ")");
        return true;
    }
    // ParseColor answers black for a name it does not know.
    const Color named = ParseColor(lower);
    if (named == Color(0, 0, 0) && lower != "black") return false;
    out = named;
    return true;
}

std::string UltraScriptNumberText(double value) {
    if (std::isnan(value)) return "not a number";
    if (std::isinf(value)) return value < 0 ? "-infinity" : "infinity";
    if (value == 0) return "0";      // no "-0"
    if (value == std::floor(value) && std::fabs(value) < 9.0e15) return std::to_string(static_cast<int64_t>(value));
    return FormatFloatClassic(value, 12);
}

bool UltraScriptConvert(const UltraScriptValue& value, UltraScriptType type, UltraScriptValue& out) {
    if (type == UltraScriptType::Any || value.Type() == type) { out = value; return true; }
    double number = 0;
    switch (type) {
        case UltraScriptType::Number:
            if (value.IsNumber()) { out = value; return true; }
            if (!value.IsString() || !WholeNumber(value.Text(), number)) return false;
            out = NumberValue(number);
            return true;
        case UltraScriptType::Integer:
            if (value.Type() == UltraScriptType::Real) number = value.Number();
            else if (!value.IsString() || !WholeNumber(value.Text(), number)) return false;
            if (!std::isfinite(number) || std::fabs(number) >= 9.2e18) return false;
            out = UltraScriptValue(static_cast<int64_t>(number));
            return true;
        case UltraScriptType::Real:
            if (value.Type() == UltraScriptType::Integer) number = value.Number();
            else if (!value.IsString() || !WholeNumber(value.Text(), number)) return false;
            out = UltraScriptValue(number);
            return true;
        case UltraScriptType::Boolean:
            if (!value.IsString()) return false;
            if (value.Text() == "true") { out = UltraScriptValue(true); return true; }
            if (value.Text() == "false") { out = UltraScriptValue(false); return true; }
            return false;
        case UltraScriptType::String:
            if (value.IsNull() || value.IsList() || value.IsObject()) return false;
            out = UltraScriptValue(value.ToText());
            return true;
        case UltraScriptType::Color: {
            Color c;
            if (!value.IsString() || !UltraScriptParseColor(value.Text(), c)) return false;
            out = UltraScriptValue(c);
            return true;
        }
        case UltraScriptType::Point: {
            double p[2];
            if (!Numbers(value, 2, p)) return false;
            out = UltraScriptValue(Point2Dd(p[0], p[1]));
            return true;
        }
        case UltraScriptType::Rect: {
            double r[4];
            if (!Numbers(value, 4, r)) return false;
            out = UltraScriptValue(Rect2Dd(r[0], r[1], r[2], r[3]));
            return true;
        }
        default:
            return false;
    }
}

// ===== TEXT =====

namespace {
    bool StartsCharacter(char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }
}

size_t UltraScriptTextLength(const std::string& text) {
    return static_cast<size_t>(std::count_if(text.begin(), text.end(), StartsCharacter));
}

std::string UltraScriptTextPart(const std::string& text, int64_t from, int64_t to) {
    if (from < 0) from = 0;
    if (to <= from) return std::string();
    int64_t character = -1;
    size_t begin = text.size(), end = text.size();
    for (size_t i = 0; i < text.size(); ++i) {
        if (!StartsCharacter(text[i])) continue;
        ++character;
        if (character == from) begin = i;
        if (character == to) { end = i; break; }
    }
    return begin >= end ? std::string() : text.substr(begin, end - begin);
}

// ===== RESULT =====

std::string UltraScriptResult::ErrorText() const {
    if (success) return std::string();
    return errorLine > 0 ? "Line " + std::to_string(errorLine) + ": " + errorMessage : errorMessage;
}

} // namespace UltraCanvas
