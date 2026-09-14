#include "Server/database/Database.h"

#include <climits>
#include <libpq-fe.h>

namespace Priston::Database
{
namespace
{
using DatabaseHandle = std::unique_ptr<PGconn, decltype(&PQfinish)>;
using QueryResult = std::unique_ptr<PGresult, decltype(&PQclear)>;

class PostgresConnection final : public Connection
{
public:
    explicit PostgresConnection(const std::string &location) : database_(nullptr, PQfinish)
    {
        ValidateText(location);
        // Bound initial network failure; caller may override connect_timeout.
        const char *keywords[] = {"connect_timeout", "dbname", nullptr};
        const char *values[] = {"5", location.c_str(), nullptr};
        database_.reset(PQconnectdbParams(keywords, values, 1));
        if (!database_ || PQstatus(database_.get()) != CONNECTION_OK)
        {
            throw Error(database_ ? PQerrorMessage(database_.get()) : "Could not allocate PostgreSQL connection");
        }
        if (PQsetClientEncoding(database_.get(), "UTF8") != 0)
        {
            throw Error(PQerrorMessage(database_.get()));
        }
    }

    bool InTransaction() const override
    {
        return PQtransactionStatus(database_.get()) != PQTRANS_IDLE;
    }

    bool TransactionFailed() const override
    {
        return PQtransactionStatus(database_.get()) == PQTRANS_INERROR;
    }

    Result Execute(const std::string &sql, const Parameters &parameters) override
    {
        ValidateText(sql);
        if (parameters.size() > INT_MAX)
        {
            throw Error("PostgreSQL parameter count exceeds limits");
        }
        std::vector<const char *> values;
        values.reserve(parameters.size());
        for (const auto &value : parameters)
        {
            if (value)
            {
                ValidateText(*value);
            }
            values.push_back(value ? value->c_str() : nullptr);
        }
        // Extended query protocol rejects multiple statements and binds values
        // separately from SQL, including quotes and backslashes in account names.
        QueryResult query(PQexecParams(database_.get(), sql.c_str(), static_cast<int>(values.size()), nullptr, values.data(), nullptr, nullptr, 0), PQclear);
        if (!query)
        {
            throw Error(PQerrorMessage(database_.get()));
        }
        const auto status = PQresultStatus(query.get());
        if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK)
        {
            throw Error(PQresultErrorMessage(query.get()));
        }
        Result result;
        const int columns = PQnfields(query.get());
        for (int column = 0; column < columns; ++column)
        {
            result.columns.emplace_back(PQfname(query.get(), column));
        }
        for (int index = 0; index < PQntuples(query.get()); ++index)
        {
            std::vector<Value> row;
            row.reserve(columns);
            for (int column = 0; column < columns; ++column)
            {
                if (PQgetisnull(query.get(), index, column))
                {
                    row.emplace_back(std::nullopt);
                }
                else
                {
                    row.emplace_back(std::string(PQgetvalue(query.get(), index, column), PQgetlength(query.get(), index, column)));
                }
            }
            result.rows.push_back(std::move(row));
        }
        const char *affected = PQcmdTuples(query.get());
        if (affected && *affected && status == PGRES_COMMAND_OK)
        {
            result.affectedRows = std::stoull(affected);
        }
        return result;
    }
private:
    DatabaseHandle database_;
};
}

std::unique_ptr<Connection> Open(const std::string &location)
{
    return std::make_unique<PostgresConnection>(location);
}

const char *BackendName()
{
    return "postgresql";
}
}
