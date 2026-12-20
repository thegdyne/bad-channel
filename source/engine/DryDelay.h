#pragma once

#include <cstddef>
#include <utility>
#include <vector>

namespace engine
{
// Holds a stereo signal back by a whole number of samples, so the dry sound lines up with a capsule
// that has latency. With none it passes straight through.
class DryDelay
{
public:
    void prepare (int samples)
    {
        line.assign (static_cast<std::size_t> (samples > 0 ? samples : 0), {});
        at = 0;
    }

    std::pair<float, float> tick (float left, float right) noexcept
    {
        std::pair<float, float> sample { left, right };
        if (! line.empty())
        {
            std::swap (sample, line[at]);
            at = at + 1 == line.size() ? 0 : at + 1;
        }
        return sample;
    }

private:
    std::vector<std::pair<float, float>> line;
    std::size_t at = 0;
};
}
