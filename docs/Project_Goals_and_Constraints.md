# Effects Mission - Project Goals and Constraints

## Goals

1. **RackAccess compatibility is first and foremost.** Every design decision must work with VoiceOver and standard Rack keyboard navigation.
2. **Accessibility, stability, reliability, and cross-machine compatibility** are required for every feature.
3. **Do not make changes that reduce accessibility, stability, or cross-machine compatibility.**
4. **Standard VCV widgets, params, ports, and menus only.** No custom widgets, no hidden gestures, no mouse-only interactions.
5. **Give params, ports, and menu items clear, specific names**, with real-unit readouts wherever a meaningful unit exists.
6. **Group related controls sensibly.** Keep functional groups contiguous in both panel layout and RackAccess tab order: per-slot groups in the multi-effects module, and Mix/Edit groups per single-effect module.
7. **Each module is a separate VCV plugin/module package.** Effects Mission is its own package (Warrior Audio Labs, EffectsMission) containing the multi-effects module and all 16 single-effect modules.
8. **Test builds: no build number in filename.** Do not package/install without user permission.
9. **No build is in progress until the user requests it.** These documents are the locked build specification. The shared port code already exists in the Electribe FX Rack Port project and is vendored, not reimplemented, during the build.

## Constraints

- **No mouse-only or hidden-gesture-only interactions** for important actions.
- **No custom control widgets.** Use CKSS, CKSSThree, RoundBlackKnob, RoundBlackSnapKnob, Trimpot where appropriate, and PJ301MPort.
- **All params must be MIDI-mappable** via standard Rack MIDI-Map and ConFlyp-compatible.
- **JSON save/load** for all persistent settings. All user settings in this plugin are parameters; there is no custom module JSON state beyond Rack's standard param persistence.
- **Reset behavior** must restore locked defaults consistently.
- **No audio-thread allocations.** Effect processor state is prepared at construction, sample-rate changes, and type changes handled on the UI side as documented in the shared port.
- **One port, one behaviour:** every effect algorithm comes from the vendored Electribe FX Rack Port snapshot. Effect specifications, ranges, defaults, tempo tables, buffer caps, and retrigger rules are defined in that project's documents and are not redefined here.
- **Panel accessibility over panel size.** Standard control sizes and spacing are non-negotiable. Panels grow rather than shrinking controls.

## Architecture Summary

- **EffectsMission (multi):** stereo in/out, three series/parallel/single-routable effect slots, per-slot Type (Off plus 18 types)/Mix/Edit 1/Edit 2/Edit 3 parameters (Edit 3 used by Stutter only, no CV trio), twelve CV inputs (Type direct stepped; Mix and both Edits with Crossfire-style mode and amount), BPM/tempo clock section, minimal master section.
- **Single-effect modules (18):** stereo in/out, Mix/Edit 1/Edit 2 with per-effect parameter names, Mix and Edit CV inputs with mode and amount, tempo controls only on Modulation Delay, BPM Sync Delay, Stutter, and Reverse. The Stutter single additionally has an Edit 3 (Amount) knob with no CV trio. No master section.
- **Shared port:** vendored `FxRackPort` v3 source (`kFxRackPortVersion = 3`, pinned and recorded in Module Specs). Consumers own tempo source selection and parameter quantities; the port owns algorithms and state.

## What Effects Mission Is Not

- Not a replacement for Sample Jockey's per-slot effect chains: Sample Jockey applies these algorithms inside sample slots, while Effects Mission is a standalone processor for live audio before or after other modules
- Not a mixer: the minimal master section only trims and protects the stereo output. There are no channel strips, sends, returns, or crossfaders
- Not a preset library in v1: no factory presets ship. Rack's built-in Preset menu Save As provides full-module user presets for every module in the package

## Alignment with Crossfire

- CV inputs for Mix and Edit parameters use the locked Crossfire CV system: Off ignores CV, Attenuator responds to positive CV only, Attenuverter responds to bipolar CV around the knob, amount scales depth, results clamp to each parameter's range
- Master gain stages use FD16 conventions: GainDb quantities -90 to +90 dB with -inf at minimum, smoothed level changes, tanh protection applied last
- Tempo Clock Input with Tempo Clock Division selector (default 16ths) follows the same derived-BPM rules as Crossfire and Sample Jockey, so one sequencer clock drives all modules consistently

## Alignment with the Electribe FX Rack Port

- Effect types, Edit ranges, defaults, units, tempo-note tables, buffer caps, and retrigger behaviour are defined in `/Users/studiomac/Documents/open code projects/Electribe FX Rack Port/docs/Effect_Specs.md` and `Effect_Detail.md`, derived from the Electribe FX JUCE project
- This plugin vendors a pinned snapshot of that port. Updating the port in this plugin is a deliberate re-vendor and retest, recorded in `docs/Module_Specs.md`
- Internal level scaling (0.2 in, 5 out around the port's ±1 calibration) is handled inside the port, so Rack-level audio behaviour is identical in the multi module and every single

## Alignment with Sample Jockey

- The same three-processor pattern appears in both modules, but configured differently: Sample Jockey selects processors per sample slot through its editor, while Effects Mission dedicates panel controls to its three slots because routing and live tweaking are its primary use
- Type CV behaviour (direct stepped replacement, change-only switching) is identical in both modules
