// include/UltraScript/UltraScriptValue.h
// The values an UltraScript works with - text, numbers, true / false, a
// colour, a point, a rectangle, a list, an application's object - and the
// rules for turning one into another. No UI, no exceptions.
// Version: 1.0.0 - values, their conversions and the result of a run
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"

#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace UltraCanvas {

class IUltraScriptable;
class UltraScriptValue;

// ===== TYPES =====
// What a value is. Any and Number are only ever declared, for a parameter or
// a property: "whatever it is", and "an integer or a real".
enum class UltraScriptType {
    Void, String, Integer, Real, Boolean, Color, Point, Rect, Object, List,
    Any, Number
};

// The name a script and the dictionary use: "string", "integer", "list" ...
const char* UltraScriptTypeName(UltraScriptType type);

// ===== LIST =====
// Shared by everything that holds it, as in JavaScript: a list passed to a
// function and appended to there is longer for the caller too.
struct UltraScriptList {
    std::vector<UltraScriptValue> items;
    UltraScriptList() = default;
    explicit UltraScriptList(std::vector<UltraScriptValue> from);
    UltraScriptList(const UltraScriptList&) = delete;
    UltraScriptList& operator=(const UltraScriptList&) = delete;
    // Lets go of lists inside lists one after another, not one inside the
    // other: a chain a script built a million deep would run out of stack.
    ~UltraScriptList();
};

// Whether `list` is `value` or somewhere inside it: putting `value` into
// `list` would then make a list that holds itself.
bool UltraScriptListIsIn(const UltraScriptList* list, const UltraScriptValue& value);

// ===== VALUE =====
class UltraScriptValue {
public:
    using ListPtr = std::shared_ptr<UltraScriptList>;
    using ObjectPtr = std::shared_ptr<IUltraScriptable>;

    UltraScriptValue() = default;                       // null
    UltraScriptValue(bool v) : data(v) {}
    UltraScriptValue(int v) : data(static_cast<int64_t>(v)) {}
    UltraScriptValue(int64_t v) : data(v) {}
    UltraScriptValue(double v) : data(v) {}
    UltraScriptValue(const char* v) : data(std::string(v ? v : "")) {}
    UltraScriptValue(std::string v) : data(std::move(v)) {}
    UltraScriptValue(const Color& v) : data(v) {}
    UltraScriptValue(const Point2Dd& v) : data(v) {}
    UltraScriptValue(const Rect2Dd& v) : data(v) {}
    UltraScriptValue(ObjectPtr v);                      // a null pointer is null
    UltraScriptValue(ListPtr v);
    static UltraScriptValue List(std::vector<UltraScriptValue> items);
    // Any other pointer would silently become true.
    template <class T> UltraScriptValue(T*) = delete;

    UltraScriptType Type() const;
    // "string", "list" - and for an object its class: "Shape".
    std::string TypeName() const;

    bool IsNull() const { return Type() == UltraScriptType::Void; }
    bool IsNumber() const { return Type() == UltraScriptType::Integer || Type() == UltraScriptType::Real; }
    bool IsString() const { return Type() == UltraScriptType::String; }
    bool IsList() const { return Type() == UltraScriptType::List; }
    bool IsObject() const { return Type() == UltraScriptType::Object; }

    // The value as it is; the type's zero when it is something else. Convert
    // with ToType first when it may be.
    const std::string& Text() const;
    int64_t Integer() const;                            // a real, truncated
    double Number() const;                              // an integer or a real
    bool Boolean() const;
    UltraCanvas::Color ColorValue() const;
    Point2Dd PointValue() const;
    Rect2Dd RectValue() const;
    ListPtr ListValue() const;
    ObjectPtr ObjectValue() const;

    // What `if` makes of it: null, false, 0 and "" are false, everything
    // else is true (an empty list too).
    bool IsTrue() const;

    // As text a person reads and `log` writes: 12.5, true, #FF0000,
    // point(1, 2), [1, 2, 3], Shape "Sun".
    std::string ToText() const;

    // The same thing? Numbers by value (1 is 1.0), a colour also against its
    // name ("red"), lists item by item, objects by what they stand for.
    bool Equals(const UltraScriptValue& other) const;

private:
    std::variant<std::monostate, std::string, int64_t, double, bool, UltraCanvas::Color,
                 Point2Dd, Rect2Dd, ObjectPtr, ListPtr> data;
};

// ===== CONVERSION =====
// `value` as `type`, by the language's rules: text that holds a number is a
// number and text that names a colour a colour, a real becomes an integer by
// dropping its fraction, anything but a list, an object or null becomes text,
// [x, y] is a point and [x, y, width, height] a rectangle. False when it
// cannot be; `out` is then left alone.
bool UltraScriptConvert(const UltraScriptValue& value, UltraScriptType type, UltraScriptValue& out);

// A colour a person writes: a CSS name ("red", "cornflowerblue"), #RGB,
// #RRGGBB, #RRGGBBAA, rgb(...), rgba(...), hsl(...), "transparent". False for
// anything else, where ParseColor would answer black.
bool UltraScriptParseColor(const std::string& text, Color& out);

// A number as text: a dot for the decimal point in every locale, no zeros
// nobody needs, twelve digits at most (0.1 + 0.2 is "0.3").
std::string UltraScriptNumberText(double value);

// The characters of UTF-8 text: how many, and the bytes of the ones from
// `from` up to and without `to` (clamped to the text).
size_t UltraScriptTextLength(const std::string& text);
std::string UltraScriptTextPart(const std::string& text, int64_t from, int64_t to);

// ===== RESULT OF A RUN =====
struct UltraScriptResult {
    bool success = false;
    UltraScriptValue value;          // what the script returned: `return`, else its last expression
    std::string valueText;           // the same as text; empty for null
    std::string errorMessage;        // English: it names the script's own words
    int errorLine = 0;               // from 1; 0 when no line is to blame
    int errorColumn = 0;             // from 1, in characters
    std::string errorType;           // "SyntaxError", "TypeError", "RuntimeError", "Stopped"
    double executionTime = 0;        // seconds
    int64_t commandsExecuted = 0;    // object commands and functions of the application

    // "Line 3: There is no variable called colour." - the message alone when
    // there is no line. Empty on success.
    std::string ErrorText() const;
};

} // namespace UltraCanvas
