#pragma once

#include "OutputGain.h"
#include "Parameters.h"

// A capsule's DSP (source/capsules/<name>/Capsule.h). Every capsule uses the same file names and
// the namespace `capsule`; CMakeLists.txt puts CAPSULE_DIR on the include path, so the framework
// includes them by name. A capsule provides:
//   Parameters.h    capsule::param::floats, stepped, bools: its parameters, in host order
//   Capsule.h       capsule::Settings and capsule::Capsule (below)
//   midi-map.json   the default MIDI CC map, one entry per parameter
//   ui/             its page. Either capsule.js alone, export function build (panel, data): its
//                   controls on the framework's page; or index.html: a page all its own. Images
//                   and fonts go beside it, in any folders (docs/ARCHITECTURE.md, UI)
//   tests/*.cpp     its own tests (optional), built into Tests
// A Capsule may also have the extras listed in source/PluginProcessor.cpp ("What a capsule may have").
//
// The example capsule: Output Gain, ramped, nothing else. At 0 dB it passes audio through.
namespace capsule
{
// The editor's size: the page (style.css) is drawn at this size.
inline constexpr int editorWidth = 360;
inline constexpr int editorHeight = 280;

struct Settings
{
    float gainDb = param::outputGain.defaultValue;
};

class Capsule
{
public:
    // get (parameter table entry) returns that parameter's current value, lock-free.
    template <typename Get>
    static Settings read (Get&& get) noexcept
    {
        return { get (param::outputGain) };
    }

    void prepare (double sampleRate, const Settings& settings) noexcept
    {
        gain.prepare (sampleRate, settings.gainDb);
    }

    // In place, stereo.
    void process (float* left, float* right, int samples, const Settings& settings) noexcept
    {
        gain.process (left, right, left, right, samples, settings.gainDb);
    }

private:
    OutputGain gain;
};
}
