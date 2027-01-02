// core/UltraDatabase/UltraDatabaseDuckdbDriver.cpp
// The DuckDB driver: an embedded engine for analysis, in a file or in memory,
// over the library UltraDatabaseDuckdbLoader.cpp finds at run time. In every
// build; without the library a connection answers DriverNotFound.
//
// What it does that DuckDB alone would not:
//   - COMMIT of a transaction one of whose statements failed is an error.
//     DuckDB answers it with success and has saved nothing.
//   - A connection starts locked down (LockedDown below): SQL text reaches
//     no file but the database, no extension and no setting.
//   - Two connections to one file share one database (the instance cache).
//     Opened twice in one process, each would overwrite the other.
//   - A value reads as the engine-neutral type that holds it, everything
//     else as DuckDB's own text; a type it cannot read is an error naming
//     the column, never an empty value.
//   - A cursor whose query fails says why. DuckDB 1.5 sometimes answers only
//     "Interrupted!", which is what a cancelled one says (DuckdbCursor).
//   - What is open at exit is closed before the library goes.
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDatabaseDuckdbApi.h"
#include "UltraDatabaseInternal.h"

#include "UltraDatabase/UltraDatabaseDuckdb.h"
#include "UltraDatabase/UltraDatabasePlugins.h"

#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <exception>
#include <filesystem>
#include <limits>
#include <locale>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ultradb_internal {

// A DuckDB script cut into its statements at the semicolons outside text and
// comments, which DuckDB spells as PostgreSQL does. Each trimmed, without its
// ';'; one of only space and comments dropped.
std::vector<std::string> DuckdbStatements(const std::string& sql) {
    std::vector<std::string> statements;
    size_t begin = 0;
    bool content = false;
    auto finish = [&](size_t end) {
        if (content) {
            while (begin < end && std::isspace(static_cast<unsigned char>(sql[begin]))) ++begin;
            while (end > begin && std::isspace(static_cast<unsigned char>(sql[end - 1]))) --end;
            statements.push_back(sql.substr(begin, end - begin));
        }
        content = false;
    };
    for (size_t i = 0; i < sql.size();) {
        if (const size_t past = PostgresUeberspringen(sql, i); past > i) {
            const bool comment = sql[i] == '-' || sql[i] == '/';
            content = content || !comment;
            i = past;
            continue;
        }
        if (sql[i] == ';') {
            finish(i);
            begin = i + 1;
        } else if (!std::isspace(static_cast<unsigned char>(sql[i]))) {
            content = true;
        }
        ++i;
    }
    finish(sql.size());
    return statements;
}

