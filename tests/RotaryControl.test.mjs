import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { test } from "node:test";

// JUCE's interop library loads from its text as a data: URL. Node caches a module by its
// URL, so the same text loads once per run; a test that needs its own copy (one bound to its
// own window.__JUCE__) changes the text. The page's own modules import each other, so they
// load from their files; they keep no state between controls.
async function importSource(path) {
  if (path.startsWith("../source/ui/")) return import(new URL(path, import.meta.url).href);
  const source = await readFile(new URL(path, import.meta.url));
  return import(`data:text/javascript;base64,${source.toString("base64")}`);
}

function element(tagName) {
  return {
    tagName,
    children: [],
    events: new Map(),
    attributes: new Map(),
    style: { setProperty() {} },
    dataset: {},
    hidden: false,
    append(...children) { this.children.push(...children); },
    addEventListener(type, callback) { this.events.set(type, callback); },
    setAttribute(name, value) { this.attributes.set(name, value); },
    removeAttribute(name) { this.attributes.delete(name); },
    focus() {},
    select() {},
    trigger(type, properties = {}) {
      this.events.get(type)({ preventDefault() {}, ...properties });
    },
  };
}

// The window's own events, for a drag: it has to leave nothing listening.
function windowEvents() {
  const events = new Map();
  return {
    events,
    addEventListener(type, callback) { events.set(type, callback); },
    removeEventListener(type, callback) { if (events.get(type) === callback) events.delete(type); },
  };
}

