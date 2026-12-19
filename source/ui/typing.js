import { createValueEntry } from "./value-entry.js";

// Typed values on a page of a capsule's own: double-click a value, or a control's name, and type
// what you want, in its own units or others ("1.5 s", "800 Hz", "-6"). Enter sets it, Escape or a
// click elsewhere leaves it. plugin.js sets this up on every page; the page marks the text with
//
//   <span data-value>...</span>              inside its control's data-param element, or
//   <span data-value="output_gain">...</span>   anywhere, for that parameter
//
// Only that text opens the box: a double-click on the control itself stays the page's (a reset).
// The box lies over the text, so nothing on the page moves.
//
// hostOf (id) is the parameter (page-link.js, hostParameter), textOf (id) its plugin-text.js.
export function setUpTyping(hostOf, textOf) {
  let box = null;   // the one that is open
  let asked = 0;

  const typeable = target => {
    const text = target instanceof Element ? target.closest("[data-value]") : null;
    const id = text?.dataset.value || text?.closest("[data-param]")?.dataset.param;
    const host = id ? hostOf(id) : null;
    return host && !host.isToggle && host.received ? { text, id, host } : null;
  };

  async function open({ text, id, host }) {
    const mine = ++asked;
    const { format, parse } = textOf(id);
    const now = await format();
    if (mine !== asked) return;
    const at = text.getBoundingClientRect();

    const { entry, open: show } = createValueEntry({ properties: {}, getScaledValue: () => "" }, {
      // Stands in for the readout, which stays where it is, under the box.
      readout: {
        textContent: now,
        addEventListener() {},
        set hidden(on) {
          if (on) return;
          box = null;
          queueMicrotask(() => entry.remove());
        },
      },
      parse,
      commit(position) {
        host.begin();
        host.set(position);
        host.end();
        host.listeners.forEach(fn => fn());   // the page's control: the plugin doesn't send back what it was sent
      },
      className: "typed-value",
    });
    const width = Math.max(72, at.width + 12);
    entry.style.width = `${width}px`;
    entry.style.left = `${Math.max(2, Math.min(window.innerWidth - width - 2, at.left + (at.width - width) / 2))}px`;
    entry.style.top = `${Math.max(2, at.top + at.height / 2 - 10)}px`;
    entry.addEventListener("keydown", event => event.stopPropagation());   // typing isn't a shortcut
    document.body.append(entry);
    box = entry;
    show();
  }

  // Before the page's own handlers, which would reset the control.
  window.addEventListener("dblclick", event => {
    const found = typeable(event.target);
    if (!found) return;
    event.preventDefault();
    event.stopPropagation();
    open(found);
  }, { capture: true });

  window.addEventListener("pointerover", event => {
    const found = typeable(event.target);
    if (found && !found.text.title) found.text.title = "Double-click to type a value";
  }, { capture: true });

  // A press on a control may not take the focus, so close it here.
  window.addEventListener("pointerdown", event => {
    ++asked;
    if (box && event.target !== box) box.blur();
  }, { capture: true });
}
