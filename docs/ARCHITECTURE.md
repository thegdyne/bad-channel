# How it works

What the code does today, briefly. Agent-maintained: update it on the same branch when the
code it describes changes. Behaviour the plugin must have is in [SPEC.md](SPEC.md); each
parameter's range and default is in [CONTROLS.md](CONTROLS.md) (generated).

## Framework and capsule

`source/capsules/<name>/` holds everything specific to one plugin, in files with the same names
in every capsule, all in namespace `capsule`: its parameter lists (`Parameters.h`), its DSP
(`Capsule.h`: a `Capsule` class with `read`, `prepare` and `process`), its default MIDI map
(`midi-map.json`), its controls (`ui/capsule.js`) and its own tests (`tests/`). Everything else
in `source/` is the framework. `CAPSULE_DIR` in CMakeLists.txt picks the capsule: it is on the
include path, so the framework includes `<Capsule.h>` and `<Parameters.h>` by name, and CMake
builds only that capsule's sources, UI file, map and tests. There is one capsule, `example`.

## Signal path

Stereo out; the input is mono or stereo. In `PluginProcessor::processBlock`:

1. MIDI CCs are applied to parameters (`receiveMidi`, see SPEC.md "MIDI control").
2. A mono input is copied to the right channel.
3. The capsule's `process`, in place. The example capsule applies Output Gain
   (`OutputGain.h` in the capsule): -60 to 0 dB, ramped over 20 ms to each new value, linear in
   amplitude. At its default (0 dB) the plugin passes audio through unchanged.

No latency, no tail. Bypassed (`processBlockBypassed`), MIDI is still applied and a mono input
is still copied to both sides; the capsule's `process` is not called. (The example's gain, on
re-enable, ramps from the last gain it rendered.)

## Parameters

`params/Params.h` has the parameter types; the capsule declares every host parameter in three
lists (floats, stepped, bools), in host order. The processor builds its parameter layout, its
state validation and the values it hands the capsule's `read` from those lists, and
`params/MidiMap.h` checks them against the capsule's `midi-map.json` at compile time. A capsule can have up to
512 parameters (`MidiLearn::maxControls`); `"cc": null` in the map means no default CC.

## State

`getStateInformation` saves the parameter tree (root tag `PluginState`, `schemaVersion` 1)
plus the learned MIDI mappings. `setStateInformation` rejects the whole state, keeping the
current values, if the tag or schema version differs, a parameter appears twice, or a value
is not a finite number in range. Unknown parameter ids are dropped.

## MIDI

`engine/MidiLearn.h` holds the default map (from the JSON, via the generated
`MidiMapData.inc`) and the learned mappings, published to the audio thread as one bit mask of
controls per channel and CC. `PluginProcessor` owns it, calls `handle` for each CC on the
audio thread, and `takeLearned` on a 10 ms message-thread timer.

## UI

`PluginEditor` is a `WebBrowserComponent` serving the files in `source/ui/` from binary data
(`PluginUI`), plus the capsule's `ui/capsule.js`, which `app.js` calls to build the controls.
Each float parameter gets a `WebSliderRelay` and a rotary knob (`rotary.js`);
each bool parameter gets a `WebToggleButtonRelay` (the page draws none yet). Parameter values
reach the page through `WebParameterSync`, at most once a frame per control, and the next
frame waits for the page's `pluginFrameHandled`. MIDI learn is native functions (`midiLearn`,
`midiCancelLearn`, `midiForget`, `midiForgetAll`, `midiState`) called from `midi.js`. The page
is drawn at the capsule's size (`capsule::editorWidth` and `editorHeight` in `Capsule.h`; 360 x 280
for the example), the window opens at that size, and it scales and resizes at that aspect ratio.

## Typed values

Every knob (float or stepped parameter) has a readout, and a value can be typed into it in
the readout's own terms. `params/TypedValue.h` gives each parameter a default readout from
its table entry (`readout`: "340 ms", "1.20 s", "12.0 kHz", "+6.0 dB", a step's name;
decimal places follow the range), and reads typed text back (`typed::positionFor`: sweeps
the control end to end, describes each position, narrows in round the nearest match and
puts the control in the middle of that readout's span, so units convert, a step's name
selects it, and every readout types back to itself). A capsule may describe controls itself with
`static std::string describe (std::string_view id, const Settings&)` in its `Capsule`,
returning "" for the default; the example doesn't. `PluginProcessor::describeParameter`
and `positionForText` do this on the message thread, and the editor exposes them to the page
as native functions `describeParameters` and `positionForText`. On the page,
`plugin-text.js` (`pluginText(id)`) wraps the two calls, and `value-entry.js`
(`createValueEntry`) is the typing box for any readout: double-click, Enter, Escape, invalid
text marked. `rotary.js` uses it, and the example capsule hands its knobs `pluginText`.

JUCE's slider and toggle states call their listeners only for values the plugin sends, and
`WebParameterSync` doesn't send back a change the page made. `rotary.js` redraws itself
after its own changes; a capsule's own controls wrap their states with `announceLocal`
(`local-state.js`) so they can redraw from listeners alone. `value-entry.js`'s default setter
calls the listeners itself.