test("rotary control sends balanced gestures and follows host automation", async () => {
  const sent = [];
  const incoming = new Map();
  globalThis.document = { createElement: element };
  globalThis.window = {
    ...windowEvents(),
    __JUCE__: {
      initialisationData: {
        __juce__sliders: ["runtime_gain"],
        __juce__functions: [],
        __juce__toggles: [],
        __juce__comboBoxes: [],
      },
      backend: {
        addEventListener(name, callback) { incoming.set(name, callback); },
        emitEvent(name, event) { sent.push({ name, ...event }); },
      },
    },
  };

  try {
    const { getSliderState } = await importSource("../JUCE/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js");
    const { createRotaryControl } = await importSource("../source/ui/rotary.js");
    const control = createRotaryControl("runtime_gain", getSliderState("runtime_gain"), 0.75);
    const [dial, label, value, entry] = control.children;
    assert.equal(dial.tagName, "div");
    assert.equal(dial.attributes.get("role"), "slider");
    assert.deepEqual(control.children.filter(child => child.tagName === "input"), [entry]);
    assert.equal(entry.type, "text");
    const receive = incoming.get("__juce__sliderruntime_gain");
    const updateFromHost = scaled => receive({ eventType: "valueChanged", value: scaled });
    assert.equal(sent.shift().eventType, "requestInitialUpdate");

    receive({ eventType: "propertiesChanged", name: "Runtime Gain", label: "dB",
      start: -80, end: 0, interval: 0, skew: 2 });
    updateFromHost(-20);
    assert.equal(label.textContent, "Runtime Gain");
    assert.equal(value.textContent, "-20.0 dB");
    assert.equal(dial.attributes.get("aria-valuenow"), "0.5625");
    assert.equal(sent.length, 0);

    function assertGesture(expectedValue) {
      assert.deepEqual(sent.map(event => event.eventType), ["sliderDragStarted", "valueChanged", "sliderDragEnded"]);
      assert.ok(Math.abs(sent[1].value - expectedValue) < 0.000001);
      sent.length = 0;
    }

    value.trigger("dblclick");
    assert.equal(entry.value, "-20");
    entry.value = "junk";
    entry.trigger("keydown", { key: "Enter" });
    assert.equal(entry.attributes.get("aria-invalid"), "true");
    assert.equal(entry.hidden, false);
    assert.equal(sent.length, 0);

    entry.value = "-23.04";
    entry.trigger("keydown", { key: "Enter" });
    assertGesture(-23.04);
    assert.equal(entry.hidden, true);

    value.trigger("dblclick");
    entry.value = "-120";
    entry.trigger("keydown", { key: "Enter" });
    assertGesture(-80);

    value.trigger("dblclick");
    entry.value = "-12";
    updateFromHost(-40);
    assert.equal(entry.value, "-12");
    entry.trigger("keydown", { key: "Escape" });
    assert.equal(value.textContent, "-40.0 dB");
    assert.equal(sent.length, 0);

    // Alt-click on the readout resets; a keyboard click (detail 0) opens the box.
    value.trigger("click", { altKey: true, detail: 1 });
    assertGesture(Math.sqrt(0.75) * 80 - 80);
    updateFromHost(-40);
    value.trigger("click", { altKey: false, detail: 1 });
    assert.equal(entry.hidden, true);
    value.trigger("click", { altKey: false, detail: 0 });
    assert.equal(entry.hidden, false);
    entry.trigger("keydown", { key: "Escape" });
    assert.equal(entry.hidden, true);
    assert.equal(sent.length, 0);

    // Option/Alt-click and double-click both reset to the default.
    const onWindow = (type, properties) => window.events.get(type)({ buttons: 1, ...properties });
    const released = () => assert.equal(window.events.size, 0);
    dial.trigger("mousedown", { button: 0, clientY: 50, altKey: true });
    assertGesture(Math.sqrt(0.75) * 80 - 80);
    released();
    updateFromHost(-40);
    dial.trigger("dblclick");
    assertGesture(Math.sqrt(0.75) * 80 - 80);

    // Vertical drag: up = more. Shift = 10x finer. 20 px up with Shift = +0.01.
    // A button let go where the page couldn't see it ends the drag.
    updateFromHost(-40);
    dial.trigger("mousedown", { button: 0, clientY: 50 });
    onWindow("mousemove", { clientY: 30, clientX: 400, shiftKey: true });
    onWindow("mousemove", { clientY: 0, buttons: 0 });
    released();
    assertGesture(Math.sqrt(0.26) * 80 - 80);

    // 20 px up without Shift = +0.1. Horizontal movement is ignored.
    updateFromHost(-40);
    dial.trigger("mousedown", { button: 0, clientY: 50, clientX: 0 });
    onWindow("mousemove", { clientY: 50, clientX: 300, shiftKey: false });
    assert.equal(sent.length, 0);
    onWindow("mousemove", { clientY: 30, clientX: 300, shiftKey: false });
    onWindow("mouseup", {});
    released();
    assertGesture(Math.sqrt(0.35) * 80 - 80);

    // Dragging down past the bottom clamps at the minimum, far outside the knob.
    updateFromHost(-40);
    dial.trigger("mousedown", { button: 0, clientY: 50 });
    onWindow("mousemove", { clientY: 5000 });
    onWindow("mouseup", {});
    released();
    assertGesture(-80);

    // Keyboard: arrow up = +0.01.
    updateFromHost(-40);
    dial.trigger("keydown", { key: "ArrowUp" });
    assertGesture(Math.sqrt(0.26) * 80 - 80);
  } finally {
    delete globalThis.document;
    delete globalThis.window;
  }
});

test("stepped knob points at the step its label names", async () => {
  const incoming = new Map();
  globalThis.document = { createElement: element };
  globalThis.window = {
    __JUCE__: {
      initialisationData: { __juce__sliders: ["mode"], __juce__functions: [], __juce__toggles: [], __juce__comboBoxes: [] },
      backend: { addEventListener(name, callback) { incoming.set(name, callback); }, emitEvent() {} },
    },
  };
  try {
    const { getSliderState } = await importSource("../JUCE/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js");
    const { createRotaryControl } = await importSource("../source/ui/rotary.js");
    const control = createRotaryControl("mode", getSliderState("mode"), 0, ["A", "B", "C"]);
    const [dial, , value] = control.children;
    const receive = incoming.get("__juce__slidermode");
    receive({ eventType: "propertiesChanged", name: "Mode", label: "", start: 0, end: 2, interval: 1, skew: 1 });
    receive({ eventType: "valueChanged", value: 0.8 }); // between A and B, nearer B
    assert.equal(value.textContent, "B");
    assert.equal(dial.attributes.get("aria-valuenow"), "0.5");
  } finally {
    delete globalThis.document;
    delete globalThis.window;
  }
});

