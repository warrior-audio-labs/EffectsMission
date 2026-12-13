# Effects Mission - Accessibility Notes (RackAccess)

## Core Principles

- Standard VCV widgets, params, ports, and menus only. No custom widgets, no lights, and no visual-only state.
- No mouse-only or hidden-gesture-only interactions for important actions.
- All params must be readable by VoiceOver via RackAccess.
- All params must be MIDI-mappable via standard Rack MIDI-Map and ConFlyp-compatible.
- Clear, specific names for every param, port, and menu item, with real-unit readouts wherever a meaningful unit exists.
- Contiguous functional groups in panel layout and RackAccess tab order.

## Control Naming Convention

- EffectsMission slots: `FX 1 Type`, `FX 1 Type CV Input`, `FX 1 Mix`, `FX 1 Mix CV Input`, `FX 1 Mix CV Mode`, `FX 1 Mix CV Amount`, `FX 1 Edit 1`, and equivalents for FX 2 and FX 3
- Routing and tempo: `Routing`, `BPM`, `Tempo Clock Input`, `Tempo Clock Division`
- Master: `Master Level`, `Master Mute`, `Master Output Protection`
- Inputs and outputs: `Left Input`, `Right Input`, `Left Output`, `Right Output`
- Singles: parameter names use each effect's own Edit names from the shared port specifications — for example a Phaser single exposes `Mix`, `Speed`, and `Depth`, with CVs named `Mix CV Input`, `Speed CV Input`, and `Depth CV Input`. The module name in RackAccess context identifies which effect's Speed is being edited.

## Tab Order Groups

**EffectsMission:**

1. Stereo Inputs: Left Input, Right Input
2. Routing selector
3. FX Slot 1 complete: Type, Type CV Input, Mix, Mix CV Input, Mix CV Mode, Mix CV Amount, Edit 1, Edit 1 CV Input, Edit 1 CV Mode, Edit 1 CV Amount, Edit 2, Edit 2 CV Input, Edit 2 CV Mode, Edit 2 CV Amount
4. FX Slot 2 complete, FX Slot 3 complete, in the same internal order
5. Tempo section: BPM, Tempo Clock Input, Tempo Clock Division
6. Master section: Master Level, Master Mute, Master Output Protection
7. Stereo Outputs: Left Output, Right Output

**Single-effect modules:** Left Input, Right Input, Mix with CV trio, Edit 1 with CV trio, Edit 2 with CV trio (Stutter single: Edit 3 Amount knob after Edit 2, no CV trio), tempo controls where present (BPM, Tempo Clock Input, Tempo Clock Division), Left Output, Right Output.

## Value Readouts

- Type selectors display effect type names, including Off.
- Edit quantities display each type's real-world values from the vendored port algorithm (Hz, Q, ms, samples/bits, dB for EQ at −18 to +18 dB, cents for Pitch, tempo-note labels `1/64` through `1/1` for note-value parameters with defaults displaying `1/16`, vowel-plus-value for Talking Modulator formant, beats for Stutter/Reverse). Conversions follow the locked suite Edit Quantity Table cited in `Module_Specs.md`. In the multi module, Edit quantities display a plain canonical 0–127 number only while the effective type is Off (or Edit 3 is unused).
- Tempo Clock Division displays named pulse groupings (Quarter, 8ths, 16ths, and so on), defaulting to 16ths so ordinary sequencer clocks need no setting.
- CV mode switches display Off, Attenuator, and Attenuverter, identical to Crossfire, and amount knobs display percentages.
- Effective values: while CV or a tempo clock overrides a knob, the corresponding quantity displays the effective sounding value from the module snapshot — effective type name under Type CV, effective Mix/Edit values under their CVs (momentary with a moving CV), and derived BPM with a `(clock)` suffix while a derived tempo is valid. Typed entries set the underlying knob values. Displays are pull-only on query.

## Context Menu Accessibility

The only module-added menu item in every module is:

- `Reset module to defaults`

Rack's built-in Preset menu provides Load/Save As user presets for every module in the package. There are no custom preset menus, routing menus, or hidden tempo menus; routing and type selection are named panel params.

## MIDI and ConFlyp Compatibility

- All parameters in all 19 modules are standard Rack params, automatically MIDI-mappable via MIDI-Map.
- ConFlyp can target any parameter by its clear, specific name, including per-slot Type, Mix, and Edit controls and every CV mode and amount.
- Type CV inputs accept stepped voltage from sequencers or sample-and-hold sources for live type switching, in addition to knob and MIDI control of types.

## No Visual-Only Information

- There are no lights, meters, or displays. Routing mode, effect types, tempo settings, and protection state are all named parameter values.
- Panel artwork labels are supplementary. Every control's identity is carried by its parameter or port name in RackAccess tab order.

## What Is NOT Accessibility-Friendly (Avoided)

- Generic Edit knobs with no per-type units or labels in single-effect modules
- Hidden routing gestures or drag-only chain editing
- CV inputs with no attenuation control where full-range modulation would be unusable
- Normalized 0 to 1 readouts where a real unit, tempo label, or named value exists
- Shrinking controls or hiding slot sections to fit a narrower panel
- Per-module custom preset systems duplicating Rack's built-in Preset menu
