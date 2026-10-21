#pragma once

#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <vector>

// Percentage-closer soft shadows on both renderers: a caster far above its
// receiver casts a wider penumbra than one touching it, deep shadow and open
// light keep their values, and a zero light tangent keeps the fixed filter.
template<class Fixture>
void CheckSoftShadows(Fixture& fixture)
{
    const auto saved = fixture.constants;
    const auto check = [](bool value, const char* message) { if(!value) throw std::runtime_error(message); };
    // The fixture's light maps 0.8 world units across its 256-texel cascade: a
    // tangent of 1.3 gives a caster 0.15 above the receiver a penumbra of about
    // twenty texels, and one 0.002 above it a fraction of a texel.
    const auto draw = [&](float separation, float tangent) {
        fixture.constants.shadowParameters[2] = tangent;
        fixture.Plane(0.0f, 0.0f, 0.8f, 0.0f, true, separation);
        fixture.Alpha(0);
        fixture.Draw();
        return fixture.Pixels();
    };
    // Mean red of the middle rows per column, and the number of columns
    // between 10% and 90% of the way from shadow to light.
    const auto penumbra = [&](const std::vector<unsigned char>& pixels, double* dark, double* lit) {
        std::vector<double> row(fixture.width, 0.0);
        const int first = fixture.height * 3 / 8, last = fixture.height * 5 / 8;
        for(int y = first; y < last; ++y)
            for(int x = 0; x < fixture.width; ++x)
                row[x] += pixels[(static_cast<std::size_t>(y) * fixture.width + x) * 4] / double(last - first);
        *dark = std::min(row[fixture.width / 8], row[fixture.width * 7 / 8]);
        *lit = std::max(row[fixture.width / 8], row[fixture.width * 7 / 8]);
        int columns = 0;
        for(const double value : row)
        {
            const double t = (value - *dark) / std::max(*lit - *dark, 1.0);
            columns += t > 0.1 && t < 0.9 ? 1 : 0;
        }
        return columns;
    };
    double hardDark = 0, hardLit = 0, softDark = 0, softLit = 0, contactDark = 0, contactLit = 0;
    const auto fixed = draw(0.15f, 0.0f);
    const int hard = penumbra(fixed, &hardDark, &hardLit);
    const auto soft = draw(0.15f, 1.3f);
    const int wide = penumbra(soft, &softDark, &softLit);
    const auto contactFixed = draw(0.002f, 0.0f);
    const auto contact = draw(0.002f, 1.3f);
    penumbra(contact, &contactDark, &contactLit);
    check(hardLit - hardDark > 60.0, "the soft-shadow fixture casts no shadow");
    check(wide >= 2 * hard && wide >= 6, "a high caster's penumbra did not widen");
    check(std::abs(softDark - hardDark) <= 2.0 && std::abs(softLit - hardLit) <= 2.0,
        "soft shadows changed deep shadow or open light");
    check(contact == contactFixed, "a contact shadow left the fixed filter");
    fixture.constants = saved;
}

// A concave crease: the shadow map's right half rises above the extension of
// the receiver's plane, as the neighbouring facet of faceted terrain does. Left
// of the crease the receiver-plane filter darkens a thin line unless the
// receiver's shading normal leans toward that facet (smoothed terrain), which
// lets the filter accept the crease.
template<class Fixture>
void CheckShadowCrease(Fixture& fixture)
{
    const auto saved = fixture.constants;
    const auto check = [](bool value, const char* message) { if(!value) throw std::runtime_error(message); };
    const auto line = [&](float leanX, float leanZ, double* lit) {
        fixture.ShadingNormal(leanX, 0.0f, leanZ);
        fixture.Plane(0.5f, 0.0f, 0.8f, 0.0f, false, 0.15f, 0.4f);
        fixture.Alpha(0);
        fixture.Draw();
        const auto pixels = fixture.Pixels();
        const auto column = [&](int x) {
            double sum = 0;
            for(int y = fixture.height * 3 / 8; y < fixture.height * 5 / 8; ++y)
                sum += pixels[(static_cast<std::size_t>(y) * fixture.width + x) * 4];
            return sum / (fixture.height / 4);
        };
        *lit = column(fixture.width / 4);
        double darkest = *lit;
        for(int x = fixture.width / 2 - 8; x < fixture.width / 2; ++x)
            darkest = std::min(darkest, column(x));
        return darkest;
    };
    double flatLit = 0, leanLit = 0;
    const double flat = line(0.0f, 0.0f, &flatLit);
    const double lean = line(0.17f, 0.98f, &leanLit);
    fixture.ShadingNormal(0.0f, 0.0f, 0.0f);
    check(flatLit - flat > 30.0, "the crease fixture draws no line on a plane-shaded receiver");
    check(std::abs(lean - leanLit) <= 2.0, "a smoothed receiver kept the crease line");
    fixture.constants = saved;
}
