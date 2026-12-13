# Effects Mission - Implementation Plan

This plan implements `docs/Module_Specs.md` exactly, vendoring the shared port from `/Users/studiomac/Documents/open code projects/Electribe FX Rack Port/` at pinned v3 (`kFxRackPortVersion = 3`, recorded in Module Specs). Effect algorithms themselves are not reimplemented here.

## Phase 1: Project Scaffold

1. Create plugin project directory `Effects Mission/`.
2. Create `src/plugin.hpp`, `src/plugin.cpp` registering the multi-effects model in this phase (the 18 single registrations are added in Phase 4, for 19 models total).
3. Create `res/EffectsMission.svg` and `res/singles/*.svg` panel artwork (Phase 5).
4. Create `Makefile` following FD16 conventions, omitting the `presets` distributable entry in v1 (no factory presets ship).
5. Create `plugin.json`: slug `EffectsMission`, brand Warrior Audio Labs, version `1.0.0`, licence `GPL-3.0-or-later` (matching FD16, whose quantity classes are copied), 19 module entries with the names and slugs in `Module_Specs.md`, a template description per module (`<Effect name> effect from Effects Mission` for singles), and tag `Effect` on all modules.
6. Vendor the port: copy `FxRackPort.hpp` and `FxRackPort.cpp` from the shared project into `src/`, retaining provenance headers (`kFxRackPortVersion = 3` is already recorded in `docs/Module_Specs.md`; verify the vendored header matches).
7. Verify `make -j4 RACK_DIR="$HOME/Rack-SDK"` compiles with the multi-effects module only.

## Phase 2: Quantities and Registration

1. Copy FD16's `GainDbParamQuantity` (singles have no pan, so `PanParamQuantity` is not copied).
2. Add quantities: Type quantity (19 labels: Off plus 18 type names), Routing quantity (Serial/Parallel/FX 1 only/FX 2 only/FX 3 only), Tempo Clock Division quantity (Quarter/8ths/8th triplet/16ths/16th triplet/32nds/32nd triplet/64ths), and per-type Edit quantities that convert normalized positions to each spec's displayed range, unit, tempo-note label, or formant vowel using the port's conversion helpers, exactly per the locked suite Edit Quantity Table in `/Users/studiomac/Documents/open code projects/Sample Jockey/docs/Module_Specs.md` (real-world values; EQ −18 to +18 dB; tempo-note defaults display `1/16`; plain canonical only for multi Off/unused Edit 3). Effective-value displays (locked): Type, Mix, Edit, and BPM quantities are custom quantities reading per-sample/block effective snapshots stored in module state — effective type name while Type CV patched, effective Mix/Edit positions through the effective type's conversion while their CV is patched, derived BPM with ` (clock)` suffix while valid — with typed entries setting the underlying base knob values. Underlying params/MIDI/patch values are unchanged.
3. Register EffectsMission params/inputs/outputs per `Module_Specs.md`: 39 params (including per-slot Edit 3), 15 inputs, 2 outputs. Register each single with its Mix/Edit params named from its spec table (Stutter single additionally Edit 3 Amount), CV mode/amount params, and tempo params where applicable.

## Phase 3: EffectsMission DSP

1. State: three `FxProcessor` instances with per-slot tracked effective type, prepared type, and pending-prepare flag/desired type; tempo derivation state (last edge time, last interval, held derived BPM with validity while age ≤ twice the last interval); smoothed master gain state; effective-value snapshots per slot (effective type selector, effective Mix/Edit 1–3 normalised positions, effective BPM and derived-valid flag) updated during DSP for the custom quantities. Tracked types initialise unset/Off so patch load flags prepares for restored types on the first block.
2. Per sample: normalize stereo input (left duplication when only left patched, right fallback when only right patched); compute effective Type per slot (knob per sample, or Type CV stepped value read at the first sample of the block and held for the whole block, change-only application; patched = connected regardless of voltage, channel 1 only, non-finite sanitised to 0 V; pending flag holds latest desired type only, no debounce in v1); compute effective Mix/Edit normalized positions from knob plus Crossfire-style CV contributions; route audio by the Routing selector read once per block (Serial chain, Parallel sum scaled by the per-block called-processor count, or single slot; pending-prepare slots pass dry in Serial/single and contribute nothing in Parallel). For every called processor run, in order: `setTempo(effectiveBpm)`, `setParams(portType, edit1, edit2, edit3)` (Edit 3 stored for Stutter, else 0.5), `processSample`. A slot with a pending prepare passes dry and its processor is not called; bypassed/Off processors are not called and freeze state. `setType` and `retrigger()` are never called. Apply smoothed Master Level/Mute gain; apply Protection last; sanitize outputs.
3. Type changes detected from the effective type value (knob any sample, Type CV once per block on stepped change) set the slot's pending-prepare flag only — never allocate or reset on the audio thread. Widget `step()` drains flags under the data lock via `prepare(desiredType, sampleRate)` (allocate + reset that processor), after which calls resume at the prepared type. Singles prepare their fixed type at construction and reprepare on sample-rate change via the same pending drain, keeping previous buffers until drained.
4. Tempo derivation implements the locked suite state machine in `Module_Specs.md` (Schmitt channel-1 edges measured per sample; first edge time-only; held derived BPM = clamp(60 / (interval × pulsesPerBeat), 30, 300) with pulsesPerBeat table 1, 2, 3, 4, 6, 8, 12, 16; valid while age ≤ twice the last interval; gap intervals longer than twice the previous discarded; division changes recompute from the last interval; unpatch/reset clear derived state). Pass the effective BPM to all called processors every block via `setTempo`.

