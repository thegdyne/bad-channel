import { createValueEntry } from "./value-entry.js";

const clampUnit = value => Math.max(0, Math.min(1, value));

// Pixels of vertical travel for the full range. Shift divides the speed by fineFactor.
export const dragPixels = 200;
export const fineFactor = 10;
// How long a knob moved from outside (MIDI, automation) shows its value.
export const valueHoldMs = 1500;
// How long a readout request may go unanswered before the knob asks again (a reply that
// never came would otherwise stop its readout; WebParameterSync resends after a second).
export const readoutTimeoutMs = 1000;

// Standard plugin knob:
// - drag up = more, down = less (vertical only), and the drag keeps going when the
//   pointer leaves the knob (the window follows it, not the knob)
// - Shift while dragging = fine adjustment, can be pressed or released mid-drag
// - double-click (or Option/Alt-click) resets to the default
// - arrow keys, Page Up/Down, Home/End when focused; Shift + arrows = fine
// - double-click the value text to type a value (value-entry.js): in the readout's own
//   units ("2.5 s", "40 ms", "800 Hz") where the plugin describes the knob
//   (plugin-text.js), else as a plain number
//
// `format`, if given, turns the knob position (0..1) into its readout, or a promise of it
// (the plugin describes the knob in real units). An empty result falls back to the
// plain readout. Call control.refresh() when a control it depends on moves.
//
// `parse`, if given, turns typed text into a knob position (0..1), or a promise of it: -1
// for text that matches nothing, nothing at all for "not mine, read it as a plain number".
//
// `snaps`, if given, says whether a stepped knob is stepping right now (a knob can have a
// mode that lets it move between its steps). It defaults to always.
//
// The knob is a plain element with role="slider". There is no native <input type="range">
// underneath, so the browser's own slider handling can't fight the drag.
export function createRotaryControl(id, state, defaultNormalised, valueLabels = [], format = undefined, snaps = () => true, parse = undefined) {
  const control = document.createElement("div");
  const name = document.createElement("label");
  const dial = document.createElement("div");
  const value = document.createElement("button");
  control.className = "control";
  name.htmlFor = id;
  dial.className = "dial";
  dial.id = id;
  dial.tabIndex = 0;
  dial.setAttribute("role", "slider");
  dial.setAttribute("aria-valuemin", "0");
  dial.setAttribute("aria-valuemax", "1");
  dial.setAttribute("aria-disabled", "true");
  dial.title = "Drag up or down. Shift-drag for fine adjustment. Double-click to reset.";
  value.className = "rotary-value";
  value.type = "button";
  value.disabled = true;

  // Stepped knobs take typing only where the plugin reads the text (a rate, say, landing on
  // the nearest step).
  const typing = createValueEntry(state, {
    readout: value,
    parse,
    accepts: () => !(stepCount && !parse),
    commit: position => setWithGesture(snap(position)),
    className: "rotary-entry",
  });
  const { entry } = typing;
  control.append(dial, name, value, entry);

  let ready = false;
  const stepCount = valueLabels.length > 1 ? valueLabels.length - 1 : 0;
  if (!stepCount || parse) value.title = parse ? "Double-click to type a value, in these units or others (2.5 s, 40 ms, 800 Hz)" : "Double-click to enter a value";
  // Scale ticks round the knob: one per step for a short stepped list, else ten
  // divisions. The stylesheet draws them from this angle.
  dial.style.setProperty("--tick", `${270 / (stepCount && stepCount <= 12 ? stepCount : 10)}deg`);

  // At most one readout request in flight (format asks the plugin, and each reply is a
  // message from the plugin to the page, as WebParameterSync limits): a render meanwhile
  // asks once more when the reply comes, for the knob as it is then.
  let asking = false;
  let askAgain = false;
  let request = 0;
  // Steps when the knob is stepped and stepping now; 0 = continuous.
  const steps = () => (stepCount && snaps() ? stepCount : 0);
  const snap = normalised => (steps() ? Math.round(normalised * stepCount) / stepCount : normalised);

  function displayText(normalised) {
    if (stepCount) return valueLabels[Math.round(normalised * stepCount)];
    const { label } = state.properties;
    return `${state.getScaledValue().toFixed(1)} ${label}`.trim();
  }

  function render() {
    const { name: parameterName, label, start, end } = state.properties;
    const raw = state.getNormalisedValue();
    if (!parameterName || !Number.isFinite(raw) || end <= start) return;
    // Stepped knobs point at the step their label names, never between steps.
    const normalised = snap(raw);

    ready = true;
    name.textContent = parameterName;
    entry.setAttribute("aria-label", `${parameterName} (${start} to ${end} ${label})`);
    dial.setAttribute("aria-label", parameterName);
    dial.removeAttribute("aria-disabled");
    dial.setAttribute("aria-valuenow", String(normalised));
    value.disabled = false;
    dial.style.setProperty("--angle", `${-135 + 270 * normalised}deg`);
    const plain = displayText(normalised);
    if (!format) {
      show(plain);
      return;
    }
    // Keep the last readout until the new one arrives.
    if (!value.textContent) show(plain);
    describe();
  }

  function describe() {
    if (asking) {
      askAgain = true;
      return;
    }
    asking = true;
    const mine = ++request;
    const normalised = snap(state.getNormalisedValue());
    const plain = displayText(normalised);
    // Done with this request: on its reply, or when it has taken too long. Only the latest
    // request's reply is shown.
    const done = () => {
      if (mine !== request || !asking) return;
      asking = false;
      if (askAgain) {
        askAgain = false;
        describe();
      }
    };
    const timer = setTimeout(done, readoutTimeoutMs);
    Promise.resolve()
      .then(() => format(normalised))
      .then(text => { if (mine === request) show(text || plain); }, () => { if (mine === request) show(plain); })
      .finally(() => {
        clearTimeout(timer);
        done();
      });
  }

  function show(text) {
    value.textContent = text;
    dial.setAttribute("aria-valuetext", text);
  }

  function setWithGesture(normalised) {
    state.sliderDragStarted();
    state.setNormalisedValue(clampUnit(normalised));
    state.sliderDragEnded();
    render();
  }

  function reset() {
    if (ready) setWithGesture(defaultNormalised);
  }

  let drag;
  function endDrag() {
    window.removeEventListener("mousemove", moveDrag);
    window.removeEventListener("mouseup", endDrag);
    window.removeEventListener("blur", endDrag);
    if (drag?.active) state.sliderDragEnded();
    drag = undefined;
  }

  function moveDrag(event) {
    // Released where the page couldn't see it.
    if (event.buttons === 0) {
      endDrag();
      return;
    }
    const delta = drag.y - event.clientY; // screen y grows downwards, so up = more
    if (delta === 0) return;
    drag.y = event.clientY;
    // Keep the unsnapped position so stepped knobs still move on slow drags.
    drag.normalised = clampUnit(drag.normalised + delta / (dragPixels * (event.shiftKey ? fineFactor : 1)));
    if (!drag.active) {
      state.sliderDragStarted();
      drag.active = true;
    }
    // A stepping knob only ever sends whole steps, so the host never holds an in-between
    // value that Smooth would later reveal.
    state.setNormalisedValue(snap(drag.normalised));
    render();
  }

  dial.addEventListener("mousedown", event => {
    if (event.button !== 0 || drag || !ready) return;
    event.preventDefault();
    dial.focus();
    if (event.altKey) {
      reset();
      return;
    }
    drag = { y: event.clientY, normalised: state.getNormalisedValue(), active: false };
    window.addEventListener("mousemove", moveDrag);
    window.addEventListener("mouseup", endDrag);
    window.addEventListener("blur", endDrag);
  });

  dial.addEventListener("dblclick", event => {
    event.preventDefault();
    reset();
  });

  dial.addEventListener("keydown", event => {
    if (!ready) return;
    const step = steps() ? 1 / stepCount : event.shiftKey ? 0.001 : 0.01;
    const current = state.getNormalisedValue();
    const keys = {
      ArrowUp: current + step,
      ArrowRight: current + step,
      ArrowDown: current - step,
      ArrowLeft: current - step,
      PageUp: current + (steps() ? step : 0.1),
      PageDown: current - (steps() ? step : 0.1),
      Home: 0,
      End: 1,
    };
    if (!(event.key in keys)) return;
    event.preventDefault();
    setWithGesture(keys[event.key]);
  });

  value.addEventListener("click", event => {
    if (event.altKey) reset();
    else if (event.detail === 0) typing.open();
  });

  // Moved from outside the window (MIDI, automation, the host): show the value in place of
  // the name for a moment, as a drag does, then go back to the name.
  let lastOutside = null;
  let showingUntil = 0;
  function flashValue() {
    const raw = state.getNormalisedValue();
    const moved = lastOutside !== null && Math.abs(raw - lastOutside) > 1e-6;
    lastOutside = raw;
    if (!ready || !moved) return;
    control.setAttribute("data-live-value", "true");
    showingUntil = performance.now() + valueHoldMs;
    setTimeout(() => {
      if (performance.now() >= showingUntil) control.setAttribute("data-live-value", "false");
    }, valueHoldMs + 20);
  }

  state.propertiesChangedEvent.addListener(render);
  state.valueChangedEvent.addListener(() => {
    render();
    flashValue();
  });
  render();
  control.refresh = render;
  return control;
}
