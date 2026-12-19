// Keeps a control on the page and a parameter in the plugin at the same value (plugin.js
// gives this to pages as plugin.link).
//
// `control` is the page's own object for the control:
//   getNormalisedValue()          its position, 0 to 1
//   setNormalisedValue(0..1)      moves it and redraws it
//   valueChangedEvent.addListener(fn)   calls fn after every change, whoever made it
//
// - The plugin's value wins at the start: until it has arrived, nothing the page does is sent.
//   So opening the window never overwrites a saved project with the page's defaults.
// - After that a change on either side goes to the other. A value the plugin already has is
//   not sent back, so a move from MIDI or automation doesn't echo.
// - Changes made while the mouse button is down are one gesture, from the first change to the
//   release, so the host records one undo step and one automation pass. A change made at any
//   other time is a gesture of its own.
const clampUnit = value => Math.max(0, Math.min(1, value));
const same = (a, b) => Math.abs(a - b) < 1e-6;

// JUCE's slider and toggle states behind one face. Make these as soon as the page loads: a
// state's first value can arrive before the page gets round to linking it.
export function hostParameter(id, state, isToggle) {
  const host = {
    id,
    isToggle,
    received: false,
    name: () => state.properties.name,
    get: () => (isToggle ? (state.getValue() ? 1 : 0) : state.getNormalisedValue()),
    set: value => (isToggle ? state.setValue(value >= 0.5) : state.setNormalisedValue(clampUnit(value))),
    // A toggle's change is a whole gesture already (WebParameterSync).
    begin: () => { if (!isToggle) state.sliderDragStarted(); },
    end: () => { if (!isToggle) state.sliderDragEnded(); },
    listeners: new Set(),
  };
  state.valueChangedEvent.addListener(() => {
    host.received = true;
    for (const listener of host.listeners) listener();
  });
  return host;
}

// Which parameters are being moved by the mouse now.
export function createGestures() {
  let held = false;
  const moving = new Set();
  return {
    press: () => { held = true; },
    release: () => {
      held = false;
      for (const host of moving) host.end();
      moving.clear();
    },
    change(host, value) {
      if (moving.has(host)) {
        host.set(value);
        return;
      }
      host.begin();
      host.set(value);
      if (held) moving.add(host);
      else host.end();
    },
  };
}

export function link(host, control, gestures) {
  let fromPlugin = false;   // the plugin is moving this control now: what it does isn't news
  const toPage = () => {
    fromPlugin = true;
    try {
      control.setNormalisedValue(host.get());
    } finally {
      fromPlugin = false;
    }
  };
  control.valueChangedEvent.addListener(() => {
    if (fromPlugin || !host.received) return;
    const value = clampUnit(control.getNormalisedValue());
    if (Number.isFinite(value) && !same(value, host.get())) gestures.change(host, value);
  });
  host.listeners.add(toPage);
  if (host.received) toPage();
}
