#include "Server/database/Database.h"

namespace Priston::Database
{
void ValidateText(const std::string &text)
{
    if (text.find('\0') != std::string::npos)
    {
        throw Error("Embedded NUL is not allowed in SQL or text parameters");
    }
}

Transaction::Transaction(Connection &connection) : connection_(connection)
{
    if (connection_.InTransaction())
    {
        throw Error("Nested transactions are not supported");
    }
    connection_.Execute("BEGIN");
}

Transaction::~Transaction()
{
    if (!committed_)
    {
        try
        {
            connection_.Execute("ROLLBACK");
        }
        catch (...)
        {
            // Do not replace an exception from the failed operation. The owner
            // must discard a connection after an unrecoverable backend failure.
        }
    }
}

void Transaction::Commit()
{
    if (committed_)
    {
        throw Error("Transaction already committed");
    }
    if (!connection_.InTransaction() || connection_.TransactionFailed())
    {
        throw Error("Cannot commit an inactive or failed transaction");
    }
    connection_.Execute("COMMIT");
    committed_ = true;
}
}
