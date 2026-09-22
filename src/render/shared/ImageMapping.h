#pragma once

#include <algorithm>
#include <cmath>

namespace Priston::Render
{
// Clip the common parameter interval, preserving the image-to-screen affine
// mapping. Double endpoints avoid signed rectangle-subtraction overflow.
struct UiImageAxis
{
    double destinationBegin = 0, destinationEnd = 0;
    double sourceBegin = 0, sourceEnd = 0;
};

inline bool ClipUiImageAxis(double destinationBegin, double destinationEnd,
    double sourceBegin, double sourceEnd, int destinationLimit, int sourceLimit,
    UiImageAxis* output)
{
    if(!output || !std::isfinite(destinationBegin) || !std::isfinite(destinationEnd) ||
        !std::isfinite(sourceBegin) || !std::isfinite(sourceEnd) ||
        destinationEnd <= destinationBegin || sourceEnd <= sourceBegin ||
        destinationLimit <= 0 || sourceLimit <= 0) return false;
    const double destinationSize = destinationEnd - destinationBegin;
    const double sourceSize = sourceEnd - sourceBegin;
    if(!std::isfinite(destinationSize) || !std::isfinite(sourceSize)) return false;
    const double begin = std::max({0.0, -destinationBegin / destinationSize, -sourceBegin / sourceSize});
    const double end = std::min({1.0, (destinationLimit - destinationBegin) / destinationSize,
        (sourceLimit - sourceBegin) / sourceSize});
    if(begin >= end) return false;
    *output = {
        std::clamp(destinationBegin + begin * destinationSize, 0.0, double(destinationLimit)),
        std::clamp(destinationBegin + end * destinationSize, 0.0, double(destinationLimit)),
        std::clamp(sourceBegin + begin * sourceSize, 0.0, double(sourceLimit)),
        std::clamp(sourceBegin + end * sourceSize, 0.0, double(sourceLimit))};
    return output->destinationEnd > output->destinationBegin && output->sourceEnd > output->sourceBegin;
}
}
