import "./plugin.js";
import { build } from "./capsule.js";

// The framework's page: heading and scaling. The capsule's controls come from its
// ui/capsule.js (source/capsules/<name>/ui/). MIDI learn and the rest are in plugin.js. A
// capsule with its own ui/index.html doesn't use this page at all.
const data = window.__JUCE__.initialisationData;
document.getElementById("product").textContent = window.plugin.productName;
const panel = document.getElementById("controls");
build(panel, data);

// The page is drawn at a fixed design size and scaled to fit the (resizable) window.
{
  const fit = () => {
    const style = getComputedStyle(document.body);
    const width = parseFloat(style.getPropertyValue("--design-w")), height = parseFloat(style.getPropertyValue("--design-h"));
    document.documentElement.style.setProperty("--scale", String(Math.min(window.innerWidth / width, window.innerHeight / height)));
  };
  window.addEventListener("resize", fit);
  fit();
}