test("rotary entry takes the readout's own units when the plugin can read them", async () => {
  const sent = [];
  const incoming = new Map();
  globalThis.document = { createElement: element };
  globalThis.window = {
    __JUCE__: {
      initialisationData: { __juce__sliders: ["time"], __juce__functions: [], __juce__toggles: [], __juce__comboBoxes: [] },
      backend: {
        addEventListener(name, callback) { incoming.set(name, callback); },
        emitEvent(name, event) { sent.push({ name, ...event }); },
      },
    },
  };
  try {
    const { getSliderState } = await importSource("../JUCE/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js");
    const { createRotaryControl } = await importSource("../source/ui/rotary.js");
    const typed = [];
    // Stands in for the plugin: "2.5 s" is a quarter of the way round, "banana" is nothing,
    // and "mine?" isn't for it (a plain number).
    const parse = text => {
      typed.push(text);
      return Promise.resolve(text === "2.5 s" ? 0.25 : text === "banana" ? -1 : undefined);
    };
    const control = createRotaryControl("time", getSliderState("time"), 0.5, [], () => Promise.resolve("~1.20 s"), undefined, parse);
    const [, , value, entry] = control.children;
    const receive = incoming.get("__juce__slidertime");
    receive({ eventType: "propertiesChanged", name: "Time", label: "%", start: 0, end: 100, interval: 0, skew: 1 });
    receive({ eventType: "valueChanged", value: 50 });
    await new Promise(resolve => setTimeout(resolve, 0));
    assert.equal(value.textContent, "~1.20 s");
    sent.length = 0;
    const enter = async () => {
      entry.events.get("keydown")({ key: "Enter", preventDefault() {} });
      await new Promise(resolve => setTimeout(resolve, 0));
    };

    value.trigger("dblclick");
    assert.equal(entry.value, "1.20 s");   // the readout, units and all, without the "~"

    entry.value = "banana";
    await enter();
    assert.equal(entry.attributes.get("aria-invalid"), "true");
    assert.equal(entry.hidden, false);
    assert.equal(sent.length, 0);

    entry.value = "2.5 s";
    await enter();
    assert.equal(entry.hidden, true);
    assert.deepEqual(sent.map(event => event.eventType), ["sliderDragStarted", "valueChanged", "sliderDragEnded"]);
    assert.ok(Math.abs(sent[1].value - 25) < 0.000001);
    sent.length = 0;

    // Not the plugin's: read as a plain number on the knob's scale, its unit allowed.
    value.trigger("dblclick");
    entry.value = "40 %";
    await enter();
    assert.equal(entry.hidden, true);
    assert.ok(Math.abs(sent[1].value - 40) < 0.000001);
    assert.deepEqual(typed, ["banana", "2.5 s", "40 %"]);
    sent.length = 0;

    // A slow reply for a box that was closed and opened again doesn't apply to the new box.
    let answer;
    const slow = createRotaryControl("time", getSliderState("time"), 0.5, [], () => Promise.resolve("~1.20 s"), undefined,
      () => new Promise(resolve => { answer = resolve; }));
    const [, , slowValue, slowEntry] = slow.children;
    receive({ eventType: "valueChanged", value: 50 });
    await new Promise(resolve => setTimeout(resolve, 0));
    sent.length = 0;
    slowValue.trigger("dblclick");
    slowEntry.value = "3 s";
    slowEntry.events.get("keydown")({ key: "Enter", preventDefault() {} });
    slowEntry.events.get("keydown")({ key: "Escape", preventDefault() {} });
    slowValue.trigger("dblclick");
    answer(0.75);
    await new Promise(resolve => setTimeout(resolve, 0));
    assert.equal(slowEntry.hidden, false);
    assert.equal(sent.length, 0);
  } finally {
    delete globalThis.document;
    delete globalThis.window;
  }
});

