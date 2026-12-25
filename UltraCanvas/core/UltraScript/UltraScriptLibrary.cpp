// core/UltraScript/UltraScriptLibrary.cpp
// The functions every UltraScript has: text, numbers, lists, colours, points
// and rectangles. Written as functions - length(name) - and most of them also
// behind a value: name.length(), list.append(4).
// Version: 1.1.0 - rangeTo
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptObject.h"
#include "UltraCanvasTextUtils.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace UltraCanvas {

namespace {

using Type = UltraScriptType;
using Value = UltraScriptValue;
using Call = UltraScriptCall;
using TypeRef = UltraScriptTypeRef;

constexpr size_t kLongestText = 8u * 1024u * 1024u;     // bytes
constexpr size_t kLongestList = 1'000'000u;             // items

// ===== TEXT =====

uint32_t ReadCharacter(const std::string& s, size_t& at) {
    const auto byte = [&](size_t i) { return static_cast<uint32_t>(static_cast<unsigned char>(s[i])); };
    const uint32_t c = byte(at);
    const int more = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
    uint32_t code = more == 0 ? c : more == 1 ? c & 0x1F : more == 2 ? c & 0x0F : c & 0x07;
    ++at;
    for (int i = 0; i < more && at < s.size(); ++i) code = (code << 6) | (byte(at++) & 0x3F);
    return code;
}

void AddCharacter(std::string& s, uint32_t code) {
    if (code < 0x80) s += static_cast<char>(code);
    else if (code < 0x800) { s += static_cast<char>(0xC0 | (code >> 6)); s += static_cast<char>(0x80 | (code & 0x3F)); }
    else if (code < 0x10000) {
        s += static_cast<char>(0xE0 | (code >> 12));
        s += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        s += static_cast<char>(0x80 | (code & 0x3F));
    } else {
        s += static_cast<char>(0xF0 | (code >> 18));
        s += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
        s += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        s += static_cast<char>(0x80 | (code & 0x3F));
    }
}

// Latin, Greek and Cyrillic letters, one for one, the same in every locale
// (towupper() is not: it does nothing for a in the C locale). A letter
// without a single partner - the German sharp s - stays.
uint32_t SwapCase(uint32_t c, bool upper) {
    if (c < 0x80) {
        if (upper) return c >= 'a' && c <= 'z' ? c - 32 : c;
        return c >= 'A' && c <= 'Z' ? c + 32 : c;
    }
    if (c == 0xFF) return upper ? 0x178 : c;
    if (c == 0x178) return upper ? c : 0xFF;
    if (c >= 0xC0 && c <= 0xFE && c != 0xD7 && c != 0xF7 && c != 0xDF)
        return upper ? (c >= 0xE0 ? c - 32 : c) : (c < 0xE0 ? c + 32 : c);
    // Latin Extended-A: pairs, the capital even in most of it, odd in two runs.
    if (c >= 0x100 && c <= 0x17E && c != 0x130 && c != 0x131 && c != 0x138 && c != 0x149 && c != 0x178) {
        const bool capitalOdd = (c >= 0x139 && c <= 0x148) || c >= 0x179;
        const bool isCapital = ((c & 1) != 0) == capitalOdd;
        return upper ? (isCapital ? c : c - 1) : (isCapital ? c + 1 : c);
    }
    if (upper) {
        if (c == 0x3AC) return 0x386;
        if (c >= 0x3AD && c <= 0x3AF) return c - 37;
        if (c == 0x3CC) return 0x38C;
        if (c == 0x3CD || c == 0x3CE) return c - 63;
        if (c == 0x3C2) return 0x3A3;
        if (c >= 0x3B1 && c <= 0x3CB) return c - 32;
        if (c >= 0x430 && c <= 0x44F) return c - 32;
        if (c >= 0x450 && c <= 0x45F) return c - 80;
    } else {
        if (c == 0x386) return 0x3AC;
        if (c >= 0x388 && c <= 0x38A) return c + 37;
        if (c == 0x38C) return 0x3CC;
        if (c == 0x38E || c == 0x38F) return c + 63;
        if (c >= 0x391 && c <= 0x3AB && c != 0x3A2) return c + 32;
        if (c >= 0x410 && c <= 0x42F) return c + 32;
        if (c >= 0x400 && c <= 0x40F) return c + 80;
    }
    return c;
}

std::string InCase(const std::string& text, bool upper) {
    std::string out;
    out.reserve(text.size());
    for (size_t at = 0; at < text.size();) AddCharacter(out, SwapCase(ReadCharacter(text, at), upper));
    return out;
}

// Characters in front of byte `at`.
int64_t CharactersTo(const std::string& text, size_t at) {
    return static_cast<int64_t>(UltraScriptTextLength(text.substr(0, at)));
}

// ===== NUMBERS =====

// The largest or smallest of the arguments, or of the items of one list.
Value Extreme(Call& call, bool largest) {
    std::vector<Value> numbers;
    if (call.Count() == 1 && call[0].IsList()) numbers = call[0].ListValue()->items;
    else for (size_t i = 0; i < call.Count(); ++i) numbers.push_back(call[i]);
    if (numbers.empty()) return call.Fail("An empty list has no smallest or largest number");
    Value best;
    for (const auto& n : numbers) {
        Value v;
        if (!UltraScriptConvert(n, Type::Number, v)) return call.Fail("Only numbers can be compared here, not " + n.TypeName());
        if (best.IsNull() || (largest ? v.Number() > best.Number() : v.Number() < best.Number())) best = v;
    }
    return best;
}

// A rounded real: an integer where one can hold it.
Value Whole(double v) {
    if (std::isfinite(v) && std::fabs(v) < 9.0e15) return Value(static_cast<int64_t>(v));
    return Value(v);
}

std::mt19937_64& Dice() {
    static std::mt19937_64 dice{ std::random_device{}() };
    return dice;
}

// ===== LISTS =====

bool Position(Call& call, int64_t index, size_t count, bool atEndToo, size_t& out) {
    const int64_t last = static_cast<int64_t>(count) - (atEndToo ? 0 : 1);
    if (index < 0 || index > last) {
        call.Fail(count == 0 && !atEndToo ? "The list is empty"
                                          : "There is no item " + std::to_string(index) + ": the list goes from 0 to " + std::to_string(last));
        return false;
    }
    out = static_cast<size_t>(index);
    return true;
}

// Orders numbers among themselves and texts among themselves.
bool Sortable(const std::vector<Value>& items) {
    bool numbers = true, texts = true;
    for (const auto& v : items) {
        if (!v.IsNumber() || std::isnan(v.Number())) numbers = false;
        if (!v.IsString()) texts = false;
    }
    return numbers || texts;
}

uint8_t Channel(double v) { return static_cast<uint8_t>(std::lround(std::clamp(std::isfinite(v) ? v : 0.0, 0.0, 255.0))); }

constexpr double kPi = 3.14159265358979323846;

} // namespace

