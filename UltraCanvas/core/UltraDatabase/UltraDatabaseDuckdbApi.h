// core/UltraDatabase/UltraDatabaseDuckdbApi.h
// The part of DuckDB's C interface the DuckDB driver calls, declared here and
// found in the library at run time (UltraDatabaseDuckdbLoader.cpp), so that
// no build needs DuckDB and a machine without it only lacks this one driver.
//
// DuckDB's C interface is stable: these functions, their arguments and these
// structures are the same from 1.4 (kOldestMajor.kOldestMinor) to 2.0. A mistake in this
// file would not be a compile error but a wrong call, so
// Tests/UltraDatabase/duckdb_abi_check.cpp compares every line of it with a
// real duckdb.h wherever the tests find one (CI always does).
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "UltraDatabase/UltraDatabaseCore.h"

namespace ultradb_internal {
namespace duckdb_api {

// The oldest DuckDB this file fits.
constexpr int kOldestMajor = 1;
constexpr int kOldestMinor = 4;

using Idx = uint64_t;

enum class State : int32_t { Ok = 0, Error = 1 };

// Handles: pointers only DuckDB looks behind.
using Database            = struct DatabaseBody*;
using Connection          = struct ConnectionBody*;
using InstanceCache       = struct InstanceCacheBody*;
using Config              = struct ConfigBody*;
using PreparedStatement   = struct PreparedStatementBody*;
using ExtractedStatements = struct ExtractedStatementsBody*;
using DataChunk           = struct DataChunkBody*;
using Vector              = struct VectorBody*;
using LogicalType         = struct LogicalTypeBody*;
using Value               = struct ValueBody*;

// duckdb_result: passed by value, looked into only by DuckDB.
struct Result {
    Idx   reserved1 = 0;
    Idx   reserved2 = 0;
    Idx   reserved3 = 0;
    void* reserved4 = nullptr;
    char* reserved5 = nullptr;
    void* internal  = nullptr;
};

// How values lie in a vector, and how they are handed back one at a time.
struct Date        { int32_t days; };
struct Time        { int64_t micros; };
struct TimeNs      { int64_t nanos; };
struct TimeTz      { uint64_t bits; };
struct Timestamp   { int64_t micros; };
struct TimestampS  { int64_t seconds; };
struct TimestampMs { int64_t millis; };
struct TimestampNs { int64_t nanos; };
struct Interval    { int32_t months; int32_t days; int64_t micros; };
struct HugeInt     { uint64_t lower; int64_t upper; };
struct UHugeInt    { uint64_t lower; uint64_t upper; };
struct Decimal     { uint8_t width; uint8_t scale; HugeInt value; };
struct Bit         { uint8_t* data; Idx size; };
struct BigNum      { uint8_t* data; Idx size; bool isNegative; };
struct ListEntry   { uint64_t offset; uint64_t length; };

// Text and bytes: up to twelve in place, longer ones behind a pointer.
union StringCell {
    struct { uint32_t length; char prefix[4]; char* data; } pointer;
    struct { uint32_t length; char data[12]; } inlined;