test("a stepped knob takes typing when the plugin reads the text, and lands on a step", async () => {
  const sent = [];
  const incoming = new Map();
  globalThis.document = { createElement: element };
  globalThis.window = {
    __JUCE__: {
      initialisationData: { __juce__sliders: ["clock"], __juce__functions: [], __juce__toggles: [], __juce__comboBoxes: [] },
      backend: {
        addEventListener(name, callback) { incoming.set(name, callback); },
        emitEvent(name, event) { sent.push({ name, ...event }); },
      },
    },
  };
  try {
    const { getSliderState } = await importSource("../JUCE/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js");
    const { createRotaryControl } = await importSource("../source/ui/rotary.js");
    const labels = ["2 kHz", "4 kHz", "8 kHz"];
    const plainStepped = createRotaryControl("clock", getSliderState("clock"), 1, labels);
    const typedStepped = createRotaryControl("clock", getSliderState("clock"), 1, labels, () => Promise.resolve(""), () => true,
      () => Promise.resolve(0.6));   // between steps 1 and 2, nearer 1
    const receive = incoming.get("__juce__sliderclock");
    receive({ eventType: "propertiesChanged", name: "Clock", label: "", start: 0, end: 2, interval: 1, skew: 1 });
    receive({ eventType: "valueChanged", value: 2 });
    await new Promise(resolve => setTimeout(resolve, 0));

    const [, , plainValue, plainEntry] = plainStepped.children;
    plainValue.trigger("dblclick");
    assert.equal(plainEntry.hidden, true);   // no typing without the plugin reading it

    const [, , value, entry] = typedStepped.children;
    value.trigger("dblclick");
    assert.equal(entry.hidden, false);
    assert.equal(entry.value, "8 kHz");
    sent.length = 0;
    entry.value = "5k";
    entry.events.get("keydown")({ key: "Enter", preventDefault() {} });
    await new Promise(resolve => setTimeout(resolve, 0));
    assert.equal(entry.hidden, true);
    assert.equal(sent[1].value, 1);   // snapped to the middle step
  } finally {
    delete globalThis.document;
    delete globalThis.window;
  }
});

test("value entry works on any readout: plain numbers, the plugin's units, invalid text, Escape", async () => {
  globalThis.document = { createElement: element };
  try {
    const { createValueEntry } = await importSource("../source/ui/value-entry.js");
    const sent = [];
    const state = {
      properties: { start: 0, end: 200, skew: 1, label: "%" },
      position: 0.25,
      getScaledValue() { return this.position * 200; },
      sliderDragStarted() { sent.push("start"); },
      setNormalisedValue(v) { this.position = v; sent.push(v); },
      sliderDragEnded() { sent.push("end"); },
    };
    const readout = element("span");
    readout.textContent = "50 %";

    const plain = createValueEntry(state, { readout });
    assert.equal(plain.entry.className, "value-entry");
    assert.equal(plain.entry.hidden, true);
    readout.trigger("dblclick");
    assert.equal(plain.entry.hidden, false);
    assert.equal(readout.hidden, true);
    assert.equal(plain.entry.value, "50");
    plain.entry.value = "lots";
    await plain.entry.events.get("keydown")({ key: "Enter", preventDefault() {} });
    assert.equal(plain.entry.attributes.get("aria-invalid"), "true");
    plain.entry.value = "150 %";
    await plain.entry.events.get("keydown")({ key: "Enter", preventDefault() {} });
    assert.deepEqual(sent, ["start", 0.75, "end"]);
    assert.equal(plain.entry.hidden, true);
    assert.equal(readout.hidden, false);

    readout.trigger("dblclick");
    plain.entry.value = "10";
    plain.entry.trigger("keydown", { key: "Escape" });
    assert.equal(plain.entry.hidden, true);
    assert.equal(state.position, 0.75);

    // With the plugin reading the text: units in the box, -1 is invalid, a position is set.
    const typedReadout = element("span");
    typedReadout.textContent = "~1.20 s";
    const asked = [];
    const parse = text => { asked.push(text); return Promise.resolve(text === "2 s" ? 0.5 : -1); };
    const committed = [];
    const typed = createValueEntry(state, { readout: typedReadout, parse, commit: p => committed.push(p) });
    typedReadout.trigger("dblclick");
    assert.equal(typed.entry.value, "1.20 s");
    typed.entry.value = "soon";
    await typed.entry.events.get("keydown")({ key: "Enter", preventDefault() {} });
    assert.equal(typed.entry.attributes.get("aria-invalid"), "true");
    typed.entry.value = "2 s";
    await typed.entry.events.get("keydown")({ key: "Enter", preventDefault() {} });
    assert.deepEqual(asked, ["soon", "2 s"]);
    assert.deepEqual(committed, [0.5]);
    assert.equal(typed.entry.hidden, true);

    // A control that doesn't take typing now doesn't open.
    const closed = createValueEntry(state, { readout: element("span"), accepts: () => false });
    closed.open();
    assert.equal(closed.entry.hidden, true);
  } finally {
    delete globalThis.document;
  }
});

