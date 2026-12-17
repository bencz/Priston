#pragma once

#include <chrono>

namespace Priston::App
{
    // How long before a frame's deadline the pacer stops sleeping and spins.
    inline constexpr std::chrono::milliseconds kSpinMargin{1};

    // Called once by the application loop. Does not advance simulation time.
    void PacePresentation();
}
