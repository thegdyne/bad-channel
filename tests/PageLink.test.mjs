import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { test } from "node:test";
import { createGestures, hostParameter, link } from "../source/ui/page-link.js";

// A page's control linked to JUCE's real slider and toggle states, with the plugin's side
// played by the test: `sent` is what reaches the plugin, plugin(id, value) is what it sends.
const sent = [];
const incoming = new Map();
const ids = { sliders: ["size", "time", "mode", "att"], toggles: ["hold"] };
globalThis.window = {
  __JUCE__: {
    initialisationData: { __juce__sliders: ids.sliders, __juce__toggles: ids.toggles, __juce__functions: [], __juce__comboBoxes: [] },
    backend: {
      addEventListener(name, callback) { incoming.set(name, callback); },
      emitEvent(name, event) { sent.push([name.replace(/^__juce__(slider|toggle)/, ""), event.eventType, event.value]); },
    },
  },
};
const source = await readFile(new URL("../JUCE/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js", import.meta.url));
const { getSliderState, getToggleState } = await import(`data:text/javascript;base64,${source.toString("base64")}`);

const plugin = (id, value) => incoming.get(`__juce__${ids.toggles.includes(id) ? "toggle" : "slider"}${id}`)({ eventType: "valueChanged", value });
const taken = () => sent.splice(0);
// The same state object serves every test, so each test uses its own parameter.
const host = id => (ids.toggles.includes(id) ? hostParameter(id, getToggleState(id), true) : hostParameter(id, getSliderState(id), false));

// A control as the mock-ups make them (four_head_looper v25).
function control(start, adjust = value => value) {
  const listeners = new Set();
  let norm = start;
  return {
    valueChangedEvent: { addListener: fn => listeners.add(fn) },
    getNormalisedValue: () => norm,
    setNormalisedValue(value) {
      const next = adjust(Math.max(0, Math.min(1, value)));
      if (next === norm) return;
      norm = next;
      listeners.forEach(fn => fn(norm));
    },
  };
}

test("the plugin's value wins at the start, and the page's default is never sent", () => {
  const size = host("size"), knob = control(0.5);
  link(size, knob, createGestures());
  taken();
  knob.setNormalisedValue(0.6);   // before the plugin has answered
  assert.deepEqual(taken(), []);
  plugin("size", 0.2);
  assert.equal(knob.getNormalisedValue(), 0.2);
  assert.deepEqual(taken(), []);

  // A value that arrived before the page linked its control counts too.
  const late = control(0.5);
  link(size, late, createGestures());
  assert.equal(late.getNormalisedValue(), 0.2);
  assert.deepEqual(taken(), []);
});

test("a drag is one gesture; a change with no button down is a gesture of its own", () => {
  const gestures = createGestures(), knob = control(0);
  link(host("time"), knob, gestures);
  plugin("time", 0.1);
  taken();

  gestures.press();
  knob.setNormalisedValue(0.3);
  knob.setNormalisedValue(0.4);
  assert.deepEqual(taken(), [["time", "sliderDragStarted", undefined], ["time", "valueChanged", 0.3], ["time", "valueChanged", 0.4]]);
  gestures.release();
  assert.deepEqual(taken(), [["time", "sliderDragEnded", undefined]]);

  knob.setNormalisedValue(0.9);
  assert.deepEqual(taken(), [["time", "sliderDragStarted", undefined], ["time", "valueChanged", 0.9], ["time", "sliderDragEnded", undefined]]);
  gestures.release();
  assert.deepEqual(taken(), []);

  plugin("time", 0.25);   // MIDI or automation
  assert.equal(knob.getNormalisedValue(), 0.25);
  assert.deepEqual(taken(), []);
});

test("a control that rounds what it is given doesn't move the parameter by itself", () => {
  const dial = control(0.5, value => (Math.abs(value - 0.5) < 0.02 ? 0.5 : value));
  link(host("att"), dial, createGestures());
  plugin("att", 0.8);
  taken();
  plugin("att", 0.51);
  assert.equal(dial.getNormalisedValue(), 0.5);
  assert.deepEqual(taken(), []);
});

test("a toggle goes both ways, with no drag messages", () => {
  const button = control(0);
  link(host("hold"), button, createGestures());
  plugin("hold", true);
  assert.equal(button.getNormalisedValue(), 1);
  taken();
  button.setNormalisedValue(0);
  assert.deepEqual(taken(), [["hold", "valueChanged", false]]);
});

test("a control that moves another one passes that on, even when the plugin moved it", () => {
  const gestures = createGestures(), mode = control(0), size = control(0);
  link(host("mode"), mode, gestures);
  link(host("size"), size, gestures);
  mode.valueChangedEvent.addListener(value => size.setNormalisedValue(value > 0.5 ? 0.75 : 0));
  plugin("mode", 0);
  plugin("size", 0);
  taken();
  plugin("mode", 1);
  assert.equal(size.getNormalisedValue(), 0.75);
  assert.deepEqual(taken(), [["size", "sliderDragStarted", undefined], ["size", "valueChanged", 0.75], ["size", "sliderDragEnded", undefined]]);
});