test("a knob keeps at most one readout request in flight, and asks again for the latest value", async () => {
  const incoming = new Map();
  globalThis.document = { createElement: element };
  globalThis.window = {
    __JUCE__: {
      initialisationData: { __juce__sliders: ["burst"], __juce__functions: [], __juce__toggles: [], __juce__comboBoxes: [] },
      backend: { addEventListener(name, callback) { incoming.set(name, callback); }, emitEvent() {} },
    },
  };
  try {
    const { getSliderState } = await importSource("../JUCE/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js");
    const { createRotaryControl, readoutTimeoutMs } = await importSource("../source/ui/rotary.js");
    const replies = [];
    let asked = 0;
    const format = () => { ++asked; return new Promise(resolve => replies.push(resolve)); };
    const control = createRotaryControl("burst", getSliderState("burst"), 0, [], format);
    const value = control.children[2];
    const receive = incoming.get("__juce__sliderburst");
    receive({ eventType: "propertiesChanged", name: "Burst", label: "dB", start: 0, end: 100, interval: 0, skew: 1 });
    const settle = () => new Promise(resolve => setTimeout(resolve, 0));
    await settle();
    // A burst of values while the first request is out: no more requests until it answers.
    for (let v = 1; v <= 30; ++v) receive({ eventType: "valueChanged", value: v });
    await settle();
    assert.equal(asked, 1);
    replies.shift()("first");
    await settle();
    assert.equal(value.textContent, "first");
    // Then exactly one more, for the knob as it is now.
    assert.equal(asked, 2);
    replies.shift()("30 dB");
    await settle();
    assert.equal(asked, 2);
    assert.equal(value.textContent, "30 dB");

    // A reply that never comes doesn't stop the readout: after readoutTimeoutMs the knob
    // asks again, and the late reply, when it comes, is not shown over the newer one.
    receive({ eventType: "valueChanged", value: 40 });
    await settle();
    assert.equal(asked, 3);
    const lost = replies.shift();
    receive({ eventType: "valueChanged", value: 50 });
    await settle();
    assert.equal(asked, 3);
    await new Promise(resolve => setTimeout(resolve, readoutTimeoutMs + 50));
    assert.equal(asked, 4);
    replies.shift()("50 dB");
    await settle();
    assert.equal(value.textContent, "50 dB");
    lost("40 dB");
    await settle();
    assert.equal(value.textContent, "50 dB");
  } finally {
    delete globalThis.document;
    delete globalThis.window;
  }
});

