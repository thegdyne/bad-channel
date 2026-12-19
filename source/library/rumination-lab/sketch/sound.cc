// The library's sound blocks for a browser: plain functions over them, compiled to WebAssembly by
// build.sh and called by lab-sketch.js. Not part of any plugin (the plugin build takes .cpp files).
#include <mutex>

// WebAssembly has one thread here, and its C++ library leaves locks out. These do nothing.
namespace std
{
struct mutex
{
};
template <typename>
struct scoped_lock
{
    explicit scoped_lock (mutex&) {}
};
scoped_lock (mutex&) -> scoped_lock<mutex>;
}

#include "../sound/Capacitors.h"
#include "../sound/Echo.h"
#include "../sound/Looper.h"
#include "../sound/Lorenz.h"
#include "../sound/Reverb.h"
#include "../sound/Slip.h"

#define EXPORT(name) __attribute__ ((export_name (name)))

namespace
{
using namespace rumination;
constexpr std::size_t most = 128;
float inL[most], inR[most], outL[most], outR[most], extra[most];   // a block in and out
float values[320];                                                // settings in, readings out

float value (int i) { return values[i]; }
bool isOn (int i) { return values[i] >= 0.5f; }
int whole (int i) { return static_cast<int> (std::lround (values[i])); }

template <typename Block>
void run (Block& block, int n)
{
    for (int i = 0; i < n; ++i)
    {
        const auto out = block.tick (Frame { inL[i], inR[i] });
        outL[i] = out.left;
        outR[i] = out.right;
    }
}
}

extern "C"
{
EXPORT ("buffers") float* buffers (int which)
{
    float* all[] { inL, inR, outL, outR, extra, values };
    return all[which];
}

EXPORT ("reverb_new") Reverb* reverbNew (double rate) { auto* b = new Reverb; b->prepare (rate); return b; }
EXPORT ("reverb_set") void reverbSet (Reverb* b) { b->set ({ value (0), value (1), value (2), value (3), value (4), whole (5), isOn (6) }); }
EXPORT ("reverb_run") void reverbRun (Reverb* b, int n) { run (*b, n); }

EXPORT ("echo_new") Echo* echoNew (double rate) { auto* b = new Echo; b->prepare (rate); return b; }
EXPORT ("echo_set") void echoSet (Echo* b) { b->set ({ value (0), value (1), value (2), value (3), value (4), isOn (5) }); }
EXPORT ("echo_run") void echoRun (Echo* b, int n) { run (*b, n); }

EXPORT ("slip_new") Slip* slipNew (double rate) { auto* b = new Slip; b->prepare (rate); return b; }
EXPORT ("slip_set") void slipSet (Slip* b) { b->set ({ value (0), value (1), value (2), value (3), value (4), whole (5), whole (6), isOn (7) }); }
EXPORT ("slip_run") void slipRun (Slip* b, int n)
{
    for (int i = 0; i < n; ++i)
    {
        const auto out = b->tick (0.5f * (inL[i] + inR[i]));
        outL[i] = out.left;
        outR[i] = out.right;
    }
}

EXPORT ("lorenz_new") Lorenz* lorenzNew() { return new Lorenz; }
EXPORT ("lorenz_run") void lorenzRun (Lorenz* b, int n, double rate, double speed, double rho)
{
    for (int done = 0; done < n; done += 32)
        b->advance (std::min (32, n - done) / rate, speed, rho);
    const auto sources = b->sources();
    const auto position = b->position();
    std::copy (sources.begin(), sources.end(), values);
    std::copy (position.begin(), position.end(), values + 4);
}

EXPORT ("capacitors_new") Capacitors* capacitorsNew (double rate) { auto* b = new Capacitors; b->prepare (rate); return b; }
EXPORT ("capacitors_run") void capacitorsRun (Capacitors* b, Lorenz* lorenz, int n, double rate)
{
    b->advance (n / rate, { { isOn (0), isOn (1), isOn (2), isOn (3) }, isOn (4), value (5) }, *lorenz);
    for (std::size_t h = 0; h < Capacitors::count; ++h)
    {
        const auto thrown = b->thrown (h);
        const float readings[] { b->charge (h), b->burst (h), thrown.position, thrown.size, thrown.semitones, thrown.pan };
        std::copy (std::begin (readings), std::end (readings), values + 6 * h);
    }
    values[24] = b->bursts();
}

EXPORT ("looper_new") Looper* looperNew (double rate) { auto* b = new Looper; b->prepare (rate); return b; }
// Plays the heads, through the capacitors if there are any, and records inL.
EXPORT ("looper_run") void looperRun (Looper* b, Capacitors* capacitors, int n)
{
    Looper::Settings now { isOn (0), isOn (1) };
    for (int h = 0; h < Looper::headCount; ++h)
    {
        const auto at = 2 + 7 * h;
        now.heads[static_cast<std::size_t> (h)] = { value (at), value (at + 1), value (at + 2), value (at + 3), isOn (at + 4), isOn (at + 5), value (at + 6) };
    }
    b->update (now);
    for (int i = 0; i < n; ++i)
    {
        if (capacitors != nullptr)
            capacitors->listen (inL[i]);
        const auto out = b->play ([&] (std::size_t h, float sample, bool round) { return capacitors != nullptr ? capacitors->process (h, sample, round) : sample; });
        b->record (inL[i], std::abs (inL[i]));
        outL[i] = out.left;
        outR[i] = out.right;
        extra[i] = capacitors != nullptr ? capacitors->takeSend() : 0.0f;
    }
    b->publish();
}
EXPORT ("looper_read") int looperRead (Looper* b)
{
    values[0] = static_cast<float> (b->state());
    values[1] = static_cast<float> (b->seconds());
    for (std::size_t h = 0; h < Looper::headCount; ++h)
    {
        values[2 + h] = b->headAt (h);
        values[6 + h] = b->headOn (h) ? 1.0f : 0.0f;
    }
    return b->takeWave (std::span<float, Looper::waveBins> { values + 16, Looper::waveBins }) ? 1 : 0;
}
}
