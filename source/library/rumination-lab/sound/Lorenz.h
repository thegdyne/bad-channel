#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace rumination
{
// The Lorenz attractor behind the four modulation sources, Q1 to Q4. Runs in audio time, so its
// speed doesn't depend on the window, the screen or the block size.
class Lorenz
{
public:
    // Speed 1 is the v25 mock-up's: 0.72 of the attractor's own time units a second.
    // rho is 28 at rest; more makes it wilder.
    void advance (double seconds, double speed, double rho = 28.0) noexcept
    {
        const auto step = seconds * speed * 0.72;
        const auto dx = 10.0 * (y - x);
        const auto dy = x * (rho - z) - y;
        const auto dz = x * y - (8.0 / 3.0) * z;
        // The attractor stays well inside these. They keep a bad step from running away.
        x = std::clamp (x + dx * step, -60.0, 60.0);
        y = std::clamp (y + dy * step, -60.0, 60.0);
        z = std::clamp (z + dz * step, 0.0, 100.0);
    }

    void kick (double alongX, double alongY) noexcept
    {
        x += alongX;
        y += alongY;
    }

    // Q1 to Q4, each -1 to 1. The page works them out the same way from position().
    std::array<float, 4> sources() const noexcept
    {
        const auto unit = [] (double value) { return static_cast<float> (std::clamp (value, -1.0, 1.0)); };
        return { unit (x / 20.0), unit (y / 26.0), unit ((z - 25.0) / 20.0), unit (sway (x * y)) };
    }

    // Q4. x times y leans one way, with tall peaks: this evens it out round 0 and brings them in.
    static double sway (double xy) noexcept { return (xy / std::sqrt (std::abs (xy) + 9.0) - 5.4) / 12.0; }

    std::array<float, 3> position() const noexcept
    {
        return { static_cast<float> (x), static_cast<float> (y), static_cast<float> (z) };
    }

private:
    // On the attractor already, so the sources move from the start.
    double x = -8.0, y = -8.0, z = 27.0;
};
}
