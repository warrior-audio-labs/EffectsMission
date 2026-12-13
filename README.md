# Effects Mission

Effects mission:

About the plug-in:

This is Effects Mission. A multi effect plugin for VCV Rack. It was inspired by very unique DSP effects I've come across over the years. I thought it would be a good idea to have the same capabilities in a module, and this is my attempt at that very thing. There are lots of effects in the module and they are listed in the section below. The plugin is 100% compatible with rack access. and should be 100% usable by those blind users using screen readers. It was vibe coded with AI, Open code specifically. I am not a software developer, and I do not claim to be. For any users, feel free to enjoy the product and submit any bug reports or errors if you find them. For any developers, if you feel that you can meaningfully make a successful contribution to this project, then please feel free to submit the contribution for review.

Effects list with descriptions.

- **EffectsMission** — Accessible stereo multi-effects processor with three assignable effect slots, Serial/Parallel/single routing, stepped Type CV, Crossfire-style Mix/Edit CVs, tempo clock sync, and master protection for RackAccess.
- **Effects Mission Chorus/Flanger** — Chorus/Flanger effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Phaser** — Phaser effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Ring Modulator** — Ring Modulator effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Compressor** — Compressor effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Decimator** — Decimator effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission EQ** — EQ effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Low Pass Filter** — Low Pass Filter effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission High Pass Filter** — High Pass Filter effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Reverb** — Reverb effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Modulation Delay** — Modulation Delay effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Grain Shifter** — Grain Shifter effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Talking Modulator** — Talking Modulator effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Pitch Shifter** — Pitch Shifter effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Distortion** — Distortion effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission BPM Sync Delay** — BPM Sync Delay effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Short Delay** — Short Delay effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Stutter** — Stutter effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.
- **Effects Mission Reverse** — Reverse effect from Effects Mission, with Mix/Edit CVs and real-unit readouts for RackAccess.

An accessible multi-effects processor for VCV Rack 2, with 18 matching
single-effect modules in the same plugin package, built with RackAccess
compatibility first. The main Effects Mission module is a stereo processor
with three serial/parallel effect slots (any of Off plus 18 Electribe-style
effect types), full Mix/Edit CV with mode and amount controls, tempo sync,
and a master level/mute/protection section. Each single-effect module is a
thin, focused wrapper around the same algorithms with its own named Edit
controls.

## Using Effects Mission with VoiceOver and RackAccess

**Multi-effects module** tab order: Stereo Inputs, Routing selector, FX Slot
1 complete (Type, Type CV, Mix with CV trio, Edit 1 with CV trio, Edit 2 with
CV trio), FX Slots 2 and 3 the same, Tempo section (BPM 30–300, Tempo Clock
Input, Tempo Clock Division default 16ths), Master section (Master Level
−90 to +90 dB, Master Mute, Master Output Protection), Stereo Outputs.

- **Routing:** Serial (FX 1 into FX 2 into FX 3), Parallel (active slots
  summed, scaled by active count), FX 1/2/3 only.
- **CV throughout:** per slot, Type CV (direct stepped switching by
  modulation voltage), Mix CV, Edit 1 CV, and Edit 2 CV inputs. Mix and Edit
  CVs have Crossfire-style mode switches (Off / Attenuator / Attenuverter)
  and amount knobs (percent), spoken clearly.
- **Mono handling:** a single patched left input feeds both channels; a
  single right input is used for both channels as fallback.
- Defaults: Serial routing, all slots Off at 50% mix, CV modes Off at 100%
  amounts, BPM 120, Tempo Clock Division 16ths, Master 0 dB with Protection
  On.

**Single-effect modules (18):** Stereo Inputs, Mix with its CV trio,
Edit 1 with its CV trio, Edit 2 with its CV trio, tempo controls on the four
tempo-synced singles (Modulation Delay, BPM Sync Delay, Stutter, Reverse;
Stutter also has Edit 3 Amount), Stereo Outputs. Edit knobs carry each
effect’s own parameter names (Speed, Depth, Cutoff, and so on from the
Electribe FX specifications). Mix is a dry/wet blend (0% is full dry bypass;
there is no output attenuator and no separate master section).

All effects come from the shared Electribe FX Rack Port v3 vendored in
`src/FxRackPort.hpp/.cpp`. Every parameter is MIDI-mappable and
ConFlyp-targetable by name. No factory presets ship in v1; Rack’s built-in
Preset menu provides full-module user presets for every module in the
package.

## Controls reference (representative)

| Control | Range | Spoken value |
|---|---|---|
| FX Type (per slot) | Off + 18 types | effect name |
| Mix / Edit amounts | 0–100% | percent, effective with CV |
| CV mode switches | Off / Attenuator / Attenuverter | label |
| BPM | 30–300 BPM | BPM |
| Tempo Clock Division | divisions from 1/4 to 1/32 beats class | label |
| Master Level | −90 to +90 dB | dB |

## Ports

Multi-effects module: Stereo Inputs (Left, Right); per slot Type CV, Mix CV,
Edit 1 CV, Edit 2 CV inputs; Tempo Clock Input; Master Left/Right outputs.
Single-effect modules: Stereo Inputs, Mix CV, Edit 1 CV, Edit 2 CV inputs
(plus tempo clock where applicable), Stereo Outputs.

## Building from source

Requirements: [VCV Rack](https://vcvrack.com/) 2.x and the
[Rack SDK](https://vcvrack.com/downloads/) for your platform, plus GNU Make and a
C++11 compiler. This plugin vendors its effects port in `src/` and has no
other dependencies.

```
export RACK_DIR=/path/to/Rack-SDK
make            # build plugin.dylib / plugin.dll / plugin.so
make dist       # create dist/EffectsMission-<version>-<os>-<cpu>.vcvplugin
make install    # build and install into your Rack user plugins folder
```

On Windows, build inside MSYS2 (mingw64 shell) with the Windows Rack SDK.
GitHub Actions builds all four packages (macOS x64 and ARM64, Windows x64,
Linux x64) on every push; pushing a tag such as `v1.0.0` publishes them as a
GitHub Release (the tag must match the version in `plugin.json`).

Design notes live in `docs/` (`Module_Specs.md`, `Accessibility_Notes.md`,
`Implementation_Plan.md`).

## Installation

Manual install: unzip the `.vcvplugin` package into Rack’s user plugins folder
(`Documents/Rack2/plugins-mac-arm64/` on macOS ARM64, `plugins-win-x64/` on
Windows, `plugins-lin-x64/` on Linux), then restart Rack. Or use `make install`
when building from source.

## Licence and origins

Effects Mission is free software under the **GNU General Public License v3.0
or later** (see the `LICENSE` file). Effects are per-sample ports of the
Electribe SX effect set from the author’s Electribe FX project, vendored as
the Electribe FX Rack Port v3 snapshot in `src/FxRackPort.hpp/.cpp`.
