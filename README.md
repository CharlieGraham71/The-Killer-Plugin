# The Killer Plugin

**Model X-D: a vintage-style synthesizer for Akai MPC standalone hardware. Made by [CharlieGraham71](https://github.com/CharlieGraham71) (Husky Audio).**

![Model X-D](images/model-x-d.png)

## What it is

Model X-D is an instrument plugin that runs on the MPC itself, with no computer needed. It is a *synthesizer*: every sound is calculated live as you play, and there are no recordings inside it.

It is inspired by classic analogue synths. You get three oscillators, five styles of vintage filter, a lush chorus, tape delay and reverb, plus an arpeggiator, one-pad chords and 62 ready-made presets. It also responds to how hard you press each pad.

**Good at:** synth bass, 808-style bass, leads, pads, synth strings and brass, plucks, electric-piano and organ-style keys, arps, risers and effects.
**Not made for:** realistic piano, acoustic guitar, violin, sax or vocals. Use sampled instruments for those.

## What it does

| Feature | What you get |
|---|---|
| **Voices** | 8 notes at once, mono with glide, or unison with 2 to 8 stacked voices |
| **Oscillators** | 3, each with 8 waves (saw, square, triangle, sine, sharktooth, pulse, supersaw, sync saw), plus a sub oscillator and white, pink or crackle noise |
| **Cross-modulation** | Oscillator 1 can bend oscillator 2 for bells and metallic sounds, hard sync for screaming leads, and FM from oscillator 3 |
| **Oscillator character** | *Vintage VCO* drifts slightly like old hardware; *Juno DCO* stays perfectly in tune |
| **Filters** | Ladder 24 dB, OTA 24 dB, SEM 12 dB (low, notch, band and high), Diode 18 dB with accent, and MS-20 style |
| **Extra filtering** | A second highpass filter in series or parallel, a 3-step bass cut, and bass compensation that keeps the low end at high resonance |
| **Movement** | 3 envelopes, 2 tempo-syncable LFOs and a 6-slot modulation matrix |
| **Pad pressure** | Press harder to open the filter and add vibrato, on that note alone. Supports polyphonic aftertouch, channel pressure and MPE |
| **Arpeggiator** | Up, Down, Up/Down, Random and Chord, 1 to 4 octaves, gate, swing and latch, locked to the song's tempo |
| **Chords** | Nine chord shapes from a single pad |
| **Effects** | Tape saturation, wavefolder, chorus (I, II, I+II and ensemble), tape delay with ping-pong, hall and plate reverb |
| **Grit and Space** | Two big performance knobs: one adds dirt, the other adds chorus, delay and reverb. Also on MIDI CC 12 and 13 |
| **Mutate** | Nudges the current preset into one of 128 repeatable variations, without changing its Master setting or main tuning |
| **Safety** | A look-ahead limiter stops the output clipping |
| **Quality switch** | *HQ* for the cleanest sound, *Eco* for about half the processor use |

## Install it on an MPC

**You need:** a standalone MPC running **MPC OS 3.10.1 or later**. It has been played on an **MPC Live III**; other models have not been tested. It does not run on the MPC Sample.

1. Download **Model-X-D-1.1.0-MPC.zip** from the [Releases](../../releases) page and unzip it.
2. On the MPC, open **Preferences > Enhancements (Beta)** and turn on **Enable Enhancements** and **External Plugin Support**.
3. Copy the folder **Husky Audio - VST - Model X-D** into a folder called **VST2 Plugins** on one of the MPC's drives.
4. Restart the MPC.
5. Press **Sounds** and choose the **MODEL X-D** tile.

## First things to try

1. Load **Pad - Warm Tape Strings** and hold a chord.
2. Load **Lead - Poly Pressure**, hold two pads and press one harder. Only that note gets brighter.
3. Load **Arp - Berlin School 16th**, hold a few pads and press play.
4. On the PERFORM page, turn **Mutate** to 40% and step through **Variation**.

If you hear crackling, set **Quality** to **Eco** on the PERFORM page.

## The pages

The pages sit on the MPC's six page buttons. Press the same button again to reach its next page. Every knob on screen matches a Q-Link knob.

| Button | Pages |
|---|---|
| 1 | QUICK, MPE |
| 2 | OSC 1-2, OSC 3, X-MOD |
| 3 | FILTER, FILTER 2, ENV, VOICE |
| 4 | LFO, MOD 1-2, MOD 3-4, MOD 5-6 |
| 5 | SAT-CHO, CHORUS, DELAY, REVERB |
| 6 | PERFORM, ARP |

![Some of the pages](images/pages.png)

## Making your own sound

1. Start from the closest preset.
2. On QUICK, turn **Cutoff** to make it darker or brighter.
3. On ENV, set how it starts and ends: a short **Amp Attack** is a pluck, a long one is a pad.
4. On OSC 1-2, try other waves: saw is buzzy, square is hollow, sine is soft.
5. On FILTER, change the **Filter Model** to change the whole character.

## The 62 presets

All are set to the same peak level (-6 dBFS).

| Group | Presets |
|---|---|
| **Basses** (12) | Subquake 808, Reese Detune, Acid 303 Squelch, Analog Moog Punch, FM Metallic Growl, Wavefold Monster, Dub Reggae Sine, Rubber Funk, Garage Organ Bass, Dark Drone, Percussive Wood, Unison Saw |
| **Leads** (10) | Screaming Sync, Liquid Portamento, G-Funk Whistle, Supersaw Anthem, Vintage Brass, Nasal Bandpass, Cyber FM Bell, Lo-Fi Tape Drift, Poly Pressure, Shimmer Fifths |
| **Pads** (10) | Blade Runner Brass, Lush Ensemble, Warm Tape Strings, Dark Glass Sweep, Hollow PWM Choir, Cosmic S&H Drift, Velvet Sub Pad, Analog Horizon, Evolving Filter, Dusty Cassette |
| **Plucks** (5) | Snappy Marimba, House Chord Stab, Glass Kalimba, Retro Synthwave, Mutated Harp |
| **Keys** (5) | Warm Analog Poly, Detuned Lo-Fi EP, Clavinet Bite, Toy Box FM, Harpsichord |
| **Arps** (4) | Berlin School 16th, Trance Gate Pulse, Random Sci-Fi, Dark Techno Bass |
| **Effects** (4) | Riser Sweep, Tape Power Down, Sub Drop Impact, Radio Static Glitch |
| **Vintage and hybrid** (12) | Juno - Pad I+II, Juno - Funk Bass, Juno - Brass, OB - Jump Brass, OB - Wide Strings, OB - Sunset Pad, 303 - Acid Squelch, Prophet - Poly-Mod, MS-20 - Screamer, Hybrid - Juno-Moog Stack, Hybrid - OB-303 Lead, Hybrid - Drift Keys |

## How the sound flows

```
pads -> chords and arpeggiator -> 3 oscillators + sub + noise -> saturation (pre)
     -> bass cut -> filter -> highpass (serial or parallel) -> saturation (post) -> volume and pan
     -> chorus -> tape delay -> reverb -> limiter
```

In HQ mode the voices run at twice the normal sample rate and the filter at four times, which reduces digital harshness. Envelopes have natural exponential curves, and knob movements are smoothed.

## Known limits

- Finger position on a pad (slide) needs MPE turned on, and **Mod6 Amount** turned up.
- Chords are fixed shapes; it does not learn a chord you play.
- Very high, heavily driven notes still have a little digital harshness.
- The limiter and HQ mode add about 2 milliseconds of delay.

## Building it from source

You need the MPC Plugin SDK. From the SDK folder:

1. Copy `source/` to `plugins/Model X-D/`.
2. Run `python3 tools/build.py "plugins/Model X-D"`.
3. Run `python3 <this repository>/tools/subpages.py "plugins/Model X-D"` to group the pages onto six buttons. Do this after every build.

| Folder | What is in it |
|---|---|
| `source/src` | The sound engine (`xd.h`), arpeggiator and chords (`player.h`), and the plugin itself (`ModelXD.cpp`) |
| `source/presets-src` | The presets. Edit `make_presets.py`, not `presets.inc` |
| `source/artwork`, `source/assets`, `source/browser_images` | The 3D picture and the images shown on the MPC |

## Maker and copyright

Made by **CharlieGraham71** (Husky Audio). Copyright (c) 2026, all rights reserved: see [LICENSE](LICENSE). The SDK parts keep their own licence: see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

This is an independent project. It is not made, approved or supported by Akai Professional, inMusic, Moog, Roland, Oberheim, Sequential or Korg. Their product names belong to them, and are used here only to describe the style of sound.
