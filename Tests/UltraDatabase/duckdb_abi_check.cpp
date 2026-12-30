// Tests/UltraDatabase/duckdb_abi_check.cpp
// The driver's own declarations of DuckDB's C interface
// (UltraDatabaseDuckdbApi.h) against a real duckdb.h: every function's return
// type and arguments, every structure's layout, every constant. The driver is
// built without that header, so nothing else would notice a slip in it. All
// at compile time; built where CMake finds a duckdb.h (see CMakeLists.txt).
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include "../../UltraCanvas/core/UltraDatabase/UltraDatabaseDuckdbApi.h"

// The functions DuckDB means to drop one day are still declared with this.
#define DUCKDB_API_ALLOW_DEPRECATED 1
#include <duckdb.h>

#include <cstddef>
#include <type_traits>

// Where the function list's own type names are found.
namespace ultradb_internal::duckdb_api {
namespace {

namespace own = ultradb_internal::duckdb_api;

// Passed alike by a C function: pointers whatever they point to, numbers and
// enumerations of one size, structures of one size, alignment and kind.
template <class A, class B>
constexpr bool PassedAlike() {
    if constexpr (std::is_void_v<A> || std::is_void_v<B>) return std::is_void_v<A> && std::is_void_v<B>;
    else if constexpr (std::is_pointer_v<A> || std::is_pointer_v<B>) return std::is_pointer_v<A> && std::is_pointer_v<B>;
    else if constexpr (std::is_floating_point_v<A> || std::is_floating_point_v<B>) return std::is_same_v<A, B>;
    else if constexpr (std::is_class_v<A> || std::is_class_v<B>)
        return std::is_class_v<A> && std::is_class_v<B> && sizeof(A) == sizeof(B) && alignof(A) == alignof(B) &&
               std::is_trivially_copyable_v<A> && std::is_trivially_copyable_v<B>;
    else return sizeof(A) == sizeof(B);
}

template <class R1, class... A1, class R2, class... A2>
constexpr bool Fits(R1 (*)(A1...), R2 (*)(A2...)) {
    if constexpr (sizeof...(A1) != sizeof...(A2)) return false;
    else return PassedAlike<R1, R2>() && (PassedAlike<A1, A2>() && ...);
}

#define ULTRADB_CHECK_FUNCTION(returns, name, cName, arguments)                                        \
    using name##Declared = returns(*) arguments;                                                       \
    static_assert(Fits(static_cast<name##Declared>(nullptr), static_cast<decltype(&::duckdb_##cName)>(nullptr)), \
                  "duckdb_" #cName " is declared otherwise in duckdb.h");
ULTRADB_DUCKDB_FUNCTIONS(ULTRADB_CHECK_FUNCTION)
ULTRADB_DUCKDB_OPTIONAL_FUNCTIONS(ULTRADB_CHECK_FUNCTION)

#define SAME_SIZE(mine, theirs) static_assert(sizeof(own::mine) == sizeof(theirs) && alignof(own::mine) == alignof(theirs))
#define SAME_PLACE(mine, field, theirs, theirField)                                                          \
    static_assert(offsetof(own::mine, field) == offsetof(theirs, theirField) &&                              \
                  sizeof(own::mine::field) == sizeof(theirs::theirField))
SAME_SIZE(Idx, idx_t);
SAME_SIZE(Result, duckdb_result);
SAME_SIZE(StringCell, duckdb_string_t);
SAME_PLACE(StringCell, pointer.data, duckdb_string_t, value.pointer.ptr);
SAME_PLACE(StringCell, inlined.data, duckdb_string_t, value.inlined.inlined);
SAME_PLACE(StringCell, inlined.length, duckdb_string_t, value.inlined.length);
SAME_PLACE(Date, days, duckdb_date, days);
SAME_PLACE(Time, micros, duckdb_time, micros);
SAME_PLACE(TimeNs, nanos, duckdb_time_ns, nanos);
SAME_PLACE(TimeTz, bits, duckdb_time_tz, bits);
SAME_PLACE(Timestamp, micros, duckdb_timestamp, micros);
SAME_PLACE(TimestampS, seconds, duckdb_timestamp_s, seconds);
SAME_PLACE(TimestampMs, millis, duckdb_timestamp_ms, millis);
SAME_PLACE(TimestampNs, nanos, duckdb_timestamp_ns, nanos);
SAME_PLACE(Interval, months, duckdb_interval, months);
SAME_PLACE(Interval, days, duckdb_interval, days);
SAME_PLACE(Interval, micros, duckdb_interval, micros);
SAME_PLACE(HugeInt, lower, duckdb_hugeint, lower);
SAME_PLACE(HugeInt, upper, duckdb_hugeint, upper);
SAME_PLACE(UHugeInt, lower, duckdb_uhugeint, lower);
SAME_PLACE(UHugeInt, upper, duckdb_uhugeint, upper);
SAME_PLACE(Decimal, width, duckdb_decimal, width);
SAME_PLACE(Decimal, scale, duckdb_decimal, scale);
SAME_PLACE(Decimal, value, duckdb_decimal, value);
SAME_PLACE(Bit, data, duckdb_bit, data);
SAME_PLACE(Bit, size, duckdb_bit, size);
SAME_PLACE(BigNum, data, duckdb_bignum, data);
SAME_PLACE(BigNum, size, duckdb_bignum, size);
SAME_PLACE(BigNum, isNegative, duckdb_bignum, is_negative);
SAME_PLACE(ListEntry, offset, duckdb_list_entry, offset);
SAME_PLACE(ListEntry, length, duckdb_list_entry, length);

#define SAME_VALUE(mine, theirs) static_assert(static_cast<int>(own::mine) == static_cast<int>(theirs))
SAME_VALUE(State::Ok, DuckDBSuccess);
SAME_VALUE(State::Error, DuckDBError);
#define SAME_TYPE(mine, theirs) SAME_VALUE(TypeId::mine, DUCKDB_TYPE_##theirs)
SAME_TYPE(Invalid, INVALID);     SAME_TYPE(Boolean, BOOLEAN);     SAME_TYPE(TinyInt, TINYINT);
SAME_TYPE(SmallInt, SMALLINT);   SAME_TYPE(Integer, INTEGER);     SAME_TYPE(BigInt, BIGINT);
SAME_TYPE(UTinyInt, UTINYINT);   SAME_TYPE(USmallInt, USMALLINT); SAME_TYPE(UInteger, UINTEGER);
SAME_TYPE(UBigInt, UBIGINT);     SAME_TYPE(Float, FLOAT);         SAME_TYPE(Double, DOUBLE);
SAME_TYPE(Timestamp, TIMESTAMP); SAME_TYPE(Date, DATE);           SAME_TYPE(Time, TIME);
SAME_TYPE(Interval, INTERVAL);   SAME_TYPE(HugeInt, HUGEINT);     SAME_TYPE(Varchar, VARCHAR);
SAME_TYPE(Blob, BLOB);           SAME_TYPE(Decimal, DECIMAL);     SAME_TYPE(TimestampS, TIMESTAMP_S);
SAME_TYPE(TimestampMs, TIMESTAMP_MS); SAME_TYPE(TimestampNs, TIMESTAMP_NS); SAME_TYPE(Enum, ENUM);
SAME_TYPE(List, LIST);           SAME_TYPE(Struct, STRUCT);       SAME_TYPE(Map, MAP);
SAME_TYPE(Uuid, UUID);           SAME_TYPE(Union, UNION);         SAME_TYPE(Bit, BIT);
SAME_TYPE(TimeTz, TIME_TZ);      SAME_TYPE(TimestampTz, TIMESTAMP_TZ); SAME_TYPE(UHugeInt, UHUGEINT);
SAME_TYPE(Array, ARRAY);         SAME_TYPE(BigNum, BIGNUM);       SAME_TYPE(SqlNull, SQLNULL);
SAME_TYPE(TimeNs, TIME_NS);
// GEOMETRY, VARIANT and TIMESTAMP_TZ_NS are newer than the oldest DuckDB
// supported: checked where the header is new enough to have them.
#if defined(DUCKDB_API_VERSION_AT_LEAST)
  #if DUCKDB_API_VERSION_AT_LEAST(2, 0, 0)
SAME_TYPE(Geometry, GEOMETRY);
SAME_TYPE(Variant, VARIANT);
SAME_TYPE(TimestampTzNs, TIMESTAMP_TZ_NS);
  #endif
#endif
SAME_VALUE(ErrorType::Invalid, DUCKDB_ERROR_INVALID);
SAME_VALUE(ErrorType::Conversion, DUCKDB_ERROR_CONVERSION);
SAME_VALUE(ErrorType::MismatchType, DUCKDB_ERROR_MISMATCH_TYPE);
SAME_VALUE(ErrorType::Transaction, DUCKDB_ERROR_TRANSACTION);
SAME_VALUE(ErrorType::Constraint, DUCKDB_ERROR_CONSTRAINT);
SAME_VALUE(ErrorType::Interrupt, DUCKDB_ERROR_INTERRUPT);
SAME_VALUE(ResultType::ChangedRows, DUCKDB_RESULT_TYPE_CHANGED_ROWS);
SAME_VALUE(ResultType::Nothing, DUCKDB_RESULT_TYPE_NOTHING);
SAME_VALUE(ResultType::QueryResult, DUCKDB_RESULT_TYPE_QUERY_RESULT);
#define SAME_STATEMENT(mine, theirs) SAME_VALUE(StatementType::mine, DUCKDB_STATEMENT_TYPE_##theirs)
SAME_STATEMENT(Select, SELECT);   SAME_STATEMENT(Insert, INSERT);   SAME_STATEMENT(Update, UPDATE);
SAME_STATEMENT(Explain, EXPLAIN); SAME_STATEMENT(Delete, DELETE);   SAME_STATEMENT(Prepare, PREPARE);
SAME_STATEMENT(Create, CREATE);   SAME_STATEMENT(Execute, EXECUTE); SAME_STATEMENT(Alter, ALTER);
SAME_STATEMENT(Transaction, TRANSACTION); SAME_STATEMENT(Copy, COPY); SAME_STATEMENT(Analyze, ANALYZE);
SAME_STATEMENT(VariableSet, VARIABLE_SET); SAME_STATEMENT(CreateFunc, CREATE_FUNC); SAME_STATEMENT(Drop, DROP);
SAME_STATEMENT(Export, EXPORT);   SAME_STATEMENT(Pragma, PRAGMA);   SAME_STATEMENT(Vacuum, VACUUM);
SAME_STATEMENT(Call, CALL);       SAME_STATEMENT(Set, SET);         SAME_STATEMENT(Load, LOAD);
SAME_STATEMENT(Attach, ATTACH);   SAME_STATEMENT(Detach, DETACH);   SAME_STATEMENT(Multi, MULTI);

} // namespace
} // namespace ultradb_internal::duckdb_api

// The check is that this file compiled; the line says that it was built.
TEST(duckdb_declarations_match_the_real_header) {
    REQUIRE(true);
}
