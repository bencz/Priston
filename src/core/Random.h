#pragma once

namespace Priston::Random
{
// A uniform integer in [0, count), 0 when count is not positive. Each thread draws from its own generator, seeded once.
// The game's rand() is 15 bits on Windows and favoured the low values of every % roll, and a shifted rand() overflowed
// on Linux; rolls that decide drops and gold use this instead.
int Below(int count);
} // namespace Priston::Random
