// Apps/UltraDBAdmin/engine/DbAdminSequence.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminSequence.h"

#include "DbAdminDuckdb.h"

#include <UltraLocalisation/UltraLocalisation.h>

namespace UltraDBAdmin {

using UltraCanvas::TrF;

namespace {

// The values are sql_variant, as each has its sequence's own type (tinyint to
// decimal(38, 0)); the widest of them holds every one.
UltraDbResult ReadMssqlSequence(const std::string& connection, const std::string& schema, const std::string& name,
                                UltraDbResultSet& out) {
    UltraDbResult result = UltraDb_Query(connection,
                                         "SELECT CONVERT(decimal(38, 0), s.current_value) AS current_value,"
                                         " CONVERT(decimal(38, 0), s.start_value) AS start_value,"
                                         " CONVERT(decimal(38, 0), s.minimum_value) AS minimum_value,"
                                         " CONVERT(decimal(38, 0), s.maximum_value) AS maximum_value,"
                                         " CONVERT(decimal(38, 0), s.increment) AS increment,"
                                         " s.is_cycling, s.is_cached, s.cache_size, s.is_exhausted,"
                                         " TYPE_NAME(s.user_type_id) AS data_type"
                                         " FROM sys.sequences AS s JOIN sys.schemas AS c ON c.schema_id = s.schema_id"
                                         " WHERE c.name = ? AND s.name = ?",
                                         {UltraDbValue(schema), UltraDbValue(name)}, out);
    if (result && out.Empty())
        return UltraDbResult::Error(UltraDbResultCode::NotFound, TrF("Could not read: {0}", schema + "." + name));
    return result;
}

} // namespace

UltraDbResult ReadSequence(const std::string& connection, SqlEngine engine, const std::string& schema,
                           const std::string& name, UltraDbResultSet& out) {
    out.Clear();
    if (engine == SqlEngine::DuckDb) return ReadDuckdbSequence(connection, schema, name, out);
    if (engine == SqlEngine::SqlServer) return ReadMssqlSequence(connection, schema, name, out);
    std::string target;
    UltraDbResult result = UltraDb_QuoteQualifiedName(connection, schema, name, target);
    if (result) result = UltraDb_Query(connection, "SELECT * FROM " + target, {}, out);
    return result;
}

} // namespace UltraDBAdmin
