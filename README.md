# Bad Channel

A dirty preamp and a broken tape machine, by Rumination Lab. Pick a cassette 4-track's small, crunchy
channel, a big 8-bus desk's open one, or run the first into the second. Then, if you want, send it through
a failing tape machine with dying capacitors: wobble, hiss, dropouts and bangs, all moved by chaos, never
by an LFO.

![The Bad Channel panel](docs/images/panel.png)

For macOS (AU and VST3), Windows and Linux (VST3 and a standalone app). Free and open source.

## Install

### macOS 11 or newer, Apple Silicon or Intel

Paste this into Terminal, then quit and reopen your DAW:

```bash
curl -fsSL https://raw.githubusercontent.com/thegdyne/bad-channel/main/scripts/install-mac.sh | bash
```

It installs the AU and the VST3 for you only, with no password. Logic uses the AU; Ableton and Bitwig
can use the VST3. The plugin isn't signed by Apple. If you download the zip with a browser instead,
macOS will block it until you clear that.

### Windows 10 or 11, 64-bit

Windows is still on 0.1.0, which has no Input or Mute.

1. Download the Windows zip from the
   [0.1.0 release](https://github.com/thegdyne/bad-channel/releases/tag/v0.1.0). Right-click it,
   Properties, tick Unblock, then extract it.
2. Copy `Bad Channel.vst3` into `C:\Program Files\Common Files\VST3` and rescan in your DAW, or
   run `Bad Channel.exe` on its own.

It isn't signed. If Windows warns you, press More info, then Run anyway. The window needs Microsoft's
WebView2, which Windows 11 includes.

### Linux (x86_64, glibc 2.38 or newer: Ubuntu 24.04, Mint 22, Fedora 40)

From the [latest release](https://github.com/thegdyne/bad-channel/releases/latest):

- **Ubuntu and Mint:** install the `.deb`, which has the standalone app and the VST3:
  `sudo apt install ./bad-channel_0.1.1_amd64.deb`
- **Other systems, for Bitwig and the like:** unpack the VST3 into `~/.vst3`:
  `mkdir -p ~/.vst3 && tar -xzf bad-channel-0.1.1-vst3-linux.tar.gz -C ~/.vst3`.
  The window needs WebKitGTK 4.1 (`webkit2gtk4.1` on Fedora).

## Start

It opens on the 4-track preamp with its EQ flat and Degrade off.

1. Put it on a track with sound coming in: a vocal, a drum bus, a DI'd guitar.
2. Turn up **4-Track Trim** until it starts to crunch. The page shows when a preamp is clipping.
   Bring **Output** down to match the level you started with.
3. Step through **4-Track Flavour** (Neutral, Warm, Scoop, Fizz). Each sets that preamp's knobs to a
   starting point you can then move.
4. Switch **Preamp** to **8-Bus** for the cleaner desk, or **4 > 8** for the 4-track driving the desk.
   Both Trims are matched: the same setting comes out as loud on either, they just clip differently.
5. Turn **Degrade** on. It starts on the **Minimal** preset. Step **Degrade Preset** up through
   **Old Tape**, **Bad Caps** and **Wrecked**, then turn **Damage** up or down to taste.

## The controls

- **Input:** the level going into the preamp, with a **Mute** and a meter. At 0 dB the sound goes in as it came.
- **Preamp:** 4-Track, 8-Bus, or 4 > 8 (one into the other).
- **4-Track:** **Trim**, a three-band EQ (**Low**, **Mid** with **Mid Freq**, **High**), **Level**, and
  four **Flavours** (Neutral, Warm, Scoop, Fizz).
- **8-Bus:** **Trim**, a four-band EQ with two swept mids (**Lo Mid** and **Hi Mid**, each with its
  frequency, and a **Width** on the Hi Mid), **Low Cut** (75 Hz, steep), **EQ In** to take the EQ out,
  and four **Flavours** (Neutral, Punch, Scoop, Crisp).
- **Degrade:** the on/off for the whole tape and capacitor stage. With it off, the sound goes through
  untouched.
  - **Tape** (its own switch): **Drive** into the tape, **Wear** (dull, worn highs), **Drift** (the tape
    moving under the head), **Dropouts**, **Hiss**, **Tape Speed** (Slow is darker and drives harder) and
    **Noise Reduction** (On pumps a little; Broken plays back wrong and lurches).
  - **Caps** (its own switch): **Leak** (the bass drains away and comes back) and **Bangs** (capacitors
    charge up and go off, mostly small, a few huge). **Bang** fires one by hand, with Degrade and Caps on.
  - **Damage** scales all of them: half way does what each fader says, the top pushes each well past it.
  - **Degrade Mix** blends the damaged sound with the clean one.
  - **Degrade Preset:** Minimal, Old Tape, Bad Caps, Wrecked.
- **Output:** the final level, then a limiter that leaves the sound alone until it is nearly at full
  scale.
- **Reset** on the 4-Track, the 8-Bus and Degrade puts that section back where it starts.
- **FINE** (CC 99): while it is held, the knobs on your MIDI controller move 12 times less.

Hold Shift while dragging for fine control, and double-click to send a control to its neutral point.
Double-click a control's name or number to type a value. Right-click a control to learn a MIDI CC.
Every control, its range and default: [docs/CONTROLS.md](docs/CONTROLS.md). Default CCs:
[source/capsules/bad-channel/midi-map.json](source/capsules/bad-channel/midi-map.json).

With Tape on, the sound comes out 10 ms late, as from a real tape head, and the host isn't told. If that
matters on a track that has to line up, nudge the track, or use the 4-track or 8-bus alone.

## Build it

It is a JUCE plugin made from [Open Starter](https://github.com/thegdyne/open-starter) and
[Pamplejuce](https://github.com/sudara/pamplejuce).

- macOS: `scripts/build-local.sh` builds and installs the AU and the VST3, and validates the AU.
- Tests: `cmake --build Builds/local --target Tests` then `./Builds/local/Tests`, or
  `scripts/full-test.sh` for Release and Debug in the Linux container.
- Linux: [docs/LINUX.md](docs/LINUX.md), or `scripts/release.sh` for the `.deb` and the tarball.
- Windows: `.github/workflows/windows.yml`, run by hand from the Actions tab.
- How the code works: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). Contributing:
  [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

[AGPL-3.0](LICENSE).