    size_t      Size() const { return inlined.length; }
    const char* Data() const { return inlined.length <= sizeof(inlined.data) ? inlined.data : pointer.data; }
};

// duckdb_type
enum class TypeId : int32_t {
    Invalid = 0, Boolean = 1, TinyInt = 2, SmallInt = 3, Integer = 4, BigInt = 5,
    UTinyInt = 6, USmallInt = 7, UInteger = 8, UBigInt = 9, Float = 10, Double = 11,
    Timestamp = 12, Date = 13, Time = 14, Interval = 15, HugeInt = 16, Varchar = 17,
    Blob = 18, Decimal = 19, TimestampS = 20, TimestampMs = 21, TimestampNs = 22,
    Enum = 23, List = 24, Struct = 25, Map = 26, Uuid = 27, Union = 28, Bit = 29,
    TimeTz = 30, TimestampTz = 31, UHugeInt = 32, Array = 33, BigNum = 35,
    SqlNull = 36, TimeNs = 39, Geometry = 40, Variant = 41, TimestampTzNs = 42
};

// duckdb_error_type: the ones a caller is told apart.
enum class ErrorType : int32_t {
    Invalid = 0, Conversion = 2, MismatchType = 5, Transaction = 10, Constraint = 18, Interrupt = 29
};

// duckdb_result_type
enum class ResultType : int32_t { Invalid = 0, ChangedRows = 1, Nothing = 2, QueryResult = 3 };

// duckdb_statement_type
enum class StatementType : int32_t {
    Invalid = 0, Select = 1, Insert = 2, Update = 3, Explain = 4, Delete = 5, Prepare = 6,
    Create = 7, Execute = 8, Alter = 9, Transaction = 10, Copy = 11, Analyze = 12,
    VariableSet = 13, CreateFunc = 14, Drop = 15, Export = 16, Pragma = 17, Vacuum = 18,
    Call = 19, Set = 20, Load = 21, Attach = 25, Detach = 26, Multi = 27, MergeInto = 30
};

// Every function the driver calls: what it returns, the driver's name for it,
// DuckDB's name without its "duckdb_", and its arguments.
#define ULTRADB_DUCKDB_FUNCTIONS(X)                                                                        \
    X(const char*, LibraryVersion, library_version, ())                                                    \
    X(void, Free, free, (void*))                                                                           \
    /* opening */                                                                                          \
    X(State, CreateConfig, create_config, (Config*))                                                       \
    X(State, SetConfig, set_config, (Config, const char*, const char*))                                    \
    X(void, DestroyConfig, destroy_config, (Config*))                                                      \
    X(InstanceCache, CreateInstanceCache, create_instance_cache, ())                                       \
    X(void, DestroyInstanceCache, destroy_instance_cache, (InstanceCache*))                                \
    X(State, GetOrCreateFromCache, get_or_create_from_cache,                                               \
      (InstanceCache, const char*, Database*, Config, char**))                                             \
    X(void, Close, close, (Database*))                                                                     \
    X(State, Connect, connect, (Database, Connection*))                                                    \
    X(void, Disconnect, disconnect, (Connection*))                                                         \
    X(void, Interrupt, interrupt, (Connection))                                                            \
    /* statements */                                                                                       \
    X(State, Query, query, (Connection, const char*, Result*))                                             \
    X(Idx, ExtractStatements, extract_statements, (Connection, const char*, ExtractedStatements*))         \
    X(const char*, ExtractStatementsError, extract_statements_error, (ExtractedStatements))                \
    X(State, PrepareExtractedStatement, prepare_extracted_statement,                                       \
      (Connection, ExtractedStatements, Idx, PreparedStatement*))                                          \
    X(void, DestroyExtracted, destroy_extracted, (ExtractedStatements*))                                   \
    X(State, Prepare, prepare, (Connection, const char*, PreparedStatement*))                              \
    X(const char*, PrepareError, prepare_error, (PreparedStatement))                                       \
    X(void, DestroyPrepare, destroy_prepare, (PreparedStatement*))                                         \
    X(StatementType, PreparedStatementType, prepared_statement_type, (PreparedStatement))                  \
    X(Idx, ParameterCount, nparams, (PreparedStatement))                                                   \
    X(State, ClearBindings, clear_bindings, (PreparedStatement))                                           \
    X(State, BindNull, bind_null, (PreparedStatement, Idx))                                                \
    X(State, BindBoolean, bind_boolean, (PreparedStatement, Idx, bool))                                    \
    X(State, BindInt64, bind_int64, (PreparedStatement, Idx, int64_t))                                     \
    X(State, BindDouble, bind_double, (PreparedStatement, Idx, double))                                    \
    X(State, BindVarcharLength, bind_varchar_length, (PreparedStatement, Idx, const char*, Idx))           \
    X(State, BindBlob, bind_blob, (PreparedStatement, Idx, const void*, Idx))                              \
    X(State, ExecutePrepared, execute_prepared, (PreparedStatement, Result*))                              \
    /* results */                                                                                          \
    X(void, DestroyResult, destroy_result, (Result*))                                                      \
    X(const char*, ResultError, result_error, (Result*))                                                   \
    X(ErrorType, ResultErrorType, result_error_type, (Result*))                                            \
    X(ResultType, ResultReturnType, result_return_type, (Result))                                          \
    X(Idx, RowsChanged, rows_changed, (Result*))                                                           \
    X(Idx, ColumnCount, column_count, (Result*))                                                           \
    X(const char*, ColumnName, column_name, (Result*, Idx))                                                \
    X(LogicalType, ColumnLogicalType, column_logical_type, (Result*, Idx))                                 \
    X(DataChunk, FetchChunk, fetch_chunk, (Result))                                                        \
    X(void, DestroyDataChunk, destroy_data_chunk, (DataChunk*))                                            \
    X(Idx, DataChunkGetSize, data_chunk_get_size, (DataChunk))                                             \
    X(Vector, DataChunkGetVector, data_chunk_get_vector, (DataChunk, Idx))                                 \
    X(void*, VectorGetData, vector_get_data, (Vector))                                                     \
    X(uint64_t*, VectorGetValidity, vector_get_validity, (Vector))                                         \
    X(Vector, ListVectorGetChild, list_vector_get_child, (Vector))                                         \
    X(Vector, StructVectorGetChild, struct_vector_get_child, (Vector, Idx))                                \
    X(Vector, ArrayVectorGetChild, array_vector_get_child, (Vector))                                       \
    /* types */                                                                                            \
    X(TypeId, GetTypeId, get_type_id, (LogicalType))                                                       \
    X(void, DestroyLogicalType, destroy_logical_type, (LogicalType*))                                      \
    X(char*, LogicalTypeGetAlias, logical_type_get_alias, (LogicalType))                                   \
    X(uint8_t, DecimalWidth, decimal_width, (LogicalType))                                                 \
    X(uint8_t, DecimalScale, decimal_scale, (LogicalType))                                                 \
    X(TypeId, DecimalInternalType, decimal_internal_type, (LogicalType))                                   \
    X(TypeId, EnumInternalType, enum_internal_type, (LogicalType))                                         \
    X(uint32_t, EnumDictionarySize, enum_dictionary_size, (LogicalType))                                   \
    X(char*, EnumDictionaryValue, enum_dictionary_value, (LogicalType, Idx))                               \
    X(LogicalType, ListTypeChildType, list_type_child_type, (LogicalType))                                 \
    X(LogicalType, ArrayTypeChildType, array_type_child_type, (LogicalType))                               \
    X(Idx, ArrayTypeArraySize, array_type_array_size, (LogicalType))                                       \
    X(LogicalType, MapTypeKeyType, map_type_key_type, (LogicalType))                                       \
    X(LogicalType, MapTypeValueType, map_type_value_type, (LogicalType))                                   \
    X(Idx, StructTypeChildCount, struct_type_child_count, (LogicalType))                                   \
    X(char*, StructTypeChildName, struct_type_child_name, (LogicalType, Idx))                              \
    X(LogicalType, StructTypeChildType, struct_type_child_type, (LogicalType, Idx))                        \
    X(Idx, UnionTypeMemberCount, union_type_member_count, (LogicalType))                                   \
    X(char*, UnionTypeMemberName, union_type_member_name, (LogicalType, Idx))                              \
    X(LogicalType, UnionTypeMemberType, union_type_member_type, (LogicalType, Idx))                        \
    /* single values, for DuckDB's own text of them */                                                     \
    X(char*, GetVarchar, get_varchar, (Value))                                                             \
    X(void, DestroyValue, destroy_value, (Value*))                                                         \
    X(Value, CreateNullValue, create_null_value, ())                                                       \
    X(bool, IsNullValue, is_null_value, (Value))                                                           \
    X(Value, CreateBool, create_bool, (bool))                                                              \
    X(Value, CreateInt8, create_int8, (int8_t))                                                            \
    X(Value, CreateInt16, create_int16, (int16_t))                                                         \
    X(Value, CreateInt32, create_int32, (int32_t))                                                         \
    X(Value, CreateInt64, create_int64, (int64_t))                                                         \
    X(Value, CreateUInt8, create_uint8, (uint8_t))                                                         \
    X(Value, CreateUInt16, create_uint16, (uint16_t))                                                      \
    X(Value, CreateUInt32, create_uint32, (uint32_t))                                                      \
    X(Value, CreateUInt64, create_uint64, (uint64_t))                                                      \
    X(Value, CreateHugeInt, create_hugeint, (HugeInt))                                                     \
    X(Value, CreateUHugeInt, create_uhugeint, (UHugeInt))                                                  \
    X(Value, CreateFloat, create_float, (float))                                                           \
    X(Value, CreateDouble, create_double, (double))                                                        \
    X(Value, CreateDecimal, create_decimal, (Decimal))                                                     \
    X(Value, CreateVarcharLength, create_varchar_length, (const char*, Idx))                               \
    X(Value, CreateBlob, create_blob, (const uint8_t*, Idx))                                               \
    X(Value, CreateDate, create_date, (Date))                                                              \
    X(Value, CreateTime, create_time, (Time))                                                              \
    X(Value, CreateTimeNs, create_time_ns, (TimeNs))                                                       \
    X(Value, CreateTimeTz, create_time_tz_value, (TimeTz))                                                 \
    X(Value, CreateTimestamp, create_timestamp, (Timestamp))                                               \
    X(Value, CreateTimestampTz, create_timestamp_tz, (Timestamp))                                          \
    X(Value, CreateTimestampS, create_timestamp_s, (TimestampS))                                           \
    X(Value, CreateTimestampMs, create_timestamp_ms, (TimestampMs))                                        \
    X(Value, CreateTimestampNs, create_timestamp_ns, (TimestampNs))                                        \
    X(Value, CreateInterval, create_interval, (Interval))                                                  \
    X(Value, CreateBit, create_bit, (Bit))                                                                 \
    X(Value, CreateBigNum, create_bignum, (BigNum))                                                        \
    X(Value, CreateUuid, create_uuid, (UHugeInt))                                                          \
    X(Value, CreateEnumValue, create_enum_value, (LogicalType, uint64_t))                                  \
    X(Value, CreateListValue, create_list_value, (LogicalType, Value*, Idx))                               \
    X(Value, CreateArrayValue, create_array_value, (LogicalType, Value*, Idx))                             \
    X(Value, CreateStructValue, create_struct_value, (LogicalType, Value*))                                \
    X(Value, CreateMapValue, create_map_value, (LogicalType, Value*, Value*, Idx))                         \
    X(Value, CreateUnionValue, create_union_value, (LogicalType, Idx, Value))

// Functions a library may lack: left null, and the driver does without.
//   ExecutePreparedStreaming - deprecated in DuckDB; without it a cursor's
//   result is held by DuckDB as a whole instead of being computed as it is read.
#define ULTRADB_DUCKDB_OPTIONAL_FUNCTIONS(X)                                                               \
    X(State, ExecutePreparedStreaming, execute_prepared_streaming, (PreparedStatement, Result*))

struct Api {
#define ULTRADB_DUCKDB_MEMBER(returns, name, cName, arguments) returns(*name) arguments = nullptr;
    ULTRADB_DUCKDB_FUNCTIONS(ULTRADB_DUCKDB_MEMBER)
    ULTRADB_DUCKDB_OPTIONAL_FUNCTIONS(ULTRADB_DUCKDB_MEMBER)
#undef ULTRADB_DUCKDB_MEMBER
};

} // namespace duckdb_api

// The loaded library's functions, loading it on the first call; nullptr with
// `error` (DriverNotFound) while there is none. Once loaded it stays: the
// same pointer from then on.
const duckdb_api::Api* DuckdbLibrary(UltraDbResult& error);

// The process's instance cache: two connections to one file share one
// database through it. Opened without it, DuckDB would open the file twice in
// one process and each would overwrite what the other wrote.
duckdb_api::InstanceCache DuckdbInstanceCache();

// Has `handler` called as the program ends, on a thread of its own, to close
// what is still open: on Linux and macOS as the main thread's thread-local
// objects go, before any exit handler or static destructor; elsewhere, and
// where another thread calls exit(), from an exit handler. To be called once,
// after the first database was opened, so that the statics DuckDB has by then
// are torn down after that handler. Not called where the
// threads are gone already (Windows, unloading a DLL): closing would wait for
// them for ever, and what is committed is on disk.
void DuckdbCloseAtExit(void (*handler)());

// The program is ending: nothing of the library may be called any more.
bool DuckdbExiting();

// The version in a library's own words ("v2.0.1") against the oldest this file
// fits. True for one that is new enough, and for a text that names no version (a
// build of DuckDB's own development).
bool DuckdbVersionFits(const std::string& version);

} // namespace ultradb_internal