std::vector<UltraScriptFunction> UltraScriptStandardLibrary() {
    std::vector<UltraScriptFunction> all;
    const auto add = [&all](const char* name, const char* description, std::vector<UltraScriptParameter> parameters, TypeRef result,
                            int receiver, std::function<Value(Call&)> run, bool anyNumber = false) {
        UltraScriptFunction f;
        f.name = name;
        f.description = description;
        f.parameters = std::move(parameters);
        f.result = std::move(result);
        f.receiver = receiver;
        f.run = std::move(run);
        f.anyNumber = anyNumber;
        all.push_back(std::move(f));
    };

    // ----- output -----
    add("log", "Writes a line to the script's output: the values, a space between them.",
        {{"value", Type::Any, "What to write"}}, Type::Void, -1, [](Call& c) {
            std::string line;
            for (size_t i = 0; i < c.Count(); ++i) line += (i > 0 ? " " : "") + c[i].ToText();
            if (c.log) c.log(line);
            return Value();
        }, true);

    // ----- values -----
    add("typeOf", "What a value is: \"string\", \"integer\", \"list\", \"Shape\" ...",
        {{"value", Type::Any, "The value"}}, Type::String, -1, [](Call& c) { return Value(c[0].TypeName()); });
    add("toString", "The value as text.", {{"value", Type::Any, "The value"}}, Type::String, 0, [](Call& c) { return Value(c[0].ToText()); });
    add("toInt", "The value as an integer, its fraction dropped.", {{"value", Type::Any, "A number, or text that holds one"}}, Type::Integer, 0, [](Call& c) {
        if (c[0].Type() == Type::Boolean) return Value(c[0].Boolean() ? 1 : 0);
        Value v;
        return UltraScriptConvert(c[0], Type::Integer, v) ? v : c.Fail(c[0].ToText() + " is not a number");
    });
    add("toReal", "The value as a real number.", {{"value", Type::Any, "A number, or text that holds one"}}, Type::Real, 0, [](Call& c) {
        if (c[0].Type() == Type::Boolean) return Value(c[0].Boolean() ? 1.0 : 0.0);
        Value v;
        return UltraScriptConvert(c[0], Type::Real, v) ? v : c.Fail(c[0].ToText() + " is not a number");
    });
    add("toBool", "Whether the value counts as true in an if. The text \"false\" does not.", {{"value", Type::Any, "The value"}}, Type::Boolean, 0,
        [](Call& c) { return Value(c[0].IsTrue() && !(c[0].IsString() && c[0].Text() == "false")); });

    // ----- text -----
    add("length", "The characters of a text, or the items of a list.", {{"value", Type::Any, "A text or a list"}}, Type::Integer, 0, [](Call& c) {
        if (c[0].IsList()) return Value(static_cast<int64_t>(c[0].ListValue()->items.size()));
        Value text;
        if (!UltraScriptConvert(c[0], Type::String, text)) return c.Fail("Only a text or a list has a length, not " + c[0].TypeName());
        return Value(static_cast<int64_t>(UltraScriptTextLength(text.Text())));
    });
    add("uppercase", "The text in capital letters.", {{"text", Type::String, "The text"}}, Type::String, 0, [](Call& c) { return Value(InCase(c[0].Text(), true)); });
    add("lowercase", "The text in small letters.", {{"text", Type::String, "The text"}}, Type::String, 0, [](Call& c) { return Value(InCase(c[0].Text(), false)); });
    add("trim", "The text without the spaces around it.", {{"text", Type::String, "The text"}}, Type::String, 0, [](Call& c) { return Value(Trim(c[0].Text())); });
    add("substring", "Part of a text: from one character up to, not with, another. The first is 0.",
        {{"text", Type::String, "The text"}, {"start", Type::Integer, "The first character"}, {"end", Type::Integer, "The character behind the last; the rest when left out", true}},
        Type::String, 0, [](Call& c) {
            return Value(UltraScriptTextPart(c[0].Text(), c[1].Integer(), c.Has(2) ? c[2].Integer() : static_cast<int64_t>(c[0].Text().size())));
        });
    add("replace", "The text with every `find` replaced.",
        {{"text", Type::String, "The text"}, {"find", Type::String, "What to look for"}, {"with", Type::String, "What to put there"}},
        Type::String, 0, [](Call& c) {
            const std::string& text = c[0].Text();
            const std::string& find = c[1].Text();
            if (find.empty()) return c.Fail("There is nothing to look for: the second text is empty");
            std::string out;
            size_t at = 0;
            for (size_t hit = text.find(find); hit != std::string::npos; hit = text.find(find, at)) {
                out.append(text, at, hit - at);
                out += c[2].Text();
                at = hit + find.size();
                if (out.size() > kLongestText) return c.Fail("The text grows too long");
            }
            out.append(text, at, std::string::npos);
            return Value(out);
        });
    add("startsWith", "Whether a text begins with another.", {{"text", Type::String, "The text"}, {"start", Type::String, "The beginning"}}, Type::Boolean, 0,
        [](Call& c) { return Value(c[0].Text().compare(0, c[1].Text().size(), c[1].Text()) == 0); });
    add("endsWith", "Whether a text ends with another.", {{"text", Type::String, "The text"}, {"end", Type::String, "The end"}}, Type::Boolean, 0, [](Call& c) {
        const std::string& text = c[0].Text();
        const std::string& end = c[1].Text();
        return Value(text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0);
    });
    add("split", "The parts of a text between a separator, as a list.",
        {{"text", Type::String, "The text"}, {"separator", Type::String, "What stands between the parts; empty: every character by itself"}},
        Type::List, 0, [](Call& c) {
            const std::string& text = c[0].Text();
            const std::string& separator = c[1].Text();
            std::vector<Value> parts;
            if (separator.empty()) {
                for (size_t at = 0; at < text.size();) {
                    const size_t start = at;
                    ReadCharacter(text, at);
                    parts.emplace_back(text.substr(start, at - start));
                    if (parts.size() > kLongestList) return c.Fail("The list grows too long");
                }
                return Value::List(std::move(parts));
            }
            size_t at = 0;
            for (size_t hit = text.find(separator); hit != std::string::npos; hit = text.find(separator, at)) {
                parts.emplace_back(text.substr(at, hit - at));
                at = hit + separator.size();
                if (parts.size() > kLongestList) return c.Fail("The list grows too long");
            }
            parts.emplace_back(text.substr(at));
            return Value::List(std::move(parts));
        });
    add("join", "The items of a list as one text.",
        {{"list", Type::List, "The list"}, {"separator", Type::String, "What to put between the items; nothing when left out", true}},
        Type::String, 0, [](Call& c) {
            std::string out;
            bool first = true;
            for (const auto& item : c[0].ListValue()->items) {
                if (!first) out += c[1].Text();
                first = false;
                out += item.ToText();
                if (out.size() > kLongestText) return c.Fail("The text grows too long");
            }
            return Value(out);
        });

    // ----- text and lists -----
    add("contains", "Whether a text holds another text, or a list an item.",
        {{"where", Type::Any, "A text or a list"}, {"what", Type::Any, "What to look for"}}, Type::Boolean, 0, [](Call& c) {
            if (c[0].IsList()) {
                const auto& items = c[0].ListValue()->items;
                return Value(std::any_of(items.begin(), items.end(), [&c](const Value& v) { return v.Equals(c[1]); }));
            }
            Value text, what;
            if (!UltraScriptConvert(c[0], Type::String, text)) return c.Fail("Only a text or a list can contain something, not " + c[0].TypeName());
            if (!UltraScriptConvert(c[1], Type::String, what)) return c.Fail("A text cannot contain " + c[1].TypeName());
            return Value(text.Text().find(what.Text()) != std::string::npos);
        });
    add("indexOf", "Where a text or a list holds something, counted from 0; -1 when it does not.",
        {{"where", Type::Any, "A text or a list"}, {"what", Type::Any, "What to look for"}}, Type::Integer, 0, [](Call& c) {
            if (c[0].IsList()) {
                const auto& items = c[0].ListValue()->items;
                const auto it = std::find_if(items.begin(), items.end(), [&c](const Value& v) { return v.Equals(c[1]); });
                return Value(it == items.end() ? int64_t{-1} : static_cast<int64_t>(it - items.begin()));
            }
            Value text, what;
            if (!UltraScriptConvert(c[0], Type::String, text)) return c.Fail("Only a text or a list can contain something, not " + c[0].TypeName());
            if (!UltraScriptConvert(c[1], Type::String, what)) return c.Fail("A text cannot contain " + c[1].TypeName());
            const size_t hit = text.Text().find(what.Text());
            return Value(hit == std::string::npos ? int64_t{-1} : CharactersTo(text.Text(), hit));
        });

    // ----- numbers -----
    add("abs", "The number without its sign.", {{"number", Type::Number, "The number"}}, Type::Number, 0, [](Call& c) {
        if (c[0].Type() == Type::Integer && c[0].Integer() > INT64_MIN) return Value(c[0].Integer() < 0 ? -c[0].Integer() : c[0].Integer());
        return Value(std::fabs(c[0].Number()));
    });
    add("round", "The nearest whole number, or the nearest with that many decimals; a half goes away from 0.",
        {{"number", Type::Number, "The number"}, {"decimals", Type::Integer, "Decimals to keep; none when left out", true}}, Type::Number, 0, [](Call& c) {
            if (c[0].Type() == Type::Integer && c[1].Integer() >= 0) return c[0];
            const double k = std::pow(10.0, static_cast<double>(std::clamp<int64_t>(c[1].Integer(), -15, 15)));
            const double v = std::round(c[0].Number() * k) / k;
            return c[1].Integer() > 0 ? Value(v) : Whole(v);
        });
    add("floor", "The whole number at or below.", {{"number", Type::Number, "The number"}}, Type::Number, 0, [](Call& c) { return c[0].Type() == Type::Integer ? c[0] : Whole(std::floor(c[0].Number())); });
    add("ceil", "The whole number at or above.", {{"number", Type::Number, "The number"}}, Type::Number, 0, [](Call& c) { return c[0].Type() == Type::Integer ? c[0] : Whole(std::ceil(c[0].Number())); });
    add("min", "The smallest of the numbers, or of a list of them.", {{"number", Type::Any, "A number, or a list"}}, Type::Number, -1, [](Call& c) { return Extreme(c, false); }, true);
    add("max", "The largest of the numbers, or of a list of them.", {{"number", Type::Any, "A number, or a list"}}, Type::Number, -1, [](Call& c) { return Extreme(c, true); }, true);
    add("sqrt", "The square root.", {{"number", Type::Real, "The number, 0 or more"}}, Type::Real, 0, [](Call& c) {
        return c[0].Number() < 0 ? c.Fail("A negative number has no square root") : Value(std::sqrt(c[0].Number()));
    });
    add("pow", "A number to the power of another.", {{"number", Type::Real, "The number"}, {"power", Type::Real, "The power"}}, Type::Real, 0, [](Call& c) {
        const double v = std::pow(c[0].Number(), c[1].Number());
        return std::isfinite(v) ? Value(v) : c.Fail("This power has no result, or one too large");
    });
    add("sin", "The sine of an angle in radians: sin(radians(30)).", {{"angle", Type::Real, "The angle"}}, Type::Real, 0, [](Call& c) { return Value(std::sin(c[0].Number())); });
    add("cos", "The cosine of an angle in radians.", {{"angle", Type::Real, "The angle"}}, Type::Real, 0, [](Call& c) { return Value(std::cos(c[0].Number())); });
    add("tan", "The tangent of an angle in radians.", {{"angle", Type::Real, "The angle"}}, Type::Real, 0, [](Call& c) { return Value(std::tan(c[0].Number())); });
    add("atan2", "The angle, in radians, of the direction x, y.", {{"y", Type::Real, "Up or down"}, {"x", Type::Real, "Left or right"}}, Type::Real, -1,
        [](Call& c) { return Value(std::atan2(c[0].Number(), c[1].Number())); });
    add("radians", "Degrees as radians.", {{"degrees", Type::Real, "The angle in degrees"}}, Type::Real, 0, [](Call& c) { return Value(c[0].Number() * kPi / 180.0); });
    add("degrees", "Radians as degrees.", {{"radians", Type::Real, "The angle in radians"}}, Type::Real, 0, [](Call& c) { return Value(c[0].Number() * 180.0 / kPi); });
    add("random", "A random number: random() from 0 up to 1, random(1, 6) a whole number from 1 to 6.",
        {{"from", Type::Integer, "The smallest", true}, {"to", Type::Integer, "The largest", true}}, Type::Number, -1, [](Call& c) {
            if (!c.Has(0)) return Value(std::uniform_real_distribution<double>(0.0, 1.0)(Dice()));
            int64_t from = c.Has(1) ? c[0].Integer() : 0, to = c.Has(1) ? c[1].Integer() : c[0].Integer();
            if (from > to) std::swap(from, to);
            return Value(std::uniform_int_distribution<int64_t>(from, to)(Dice()));
        });

    // ----- lists -----
    // A hair less, or more, than the quotient: 0 to 1 by 0.1 is ten numbers
    // without the 1 and eleven with it.
    const auto numbers = [](Call& c, const Value& from, const Value& to, const Value& step, bool withTheLast) {
        const double a = from.Number(), b = to.Number(), s = step.Number();
        if (s == 0 || !std::isfinite(a) || !std::isfinite(b) || !std::isfinite(s)) return c.Fail("The step of a range cannot be 0");
        const double count = withTheLast ? std::floor((b - a) / s + 1e-9) + 1 : std::ceil((b - a) / s - 1e-9);
        if (count > static_cast<double>(kLongestList)) return c.Fail("A range of more than a million numbers is too long");
        const bool whole = from.Type() == Type::Integer && step.Type() == Type::Integer;
        std::vector<Value> items;
        for (int64_t i = 0; i < static_cast<int64_t>(count); ++i)
            items.push_back(whole ? Value(from.Integer() + i * step.Integer()) : Value(a + static_cast<double>(i) * s));
        return Value::List(std::move(items));
    };
    add("range", "The whole numbers from one up to, not with, another: range(3) is [0, 1, 2], range(1, 4) is [1, 2, 3].",
        {{"from", Type::Number, "The first; with one argument, the number to stop at"}, {"to", Type::Number, "The number to stop at", true}, {"step", Type::Number, "From one to the next; 1 when left out", true}},
        Type::List, -1, [numbers](Call& c) {
            const Value from = c.Has(1) ? c[0] : Value(0), to = c.Has(1) ? c[1] : c[0];
            return numbers(c, from, to, c.Has(2) ? c[2] : Value(1), false);
        });
    add("rangeTo", "The whole numbers from one up to and with another: rangeTo(1, 3) is [1, 2, 3].",
        {{"from", Type::Number, "The first"}, {"to", Type::Number, "The last"}, {"step", Type::Number, "From one to the next; 1 when left out", true}},
        Type::List, -1, [numbers](Call& c) { return numbers(c, c[0], c[1], c.Has(2) ? c[2] : Value(1), true); });
    add("count", "The number of items in a list.", {{"list", Type::List, "The list"}}, Type::Integer, 0,
        [](Call& c) { return Value(static_cast<int64_t>(c[0].ListValue()->items.size())); });
    add("first", "The first item of a list.", {{"list", Type::List, "The list"}}, Type::Any, 0, [](Call& c) {
        const auto& items = c[0].ListValue()->items;
        return items.empty() ? c.Fail("The list is empty") : items.front();
    });
    add("last", "The last item of a list.", {{"list", Type::List, "The list"}}, Type::Any, 0, [](Call& c) {
        const auto& items = c[0].ListValue()->items;
        return items.empty() ? c.Fail("The list is empty") : items.back();
    });
    add("item", "An item of a list by its number, from 0; list[2] is the same.", {{"index", Type::Integer, "Its number"}, {"list", Type::List, "The list"}}, Type::Any, 1, [](Call& c) {
        const auto& items = c[1].ListValue()->items;
        size_t at = 0;
        return Position(c, c[0].Integer(), items.size(), false, at) ? items[at] : Value();
    });
    add("append", "Puts a value at the end of a list. The list itself grows.", {{"list", Type::List, "The list"}, {"value", Type::Any, "The value"}}, Type::List, 0, [](Call& c) {
        const auto list = c[0].ListValue();
        if (list->items.size() >= kLongestList) return c.Fail("The list grows too long");
        if (UltraScriptListIsIn(list.get(), c[1])) return c.Fail("A list cannot hold itself");
        list->items.push_back(c[1]);
        return c[0];
    });
    add("insert", "Puts a value into a list in front of an item. The list itself grows.",
        {{"list", Type::List, "The list"}, {"index", Type::Integer, "The number the value will have, from 0"}, {"value", Type::Any, "The value"}}, Type::List, 0, [](Call& c) {
            const auto list = c[0].ListValue();
            size_t at = 0;
            if (!Position(c, c[1].Integer(), list->items.size(), true, at)) return Value();
            if (list->items.size() >= kLongestList) return c.Fail("The list grows too long");
            if (UltraScriptListIsIn(list.get(), c[2])) return c.Fail("A list cannot hold itself");
            list->items.insert(list->items.begin() + static_cast<std::ptrdiff_t>(at), c[2]);
            return c[0];
        });
    add("removeItem", "Takes an item out of a list and returns it. The list itself shrinks.",
        {{"list", Type::List, "The list"}, {"index", Type::Integer, "Its number, from 0"}}, Type::Any, 0, [](Call& c) {
            const auto list = c[0].ListValue();
            size_t at = 0;
            if (!Position(c, c[1].Integer(), list->items.size(), false, at)) return Value();
            Value gone = list->items[at];
            list->items.erase(list->items.begin() + static_cast<std::ptrdiff_t>(at));
            return gone;
        });
    add("reverse", "A new list with the items the other way round.", {{"list", Type::List, "The list"}}, Type::List, 0, [](Call& c) {
        std::vector<Value> items = c[0].ListValue()->items;
        std::reverse(items.begin(), items.end());
        return Value::List(std::move(items));
    });
    add("sort", "A new list with the items in order: numbers by size, texts by their characters.", {{"list", Type::List, "The list"}}, Type::List, 0, [](Call& c) {
        std::vector<Value> items = c[0].ListValue()->items;
        if (!Sortable(items)) return c.Fail("Only a list of numbers or a list of texts can be sorted");
        std::stable_sort(items.begin(), items.end(), [](const Value& a, const Value& b) {
            return a.IsString() ? a.Text() < b.Text() : a.Number() < b.Number();
        });
        return Value::List(std::move(items));
    });
    add("slice", "Part of a list, as a new one: from one item up to, not with, another. The first is 0.",
        {{"list", Type::List, "The list"}, {"start", Type::Integer, "The first item"}, {"end", Type::Integer, "The item behind the last; the rest when left out", true}},
        Type::List, 0, [](Call& c) {
            const auto& items = c[0].ListValue()->items;
            const auto size = static_cast<int64_t>(items.size());
            const int64_t from = std::clamp<int64_t>(c[1].Integer(), 0, size);
            const int64_t to = std::clamp<int64_t>(c.Has(2) ? c[2].Integer() : size, from, size);
            return Value::List(std::vector<Value>(items.begin() + from, items.begin() + to));
        });

    // ----- colours, points, rectangles -----
    add("rgb", "A colour from its red, green and blue parts, 0 to 255; the fourth is how solid it is, 255 when left out.",
        {{"red", Type::Real, "0 to 255"}, {"green", Type::Real, "0 to 255"}, {"blue", Type::Real, "0 to 255"}, {"alpha", Type::Real, "0 (clear) to 255 (solid)", true}},
        Type::Color, -1, [](Call& c) {
            return Value(Color(Channel(c[0].Number()), Channel(c[1].Number()), Channel(c[2].Number()), c.Has(3) ? Channel(c[3].Number()) : uint8_t{255}));
        });
    add("hsl", "A colour from its hue, saturation and lightness.",
        {{"hue", Type::Real, "0 to 360: 0 red, 120 green, 240 blue"}, {"saturation", Type::Real, "0 to 100"}, {"lightness", Type::Real, "0 (black) to 100 (white)"}},
        Type::Color, -1, [](Call& c) {
            double hue = std::fmod(c[0].Number(), 360.0);
            if (hue < 0) hue += 360.0;
            const double s = std::clamp(c[1].Number(), 0.0, 100.0) / 100.0, l = std::clamp(c[2].Number(), 0.0, 100.0) / 100.0;
            const double chroma = (1.0 - std::fabs(2.0 * l - 1.0)) * s;
            const auto part = [&](double n) {
                const double k = std::fmod(n + hue / 30.0, 12.0);
                return Channel((l - chroma / 2.0 * std::max(-1.0, std::min({ k - 3.0, 9.0 - k, 1.0 }))) * 255.0);
            };
            return Value(Color(part(0), part(8), part(4)));
        });
    add("color", "A colour from text: a name (\"red\"), \"#FF8000\", \"rgb(255, 128, 0)\".", {{"text", Type::Color, "The colour"}}, Type::Color, -1, [](Call& c) { return c[0]; });
    add("point", "A point.", {{"x", Type::Real, "To the right"}, {"y", Type::Real, "Down"}}, Type::Point, -1, [](Call& c) { return Value(Point2Dd(c[0].Number(), c[1].Number())); });
    add("rect", "A rectangle.", {{"x", Type::Real, "Its left edge"}, {"y", Type::Real, "Its top edge"}, {"width", Type::Real, "Its width"}, {"height", Type::Real, "Its height"}},
        Type::Rect, -1, [](Call& c) { return Value(Rect2Dd(c[0].Number(), c[1].Number(), c[2].Number(), c[3].Number())); });
    return all;
}

} // namespace UltraCanvas