namespace {

using namespace duckdb_api;

const char* kDriverId = "duckdb";

UltraDbResult Fail(UltraDbResultCode code, const std::string& message) {
    return UltraDbResult::Error(code, message, kDriverId);
}

bool Contains(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

std::string Upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// ---- Errors ----------------------------------------------------------------

UltraDbResultCode MapError(ErrorType type, const std::string& message) {
    switch (type) {
        case ErrorType::Constraint:   return UltraDbResultCode::ConstraintViolation;
        case ErrorType::Interrupt:    return UltraDbResultCode::Cancelled;
        case ErrorType::Conversion:
        case ErrorType::MismatchType: return UltraDbResultCode::TypeMismatch;
        case ErrorType::Transaction:
            // One type for three things: a key another transaction took first,
            // which only the COMMIT can see; a row another transaction changed,
            // worth trying again; and BEGIN or COMMIT out of place.
            if (Contains(message, "constraint violation")) return UltraDbResultCode::ConstraintViolation;
            if (Contains(message, "onflict"))              return UltraDbResultCode::Busy;
            return UltraDbResultCode::QueryFailed;
        default:                      return UltraDbResultCode::QueryFailed;
    }
}

// A statement DuckDB would not prepare: it gives the message only, which
// starts with the error's kind.
UltraDbResult PrepareFailure(const char* said) {
    const std::string message = said && *said ? said : "DuckDB cannot prepare this statement";
    ErrorType type = ErrorType::Invalid;
    if (message.rfind("Constraint Error", 0) == 0)              type = ErrorType::Constraint;
    else if (message.rfind("Conversion Error", 0) == 0)         type = ErrorType::Conversion;
    else if (message.rfind("Mismatch Type Error", 0) == 0)      type = ErrorType::MismatchType;
    else if (message.rfind("TransactionContext Error", 0) == 0) type = ErrorType::Transaction;
    else if (message.rfind("INTERRUPT Error", 0) == 0)          type = ErrorType::Interrupt;
    return Fail(MapError(type, message), message);
}

UltraDbResult ResultFailure(const Api& api, Result& result) {
    const char* said = api.ResultError(&result);
    const std::string message = said && *said ? said : "DuckDB failed and does not say why";
    return Fail(MapError(api.ResultErrorType(&result), message), message);
}

UltraDbResult Ended() {
    return Fail(UltraDbResultCode::Misuse, "the program is ending: its DuckDB connections are closed");
}

UltraDbResult Stopped() { return Fail(UltraDbResultCode::Cancelled, "cancelled"); }

// ---- Types and values ------------------------------------------------------

// DuckDB's string, taken over.
std::string TakeText(const Api& api, char* text) {
    std::string out = text ? text : "";
    if (text) api.Free(text);
    return out;
}

// A column's type - for a nested one, with the types inside it.
class ColumnType {
public:
    ColumnType(const Api& api, LogicalType handle) : api_(api), handle_(handle), id(api.GetTypeId(handle)) {
        switch (id) {
            case TypeId::Decimal:
                width    = api.DecimalWidth(handle);
                scale    = api.DecimalScale(handle);
                internal = api.DecimalInternalType(handle);
                break;
            case TypeId::Enum:
                internal = api.EnumInternalType(handle);
                break;
            case TypeId::List:
                AddChild("", api.ListTypeChildType(handle));
                break;
            case TypeId::Array:
                length = api.ArrayTypeArraySize(handle);
                AddChild("", api.ArrayTypeChildType(handle));
                break;
            case TypeId::Map:
                AddChild("key", api.MapTypeKeyType(handle));
                AddChild("value", api.MapTypeValueType(handle));
                break;
            case TypeId::Struct:
                for (Idx i = 0, n = api.StructTypeChildCount(handle); i < n; ++i)
                    AddChild(TakeText(api, api.StructTypeChildName(handle, i)), api.StructTypeChildType(handle, i));
                break;
            case TypeId::Union:
                for (Idx i = 0, n = api.UnionTypeMemberCount(handle); i < n; ++i)
                    AddChild(TakeText(api, api.UnionTypeMemberName(handle, i)), api.UnionTypeMemberType(handle, i));
                break;
            default:
                break;
        }
    }
    ~ColumnType() { if (!DuckdbExiting()) api_.DestroyLogicalType(&handle_); }
    ColumnType(const ColumnType&) = delete;
    ColumnType& operator=(const ColumnType&) = delete;

    LogicalType Handle() const { return handle_; }
    const ColumnType& Child(size_t i) const { return *children[i].second; }

    // An ENUM's texts, read once.
    const std::string& EnumText(uint32_t index) const {
        if (enumTexts_.empty())
            for (uint32_t i = 0, n = api_.EnumDictionarySize(handle_); i < n; ++i)
                enumTexts_.push_back(TakeText(api_, api_.EnumDictionaryValue(handle_, i)));
        static const auto& kNone = *new std::string;   // not destroyed: see RunAtExit
        return index < enumTexts_.size() ? enumTexts_[index] : kNone;
    }

    // DuckDB's spelling, as typeof() gives it; an enumeration as "ENUM"
    // unless it has a name, since its list of values can be any length.
    std::string Name() const {
        if (std::string alias = TakeText(api_, api_.LogicalTypeGetAlias(handle_)); !alias.empty()) return alias;
        switch (id) {
            case TypeId::Boolean:       return "BOOLEAN";
            case TypeId::TinyInt:       return "TINYINT";
            case TypeId::SmallInt:      return "SMALLINT";
            case TypeId::Integer:       return "INTEGER";
            case TypeId::BigInt:        return "BIGINT";
            case TypeId::UTinyInt:      return "UTINYINT";
            case TypeId::USmallInt:     return "USMALLINT";
            case TypeId::UInteger:      return "UINTEGER";
            case TypeId::UBigInt:       return "UBIGINT";
            case TypeId::HugeInt:       return "HUGEINT";
            case TypeId::UHugeInt:      return "UHUGEINT";
            case TypeId::BigNum:        return "BIGNUM";
            case TypeId::Float:         return "FLOAT";
            case TypeId::Double:        return "DOUBLE";
            case TypeId::Decimal:       return "DECIMAL(" + std::to_string(width) + "," + std::to_string(scale) + ")";
            case TypeId::Varchar:       return "VARCHAR";
            case TypeId::Blob:          return "BLOB";
            case TypeId::Bit:           return "BIT";
            case TypeId::Uuid:          return "UUID";
            case TypeId::Date:          return "DATE";
            case TypeId::Time:          return "TIME";
            case TypeId::TimeNs:        return "TIME_NS";
            case TypeId::TimeTz:        return "TIME WITH TIME ZONE";
            case TypeId::Timestamp:     return "TIMESTAMP";
            case TypeId::TimestampS:    return "TIMESTAMP_S";
            case TypeId::TimestampMs:   return "TIMESTAMP_MS";
            case TypeId::TimestampNs:   return "TIMESTAMP_NS";
            case TypeId::TimestampTz:   return "TIMESTAMP WITH TIME ZONE";
            case TypeId::TimestampTzNs: return "TIMESTAMP_NS WITH TIME ZONE";
            case TypeId::Interval:      return "INTERVAL";
            case TypeId::Enum:          return "ENUM";
            case TypeId::SqlNull:       return "NULL";
            case TypeId::Geometry:      return "GEOMETRY";
            case TypeId::Variant:       return "VARIANT";
            case TypeId::List:          return Child(0).Name() + "[]";
            case TypeId::Array:         return Child(0).Name() + "[" + std::to_string(length) + "]";
            case TypeId::Map:           return "MAP(" + Child(0).Name() + ", " + Child(1).Name() + ")";
            case TypeId::Struct:        return "STRUCT(" + Members() + ")";
            case TypeId::Union:         return "UNION(" + Members() + ")";
            default:                    return "type " + std::to_string(static_cast<int>(id));
        }
    }

    // This type, or one inside it, that ReadValue has no way to read.
    const ColumnType* Unreadable() const {
        switch (id) {
            case TypeId::Invalid:
            case TypeId::Geometry:
            case TypeId::Variant:
                return this;
            default:
                if (id > TypeId::TimestampTzNs) return this;   // of a DuckDB newer than this driver
        }
        for (const auto& child : children)
            if (const ColumnType* found = child.second->Unreadable()) return found;
        return nullptr;
    }

private:
    const Api&  api_;
    LogicalType handle_;
    mutable std::vector<std::string> enumTexts_;

    void AddChild(std::string name, LogicalType type) {
        children.emplace_back(std::move(name), std::make_unique<ColumnType>(api_, type));
    }
    std::string Members() const {
        std::string out;
        for (const auto& child : children) {
            if (!out.empty()) out += ", ";
            out += child.first + " " + child.second->Name();
        }
        return out;
    }

public:
    TypeId  id;
    uint8_t width = 0;
    uint8_t scale = 0;
    TypeId  internal = TypeId::Invalid;   // what holds a DECIMAL or an ENUM
    Idx     length = 0;                   // an ARRAY's
    std::vector<std::pair<std::string, std::unique_ptr<ColumnType>>> children;
};

// One vector of values, with what is asked of it row by row.
struct Cells {
    Cells(const Api& api, Vector v) : vector(v), data(api.VectorGetData(v)), validity(api.VectorGetValidity(v)) {}
    bool IsNull(Idx row) const { return validity && ((validity[row / 64] >> (row % 64)) & 1) == 0; }
    template <class T> const T& At(Idx row) const { return static_cast<const T*>(data)[row]; }

    Vector          vector;
    const void*     data;
    const uint64_t* validity;   // null: no value is NULL
};

uint32_t EnumIndex(const ColumnType& type, const Cells& cells, Idx row) {
    switch (type.internal) {
        case TypeId::UTinyInt:  return cells.At<uint8_t>(row);
        case TypeId::USmallInt: return cells.At<uint16_t>(row);
        default:                return cells.At<uint32_t>(row);
    }
}

HugeInt DecimalUnits(const ColumnType& type, const Cells& cells, Idx row) {
    int64_t units = 0;
    switch (type.internal) {
        case TypeId::SmallInt: units = cells.At<int16_t>(row); break;
        case TypeId::Integer:  units = cells.At<int32_t>(row); break;
        case TypeId::BigInt:   units = cells.At<int64_t>(row); break;
        default:               return cells.At<HugeInt>(row);
    }
    return HugeInt{static_cast<uint64_t>(units), units < 0 ? -1 : 0};
}

// A single value as DuckDB's own object, for its own text of it. The caller
// destroys it.
Value MakeValue(const Api& api, const ColumnType& type, const Cells& cells, Idx row) {
    if (type.id == TypeId::SqlNull || cells.IsNull(row)) return api.CreateNullValue();

    // The values of a list's or an array's stretch of its child vector.
    auto make = [&](const ColumnType& child, const Cells& from, Idx first, Idx count) {
        std::vector<Value> values;
        values.reserve(static_cast<size_t>(count) + 1);   // DuckDB takes no null pointer, not even for none
        for (Idx i = 0; i < count; ++i) values.push_back(MakeValue(api, child, from, first + i));
        return values;
    };
    auto destroy = [&](std::vector<Value>& values) { for (Value& v : values) api.DestroyValue(&v); };

    switch (type.id) {
        case TypeId::Boolean:       return api.CreateBool(cells.At<bool>(row));
        case TypeId::TinyInt:       return api.CreateInt8(cells.At<int8_t>(row));
        case TypeId::SmallInt:      return api.CreateInt16(cells.At<int16_t>(row));
        case TypeId::Integer:       return api.CreateInt32(cells.At<int32_t>(row));
        case TypeId::BigInt:        return api.CreateInt64(cells.At<int64_t>(row));
        case TypeId::UTinyInt:      return api.CreateUInt8(cells.At<uint8_t>(row));
        case TypeId::USmallInt:     return api.CreateUInt16(cells.At<uint16_t>(row));
        case TypeId::UInteger:      return api.CreateUInt32(cells.At<uint32_t>(row));
        case TypeId::UBigInt:       return api.CreateUInt64(cells.At<uint64_t>(row));
        case TypeId::HugeInt:       return api.CreateHugeInt(cells.At<HugeInt>(row));
        case TypeId::UHugeInt:      return api.CreateUHugeInt(cells.At<UHugeInt>(row));
        case TypeId::Float:         return api.CreateFloat(cells.At<float>(row));
        case TypeId::Double:        return api.CreateDouble(cells.At<double>(row));
        case TypeId::Decimal:       return api.CreateDecimal({type.width, type.scale, DecimalUnits(type, cells, row)});
        case TypeId::Date:          return api.CreateDate(cells.At<Date>(row));
        case TypeId::Time:          return api.CreateTime(cells.At<Time>(row));
        case TypeId::TimeNs:        return api.CreateTimeNs(cells.At<TimeNs>(row));
        case TypeId::TimeTz:        return api.CreateTimeTz(cells.At<TimeTz>(row));
        case TypeId::Timestamp:     return api.CreateTimestamp(cells.At<Timestamp>(row));
        case TypeId::TimestampTz:   return api.CreateTimestampTz(cells.At<Timestamp>(row));
        case TypeId::TimestampS:    return api.CreateTimestampS(cells.At<TimestampS>(row));
        case TypeId::TimestampMs:   return api.CreateTimestampMs(cells.At<TimestampMs>(row));
        case TypeId::TimestampNs:
        case TypeId::TimestampTzNs: return api.CreateTimestampNs(cells.At<TimestampNs>(row));
        case TypeId::Interval:      return api.CreateInterval(cells.At<Interval>(row));
        case TypeId::Enum:          return api.CreateEnumValue(type.Handle(), EnumIndex(type, cells, row));
        case TypeId::Uuid: {
            // Held as a signed number, its top bit turned so that they sort.
            const HugeInt held = cells.At<HugeInt>(row);
            return api.CreateUuid({held.lower, static_cast<uint64_t>(held.upper) ^ (uint64_t{1} << 63)});
        }
        case TypeId::Varchar: {
            const StringCell& text = cells.At<StringCell>(row);
            return api.CreateVarcharLength(text.Data(), text.Size());
        }
        case TypeId::Blob: {
            const StringCell& bytes = cells.At<StringCell>(row);
            return api.CreateBlob(reinterpret_cast<const uint8_t*>(bytes.Data()), bytes.Size());
        }
        case TypeId::Bit: {
            const StringCell& bits = cells.At<StringCell>(row);
            std::string copy(bits.Data(), bits.Size());
            return api.CreateBit({reinterpret_cast<uint8_t*>(copy.data()), copy.size()});
        }
        case TypeId::BigNum: {
            // Three bytes of length and sign, then the digits, most
            // significant first; every bit of a negative one turned over.
            const StringCell& held = cells.At<StringCell>(row);
            std::string bytes(held.Data(), held.Size());
            const bool negative = !bytes.empty() && (static_cast<uint8_t>(bytes[0]) & 0x80) == 0;
            std::string digits = bytes.size() > 3 ? bytes.substr(3) : std::string(1, '\0');
            if (negative) for (char& c : digits) c = static_cast<char>(~c);
            return api.CreateBigNum({reinterpret_cast<uint8_t*>(digits.data()), digits.size(), negative});
        }
        case TypeId::List: {
            const ListEntry entry = cells.At<ListEntry>(row);
            const Cells child(api, api.ListVectorGetChild(cells.vector));
            std::vector<Value> values = make(type.Child(0), child, entry.offset, entry.length);
            Value list = api.CreateListValue(type.Child(0).Handle(), values.data(), entry.length);
            destroy(values);
            return list;
        }
        case TypeId::Array: {
            const Cells child(api, api.ArrayVectorGetChild(cells.vector));
            std::vector<Value> values = make(type.Child(0), child, row * type.length, type.length);
            Value array = api.CreateArrayValue(type.Child(0).Handle(), values.data(), type.length);
            destroy(values);
            return array;
        }
        case TypeId::Map: {
            // A list of {key, value}.
            const ListEntry entry = cells.At<ListEntry>(row);
            const Vector pairs = api.ListVectorGetChild(cells.vector);
            const Cells keyCells(api, api.StructVectorGetChild(pairs, 0));
            const Cells valueCells(api, api.StructVectorGetChild(pairs, 1));
            std::vector<Value> keys   = make(type.Child(0), keyCells, entry.offset, entry.length);
            std::vector<Value> values = make(type.Child(1), valueCells, entry.offset, entry.length);
            Value map = api.CreateMapValue(type.Handle(), keys.data(), values.data(), entry.length);
            destroy(keys);
            destroy(values);
            return map;
        }
        case TypeId::Struct: {
            std::vector<Value> values;
            for (size_t i = 0; i < type.children.size(); ++i)
                values.push_back(MakeValue(api, type.Child(i), Cells(api, api.StructVectorGetChild(cells.vector, i)), row));
            Value fields = api.CreateStructValue(type.Handle(), values.data());
            destroy(values);
            return fields;
        }
        case TypeId::Union: {
            // A struct whose first field says which of the others counts.
            const Cells tags(api, api.StructVectorGetChild(cells.vector, 0));
            const Idx tag = tags.At<uint8_t>(row);
            if (tag >= type.children.size()) return nullptr;
            Value member = MakeValue(api, type.Child(static_cast<size_t>(tag)),
                                     Cells(api, api.StructVectorGetChild(cells.vector, tag + 1)), row);
            // DuckDB makes one only of a member of exactly the declared type;
            // a NULL, or JSON's text, is not. It reads as its member anyhow.
            Value made = api.CreateUnionValue(type.Handle(), tag, member);
            if (made == nullptr) return member;
            api.DestroyValue(&member);
            return made;
        }
        default:
            return nullptr;
    }
}

std::string ValueText(const Api& api, const ColumnType& type, const Cells& cells, Idx row) {
    Value value = MakeValue(api, type, cells, row);
    if (value == nullptr) throw std::runtime_error("DuckDB cannot spell a " + type.Name() + " value");
    // A union that holds a NULL: not NULL itself, and spelled so.
    std::string text = api.IsNullValue(value) ? "NULL" : TakeText(api, api.GetVarchar(value));
    api.DestroyValue(&value);
    if (type.id == TypeId::TimestampTzNs) text += "+00";   // UTC, as TIMESTAMPTZ says it
    return text;
}

// A DECIMAL that fits a 64-bit number, digit for digit: 12345 at scale 2 is
// "123.45", -5 is "-0.05".
std::string DecimalText(int64_t units, uint8_t scale) {
    const bool negative = units < 0;
    std::string digits = std::to_string(negative ? 0 - static_cast<uint64_t>(units) : static_cast<uint64_t>(units));
    if (scale > 0) {
        if (digits.size() <= scale) digits.insert(0, scale + 1u - digits.size(), '0');
        digits.insert(digits.size() - scale, ".");
    }
    return negative ? "-" + digits : digits;
}

// A FLOAT as the double its shortest text names: 0.1, not the
// 0.10000000149011612 the four bytes are when widened.
double WidenFloat(float value) {
    const double widened = value;
    if (!std::isfinite(value) || (std::fabs(value) < 16777216.0f && value == std::trunc(value))) return widened;
    thread_local std::ostringstream text = [] {
        std::ostringstream s;
        s.imbue(std::locale::classic());
        return s;
    }();
    for (int digits = 6; digits <= 9; ++digits) {
        text.str(std::string());
        text.clear();
        text.precision(digits);
        text << value;
        double back = 0.0;
        if (ParseDoubleClassic(text.str(), back) && static_cast<float>(back) == value) return back;
    }
    return widened;
}

UltraDbValue ReadValue(const Api& api, const ColumnType& type, const Cells& cells, Idx row) {
    if (type.id == TypeId::SqlNull || cells.IsNull(row)) return nullptr;
    constexpr uint64_t kLargest = static_cast<uint64_t>(std::numeric_limits<int64_t>::max());
    switch (type.id) {
        case TypeId::Boolean:   return cells.At<bool>(row);
        case TypeId::TinyInt:   return static_cast<int64_t>(cells.At<int8_t>(row));
        case TypeId::SmallInt:  return static_cast<int64_t>(cells.At<int16_t>(row));
        case TypeId::Integer:   return static_cast<int64_t>(cells.At<int32_t>(row));
        case TypeId::BigInt:    return cells.At<int64_t>(row);
        case TypeId::UTinyInt:  return static_cast<int64_t>(cells.At<uint8_t>(row));
        case TypeId::USmallInt: return static_cast<int64_t>(cells.At<uint16_t>(row));
        case TypeId::UInteger:  return static_cast<int64_t>(cells.At<uint32_t>(row));
        // sum() of whole numbers is a HUGEINT: an Int while it fits one,
        // exact text past that.
        case TypeId::UBigInt:
            if (cells.At<uint64_t>(row) <= kLargest) return static_cast<int64_t>(cells.At<uint64_t>(row));
            break;
        case TypeId::HugeInt: {
            const HugeInt held = cells.At<HugeInt>(row);
            const int64_t low = static_cast<int64_t>(held.lower);
            if (held.upper == (low < 0 ? -1 : 0)) return low;
            break;
        }
        case TypeId::UHugeInt:
            if (cells.At<UHugeInt>(row).upper == 0 && cells.At<UHugeInt>(row).lower <= kLargest)
                return static_cast<int64_t>(cells.At<UHugeInt>(row).lower);
            break;
        case TypeId::Float:     return WidenFloat(cells.At<float>(row));
        case TypeId::Double:    return cells.At<double>(row);
        case TypeId::Decimal:
            if (type.internal == TypeId::HugeInt) break;
            return DecimalText(static_cast<int64_t>(DecimalUnits(type, cells, row).lower), type.scale);
        case TypeId::Varchar: {
            const StringCell& text = cells.At<StringCell>(row);
            return std::string(text.Data(), text.Size());
        }
        case TypeId::Blob: {
            const StringCell& bytes = cells.At<StringCell>(row);
            const auto* first = reinterpret_cast<const uint8_t*>(bytes.Data());
            return std::vector<uint8_t>(first, first + bytes.Size());
        }
        case TypeId::Enum:      return type.EnumText(EnumIndex(type, cells, row));
        default:                break;
    }
    return ValueText(api, type, cells, row);
}

// A result's columns, and the reading of its chunks.
class Columns {
public:
    UltraDbResult Describe(const Api& api, Result& result) {
        types_.clear();
        names_.clear();
        info_.clear();
        for (Idx c = 0, n = api.ColumnCount(&result); c < n; ++c) {
            const char* name = api.ColumnName(&result, c);
            names_.emplace_back(name ? name : "");
            types_.push_back(std::make_unique<ColumnType>(api, api.ColumnLogicalType(&result, c)));
            if (const ColumnType* unreadable = types_.back()->Unreadable())
                return Fail(UltraDbResultCode::Unsupported,
                            "column '" + names_.back() + "' holds " + unreadable->Name() +
                                " values, which this driver cannot read: cast the column to VARCHAR in the query");
            UltraDbColumnInfo info;
            info.name         = names_.back();
            info.declaredType = types_.back()->Name();
            info_.push_back(std::move(info));
        }
        return UltraDbResult::Ok();
    }

    void SetOn(UltraDbResultSet& out) const {
        out.SetColumns(names_);
        out.SetColumnInfo(info_);
    }

    // Rows [from, to) of `chunk`.
    void Read(const Api& api, DataChunk chunk, Idx from, Idx to, UltraDbResultSet& out) const {
        std::vector<Cells> cells;
        cells.reserve(types_.size());
        for (size_t c = 0; c < types_.size(); ++c) cells.emplace_back(api, api.DataChunkGetVector(chunk, c));
        for (Idx row = from; row < to; ++row) {
            std::vector<UltraDbValue> values;
            values.reserve(types_.size());
            for (size_t c = 0; c < types_.size(); ++c) values.push_back(ReadValue(api, *types_[c], cells[c], row));
            out.AddRow(std::move(values));
        }
    }

    void Clear() { types_.clear(); }

private:
    std::vector<std::unique_ptr<ColumnType>> types_;
    std::vector<std::string>                 names_;
    std::vector<UltraDbColumnInfo>           info_;
};

// ---- Links -----------------------------------------------------------------

using Clock = std::chrono::steady_clock;

// What a prepared statement or a cursor keeps open on its link.
struct Kept {
    PreparedStatement statement = nullptr;
    Result            result;
    bool              hasResult = false;
    DataChunk         chunk = nullptr;
    Columns           columns;
    // A cursor's result that DuckDB computes as it is read, and the time the
    // calls for it took so far.
    bool              streams = false;
    Clock::duration   took{};

    void Release(const Api& api) {
        columns.Clear();
        if (chunk) api.DestroyDataChunk(&chunk);
        if (hasResult) api.DestroyResult(&result);
        hasResult = false;
        if (statement) api.DestroyPrepare(&statement);
    }
};

// DuckDB keeps objects of its own per thread. They are destroyed with the
// thread's other ones when it ends - on the main thread, before a static's
// destructor or an exit handler runs - and closing a database there afterwards
// reaches into them, and crashes one time in two. So a thread that uses DuckDB is watched, and
// once its objects are gone what is still to be let go of goes on another.
thread_local bool threadIsEnding = false;

void WatchThread() {
    struct End {
        ~End() { threadIsEnding = true; }
    };
    thread_local End end;
    (void)end;
}

template <class Body>
void LettingGo(Body&& body) {
    if (!threadIsEnding) {
        WatchThread();
        body();
        return;
    }
    try {
        std::thread(body).join();
    } catch (const std::system_error&) {
        // No thread to be had as the program ends: left open.
    }
}

// One DuckDB connection and everything open on it: a session, or a streaming
// cursor's own. Held by the connection, its statements and its cursors, so
// whichever goes last closes it - or the program's exit does (CloseAll).
class Link {
public:
    static std::shared_ptr<Link> Make(const Api& api, Database database, Connection connection);
    ~Link() { Close(); }
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;

    // One call on the link; false once the link is closed.
    class Call {
    public:
        explicit Call(Link& link) : link_(link), lock_(link.call_) {
            WatchThread();
            {
                std::lock_guard<std::mutex> state(link_.state_);
                link_.running_ = true;
                link_.cancelled_.store(false);
            }
            link_.Sweep();
        }
        ~Call() {
            link_.Sweep();
            std::lock_guard<std::mutex> state(link_.state_);
            link_.running_ = false;
        }
        Call(const Call&) = delete;
        Call& operator=(const Call&) = delete;
        explicit operator bool() const { return link_.connection_ != nullptr && !DuckdbExiting(); }

    private:
        Link& link_;
        std::lock_guard<std::mutex> lock_;
    };

    // During a call:
    const Api& Functions() const { return api_; }
    Connection Handle() const { return connection_; }
    Database   OpenedFrom() const { return database_; }
    bool       Cancelled() const { return cancelled_.load(); }
    // In this call or an earlier one: DuckDB tells of an interrupt that comes
    // as a call ends in the next one.
    bool       EverCancelled() const { return everCancelled_.load(); }
    std::shared_ptr<Kept> Keep(PreparedStatement statement) {
        auto kept = std::make_shared<Kept>();
        kept->statement = statement;
        kept_.insert(kept);
        return kept;
    }
    // Discard, for who is in the call: released as it ends.
    void DiscardAfterwards(const std::shared_ptr<Kept>& kept) {
        std::lock_guard<std::mutex> state(state_);
        discarded_.push_back(kept);
    }

    // Any time, from any thread, without waiting for a call under way - which
    // would hold up whoever lets go of a statement while a long query runs:
    // released by the call that ends next, or here when none runs.
    void Discard(const std::shared_ptr<Kept>& kept) {
        if (DuckdbExiting()) return;
        {
            std::lock_guard<std::mutex> state(state_);
            discarded_.push_back(kept);
        }
        LettingGo([this] {
            if (!call_.try_lock()) return;
            Sweep();
            call_.unlock();
        });
    }

    // Stops the call under way; with none, does nothing.
    void Interrupt() {
        std::lock_guard<std::mutex> state(state_);
        if (!running_ || !connection_ || DuckdbExiting()) return;
        cancelled_.store(true);
        everCancelled_.store(true);
        api_.Interrupt(connection_);
    }

    // Waits for a call under way - or, stopping, ends it. Asked for until it
    // has ended: DuckDB forgets an interrupt that comes just before the
    // statement begins.
    void Close(bool stopping = false) {
        if (DuckdbExiting()) return;
        LettingGo([this, stopping] {
            std::unique_lock<std::mutex> lock(call_, std::defer_lock);
            if (!stopping) lock.lock();
            else
                while (!lock.try_lock()) {
                    Interrupt();
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
            Sweep();
            for (const auto& kept : kept_) kept->Release(api_);
            kept_.clear();
            std::lock_guard<std::mutex> state(state_);
            if (connection_) api_.Disconnect(&connection_);
            if (database_) api_.Close(&database_);
            connection_ = nullptr;
            database_ = nullptr;
        });
    }

    // At exit: every link still open, those in the middle of a call stopped.
    // Then again, until none is: a cursor being opened meanwhile gets a link of
    // its own, and its query ran on as DuckDB's statics went.
    static void CloseAll() {
        for (;;) {
            std::vector<std::shared_ptr<Link>> links;
            {
                std::lock_guard<std::mutex> lock(Registry().mutex);
                for (const auto& entry : Registry().links)
                    if (auto link = entry.lock(); link && link->IsOpen()) links.push_back(std::move(link));
            }
            if (links.empty()) return;
            for (const auto& link : links) link->Interrupt();
            for (const auto& link : links) link->Close(true);
        }
    }

private:
    Link(const Api& api, Database database, Connection connection)
        : api_(api), database_(database), connection_(connection) {}

    bool IsOpen() {
        std::lock_guard<std::mutex> state(state_);
        return connection_ != nullptr;
    }

    // Under call_.
    void Sweep() {
        std::vector<std::shared_ptr<Kept>> gone;
        {
            std::lock_guard<std::mutex> state(state_);
            gone.swap(discarded_);
        }
        for (const auto& kept : gone)
            if (kept_.erase(kept) > 0) kept->Release(api_);
    }

    // Never destroyed: CloseAll runs from an atexit handler, and links are
    // still let go of after it.
    struct Links {
        std::mutex                       mutex;
        std::vector<std::weak_ptr<Link>> links;
    };
    static Links& Registry() {
        static auto* links = new Links;
        return *links;
    }

    const Api&        api_;
    std::mutex        call_;                  // held through a call
    std::unordered_set<std::shared_ptr<Kept>> kept_;        // guarded by call_
    std::mutex        state_;                 // the rest; never held through a call
    std::vector<std::shared_ptr<Kept>>        discarded_;
    Database          database_;              // null for a cursor's own link
    Connection        connection_;
    bool              running_ = false;
    std::atomic<bool> cancelled_{false};
    std::atomic<bool> everCancelled_{false};
};

std::shared_ptr<Link> Link::Make(const Api& api, Database database, Connection connection) {
    std::shared_ptr<Link> link(new Link(api, database, connection));
    static std::once_flag once;
    std::call_once(once, [] { DuckdbCloseAtExit(&Link::CloseAll); });
    std::lock_guard<std::mutex> lock(Registry().mutex);
    auto& links = Registry().links;
    links.erase(std::remove_if(links.begin(), links.end(), [](const auto& l) { return l.expired(); }), links.end());
    links.push_back(link);
    return link;
}

// DuckDB reports its errors through its return values, but a few of its own
// failures leave it as C++ exceptions. None may leave the driver.
template <class Body>
UltraDbResult Guarded(Body&& body) {
    try {
        return body();
    } catch (const std::exception& e) {
        return Fail(UltraDbResultCode::Internal, e.what());
    } catch (...) {
        return Fail(UltraDbResultCode::Internal, "DuckDB failed without saying how");
    }
}

// ---- Running statements ----------------------------------------------------

UltraDbResult Bind(const Api& api, PreparedStatement statement, const UltraDbParams& params) {
    const Idx wanted = api.ParameterCount(statement);
    if (wanted != params.size())
        return Fail(UltraDbResultCode::InvalidArgument,
                    "the statement takes " + std::to_string(wanted) + " parameter(s), " +
                        std::to_string(params.size()) + " given");
    api.ClearBindings(statement);
    for (size_t i = 0; i < params.size(); ++i) {
        const UltraDbValue& v = params[i];
        const Idx at = i + 1;
        State state = State::Ok;
        const char* hint = "";
        switch (v.Type()) {
            case UltraDbType::Null:    state = api.BindNull(statement, at); break;
            case UltraDbType::Boolean: state = api.BindBoolean(statement, at, v.AsBool()); break;
            case UltraDbType::Int:     state = api.BindInt64(statement, at, v.AsInt64()); break;
            case UltraDbType::Double:  state = api.BindDouble(statement, at, v.AsDouble()); break;
            case UltraDbType::Text: {
                const std::string text = v.AsString();
                state = api.BindVarcharLength(statement, at, text.data(), text.size());
                hint = ": text has to be valid UTF-8 (bytes go in a Blob)";
                break;
            }
            case UltraDbType::Blob: {
                const std::vector<uint8_t> bytes = v.AsBlob();
                state = api.BindBlob(statement, at, bytes.empty() ? static_cast<const void*>("") : bytes.data(),
                                     bytes.size());
                break;
            }
        }
        if (state != State::Ok)
            return Fail(UltraDbResultCode::InvalidArgument,
                        "DuckDB refuses parameter " + std::to_string(at) + hint);
    }
    return UltraDbResult::Ok();
}

// What a transaction statement does, by its first word.
enum class TransactionStep { NoStep, Begin, Commit, Rollback };

TransactionStep StepOf(const std::string& sql) {
    size_t i = 0;
    while (i < sql.size()) {
        const size_t past = PostgresUeberspringen(sql, i);
        if (past > i) { i = past; continue; }
        if (std::isalpha(static_cast<unsigned char>(sql[i]))) break;
        ++i;
    }
    size_t end = i;
    while (end < sql.size() && std::isalpha(static_cast<unsigned char>(sql[end]))) ++end;
    const std::string word = Upper(sql.substr(i, end - i));
    if (word == "BEGIN" || word == "START")    return TransactionStep::Begin;
    if (word == "COMMIT" || word == "END")     return TransactionStep::Commit;
    if (word == "ROLLBACK" || word == "ABORT") return TransactionStep::Rollback;
    return TransactionStep::NoStep;
}

// Whether a statement can leave behind what only its own connection sees - a
// temporary table, a search path (USE), a variable, a PREPAREd statement. Yes
// for anything not known to be harmless.
bool ChangesSession(StatementType type, const std::string& sql) {
    switch (type) {
        case StatementType::Select:
        case StatementType::Insert:
        case StatementType::Update:
        case StatementType::Delete:
        case StatementType::MergeInto:
        case StatementType::Explain:
        case StatementType::Transaction:
        case StatementType::Alter:
        case StatementType::Drop:
        case StatementType::Copy:
        case StatementType::Export:
        case StatementType::Analyze:
        case StatementType::Vacuum:
        case StatementType::Attach:
        case StatementType::Detach:
            return false;
        case StatementType::Create:
        case StatementType::CreateFunc:
            return Contains(Upper(sql), "TEMP");
        default:
            return true;
    }
}

// A session's link with its transaction. Every method runs during a Call.
class Session {
public:
    explicit Session(std::shared_ptr<Link> link) : link_(std::move(link)) {}

    const std::shared_ptr<Link>& TheLink() const { return link_; }

    // Another connection of this database would see just what this one does.
    bool IsPlain() const { return plain_ && !inTransaction_; }

    UltraDbResult Prepare(const std::string& sql, PreparedStatement& statement) {
        UltraDbResult prepared = Guarded([&] { return PrepareOn(*link_, sql, statement); });
        if (!prepared) Failed(prepared);
        return prepared;
    }

    static UltraDbResult PrepareOn(Link& link, const std::string& sql, PreparedStatement& statement) {
        const Api& api = link.Functions();
        statement = nullptr;
        if (sql.find('\0') != std::string::npos)
            return Fail(UltraDbResultCode::InvalidArgument, "the statement contains a NUL byte");
        if (api.Prepare(link.Handle(), sql.c_str(), &statement) == State::Ok) return UltraDbResult::Ok();
        UltraDbResult failure = PrepareFailure(statement ? api.PrepareError(statement) : nullptr);
        if (statement) api.DestroyPrepare(&statement);
        statement = nullptr;
        return failure;
    }

    // Binds and runs; `result` is the caller's to destroy when `hasResult`.
    UltraDbResult Run(PreparedStatement statement, const std::string& sql, const UltraDbParams& params,
                      Result& result, bool& hasResult) {
        const Api& api = link_->Functions();
        hasResult = false;
        const StatementType type = api.PreparedStatementType(statement);
        const TransactionStep step = type == StatementType::Transaction ? StepOf(sql) : TransactionStep::NoStep;
        if (step == TransactionStep::Commit)
            if (UltraDbResult kept = CheckCommit(); !kept) return kept;
        if (UltraDbResult bound = Bind(api, statement, params); !bound) return bound;
        if (link_->Cancelled()) return Stopped();

        hasResult = true;
        if (api.ExecutePrepared(statement, &result) != State::Ok) {
            UltraDbResult failure = ResultFailure(api, result);
            if (step == TransactionStep::Commit || step == TransactionStep::Rollback) Finished();
            return failure;
        }
        if (step == TransactionStep::Begin) inTransaction_ = true;
        else if (step != TransactionStep::NoStep) Finished();
        if (ChangesSession(type, sql)) plain_ = false;
        return UltraDbResult::Ok();
    }

    // Runs, reads every row into `out`, and says what changed.
    UltraDbResult RunToEnd(PreparedStatement statement, const std::string& sql, const UltraDbParams& params,
                           UltraDbResultSet& out, bool& returnsRows) {
        const Api& api = link_->Functions();
        out.Clear();
        returnsRows = false;
        Result result;
        bool hasResult = false;
        UltraDbResult outcome = Guarded([&] {
            UltraDbResult ran = Run(statement, sql, params, result, hasResult);
            if (!ran) return ran;
            if (api.ResultReturnType(result) != ResultType::QueryResult) {
                ran.affectedRows = static_cast<int64_t>(api.RowsChanged(&result));
                return ran;
            }
            returnsRows = true;
            const StatementType type = api.PreparedStatementType(statement);
            Columns columns;
            if (UltraDbResult described = columns.Describe(api, result); !described) return described;
            columns.SetOn(out);
            struct Chunk {
                const Api& api;
                DataChunk  handle;
                ~Chunk() { if (handle) api.DestroyDataChunk(&handle); }
            };
            for (;;) {
                const Chunk chunk{api, api.FetchChunk(result)};
                if (!chunk.handle) break;
                columns.Read(api, chunk.handle, 0, api.DataChunkGetSize(chunk.handle), out);
                // Only what has changed nothing can still be called off.
                if (type == StatementType::Select && link_->Cancelled()) return Stopped();
            }
            // INSERT ... RETURNING: a row for each row it changed.
            switch (type) {
                case StatementType::Insert:
                case StatementType::Update:
                case StatementType::Delete:
                case StatementType::MergeInto: ran.affectedRows = static_cast<int64_t>(out.Size()); break;
                default:                       break;
            }
            return ran;
        });
        if (hasResult) api.DestroyResult(&result);
        if (!outcome) {
            out.Clear();
            Failed(outcome);
        }
        return outcome;
    }

    // One statement of a script. DuckDB may make several of it (an older one's
    // PIVOT first creates a type): all run, the last one's rows count.
    UltraDbResult RunPiece(const std::string& sql, UltraDbResultSet& out, bool& returnsRows) {
        const Api& api = link_->Functions();
        out.Clear();
        returnsRows = false;
        if (sql.find('\0') != std::string::npos)
            return Fail(UltraDbResultCode::InvalidArgument, "the statement contains a NUL byte");
        ExtractedStatements extracted = nullptr;
        const Idx count = api.ExtractStatements(link_->Handle(), sql.c_str(), &extracted);
        UltraDbResult outcome;
        if (count == 0) {
            const char* said = extracted ? api.ExtractStatementsError(extracted) : nullptr;
            outcome = PrepareFailure(said);
            Failed(outcome);
        }
        for (Idx i = 0; i < count && outcome; ++i) {
            PreparedStatement statement = nullptr;
            if (api.PrepareExtractedStatement(link_->Handle(), extracted, i, &statement) == State::Ok) {
                outcome = RunToEnd(statement, sql, {}, out, returnsRows);
            } else {
                outcome = PrepareFailure(statement ? api.PrepareError(statement) : nullptr);
                Failed(outcome);
            }
            if (statement) api.DestroyPrepare(&statement);
        }
        if (extracted) api.DestroyExtracted(&extracted);
        return outcome;
    }

    // Something failed. Inside a transaction most failures end it there and
    // then, and DuckDB refuses every statement until it is rolled back; the
    // first one is what a COMMIT then answers with.
    void Failed(const UltraDbResult& failure) {
        if (inTransaction_ && !failure_) failure_ = failure;
    }

private:
    void Finished() {
        inTransaction_ = false;
        failure_.reset();
    }

    // A COMMIT after a failure: DuckDB answers success to one whose
    // transaction it has given up, with nothing saved. Not every failure ends
    // a transaction, so it is asked, with a statement of no effect.
    UltraDbResult CheckCommit() {
        if (!failure_) return UltraDbResult::Ok();
        const Api& api = link_->Functions();
        Result probe;
        const bool alive = api.Query(link_->Handle(), "SELECT 1", &probe) == State::Ok;
        api.DestroyResult(&probe);
        if (alive) return UltraDbResult::Ok();
        Result undone;
        (void)api.Query(link_->Handle(), "ROLLBACK", &undone);
        api.DestroyResult(&undone);
        UltraDbResult lost = Fail(failure_->code,
                                  "nothing was committed: a statement of the transaction had failed, and it was "
                                  "rolled back. The statement's error: " + failure_->message);
        Finished();
        return lost;
    }

    std::shared_ptr<Link>        link_;
    bool                         plain_ = true;
    bool                         inTransaction_ = false;
    std::optional<UltraDbResult> failure_;
};

// ---- Statement -------------------------------------------------------------

class DuckdbStatement : public IUltraDbStatement {
public:
    DuckdbStatement(std::shared_ptr<Session> session, std::shared_ptr<Kept> kept, std::string sql)
        : session_(std::move(session)), kept_(std::move(kept)), sql_(std::move(sql)) {}
    ~DuckdbStatement() override { session_->TheLink()->Discard(kept_); }

    UltraDbResult Execute(const UltraDbParams& params, UltraDbResultSet& out) override {
        out.Clear();
        const Link::Call call(*session_->TheLink());
        if (!call) return Ended();
        bool returnsRows = false;
        return session_->RunToEnd(kept_->statement, sql_, params, out, returnsRows);
    }

private:
    std::shared_ptr<Session> session_;
    std::shared_ptr<Kept>    kept_;
    std::string              sql_;
};

// ---- Cursor ----------------------------------------------------------------

// Pages through a result: one DuckDB computes as it is read, on a link of the
// cursor's own, or one it holds, on the session's.
class DuckdbCursor : public IUltraDbCursor {
public:
    DuckdbCursor(std::shared_ptr<Link> link, std::shared_ptr<Kept> kept)
        : link_(std::move(link)), kept_(std::move(kept)) {}
    ~DuckdbCursor() override { link_->Discard(kept_); }

    UltraDbResult Fetch(size_t maxRows, UltraDbResultSet& out, bool& exhausted) override {
        out.Clear();
        const Link::Call call(*link_);
        exhausted = true;
        if (!call) return Ended();
        const Clock::time_point began = Clock::now();
        UltraDbResult outcome = Guarded([&] {
            const Api& api = link_->Functions();
            kept_->columns.SetOn(out);
            while (!done_ && out.Size() < maxRows) {
                if (!kept_->chunk) {
                    kept_->chunk = api.FetchChunk(kept_->result);
                    read_ = 0;
                    if (!kept_->chunk) {
                        done_ = true;
                        // Computed as it is read, it can also fail as it is read.
                        if (Failed()) return Failure(kept_->took + (Clock::now() - began));
                        break;
                    }
                }
                const Idx size = api.DataChunkGetSize(kept_->chunk);
                const Idx until = std::min<Idx>(size, read_ + (maxRows - out.Size()));
                kept_->columns.Read(api, kept_->chunk, read_, until, out);
                read_ = until;
                if (read_ >= size) api.DestroyDataChunk(&kept_->chunk);
                if (link_->Cancelled()) return Stopped();
            }
            return UltraDbResult::Ok();
        });
        kept_->took += Clock::now() - began;
        if (!outcome) done_ = true;
        exhausted = done_;
        return outcome;
    }

private:
    bool Failed() const {
        const char* said = link_->Functions().ResultError(&kept_->result);
        return said && *said;
    }

    // Why the result ended early. A worker of DuckDB's that comes to a row it
    // cannot compute keeps the error and raises the connection's interrupt, to
    // stop the other workers; in 1.5 a reader that looks just then is told of
    // the interrupt, and the error is gone with the query. So an interrupt not
    // asked for here is a query that failed, never one that was cancelled: it
    // runs again, its rows dropped, until DuckDB names the error. It is a
    // SELECT, on a connection of its own. One that took longer than kLongest
    // to fail is not run again: the answer says that the error is lost.
    UltraDbResult Failure(Clock::duration took) {
        constexpr std::chrono::seconds kLongest{5};
        const Api& api = link_->Functions();
        const auto unasked = [&] {
            return api.ResultErrorType(&kept_->result) == ErrorType::Interrupt && !link_->EverCancelled();
        };
        if (!kept_->streams || !unasked()) return ResultFailure(api, kept_->result);

        const Clock::time_point until = Clock::now() + kLongest;
        const auto inTime = [&] { return Clock::now() < until; };
        while (took < kLongest && inTime()) {
            api.DestroyResult(&kept_->result);
            if (api.ExecutePreparedStreaming(kept_->statement, &kept_->result) == State::Ok)
                while (inTime() && !link_->EverCancelled()) {
                    DataChunk dropped = api.FetchChunk(kept_->result);
                    if (!dropped) break;
                    api.DestroyDataChunk(&dropped);
                }
            if (link_->EverCancelled()) return Stopped();
            if (!Failed()) break;   // no time left, or it does not fail every time
            if (!unasked()) return ResultFailure(api, kept_->result);
        }
        return Fail(UltraDbResultCode::QueryFailed,
                    "the query failed at one of its rows and DuckDB lost the reason; running it again usually shows it");
    }

    std::shared_ptr<Link> link_;
    std::shared_ptr<Kept> kept_;
    Idx                   read_ = 0;   // rows of the chunk already handed out
    bool                  done_ = false;
};

// ---- Connection ------------------------------------------------------------

class DuckdbConnection : public IUltraDbConnection {
public:
    explicit DuckdbConnection(std::shared_ptr<Link> link)
        : link_(link), session_(std::make_shared<Session>(std::move(link))) {}

    std::string DriverName() const override { return kDriverId; }

    std::unique_ptr<IUltraDbStatement> Prepare(const std::string& sql, UltraDbResult& error) override {
        const Link::Call call(*link_);
        if (!call) { error = Ended(); return nullptr; }
        PreparedStatement statement = nullptr;
        error = session_->Prepare(sql, statement);
        if (!error) return nullptr;
        return std::make_unique<DuckdbStatement>(session_, link_->Keep(statement), sql);
    }

    UltraDbResult ExecuteDirect(const std::string& sql, const UltraDbParams& params, UltraDbResultSet& out) override {
        out.Clear();
        const Link::Call call(*link_);
        if (!call) return Ended();
        bool returnsRows = false;

        // With parameters, exactly one statement is expected.
        if (!params.empty()) {
            PreparedStatement statement = nullptr;
            UltraDbResult outcome = session_->Prepare(sql, statement);
            if (!outcome) return outcome;
            outcome = session_->RunToEnd(statement, sql, params, out, returnsRows);
            link_->Functions().DestroyPrepare(&statement);
            return outcome;
        }

        // Without, a script: the last statement's rows and changes count.
        UltraDbResult outcome;
        for (const std::string& piece : DuckdbStatements(sql)) {
            if (link_->Cancelled()) return Stopped();
            outcome = Guarded([&] { return session_->RunPiece(piece, out, returnsRows); });
            if (!outcome) return outcome;
        }
        return outcome;
    }

    UltraDbResult ExecuteBatch(const std::string& sql, std::vector<UltraDbStatementResult>& out) override {
        out.clear();
        const Link::Call call(*link_);
        if (!call) return Ended();
        for (std::string& piece : DuckdbStatements(sql)) {
            UltraDbStatementResult one;
            one.result = link_->Cancelled() ? Stopped() : Guarded([&] {
                return session_->RunPiece(piece, one.rows, one.returnsRows);
            });
            one.sql = std::move(piece);
            out.push_back(std::move(one));
            if (!out.back().result) return out.back().result;
        }
        return UltraDbResult::Ok();
    }

    // Reaches the statement under way and the cursor pages under way, which
    // run on links of their own.
    UltraDbResult Cancel() override {
        link_->Interrupt();
        std::lock_guard<std::mutex> lock(cursorsMutex_);
        for (const auto& entry : cursorLinks_)
            if (auto cursor = entry.lock()) cursor->Interrupt();
        return UltraDbResult::Ok();
    }

    // DuckDB drops a result still being computed when its connection runs
    // anything else, so a cursor reads on a connection of its own, where rows
    // come as they are found and none are held. What another connection could
    // not see - an open transaction's changes, a temporary table - is read on
    // this one, DuckDB holding the result.
    std::unique_ptr<IUltraDbCursor> OpenCursor(const std::string& sql, const UltraDbParams& params,
                                               UltraDbResult& error) override {
        const size_t statements = DuckdbStatements(sql).size();
        if (statements != 1) {
            error = Fail(UltraDbResultCode::InvalidArgument,
                         statements == 0 ? "a cursor needs a statement" : "a cursor takes one statement");
            return nullptr;
        }
        std::shared_ptr<Link> own;
        {
            const Link::Call call(*link_);
            if (!call) { error = Ended(); return nullptr; }
            Connection connection = nullptr;
            const Api& api = link_->Functions();
            if (session_->IsPlain() && api.ExecutePreparedStreaming != nullptr &&
                api.Connect(link_->OpenedFrom(), &connection) == State::Ok)
                own = Link::Make(api, nullptr, connection);
        }
        if (own) {
            {
                std::lock_guard<std::mutex> lock(cursorsMutex_);
                cursorLinks_.erase(std::remove_if(cursorLinks_.begin(), cursorLinks_.end(),
                                                  [](const auto& l) { return l.expired(); }), cursorLinks_.end());
                cursorLinks_.push_back(own);
            }
            const Link::Call call(*own);
            if (!call) { error = Ended(); return nullptr; }
            std::shared_ptr<Kept> kept;
            bool reads = false;
            error = Guarded([&] {
                PreparedStatement statement = nullptr;
                if (UltraDbResult prepared = Session::PrepareOn(*own, sql, statement); !prepared) return prepared;
                kept = own->Keep(statement);
                const Api& api = own->Functions();
                reads = api.PreparedStatementType(statement) == StatementType::Select;
                if (!reads) return UltraDbResult::Ok();   // INSERT ... RETURNING and the like: below
                if (UltraDbResult bound = Bind(api, statement, params); !bound) return bound;
                kept->streams = true;
                kept->hasResult = true;
                const Clock::time_point began = Clock::now();
                const State ran = api.ExecutePreparedStreaming(statement, &kept->result);
                kept->took = Clock::now() - began;
                if (ran != State::Ok) return ResultFailure(api, kept->result);
                return kept->columns.Describe(api, kept->result);
            });
            if (!error) return nullptr;
            if (reads) return std::make_unique<DuckdbCursor>(own, kept);
        }

        const Link::Call call(*link_);
        if (!call) { error = Ended(); return nullptr; }
        std::shared_ptr<Kept> kept;
        error = Guarded([&] {
            PreparedStatement statement = nullptr;
            if (UltraDbResult prepared = session_->Prepare(sql, statement); !prepared) return prepared;
            kept = link_->Keep(statement);
            if (UltraDbResult ran = session_->Run(statement, sql, params, kept->result, kept->hasResult); !ran)
                return ran;
            return kept->columns.Describe(link_->Functions(), kept->result);
        });
        if (!error) {
            session_->Failed(error);
            if (kept) link_->DiscardAfterwards(kept);
            return nullptr;
        }
        return std::make_unique<DuckdbCursor>(link_, kept);
    }

    UltraDbResult ListSchemas(std::vector<std::string>& out) override { return DuckdbListSchemas(*this, out); }
    UltraDbResult ListObjects(const std::string& schema, std::vector<UltraDbObjectSummary>& out) override {
        return DuckdbListObjects(*this, schema, out);
    }
    UltraDbResult DescribeTable(const std::string& schema, const std::string& table,
                                UltraDbTableSchema& out) override {
        return DuckdbDescribeTable(*this, schema, table, out);
    }

private:
    std::shared_ptr<Link>            link_;
    std::shared_ptr<Session>         session_;
    std::mutex                       cursorsMutex_;
    std::vector<std::weak_ptr<Link>> cursorLinks_;
};

// ---- Driver ----------------------------------------------------------------

// The settings that shut SQL text in, in the order they have to be made: once
// files are out of reach some settings can no longer change, and the last one
// keeps all of them as they are. An option of the same name replaces each.
constexpr std::pair<const char*, const char*> kLockedDown[] = {
    {"autoinstall_known_extensions", "false"},
    {"autoload_known_extensions",    "false"},
    {"allow_community_extensions",   "false"},
    {"enable_external_access",       "false"},
    {"lock_configuration",           "true"},
};

class DuckdbDriver : public IUltraDbDriverPlugin {
public:
    std::string GetName() const override { return "UltraDatabase DuckDB driver"; }
    std::vector<std::string> GetDriverIds() const override { return {"duckdb"}; }

    std::unique_ptr<IUltraDbConnection> Open(const UltraDbConnectionConfig& config, UltraDbResult& error) override {
        std::shared_ptr<Link> link;
        error = Guarded([&] { return OpenLink(config, link); });
        return error ? std::make_unique<DuckdbConnection>(std::move(link)) : nullptr;
    }

private:
    static UltraDbResult OpenLink(const UltraDbConnectionConfig& config, std::shared_ptr<Link>& link) {
        // DuckDB's own name for no file; ":memory:name" is one that several
        // connections of the program share.
        const std::string path = config.database.empty() ? std::string(":memory:") : ExpandUserPath(config.database);
        const bool inMemory = path.rfind(":memory:", 0) == 0;
        if (config.encryptionKey != nullptr)
            return Fail(UltraDbResultCode::Unsupported,
                        "encryptionKey is for SQLite files: a DuckDB file would be written unencrypted");
        if (inMemory && config.readOnly)
            return Fail(UltraDbResultCode::InvalidArgument,
                        "an in-memory database starts empty: opened read-only it could never hold anything");

        UltraDbResult loaded;
        const Api* api = DuckdbLibrary(loaded);
        if (api == nullptr) return loaded;

        struct Settings {
            const Api& api;
            Config     handle = nullptr;
            ~Settings() { api.DestroyConfig(&handle); }
        } settings{*api};
        if (api->CreateConfig(&settings.handle) != State::Ok)
            return Fail(UltraDbResultCode::Internal, "DuckDB has no configuration to open with");
        if (UltraDbResult set = Configure(*api, settings.handle, config, inMemory); !set) return set;

        Database database = nullptr;
        char* said = nullptr;
        const std::string file = inMemory ? path : OneSpelling(path);
        if (api->GetOrCreateFromCache(DuckdbInstanceCache(), file.c_str(), &database, settings.handle, &said) !=
            State::Ok)
            return OpenFailure(path, TakeText(*api, said));
        Connection connection = nullptr;
        if (api->Connect(database, &connection) != State::Ok) {
            api->Close(&database);
            return Fail(UltraDbResultCode::ConnectionFailed, "open '" + path + "': DuckDB gives no connection");
        }
        link = Link::Make(*api, database, connection);
        return UltraDbResult::Ok();
    }

    // The file's full path, links followed: DuckDB finds a file it has open
    // already by its name, 1.4 by the name as it is spelled - and a file open
    // twice over is two databases writing into one file. What is no file's
    // name ("md:sales", "https://...") stays as it is.
    static std::string OneSpelling(const std::string& path) {
        size_t scheme = 0;
        while (scheme < path.size() && std::isalnum(static_cast<unsigned char>(path[scheme]))) ++scheme;
        if (scheme > 1 && scheme < path.size() && path[scheme] == ':') return path;
        std::error_code ec;
        const std::filesystem::path full = std::filesystem::absolute(UltraCanvas::PathFromUtf8(path), ec);
        if (ec) return path;
        const std::filesystem::path real = std::filesystem::weakly_canonical(full, ec);
        return UltraCanvas::PathToUtf8(ec ? full.lexically_normal() : real);
    }

    static UltraDbResult Configure(const Api& api, Config settings, const UltraDbConnectionConfig& config,
                                   bool inMemory) {
        std::vector<std::pair<std::string, std::string>> last(std::begin(kLockedDown), std::end(kLockedDown));
        std::vector<std::pair<std::string, std::string>> first;
        // Larger than its memory limit, a query spills into a folder beside
        // the database file. In memory there is no such place, and DuckDB
        // would make one in the working directory.
        if (inMemory) first.emplace_back("temp_directory", "");
        for (const auto& [name, value] : config.options) {
            const std::string key = Lower(name);
            auto replaces = [&](auto& list) {
                for (auto& entry : list)
                    if (entry.first == key) { entry.second = value; return true; }
                return false;
            };
            if (!replaces(last) && !replaces(first)) first.emplace_back(key, value);
        }
        if (config.readOnly) first.emplace_back("access_mode", "READ_ONLY");
        // DuckDB 1.5 adds a column with a computed default (now(), [1, 2]) in
        // a transaction by changing a setting of its own for that while, and
        // the lock would refuse it: this one setting stays open. Other
        // versions have no such setting, or do not change it.
        const std::string version = UltraDb_DuckdbVersion();
        if (version.rfind("v1.5.", 0) == 0 &&
            std::none_of(first.begin(), first.end(), [](const auto& set) { return set.first == "allowed_configs"; }))
            first.emplace_back("allowed_configs", "['current_transaction_invalidation_policy']");
        first.insert(first.end(), last.begin(), last.end());
        for (const auto& [name, value] : first)
            if (api.SetConfig(settings, name.c_str(), value.c_str()) != State::Ok)
                return Fail(UltraDbResultCode::InvalidArgument,
                            "DuckDB refuses the option '" + name + "': it does not take this value, or not as text");
        return UltraDbResult::Ok();
    }

    static UltraDbResult OpenFailure(const std::string& path, const std::string& said) {
        const std::string message = "open '" + path + "': " + (said.empty() ? "DuckDB does not say why" : said);
        // Another process has the file: one may write it, or several read it.
        if (Contains(said, "Could not set lock") || Contains(said, "Conflicting lock") ||
            Contains(said, "being used by another process"))
            return Fail(UltraDbResultCode::Busy, message);
        if (Contains(said, "options were not recognized"))
            return Fail(UltraDbResultCode::InvalidArgument, message);
        return Fail(UltraDbResultCode::ConnectionFailed, message);
    }
};

} // namespace

IUltraDbDriverPlugin* BuiltinDuckdbDriver() {
#if defined(__EMSCRIPTEN__)
    return nullptr;   // a page loads no libraries
#else
    static DuckdbDriver driver;
    static std::once_flag once;
    std::call_once(once, [] { UltraDatabase_RegisterDriver(&driver); });
    return &driver;
#endif
}

} // namespace ultradb_internal
