# Controls reference

**Generated from the plugin. Do not edit by hand.** It is regenerated when someone runs this, not on every build, so it can be behind the code:

```bash
scripts/run-in-container.sh ./build-linux/Tests "[.write-controls-doc]"
```

How the signal path works: [ARCHITECTURE.md](ARCHITECTURE.md). Default MIDI CCs: the capsule's `midi-map.json` (`source/capsules/<name>/midi-map.json`).

## Every parameter

| Control | Id | Type | Range | Default |
|---|---|---|---|---|
| 4-Track Trim | `ft_trim` | Knob | 0 to 40 dB | 14 dB |
| 4-Track Low | `ft_low` | Knob | -10 to 10 dB | 0 dB |
| 4-Track Mid | `ft_mid` | Knob | -12 to 12 dB | 0 dB |
| 4-Track Mid Freq | `ft_mid_freq` | Knob | 250 to 5000 Hz | 1000 Hz |
| 4-Track High | `ft_high` | Knob | -10 to 10 dB | 0 dB |
| 4-Track Level | `ft_level` | Knob | -40 to 12 dB | 0 dB |
| 8-Bus Trim | `eb_trim` | Knob | 0 to 40 dB | 14 dB |
| 8-Bus Low | `eb_low` | Knob | -15 to 15 dB | 0 dB |
| 8-Bus Lo Mid | `eb_lomid` | Knob | -15 to 15 dB | 0 dB |
| 8-Bus Lo Mid Freq | `eb_lomid_freq` | Knob | 45 to 3000 Hz | 300 Hz |
| 8-Bus Hi Mid | `eb_himid` | Knob | -15 to 15 dB | 0 dB |
| 8-Bus Hi Mid Freq | `eb_himid_freq` | Knob | 500 to 18000 Hz | 3000 Hz |
| 8-Bus Hi Mid Width | `eb_himid_width` | Knob | 0.1 to 3 oct | 2 oct |
| 8-Bus High | `eb_high` | Knob | -15 to 15 dB | 0 dB |
| Tape Drive | `tape_drive` | Knob | 0 to 100 % | 15 % |
| Tape Wear | `tape_wear` | Knob | 0 to 100 % | 10 % |
| Tape Drift | `tape_drift` | Knob | 0 to 100 % | 10 % |
| Tape Dropouts | `tape_dropout` | Knob | 0 to 100 % | 0 % |
| Tape Hiss | `tape_hiss` | Knob | 0 to 100 % | 10 % |
| Cap Leak | `cap_leak` | Knob | 0 to 100 % | 25 % |
| Cap Bangs | `cap_bangs` | Knob | 0 to 100 % | 15 % |
| Damage | `damage` | Knob | 0 to 100 % | 50 % |
| Degrade Mix | `mix` | Knob | 0 to 100 % | 100 % |
| Output | `output` | Knob | -24 to 12 dB | 0 dB |
| Input | `input_level` | Knob | -24 to 12 dB | 0 dB |
| Preamp | `preamp` | Steps | 4-Track, 8-Bus, 4 > 8 | 4-Track |
| Noise Reduction | `noise_red` | Steps | Off, On, Broken | Off |
| Tape Speed | `tape_speed` | Steps | Slow, Fast | Fast |
| 4-Track Flavour | `ft_flavor` | Steps | Neutral, Warm, Scoop, Fizz | Neutral |
| 8-Bus Flavour | `eb_flavor` | Steps | Neutral, Punch, Scoop, Crisp | Neutral |
| Degrade Preset | `deg_flavor` | Steps | Minimal, Old Tape, Bad Caps, Wrecked | Minimal |
| 8-Bus Low Cut | `eb_lowcut` | Switch | Off, On | Off |
| 8-Bus EQ In | `eb_eq_in` | Switch | Off, On | On |
| Degrade | `degrade` | Switch | Off, On | Off |
| Tape | `tape_on` | Switch | Off, On | On |
| Caps | `caps_on` | Switch | Off, On | Off |
| Bang | `bang` | Switch | Off, On | Off |
| 4-Track Reset | `ft_reset` | Switch | Off, On | Off |
| 8-Bus Reset | `eb_reset` | Switch | Off, On | Off |
| Degrade Reset | `deg_reset` | Switch | Off, On | Off |
| Fine | `fine` | Switch | Off, On | Off |
| Input Mute | `input_mute` | Switch | Off, On | Off |