## Phase 4: Single-Effect Modules

1. Implement one shared single-effect module base (input normalization, Mix/Edit CV computation, tempo section where present, processor wiring) parameterized by its fixed port type index and Edit names. Constructor Edit defaults come from the locked Single-Effect Normalised Defaults table in `Module_Specs.md` (via the port's `actualToNormalized`); the Stutter single adds its Edit 3 Amount knob at normalised default 1.0 with no CV trio.
2. Generate 18 model registrations from the spec table in `Module_Specs.md`, each with a `createModel` entry using the shared widget class with per-module label text.
3. Generate the 18 panel SVGs from one template with the module name and Edit parameter names substituted, keeping widget coordinates identical across singles so tab order and muscle memory transfer between them (Stutter single adds its Amount knob; tempo singles populate the reserved tempo positions).

## Phase 5: Widget and Panel Layout

1. EffectsMission widget: screws at four corners; tab order exactly as in `Module_Specs.md`; three slot sections with Type, Mix, Edit 1, Edit 2, Edit 3 knobs, four CV jacks per slot, and CV mode switches with amount knobs beside their CV jacks; Routing knob in the input/routing area; tempo section (BPM knob, Tempo Clock Input, Tempo Clock Division knob); master section (Level, Mute, Protection); stereo inputs at the top and outputs at the bottom of the signal path area.
2. Singles widgets from the shared template: stereo inputs, Mix/Edit knobs with named labels and their CV jacks with mode switches and amount knobs (Stutter single adds its Amount knob in the edit-row area), tempo controls on the four tempo singles only with the tempo template positions reserved blank on all other singles so coordinates stay identical, stereo outputs. Four corner screws on every module including singles.
3. Panels target approximately 24 HP (EffectsMission) and 12 HP (singles) at standard 3U height and standard control sizes with at least 2 mm clear between footprints. SVG coordinates must match code positions. Grow to the next whole HP rather than shrinking controls, and record final exact widths in `Module_Specs.md` after drawing.

## Phase 6: Context Menu and Reset

1. EffectsMission and singles append only **Reset module to defaults**, wrapped in `history::ModuleChange` following FD16's pattern.
2. No custom JSON state exists in any module: Rack param persistence covers every stored setting. `onReset` is mandatory in every module: call the Rack base implementation first (parameter defaults), then clear runtime state — multi tracked types reset unset with pending prepares flagged at Off, tempo derivation cleared, master smoothed state initialised to its default target, snapshots reset; singles flag a reprepare of their fixed type and tempo singles clear tempo state. Mark Master Output Protection non-randomisable; all other params keep Rack-default randomise behaviour.
3. Rack's built-in Preset menu (Save As/Load) works unmodified for every module; do not add custom preset menu items.

## Phase 7: Debug and Stability Sweep

- No audio-thread allocations. Port buffers are prepared at construction, sample-rate changes, and type changes handled as documented in the port; type CV changes only reset existing processor state.
- Parallel routing gain staging verified: summed active processors divided by active count, plus processor Mix blending, cannot exceed sane levels before master protection.
- Every CV result, stepped Type CV value, tempo derivation, and param value clamped before use; outputs sanitized every sample in every module.
- Type CV with audio-rate noise sources cannot thrash processor resets: stepped values are sampled per block and acted on only on change.
- Mono-left normalization verified for left-only, right-only, stereo, and unpatched inputs on every module.

## Phase 8: Accessibility Review

- Tab order matches `Module_Specs.md` exactly in EffectsMission and in every single (shared template), with per-slot and per-parameter groups contiguous.
- Edit quantities display real units, tempo-note labels, cents, dB, and formant vowels per type, never bare normalized numbers.
- All parameters are standard Rack params: MIDI-mappable via MIDI-Map and ConFlyp-compatible in all 19 modules.
- No lights, meters, or visual-only state. Routing and type selections are named snap-knob values readable by VoiceOver.

## Phase 9: Compile and Test Build

1. `make -j4 RACK_DIR="$HOME/Rack-SDK"` - verify clean compile of all 19 modules.
2. `make dist RACK_DIR="$HOME/Rack-SDK"` - create test build.
3. Package and install only with user permission. No build number in test-build filenames.

## Estimated Counts

- **EffectsMission:** 39 params, 15 inputs, 2 outputs.
- **Each single:** 9 params and 5 inputs (11 params and 6 inputs for tempo singles Modulation Delay, BPM Sync Delay, and Reverse; 12 params and 6 inputs for the Stutter tempo single with its Edit 3 knob), 2 outputs.

## Files to Create

- `Effects Mission/src/EffectsMission.cpp` - multi-effects module + widget
- `Effects Mission/src/FxRackPort.hpp`, `Effects Mission/src/FxRackPort.cpp` - vendored shared port v3 (pinned, `kFxRackPortVersion = 3`)
- `Effects Mission/src/SingleEffect.cpp` - shared single-effect module base and 18 registrations
- `Effects Mission/src/plugin.cpp`, `Effects Mission/src/plugin.hpp`
- `Effects Mission/res/EffectsMission.svg`, `Effects Mission/res/singles/*.svg`
- `Effects Mission/Makefile`
- `Effects Mission/plugin.json`

## Testing Checklist

- [ ] Plugin loads in VCV Rack with all 19 modules visible in the browser
- [ ] EffectsMission defaults: Serial routing, all slots Off pass-through sounds identical to input, BPM 120, Master 0 dB/Mute Off/Protection On
- [ ] Each slot's 19 type positions select the correct port algorithm (including Stutter and Reverse), with Edit quantities redisplaying per-type ranges, units, and tempo labels
- [ ] Serial, Parallel (including level scaling by active count), and each single-slot routing mode behave as specified, including all-Off pass-through in every mode
- [ ] Type CV stepped voltages select types audibly per zone, hold steady types under steady CV, and reset processors only on change
- [ ] Mix/Edit CV modes Off, Attenuator (positive only), and Attenuverter (bipolar) behave per the Crossfire formulas at several amount settings
- [ ] Tempo Clock Input at 16ths default reads correct BPM from sequencer clocks; Quarter setting reads quarter-note clocks correctly; unpatched falls back to the BPM knob
- [ ] Master Level reaches silence at -inf, Mute silences, Protection catches boosted peaks last, in both routing extremes
- [ ] Mono-left and right-only input normalization works on EffectsMission and every single
- [ ] Each single module passes its effect with correctly named Edit controls, CVs, and (where present) tempo controls, and bypasses cleanly at Mix 0%
- [ ] Buffer-cap switch Chorus/Flanger to Modulation Delay (and to Reverse) reprepares safely on the UI thread with dry gap only in the multi module; sample-rate change reprepares with no crash
- [ ] Patch load with non-Off types flags prepares on first block and starts dry until drained; Reset clears tails and tracked types so re-selecting the same type reprepares; Randomize cannot change Master Output Protection and cannot select invalid types
- [ ] Tempo first pulse, timeout fallback at twice the last interval, division-change recompute, gap discard, and out-of-range clock clamping behave per the locked state machine; derived BPM displays with `(clock)` suffix only while valid
- [ ] Type CV at exact zone boundaries and centres selects the documented types; Parallel with a Mix 0% active slot halves as specified; polyphonic cables contribute channel 1 only
- [ ] Edit quantity readout follows the effective type while Type CV overrides the knob, and effective Mix/Edit/BPM displays match sounding values with static CV/tempo clock patched
- [ ] RackAccess and ConFlyp tested on duplicate-name singles (for example Phaser versus Chorus/Flanger `Speed`), not only representative modules
- [ ] Patch save/load and Rack Reset restore all defaults
- [ ] RackAccess tabs in locked order in EffectsMission and in a single, reads all named values including tempo labels and formant vowels
- [ ] MIDI-Map can map all parameters and ConFlyp can target all parameters by name in representative modules
