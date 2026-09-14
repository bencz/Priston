#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace Priston::Database
{
using Value = std::optional<std::string>;
using Parameters = std::vector<Value>;

struct Result
{
    std::vector<std::string> columns;
    std::vector<std::vector<Value>> rows;
    std::uint64_t affectedRows = 0;
};

class Error : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

// A connection is owned by one thread. Use one connection per worker; do not
// share transactions across connections. SQL is a single statement, uses $1,
// $2, ... parameters, and never includes caller-provided identifiers or values.
// Text values are UTF-8 without embedded NULs. nullopt represents SQL NULL.
class Connection
{
public:
    virtual ~Connection() = default;
    Connection(const Connection &) = delete;
    Connection &operator=(const Connection &) = delete;
    virtual Result Execute(const std::string &sql, const Parameters &parameters = {}) = 0;
    virtual bool InTransaction() const = 0;
    virtual bool TransactionFailed() const = 0;
protected:
    Connection() = default;
};

// SQLite: a file path or :memory:. PostgreSQL: a libpq connection string.
// Backend selection is performed by CMake, never by gameplay conditionals.
std::unique_ptr<Connection> Open(const std::string &location);
const char *BackendName();
void ValidateText(const std::string &text);

// Connection must outlive the transaction. Destruction rolls back unless Commit
// succeeded. Nested transactions are rejected rather than committing outer work.
class Transaction
{
public:
    explicit Transaction(Connection &connection);
    ~Transaction();
    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;
    void Commit();
private:
    Connection &connection_;
    bool committed_ = false;
};
}
