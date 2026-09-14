#include "Server/database/Database.h"

#include <climits>
#include <cstring>
#include <sqlite3.h>

namespace Priston::Database
{
namespace
{
using DatabaseHandle = std::unique_ptr<sqlite3, decltype(&sqlite3_close_v2)>;
using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

class SqliteConnection final : public Connection
{
public:
    explicit SqliteConnection(const std::string &location) : database_(nullptr, sqlite3_close_v2)
    {
        ValidateText(location);
        if (location.empty())
        {
            throw Error("SQLite database path must not be empty");
        }
        sqlite3 *handle = nullptr;
        const int status = sqlite3_open_v2(location.c_str(), &handle, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr);
        database_.reset(handle);
        Check(status);
        Check(sqlite3_extended_result_codes(database_.get(), 1));
        Check(sqlite3_busy_timeout(database_.get(), 5000));
        Execute("PRAGMA foreign_keys = ON", {});
        Execute("PRAGMA journal_mode = WAL", {});
        Execute("PRAGMA synchronous = FULL", {});
    }

    bool InTransaction() const override
    {
        return sqlite3_get_autocommit(database_.get()) == 0;
    }

    bool TransactionFailed() const override
    {
        // SQLite statement errors generally leave the transaction usable.
        // Fatal errors that auto-rollback are detected by InTransaction().
        return false;
    }

    Result Execute(const std::string &sql, const Parameters &parameters) override
    {
        ValidateText(sql);
        if (sql.size() >= INT_MAX || parameters.size() > INT_MAX)
        {
            throw Error("SQLite statement exceeds size limits");
        }
        sqlite3_stmt *raw = nullptr;
        const char *tail = nullptr;
        const int status = sqlite3_prepare_v2(database_.get(), sql.c_str(), static_cast<int>(sql.size() + 1), &raw, &tail);
        Statement statement(raw, sqlite3_finalize);
        Check(status);
        if (!statement)
        {
            throw Error("Expected a SQL statement");
        }
        // Reject additional statements before executing any part of the query.
        while (tail && *tail)
        {
            sqlite3_stmt *extra = nullptr;
            const char *next = nullptr;
            const int extraStatus = sqlite3_prepare_v2(database_.get(), tail, -1, &extra, &next);
            Statement extraStatement(extra, sqlite3_finalize);
            Check(extraStatus);
            if (extraStatement)
            {
                throw Error("Only one SQL statement is allowed per Execute call");
            }
            tail = next;
        }
        if (sqlite3_bind_parameter_count(statement.get()) != static_cast<int>(parameters.size()))
        {
            throw Error("SQL parameter count mismatch");
        }
        for (std::size_t index = 0; index < parameters.size(); ++index)
        {
            const auto &value = parameters[index];
            // SQLite numbers parameters by first occurrence. Bind by name so
            // $2 before $1 means exactly the same thing as it does in libpq.
            const std::string name = "$" + std::to_string(index + 1);
            const int slot = sqlite3_bind_parameter_index(statement.get(), name.c_str());
            if (!slot)
            {
                throw Error("SQL parameters must use consecutive $1, $2, ... names");
            }
            if (value)
            {
                ValidateText(*value);
                if (value->size() > INT_MAX)
                {
                    throw Error("SQLite parameter exceeds size limits");
                }
                Check(sqlite3_bind_text(statement.get(), slot, value->data(), static_cast<int>(value->size()), SQLITE_TRANSIENT));
            }
            else
            {
                Check(sqlite3_bind_null(statement.get(), slot));
            }
        }
        Result result;
        const int columns = sqlite3_column_count(statement.get());
        for (int column = 0; column < columns; ++column)
        {
            result.columns.emplace_back(sqlite3_column_name(statement.get(), column));
        }
        const auto changesBefore = sqlite3_total_changes64(database_.get());
        int step = SQLITE_OK;
        while ((step = sqlite3_step(statement.get())) == SQLITE_ROW)
        {
            std::vector<Value> row;
            row.reserve(columns);
            for (int column = 0; column < columns; ++column)
            {
                if (sqlite3_column_type(statement.get(), column) == SQLITE_NULL)
                {
                    row.emplace_back(std::nullopt);
                }
                else
                {
                    const auto *text = sqlite3_column_text(statement.get(), column);
                    if (!text)
                    {
                        throw Error("SQLite could not allocate result text");
                    }
                    row.emplace_back(std::string(reinterpret_cast<const char *>(text), sqlite3_column_bytes(statement.get(), column)));
                }
            }
            result.rows.push_back(std::move(row));
        }
        if (step != SQLITE_DONE)
        {
            Check(step);
        }
        if (sqlite3_total_changes64(database_.get()) != changesBefore)
        {
            result.affectedRows = static_cast<std::uint64_t>(sqlite3_changes64(database_.get()));
        }
        return result;
    }

private:
    void Check(int status) const
    {
        if (status != SQLITE_OK)
        {
            throw Error(database_ ? sqlite3_errmsg(database_.get()) : sqlite3_errstr(status));
        }
    }
    DatabaseHandle database_;
};
}

std::unique_ptr<Connection> Open(const std::string &location)
{
    return std::make_unique<SqliteConnection>(location);
}

const char *BackendName()
{
    return "sqlite";
}
}