test("pluginText asks the plugin for readouts and positions, and loading it calls nothing", async () => {
  const sent = [];
  const incoming = new Map();
  globalThis.window = {
    __JUCE__: {
      initialisationData: { __juce__sliders: [], __juce__functions: ["describeParameters", "positionForText"], __juce__toggles: [], __juce__comboBoxes: [] },
      backend: {
        addEventListener(name, callback) { incoming.set(name, callback); },
        emitEvent(name, event) { sent.push({ name, ...event }); },
      },
    },
  };
  try {
    // plugin-text.js imports ./index.js, which the build puts beside it: give it JUCE's.
    const juce = await readFile(new URL("../JUCE/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js", import.meta.url));
    // Its own copy (a data: URL module is cached by its text), so its promise handler
    // listens on this test's window.
    const juceUrl = `data:text/javascript;base64,${Buffer.concat([juce, Buffer.from("\n// plugin-text test\n")]).toString("base64")}`;
    const source = (await readFile(new URL("../source/ui/plugin-text.js", import.meta.url), "utf8")).replace("./index.js", juceUrl);
    const { pluginText } = await import(`data:text/javascript;base64,${Buffer.from(source).toString("base64")}`);
    assert.equal(sent.length, 0);

    const { format, parse } = pluginText("delay_time");
    assert.equal(sent.length, 0);
    const complete = incoming.get("__juce__complete");

    const shown = format(0.3);
    await new Promise(resolve => setTimeout(resolve, 0));
    // emitEvent("__juce__invoke", { name, params, resultId }): the function name wins the spread.
    assert.equal(sent.length, 1);
    assert.equal(sent[0].name, "describeParameters");
    assert.deepEqual(sent[0].params, [["delay_time"]]);
    complete({ promiseId: sent[0].resultId, result: { delay_time: "340 ms" } });
    assert.equal(await shown, "340 ms");

    const position = parse("2.5 s");
    assert.equal(sent[1].name, "positionForText");
    assert.deepEqual(sent[1].params, ["delay_time", "2.5 s"]);
    complete({ promiseId: sent[1].resultId, result: 0.8 });
    assert.equal(await position, 0.8);
  } finally {
    delete globalThis.window;
  }
});

test("announceLocal tells a state's listeners about changes made on the page, once", async () => {
  const { announceLocal } = await importSource("../source/ui/local-state.js");
  const heard = [];
  const sent = [];
  const listeners = () => { const list = []; return { addListener: f => list.push(f), callListeners: () => list.forEach(f => f()) }; };
  const slider = { valueChangedEvent: listeners(), setNormalisedValue(v) { sent.push(v); } };
  const toggle = { valueChangedEvent: listeners(), setValue(v) { sent.push(v); } };
  assert.equal(announceLocal(slider), slider);
  assert.equal(announceLocal(announceLocal(toggle)), toggle);
  slider.valueChangedEvent.addListener(() => heard.push("slider"));
  toggle.valueChangedEvent.addListener(() => heard.push("toggle"));
  slider.setNormalisedValue(0.25);
  toggle.setValue(true);
  assert.deepEqual(sent, [0.25, true]);
  assert.deepEqual(heard, ["slider", "toggle"]);
  assert.equal(announceLocal(null), null);
});

test("value entry's default setter tells the listeners, unless announceLocal already does", async () => {
  globalThis.document = { createElement: element };
  try {
    const { createValueEntry } = await importSource("../source/ui/value-entry.js");
    const { announceLocal } = await importSource("../source/ui/local-state.js");
    const make = () => {
      const list = [];
      return {
        heard: 0,
        properties: { start: 0, end: 100, skew: 1, label: "" },
        getScaledValue() { return 0; },
        sliderDragStarted() {}, sliderDragEnded() {},
        setNormalisedValue() {},
        valueChangedEvent: { addListener: f => list.push(f), callListeners: () => list.forEach(f => f()) },
      };
    };
    for (const wrapped of [false, true]) {
      const state = make();
      if (wrapped) announceLocal(state);
      state.valueChangedEvent.addListener(() => ++state.heard);
      const readout = element("span");
      const { entry } = createValueEntry(state, { readout });
      readout.trigger("dblclick");
      entry.value = "40";
      await entry.events.get("keydown")({ key: "Enter", preventDefault() {} });
      assert.equal(state.heard, 1, wrapped ? "wrapped" : "plain");
    }
  } finally {
    delete globalThis.document;
  }
});
