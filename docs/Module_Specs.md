# Effects Mission - Module Specifications

## Plugin Identity

- **Plugin:** Effects Mission
- **Brand:** Warrior Audio Labs
- **Plugin slug:** EffectsMission
- **Modules:** 19 — `EffectsMission` (multi-effects processor) plus 18 single-effect modules listed under Singles below (all 18 shared-port types, including Stutter and Reverse)
- **Panel sizes (locked arrangement, builder-proved grid):** EffectsMission targets approximately 24 HP wide; singles share one uniform template targeting approximately 12 HP wide, all at standard 3U height. Standard control sizes only, at least 2 mm clear between footprints, four corner screws on every module including singles. Non-tempo singles reserve the BPM/Tempo Clock Input/Tempo Clock Division template positions blank so all single coordinates stay identical (the Stutter single's Amount knob is the one documented exception, in the edit-row area). Starting widths are targets only: panels grow to the next whole HP rather than shrinking controls, with no maximum imposed. As built: **EffectsMission 32 HP** (480 px widget units, grown from the approximately 24 HP target for slot spacing), **singles 12 HP** (180 px widget units).
- **Status:** Implemented, swept, and compiled 2026-12-09 at user direction, using the vendored pinned shared port v3 (`kFxRackPortVersion = 3`, 18 types) snapshot (including the prepare() buffer-release fix shared with Sample Jockey's snapshot). All 18 port types are usable here: selectors are 0 = Off plus 1–18 mapping to port types 0–17, clamped on load, never inferred from the port type count. Packaged as plain-named `EffectsMission-mac-arm64.vcvplugin` in the Effects Mission test-builds folder and clean-installed into Rack's `plugins-mac-arm64/EffectsMission` folder at user request 2026-12-10.

## Shared Conventions (All 19 Modules)

- **Stereo input normalization:** Left and Right inputs are a stereo pair. If only the Left input is patched, it feeds both channels. If only the Right input is patched, it feeds both channels as a fallback. If neither is patched, both channels are silent. Outputs are always stereo pairs.
- **Effect algorithms:** Every effect comes from the vendored Electribe FX Rack Port snapshot. Types, Edit ranges, defaults, units, tempo-note values, buffer caps, and retrigger behaviour are specified in that project's `Effect_Specs.md` and `Effect_Detail.md` and are not redefined here. The vendored port version is pinned here and recorded in code: shared port v3 (`kFxRackPortVersion = 3`). Every selector in this plugin exposes Off plus all 18 port types (multi selector 0–18 clamped on load; singles fixed to their type). Edit 3 exists only for Stutter (multi slot knob and Stutter single) and is passed at its stored position there; for every other type Edit 3 is unused and passed at 0.5. Processor lifecycle (locked): each processor is prepared for its current type only via `prepare(typeIndex, sampleRate)` on the UI thread — at construction (multi Off slots prepared as port type 0 and bypassed; singles at their fixed type), when a pending type change drains, and on sample-rate change. Type changes detected in `process()` set a per-processor pending-prepare flag and never allocate on the audio thread; until the widget `step()` drains the flag under the data lock and prepares that processor, a multi slot with a pending type passes dry audio untouched (its processor is not called). Singles keep running previous buffers until a sample-rate reprepare drains. Patch load initialises tracked types to unset/Off so restored types flag prepares on the first block. Per-block call sequence for every called processor: `setTempo(effectiveBpm)`, then `setParams(portType, edit1, edit2, edit3)`, then `processSample`; `setType` is never called separately and `retrigger()` is never called anywhere in this plugin. Bypassed processors (Type Off or excluded by routing) are not called and freeze state, but pending prepares still drain while bypassed.
- **CV system (Mix and Edit CVs):** Crossfire-style. Each CV input has a mode switch (Off / Attenuator / Attenuverter, default Off) and an amount knob (0–100%, default 100%). With `s = clamp(V/10, -1, 1)` scaled by amount: Attenuator adds only the positive part, Attenuverter adds the bipolar value, and the result is added to the knob's normalized position and clamped to 0–1. Unpatched or 0 volts leaves knob values unchanged. CVs are read continuously per sample.
- **Type CV (multi-effects module only):** direct stepped replacement with no mode or amount. `index = clamp(floor((V / 10) × 19), 0, 18)`, replacing the Type knob while patched. Patched means cable-connected regardless of voltage, so a patched 0 V source selects Off and overrides the knob; non-finite voltage sanitises to 0 V (Off); a polyphonic cable contributes channel 1 only. The voltage is read once at the first sample of each Rack process block and that stepped index is the effective type for the whole block (unpatched knob type is read per sample). Knob movements while patched are stored silently and take effect immediately on unpatch. Acted on only when the stepped value changes, at which point the slot flags a pending prepare for the new type (see Effect algorithms lifecycle above); the pending flag holds only the latest desired type, so prepares occur at most once per UI frame even under boundary noise. There is no debounce or minimum dwell in v1: noise crossing a zone boundary every block can re-flag prepares every block, documented as a limitation. Parallel active-count and all type handling use the effective type after Type CV.
- **Type CV zone table (locked):** selector *k* covers `10k/19` to `10(k+1)/19` volts; use the centre voltage to program a CV source reliably.

| Selector | Type | Voltage range (V) | Centre (V) |
|---|---|---|---|
| 0 | Off | −10 (any negative) to <0.53 | 0.26 |
| 1 | Chorus/Flanger | 0.53 to <1.05 | 0.79 |
| 2 | Phaser | 1.05 to <1.58 | 1.32 |
| 3 | Ring Modulator | 1.58 to <2.11 | 1.84 |
| 4 | Compressor | 2.11 to <2.63 | 2.37 |
| 5 | Decimator | 2.63 to <3.16 | 2.89 |
| 6 | EQ | 3.16 to <3.68 | 3.42 |
| 7 | Low Pass Filter | 3.68 to <4.21 | 3.95 |
| 8 | High Pass Filter | 4.21 to <4.74 | 4.47 |
| 9 | Reverb | 4.74 to <5.26 | 5.00 |
| 10 | Modulation Delay | 5.26 to <5.79 | 5.53 |
| 11 | Grain Shifter | 5.79 to <6.32 | 6.05 |
| 12 | Talking Modulator | 6.32 to <6.84 | 6.58 |
| 13 | Pitch Shifter | 6.84 to <7.37 | 7.11 |
| 14 | Distortion | 7.37 to <7.89 | 7.63 |
| 15 | BPM Sync Delay | 7.89 to <8.42 | 8.16 |
| 16 | Short Delay | 8.42 to <8.95 | 8.68 |
| 17 | Stutter | 8.95 to <9.47 | 9.21 |
| 18 | Reverse | 9.47 to 10+ (clamped) | 9.74 |
- **Tempo:** BPM knob (30–300, default 120, snapped integer, BPM unit) is the fallback tempo. The Tempo Clock Input derives BPM as `60 / (pulse interval seconds × pulses per beat)` using the Tempo Clock Division selector (Quarter, 8ths, 8th triplet, 16ths, 16th triplet, 32nds, 32nd triplet, 64ths; pulses per beat 1, 2, 3, 4, 6, 8, 12, 16; default 16ths), clamped to 30–300. Locked state machine (suite rule): standard Schmitt-trigger rising edges on channel 1 only, measured per sample; the first edge records time only and the knob remains effective until the second pulse; each later interval replaces the held derived BPM with no averaging, and a clamped out-of-range value still overrides the knob while valid. The held value is valid while age since the last edge is at most twice the last measured interval, after which the knob applies. An interval longer than twice the previous interval is discarded as a gap (edge re-records time only). Changing the division recomputes from the last interval if still valid. Unpatching clears derived state immediately; module reset clears tempo state back to the knob; no tempo state is saved. Effective BPM (valid derived, otherwise knob, delivered clamped 30–300) is pushed per block per the processor lifecycle above.
- **Effective-value displays (locked):** custom quantities display effective (sounding) values from per-sample/block snapshots stored by the module, while underlying params remain knob positions (MIDI bindings and saved patch values unchanged). Type quantity displays the knob selector normally and the effective type name while Type CV is patched. Mix and Edit quantities display knob values normally and, while the corresponding CV is patched, the effective clamped position converted through the effective type's real-unit quantity from the latest snapshot (momentary with a moving CV, exact with a static offset); typed entries set the base knob value ignoring current CV contribution. BPM quantity (multi and tempo singles) displays the knob normally and the valid derived BPM with suffix ` (clock)` while a derived tempo is valid; typed entries set the knob. Edit quantities follow the effective type (including under Type CV) for range/unit. Displays are pull-only on query; no announcement is pushed when CV or tempo changes while focus is elsewhere.
- **Edit quantity convention (locked):** Edit quantities display the vendored port algorithm's real-world values, using exactly the locked conversion table in `/Users/studiomac/Documents/open code projects/Sample Jockey/docs/Module_Specs.md` (Edit Quantity Table: endpoints, formulas, rounding, and spec-default displayed values per edit, derived from the port code). This supersedes any plain 0–127 display statement for edits with meaningful units. EQ gains display −18 to +18 dB (port detail/code mapping, superseding the source “dB-ish” label). Modulation Delay Time and BPM Sync Delay Time default to position 32/127 displaying `1/16` (superseding the erroneous `1/6` parenthetical in the port table). Singles have no Off state; Reverse has no Edit 3 control.
- **Reset (locked):** every module implements `onReset` mandatorily: Rack base parameter defaults first, then runtime clearing — multi tracked types reset unset with pending prepares flagged at Off, tempo derivation cleared, master smoothed state initialised to its default target, effective snapshots reset; singles flag a reprepare of their fixed type (buffers cleared on drain) and tempo singles clear tempo state. Resetting tracked types guarantees that re-selecting a previously used type after reset always reprepares instead of comparing equal to stale tracked state. There is no custom JSON state in any module; processor runtime state (tails, derived tempo) does not persist in saved patches. **Randomize:** Rack defaults for every parameter except Master Output Protection in the multi module, which is marked non-randomisable so Randomize can never silently remove the output ceiling.

## EffectsMission (Multi-Effects Module)

### Routing

One snapped **Routing** selector knob with five positions, displayed by name:

1. **Serial:** Input → FX 1 → FX 2 → FX 3 → Master
2. **Parallel:** Input feeds all slots; active processors are summed and divided by the active count; with no active processors the dry input passes unchanged. Active count is computed once per process block (first sample) from effective types after Type CV, counting only processors actually called that block (routed in, effective type not Off, no pending prepare). A slot with a pending prepare contributes nothing to the Parallel sum during the brief drain; in Serial/single modes it passes dry.
3. **FX 1 only:** only Slot 1 processes audio; Slots 2 and 3 are bypassed entirely
4. **FX 2 only**
5. **FX 3 only**

In Serial, Parallel, and single-slot modes, a slot with Type Off passes its input unchanged. In Parallel mode each active processor's own Mix still blends its dry/wet locally before the scaled sum, so a type-selected slot at Mix 0% still counts as active with a pure-dry local output (for example FX 1 at Mix 0% plus FX 2 at Mix 100% yields `(dry + wet) / 2`). Inactive or excluded slots contribute nothing to the Parallel sum. The Routing selector is read once at the first sample of each block and applies to the whole block, with no crossfade between routings.

### Parameter IDs

Real-unit readouts are used wherever a meaningful unit exists. Edit quantities are per-type custom quantities converting normalized positions to each type's displayed range, unit, tempo-note label, or formant vowel as specified in the port documents.

#### Routing and Tempo Parameters

| Param ID | Type | Range (displayed) | Default | Name | Description |
|---|---|---|---|---|---|
| `ROUTING_PARAM` | RoundBlackSnapKnob | Serial / Parallel / FX 1 only / FX 2 only / FX 3 only | Serial | Routing | Processor routing mode |
| `BPM_PARAM` | RoundBlackSnapKnob | 30 to 300 BPM | 120 | BPM | Fallback tempo when no tempo clock pulses arrive |
| `TEMPO_CLOCK_DIVISION_PARAM` | RoundBlackSnapKnob | Quarter / 8ths / 8th triplet / 16ths / 16th triplet / 32nds / 32nd triplet / 64ths | 16ths | Tempo Clock Division | Pulses per beat for derived BPM |

#### Per-Slot Parameters (repeated for FX slots 1-3)

ID expansion (locked): `FX_X_` expands literally to `FX1_`, `FX2_`, or `FX3_` in every per-slot parameter and input ID below and in Input IDs (for example `FX2_EDIT3_PARAM`, `FX3_TYPE_CV_INPUT`). No other expansion is permitted.

| Param ID | Type | Range (displayed) | Default | Name | Description |
|---|---|---|---|---|---|
| `FX_X_TYPE_PARAM` | RoundBlackSnapKnob | Off plus 18 type names | Off | FX X Type | Effect type for this slot |
| `FX_X_MIX_PARAM` | RoundBlackKnob | 0% to 100% | 50% | FX X Mix | Dry/wet mix for this slot |
| `FX_X_MIX_CV_MODE_PARAM` | CKSSThree | Off / Attenuator / Attenuverter | Off | FX X Mix CV Mode | Mix CV behaviour |
| `FX_X_MIX_CV_AMOUNT_PARAM` | RoundBlackKnob | 0% to 100% | 100% | FX X Mix CV Amount | Mix CV depth |
| `FX_X_EDIT1_PARAM` | RoundBlackKnob | Per-type range/unit | Per-type reset position | FX X Edit 1 | First effect parameter (quantity remaps per type) |
| `FX_X_EDIT1_CV_MODE_PARAM` | CKSSThree | Off / Attenuator / Attenuverter | Off | FX X Edit 1 CV Mode | Edit 1 CV behaviour |
| `FX_X_EDIT1_CV_AMOUNT_PARAM` | RoundBlackKnob | 0% to 100% | 100% | FX X Edit 1 CV Amount | Edit 1 CV depth |
| `FX_X_EDIT2_PARAM` | RoundBlackKnob | Per-type range/unit | Per-type reset position | FX X Edit 2 | Second effect parameter (quantity remaps per type) |
| `FX_X_EDIT2_CV_MODE_PARAM` | CKSSThree | Off / Attenuator / Attenuverter | Off | FX X Edit 2 CV Mode | Edit 2 CV behaviour |
| `FX_X_EDIT2_CV_AMOUNT_PARAM` | RoundBlackKnob | 0% to 100% | 100% | FX X Edit 2 CV Amount | Edit 2 CV depth |
| `FX_X_EDIT3_PARAM` | RoundBlackKnob | Per-type range/unit (Stutter Amount) | 0.5 | FX X Edit 3 | Third effect parameter, used by Stutter only; no CV trio in the multi module |

Edit reset positions follow the port's defaults handling: reset sets each Edit position to the normalized equivalent of the first catalog type's spec defaults (Chorus/Flanger: both edits at 64/127 ≈ 0.504; Edit 3 reset position 0.5), since all types default to Off. Switching type never moves Edit knobs; positions persist and are redisplayed in the new type's range. Audible consequence, documented: after reset, selecting Low Pass Filter without moving Edit 1 gives position 64/127 through the LPF cutoff conversion (about 9.1 kHz), not the LPF spec-default position 100/127 (about 14.2 kHz). While the effective type is Off, Edit quantities display the plain canonical number `round(p × 127)` with no unit (positions remain adjustable); Edit 3 does the same for every effective type except Stutter. On switching to a real type by knob or Type CV, quantities immediately follow the effective type.

#### Master Parameters

| Param ID | Type | Range (displayed) | Default | Name | Description |
|---|---|---|---|---|---|
| `MASTER_LEVEL_PARAM` | GainDbParamQuantity | -90 to +90 dB | 0 dB | Master Level | Final master gain, -inf at minimum |
| `MASTER_MUTE_PARAM` | CKSS | Off / On | Off | Master Mute | Mute master |
| `MASTER_PROTECTION_PARAM` | CKSS | Off / On | On | Master Output Protection | FD16 tanh soft limiting, applied last |

### Input IDs

| Input ID | Name |
|---|---|
| `INPUT_LEFT` | Left Input |
| `INPUT_RIGHT` | Right Input |
| `FX_X_TYPE_CV_INPUT` (x3) | FX X Type CV Input |
| `FX_X_MIX_CV_INPUT` (x3) | FX X Mix CV Input |
| `FX_X_EDIT1_CV_INPUT` (x3) | FX X Edit 1 CV Input |
| `FX_X_EDIT2_CV_INPUT` (x3) | FX X Edit 2 CV Input |
| `TEMPO_CLOCK_INPUT` | Tempo Clock Input |

### Output IDs

| Output ID | Name |
|---|---|
| `OUTPUT_LEFT` | Left Output |
| `OUTPUT_RIGHT` | Right Output |

### DSP Behaviour

1. Normalize the stereo input (mono-left duplication as described above).
2. Route by the Routing selector. In Serial and single-slot modes, each processor's output is `dry × (1 − Mix) + wet × Mix` for its stage input, with Type Off passing dry unchanged. In Parallel mode each active processor receives the module input independently, outputs are summed and divided by the active processor count (dry passes unchanged when none are active).
3. Type CV, when patched, replaces the Type knob stepped value per slot and is acted on only when the stepped value changes; a type change flags that slot's pending prepare per the lifecycle contract above (slot passes dry in Serial/single modes and contributes nothing in Parallel until prepared).
4. Mix and Edit CVs compute effective normalized positions per sample from knob values plus their mode/amount-scaled CV contributions, clamped to 0–1, and are passed to the port processors.
5. Tempo (BPM knob or derived tempo clock BPM) is passed to all processors each block.
6. Master Level and Mute combine in one smoothed gain state: coefficient `clamp(sampleTime × 50, 0, 1)`, target from the copied FD16 GainDb mapping (−90 dB = 0 linear) multiplied by 0 when muted, initialised to target at construction/load/reset. Then Master Protection `10 × tanh(x/10)` per side when On. Non-finite samples become 0 before use and on outputs. All inputs are mono channel 1 only in v1 (polyphonic cables contribute channel 1; Tempo Clock Input channel 1 only).

## Single-Effect Modules (18)

One module per port effect type. Every single-effect module name is prefixed with Effects Mission; slugs remain the bare effect names:

| Module name | Slug | Edit 1 name | Edit 2 name | Tempo controls |
|---|---|---|---|---|
| Effects Mission Chorus/Flanger | ChorusFlanger | Speed | Depth | No |
| Effects Mission Phaser | Phaser | Speed | Depth | No |
| Effects Mission Ring Modulator | RingModulator | OSC Freq | Balance | No |
| Effects Mission Compressor | Compressor | Sensitivity | Attack | No |
| Effects Mission Decimator | Decimator | Frequency | Bit Depth | No |
| Effects Mission EQ | EQ | Low Gain | High Gain | No |
| Effects Mission Low Pass Filter | LowPassFilter | Cutoff | Resonance | No |
| Effects Mission High Pass Filter | HighPassFilter | Cutoff | Resonance | No |
| Effects Mission Reverb | Reverb | Time | Level | No |
| Effects Mission Modulation Delay | ModulationDelay | Time | Depth | Yes |
| Effects Mission Grain Shifter | GrainShifter | Speed | Balance | No |
| Effects Mission Talking Modulator | TalkingModulator | Formant | Offset | No |
| Effects Mission Pitch Shifter | PitchShifter | Pitch | Balance | No |
| Effects Mission Distortion | Distortion | Gain | Level | No |
| Effects Mission BPM Sync Delay | BpmSyncDelay | Time | Depth | Yes |
| Effects Mission Short Delay | ShortDelay | Time | Depth | No |
| Effects Mission Stutter | Stutter | Division | Length | Yes |
| Effects Mission Reverse | Reverse | Length | Mode | Yes |

### Single-Effect Normalised Defaults (locked)

Constructor defaults for singles, computed with the port's `actualToNormalized` helper from each spec's min/max/default. The multi module never loads these on switching; its reset positions are in Per-Slot Parameters above.

| Type | Edit 1 normalised default | Edit 2 normalised default | Edit 3 normalised default |
|---|---|---|---|
| Chorus/Flanger | 64/127 | 64/127 | — |
| Phaser | 64/127 | 64/127 | — |
| Ring Modulator | 64/127 | 64/127 | — |
| Compressor | 64/127 | 32/127 | — |
| Decimator | 64/127 | 64/127 | — |
| EQ | 0.5 | 0.5 | — |
| Low Pass Filter | 100/127 | 10/127 | — |
| High Pass Filter | 10/127 | 10/127 | — |
| Reverb | 64/127 | 64/127 | — |
| Modulation Delay | 32/127 | 64/127 | — |
| Grain Shifter | 0.5 | 64/127 | — |
| Talking Modulator | 64/127 | 0.5 | — |
| Pitch Shifter | 0.5 | 64/127 | — |
| Distortion | 64/127 | 64/127 | — |
| BPM Sync Delay | 32/127 | 64/127 | — |
| Short Delay | 32/127 | 64/127 | — |
| Stutter | 2/3 (step 2) | 64/127 | 1.0 |
| Reverse | 0.75 (step 6) | 0 | — |

### Single-Effect IDs (locked)

Generic shared-base IDs with per-module display names. Params: `MIX_PARAM` (name `Mix`), `EDIT1_PARAM` and `EDIT2_PARAM` (named with that effect's Edit 1/Edit 2 names, e.g. `Speed`, `Depth`), `EDIT3_PARAM` (Stutter only, name `Amount`), `MIX_CV_MODE_PARAM`, `MIX_CV_AMOUNT_PARAM`, `EDIT1_CV_MODE_PARAM`, `EDIT1_CV_AMOUNT_PARAM`, `EDIT2_CV_MODE_PARAM`, `EDIT2_CV_AMOUNT_PARAM` (CV names follow their target parameter, e.g. `Speed CV Mode`), and on tempo singles `BPM_PARAM` (name `BPM`) and `TEMPO_CLOCK_DIVISION_PARAM`. Inputs: `INPUT_LEFT`, `INPUT_RIGHT`, `MIX_CV_INPUT`, `EDIT1_CV_INPUT`, `EDIT2_CV_INPUT`, and `TEMPO_CLOCK_INPUT` (tempo singles only; Stutter Edit 3 has no CV input). Outputs: `OUTPUT_LEFT`, `OUTPUT_RIGHT`. All ports in every module use `PJ301MPort`. Slug-to-port mapping follows the singles table order above (ChorusFlanger = port type 0 through Reverse = port type 17).

### Shared Single-Effect Conventions

- **Parameters per module:** Mix, Edit 1, Edit 2 (named with that effect's own Edit names above), each with a CV input, mode switch, and amount knob using the shared CV system. Defaults: Mix 50%, Edits at that type's spec-default normalized positions, all CV modes Off at 100% amounts. Exception: the Stutter single additionally has an Edit 3 knob named `Amount` (default 100%, normalised 1.0) with no CV trio.
- **DSP formula:** output = `dry × (1 − Mix) + wet × Mix` with effective Mix sanitised to 0–1. Mix 0% is full dry bypass, not silence; singles have no output attenuator or mute.
- **Tempo singles only** (Modulation Delay, BPM Sync Delay, Stutter, Reverse) additionally have a BPM knob (30–300, default 120) and Tempo Clock Division selector (default 16ths) with the shared Tempo Clock Input.
- **Inputs:** Left Input, Right Input, Mix CV Input, Edit 1 CV Input (named with the effect's Edit 1 name, for example `Speed CV Input`), Edit 2 CV Input (Stutter's Edit 3 has no CV input), plus Tempo Clock Input on the four tempo singles. CV mode/amount params are named after their target parameter equivalently.
- **Counts:** standard singles 9 params / 5 inputs; tempo singles 11 params / 6 inputs (Reverse included); Stutter single 12 params / 6 inputs (extra Edit 3 knob). All singles have 2 outputs.
- **Outputs:** Left Output, Right Output.
- **No master section, protection switch, Type selector, or routing controls.** The fixed type is the module itself; Mix is a dry/wet blend (`dry × (1 − Mix) + wet × Mix`), so Mix 0% is full dry bypass, not silence, and singles deliberately have no output attenuator or mute. There is no custom JSON state.
- **Panel:** one uniform template targeting approximately 12 HP wide for all 18 singles, with per-module SVG label text for the effect name and its Edit parameter names. Tempo singles place BPM, Tempo Clock Input, and Tempo Clock Division in the same template positions on every module for consistency, present only on those four modules (reserved blank area on other modules is decided in the panel question). The Stutter single adds its Amount knob in the template's edit row area.

## Context Menu

EffectsMission and every single-effect module use only Rack's built-in menu items plus this module's own:

1. **Reset module to defaults**

There are no custom preset menus. Rack's built-in Preset menu provides user presets via Save As for every module in the package; no factory preset files ship in v1.

## Defaults Summary

- **EffectsMission:** Routing Serial; all slots Type Off, Mix 50%, Edits at reset positions; all CV modes Off at 100% amounts; BPM 120; Tempo Clock Division 16ths; Master Level 0 dB, Mute Off, Protection On
- **Singles:** Mix 50%; Edits at that type's spec-default normalized positions; CV modes Off at 100% amounts; tempo singles BPM 120 and Division 16ths

## Accessibility (RackAccess)

- Standard Rack widgets, params, ports, and menus only. No custom widgets and no lights.
- Explicit names throughout. Multi-effects slot controls are named by slot and parameter (`FX 1 Mix CV Mode`); single-effect Edit controls use each effect's own parameter names (`Speed`, `Depth`, `Cutoff`, `Resonance`, and so on) in the context of their module name.
- Tab order (EffectsMission): Left Input, Right Input, Routing, FX 1 complete (Type, Type CV Input, Mix, Mix CV Input/Mode/Amount, Edit 1, Edit 1 CV Input/Mode/Amount, Edit 2, Edit 2 CV Input/Mode/Amount), FX 2 complete, FX 3 complete, BPM, Tempo Clock Input, Tempo Clock Division, Master Level, Master Mute, Master Output Protection, Left Output, Right Output.
- Tab order (singles): Left Input, Right Input, Mix with CV trio, Edit 1 with CV trio, Edit 2 with CV trio, tempo controls where present, Left Output, Right Output.
- All parameters are MIDI-mappable via MIDI-Map and ConFlyp-compatible in every module.

## Not Included (Out of Scope for v1)

- Tempo-synced time-stretching, loop slicing, or sample playback (the port's effects only)
- Per-slot or per-module protection on singles (protection exists only on the multi-effects master)
- Factory preset files shipped in the package
- A swing parameter or tempo clock division beyond the tempo section defined above
