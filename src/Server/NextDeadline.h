#pragma once

#include "platform/Types.h"

#include <cstdint>

namespace Priston
{
// The earliest of a set of dwPlayServTime deadlines (0 is none), so a per-tick scan runs only once one is due. A
// deadline that is cleared or moved later stays here until the scan that finds it recomputes the earliest.
class NextDeadline
{
public:
    void Add(DWORD deadline)
    {
        if (deadline && (!next || static_cast<std::int32_t>(deadline - next) < 0))
            next = deadline;
    }

    bool Due(DWORD now) const
    {
        return next && static_cast<std::int32_t>(next - now) <= 0;
    }

    void Reset()
    {
        next = 0;
    }

private:
    DWORD next = 0;
};
} // namespace Priston
