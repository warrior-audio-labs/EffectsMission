#include "plugin.hpp"
#include "EffectsMissionCommon.hpp"
#include <algorithm>
#include <cmath>
#include <mutex>

struct EffectsMission : Module {
	static constexpr int SLOTS = 3;
	static constexpr int ROUTING_PARAM = 0;
	static constexpr int BPM_PARAM = 1;
	static constexpr int TEMPO_CLOCK_DIVISION_PARAM = 2;

	enum SlotParam {
		FX_TYPE = 0, FX_MIX, FX_MIX_CV_MODE, FX_MIX_CV_AMOUNT,
		FX_EDIT1, FX_EDIT1_CV_MODE, FX_EDIT1_CV_AMOUNT,
		FX_EDIT2, FX_EDIT2_CV_MODE, FX_EDIT2_CV_AMOUNT,
		FX_EDIT3, FX_PARAM_COUNT
	};
	static constexpr int SLOT_PARAMS_BASE = 3;
	static constexpr int MASTER_LEVEL_PARAM = SLOT_PARAMS_BASE + SLOTS * FX_PARAM_COUNT;
	static constexpr int MASTER_MUTE_PARAM = MASTER_LEVEL_PARAM + 1;
	static constexpr int MASTER_PROTECTION_PARAM = MASTER_LEVEL_PARAM + 2;
	static constexpr int MASTER_BYPASS_PARAM = MASTER_LEVEL_PARAM + 3;
	// Focused editor (alias) params - UI uses these; they sync to selected slot's real params.
	static constexpr int SELECTED_EFFECT_PARAM = MASTER_LEVEL_PARAM + 4;
	static constexpr int EDITOR_FX_TYPE_PARAM = MASTER_LEVEL_PARAM + 5;
	static constexpr int EDITOR_FX_MIX_PARAM = MASTER_LEVEL_PARAM + 6;
	static constexpr int EDITOR_FX_MIX_CV_MODE_PARAM = MASTER_LEVEL_PARAM + 7;
	static constexpr int EDITOR_FX_MIX_CV_AMOUNT_PARAM = MASTER_LEVEL_PARAM + 8;
	static constexpr int EDITOR_FX_EDIT1_PARAM = MASTER_LEVEL_PARAM + 9;
	static constexpr int EDITOR_FX_EDIT1_CV_MODE_PARAM = MASTER_LEVEL_PARAM + 10;
	static constexpr int EDITOR_FX_EDIT1_CV_AMOUNT_PARAM = MASTER_LEVEL_PARAM + 11;
	static constexpr int EDITOR_FX_EDIT2_PARAM = MASTER_LEVEL_PARAM + 12;
	static constexpr int EDITOR_FX_EDIT2_CV_MODE_PARAM = MASTER_LEVEL_PARAM + 13;
	static constexpr int EDITOR_FX_EDIT2_CV_AMOUNT_PARAM = MASTER_LEVEL_PARAM + 14;
	static constexpr int EDITOR_FX_EDIT3_PARAM = MASTER_LEVEL_PARAM + 15;
	static constexpr int PARAMS_LEN = MASTER_LEVEL_PARAM + 16;

	static constexpr int fxParamId(int s, int p) {
		return SLOT_PARAMS_BASE + s * FX_PARAM_COUNT + p;
	}

	enum SlotInput { FX_TYPE_CV = 0, FX_MIX_CV, FX_EDIT1_CV, FX_EDIT2_CV, FX_INPUT_COUNT };
	static constexpr int INPUT_LEFT = 0;
	static constexpr int INPUT_RIGHT = 1;
	static constexpr int SLOT_INPUTS_BASE = 2;
	static constexpr int TEMPO_CLOCK_INPUT = SLOT_INPUTS_BASE + SLOTS * FX_INPUT_COUNT;
	static constexpr int INPUTS_LEN = TEMPO_CLOCK_INPUT + 1;

	static constexpr int fxInputId(int s, int i) {
		return SLOT_INPUTS_BASE + s * FX_INPUT_COUNT + i;
	}

	enum OutputId { OUTPUT_LEFT = 0, OUTPUT_RIGHT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	struct SlotSnapshot {
		int effType = 0;
		float effMix = 0.5f;
		float effE1 = 64.f / 127.f;
		float effE2 = 64.f / 127.f;
		float effE3 = 0.5f;
	};
	SlotSnapshot snapshots[SLOTS];
	bool derivedValidSnapshot = false;
	double heldBpmSnapshot = 120.0;

	efxrack::FxProcessor processors[SLOTS];
	int preparedPort[SLOTS] = {0, 0, 0};
	bool pendingPrepare[SLOTS] = {false, false, false};
	int desiredPort[SLOTS] = {0, 0, 0};
	int trackedType[SLOTS] = {-1, -1, -1};

	FxTempoTracker tempo;
	dsp::SchmittTrigger tempoTrigger;
	int lastTempoDivision = -1;
	double time = 0.0;
	float masterGainSmooth = 1.f;

	std::recursive_mutex dataMutex;

	double quantitySampleRate() const {
		return (APP && APP->engine) ? (double) APP->engine->getSampleRate() : 44100.0;
	}
	float paramVal(int id) {
		return fxSanitize(params[id].getValue());
	}

	// Effective-value quantities (locked): displays read module snapshots
	// while CV/tempo overrides are patched; typed entries set base knobs.
	struct BpmQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<EffectsMission*>(module);
			if (!m)
				return string::f("%d BPM", (int) std::lround(fxSanitize(getValue())));
			std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
			if (m->derivedValidSnapshot)
				return string::f("%d BPM (clock)", (int) std::lround(m->heldBpmSnapshot));
			return string::f("%d BPM", (int) std::lround(fxSanitize(getValue())));
		}
		float getDisplayValue() override {
			auto* m = dynamic_cast<EffectsMission*>(module);
			if (!m)
				return fxSanitize(getValue());
			std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
			return m->derivedValidSnapshot ? (float) m->heldBpmSnapshot : fxSanitize(getValue());
		}
		void setDisplayValue(float displayValue) override {
			setValue(fxClamp(fxSanitize(displayValue), 30.f, 300.f));
		}
	};

	struct TypeQuantity : ParamQuantity {
		int slot() const {
			return fxClampi((paramId - SLOT_PARAMS_BASE) / FX_PARAM_COUNT, 0, 2);
		}
		int effectiveSelector() {
			auto* m = dynamic_cast<EffectsMission*>(module);
			if (!m)
				return fxClampi((int) std::round(fxSanitize(getValue())), 0, 18);
			std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
			int s = slot();
			if (m->inputs[fxInputId(s, FX_TYPE_CV)].isConnected())
				return fxClampi(m->snapshots[s].effType, 0, 18);
			return fxClampi((int) std::round(m->paramVal(fxParamId(s, FX_TYPE))), 0, 18);
		}
		std::string getDisplayValueString() override {
			return fxTypeName(effectiveSelector());
		}
		float getDisplayValue() override {
			return (float) effectiveSelector();
		}
		void setDisplayValue(float displayValue) override {
			setValue(fxClamp(fxSanitize(displayValue), 0.f, 18.f));
		}
	};

	struct MixQuantity : ParamQuantity {
		int slot() const {
			return fxClampi((paramId - SLOT_PARAMS_BASE) / FX_PARAM_COUNT, 0, 2);
		}
		float displayPos() {
			auto* m = dynamic_cast<EffectsMission*>(module);
			if (!m)
				return fxClamp(fxSanitize(getValue()), 0.f, 1.f);
			std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
			int s = slot();
			if (m->inputs[fxInputId(s, FX_MIX_CV)].isConnected())
				return fxClamp(m->snapshots[s].effMix, 0.f, 1.f);
			return fxClamp(m->paramVal(fxParamId(s, FX_MIX)), 0.f, 1.f);
		}
		std::string getDisplayValueString() override {
			return fxPct(displayPos());
		}
		float getDisplayValue() override {
			return displayPos() * 100.f;
		}
		void setDisplayValue(float displayValue) override {
			setValue(fxClamp(fxSanitize(displayValue) / 100.f, 0.f, 1.f));
		}
	};

	struct EditQuantity : ParamQuantity {
		int slot() const {
			return fxClampi((paramId - SLOT_PARAMS_BASE) / FX_PARAM_COUNT, 0, 2);
		}
		int editIndex() const {
			int off = (paramId - SLOT_PARAMS_BASE) % FX_PARAM_COUNT;
			if (off == FX_EDIT1)
				return 0;
			if (off == FX_EDIT2)
				return 1;
			return 2;
		}
		int cvInputIdFor(int s) {
			int e = editIndex();
			if (e == 0)
				return fxInputId(s, FX_EDIT1_CV);
			if (e == 1)
				return fxInputId(s, FX_EDIT2_CV);
			return -1;
		}
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<EffectsMission*>(module);
			if (!m)
				return string::f("%d", (int) std::lround(fxClamp(fxSanitize(getValue()), 0.f, 1.f) * 127.f));
			std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
			int s = slot();
			int e = editIndex();
			int sel = m->inputs[fxInputId(s, FX_TYPE_CV)].isConnected()
				? fxClampi(m->snapshots[s].effType, 0, 18)
				: fxClampi((int) std::round(m->paramVal(fxParamId(s, FX_TYPE))), 0, 18);
			float pos = fxClamp(m->paramVal(paramId), 0.f, 1.f);
			int cvIn = cvInputIdFor(s);
			if (cvIn >= 0 && m->inputs[cvIn].isConnected()) {
				pos = e == 0 ? m->snapshots[s].effE1 : m->snapshots[s].effE2;
			}
			return formatFxEdit(sel, e, pos, m->quantitySampleRate());
		}
		float getDisplayValue() override {
			auto* m = dynamic_cast<EffectsMission*>(module);
			if (!m)
				return fxClamp(fxSanitize(getValue()), 0.f, 1.f) * 127.f;
			std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
			int s = slot();
			int e = editIndex();
			int sel = m->inputs[fxInputId(s, FX_TYPE_CV)].isConnected()
				? fxClampi(m->snapshots[s].effType, 0, 18)
				: fxClampi((int) std::round(m->paramVal(fxParamId(s, FX_TYPE))), 0, 18);
			float pos = fxClamp(m->paramVal(paramId), 0.f, 1.f);
			int cvIn = cvInputIdFor(s);
			if (cvIn >= 0 && m->inputs[cvIn].isConnected()) {
				pos = e == 0 ? m->snapshots[s].effE1 : m->snapshots[s].effE2;
			}
			return fxEditDisplayValue(sel, e, pos, m->quantitySampleRate());
		}
		void setDisplayValue(float displayValue) override {
			auto* m = dynamic_cast<EffectsMission*>(module);
			int sel = 0;
			double sr = 44100.0;
			if (m) {
				std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
				int s = slot();
				sel = m->inputs[fxInputId(s, FX_TYPE_CV)].isConnected()
					? fxClampi(m->snapshots[s].effType, 0, 18)
					: fxClampi((int) std::round(m->paramVal(fxParamId(s, FX_TYPE))), 0, 18);
				sr = m->quantitySampleRate();
			}
			setValue(fxEditNormalizedFromDisplay(sel, editIndex(), displayValue, sr));
		}
	};

	EffectsMission() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

		configSwitch(ROUTING_PARAM, 0.f, 4.f, 0.f, "Routing", {"Serial", "Parallel", "FX 1 only", "FX 2 only", "FX 3 only"});
		paramQuantities[ROUTING_PARAM]->snapEnabled = true;
		configParam<BpmQuantity>(BPM_PARAM, 30.f, 300.f, 120.f, "BPM");
		paramQuantities[BPM_PARAM]->snapEnabled = true;
		configSwitch(TEMPO_CLOCK_DIVISION_PARAM, 0.f, 7.f, 3.f, "Tempo Clock Division", {"Quarter", "8ths", "8th triplet", "16ths", "16th triplet", "32nds", "32nd triplet", "64ths"});
		paramQuantities[TEMPO_CLOCK_DIVISION_PARAM]->snapEnabled = true;

		float editDefault = 64.f / 127.f;
		for (int s = 0; s < SLOTS; s++) {
			int n = s + 1;
			configParam<TypeQuantity>(fxParamId(s, FX_TYPE), 0.f, 18.f, 0.f, string::f("FX %d Type", n));
			paramQuantities[fxParamId(s, FX_TYPE)]->snapEnabled = true;
			configParam<MixQuantity>(fxParamId(s, FX_MIX), 0.f, 1.f, 0.5f, string::f("FX %d Mix", n));
			configSwitch(fxParamId(s, FX_MIX_CV_MODE), 0.f, 2.f, 0.f, string::f("FX %d Mix CV Mode", n), {"Off", "Attenuator", "Attenuverter"});
			configParam(fxParamId(s, FX_MIX_CV_AMOUNT), 0.f, 1.f, 1.f, string::f("FX %d Mix CV Amount", n), "%", 0.f, 100.f);
			configParam<EditQuantity>(fxParamId(s, FX_EDIT1), 0.f, 1.f, editDefault, string::f("FX %d Edit 1", n));
			configSwitch(fxParamId(s, FX_EDIT1_CV_MODE), 0.f, 2.f, 0.f, string::f("FX %d Edit 1 CV Mode", n), {"Off", "Attenuator", "Attenuverter"});
			configParam(fxParamId(s, FX_EDIT1_CV_AMOUNT), 0.f, 1.f, 1.f, string::f("FX %d Edit 1 CV Amount", n), "%", 0.f, 100.f);
			configParam<EditQuantity>(fxParamId(s, FX_EDIT2), 0.f, 1.f, editDefault, string::f("FX %d Edit 2", n));
			configSwitch(fxParamId(s, FX_EDIT2_CV_MODE), 0.f, 2.f, 0.f, string::f("FX %d Edit 2 CV Mode", n), {"Off", "Attenuator", "Attenuverter"});
			configParam(fxParamId(s, FX_EDIT2_CV_AMOUNT), 0.f, 1.f, 1.f, string::f("FX %d Edit 2 CV Amount", n), "%", 0.f, 100.f);
			configParam<EditQuantity>(fxParamId(s, FX_EDIT3), 0.f, 1.f, 0.5f, string::f("FX %d Edit 3", n));

			configInput(fxInputId(s, FX_TYPE_CV), string::f("FX %d Type CV Input", n));
			configInput(fxInputId(s, FX_MIX_CV), string::f("FX %d Mix CV Input", n));
			configInput(fxInputId(s, FX_EDIT1_CV), string::f("FX %d Edit 1 CV Input", n));
			configInput(fxInputId(s, FX_EDIT2_CV), string::f("FX %d Edit 2 CV Input", n));
		}

		configParam<FxGainDbParamQuantity>(MASTER_LEVEL_PARAM, -90.f, 90.f, 0.f, "Master Level");
		configSwitch(MASTER_MUTE_PARAM, 0.f, 1.f, 0.f, "Master Mute", {"Off", "On"});
		configSwitch(MASTER_PROTECTION_PARAM, 0.f, 1.f, 1.f, "Master Output Protection", {"Off", "On"});
		configSwitch(MASTER_BYPASS_PARAM, 0.f, 1.f, 0.f, "Bypass", {"Off", "On"});
		paramQuantities[MASTER_PROTECTION_PARAM]->randomizeEnabled = false;

		configSwitch(SELECTED_EFFECT_PARAM, 0.f, 2.f, 0.f, "Selected Effect", {"Effect 1", "Effect 2", "Effect 3"});
		paramQuantities[SELECTED_EFFECT_PARAM]->snapEnabled = true;
		configParam(EDITOR_FX_TYPE_PARAM, 0.f, 18.f, 0.f, "Selected Effect Type");
		paramQuantities[EDITOR_FX_TYPE_PARAM]->snapEnabled = true;
		configParam(EDITOR_FX_MIX_PARAM, 0.f, 1.f, 0.5f, "Selected Effect Mix", "%", 0.f, 100.f);
		configSwitch(EDITOR_FX_MIX_CV_MODE_PARAM, 0.f, 2.f, 0.f, "Selected Effect Mix CV Mode", {"Off", "Attenuator", "Attenuverter"});
		configParam(EDITOR_FX_MIX_CV_AMOUNT_PARAM, 0.f, 1.f, 1.f, "Selected Effect Mix CV Amount", "%", 0.f, 100.f);
		configParam(EDITOR_FX_EDIT1_PARAM, 0.f, 1.f, editDefault, "Selected Effect Edit 1");
		configSwitch(EDITOR_FX_EDIT1_CV_MODE_PARAM, 0.f, 2.f, 0.f, "Selected Effect Edit 1 CV Mode", {"Off", "Attenuator", "Attenuverter"});
		configParam(EDITOR_FX_EDIT1_CV_AMOUNT_PARAM, 0.f, 1.f, 1.f, "Selected Effect Edit 1 CV Amount", "%", 0.f, 100.f);
		configParam(EDITOR_FX_EDIT2_PARAM, 0.f, 1.f, editDefault, "Selected Effect Edit 2");
		configSwitch(EDITOR_FX_EDIT2_CV_MODE_PARAM, 0.f, 2.f, 0.f, "Selected Effect Edit 2 CV Mode", {"Off", "Attenuator", "Attenuverter"});
		configParam(EDITOR_FX_EDIT2_CV_AMOUNT_PARAM, 0.f, 1.f, 1.f, "Selected Effect Edit 2 CV Amount", "%", 0.f, 100.f);
		configParam(EDITOR_FX_EDIT3_PARAM, 0.f, 1.f, 0.5f, "Selected Effect Edit 3");

		configInput(INPUT_LEFT, "Left Input");
		configInput(INPUT_RIGHT, "Right Input");
		configInput(TEMPO_CLOCK_INPUT, "Tempo Clock Input");
		configOutput(OUTPUT_LEFT, "Left Output");
		configOutput(OUTPUT_RIGHT, "Right Output");

		for (int s = 0; s < SLOTS; s++) {
			processors[s].prepare(efxrack::FX_ChorusFlanger, 44100.0);
			preparedPort[s] = efxrack::FX_ChorusFlanger;
			desiredPort[s] = efxrack::FX_ChorusFlanger;
			pendingPrepare[s] = false;
			trackedType[s] = -1;
		}
		resetSnapshotsLocked();
		masterGainSmooth = masterGainTarget();
	}

	float masterGainTarget() {
		bool muted = paramVal(MASTER_MUTE_PARAM) > 0.5f;
		return muted ? 0.f : fxDbToLinear(paramVal(MASTER_LEVEL_PARAM));
	}

	int selectedEffect() {
		return fxClampi((int) std::round(paramVal(SELECTED_EFFECT_PARAM)), 0, SLOTS - 1);
	}

	int lastSelectedEffect = -1;
	float lastEditorVals[11] = {NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN};

	void loadEditorFromSlot(int s) {
		s = fxClampi(s, 0, SLOTS - 1);
		params[EDITOR_FX_TYPE_PARAM].setValue(paramVal(fxParamId(s, FX_TYPE)));
		params[EDITOR_FX_MIX_PARAM].setValue(paramVal(fxParamId(s, FX_MIX)));
		params[EDITOR_FX_MIX_CV_MODE_PARAM].setValue(paramVal(fxParamId(s, FX_MIX_CV_MODE)));
		params[EDITOR_FX_MIX_CV_AMOUNT_PARAM].setValue(paramVal(fxParamId(s, FX_MIX_CV_AMOUNT)));
		params[EDITOR_FX_EDIT1_PARAM].setValue(paramVal(fxParamId(s, FX_EDIT1)));
		params[EDITOR_FX_EDIT1_CV_MODE_PARAM].setValue(paramVal(fxParamId(s, FX_EDIT1_CV_MODE)));
		params[EDITOR_FX_EDIT1_CV_AMOUNT_PARAM].setValue(paramVal(fxParamId(s, FX_EDIT1_CV_AMOUNT)));
		params[EDITOR_FX_EDIT2_PARAM].setValue(paramVal(fxParamId(s, FX_EDIT2)));
		params[EDITOR_FX_EDIT2_CV_MODE_PARAM].setValue(paramVal(fxParamId(s, FX_EDIT2_CV_MODE)));
		params[EDITOR_FX_EDIT2_CV_AMOUNT_PARAM].setValue(paramVal(fxParamId(s, FX_EDIT2_CV_AMOUNT)));
		params[EDITOR_FX_EDIT3_PARAM].setValue(paramVal(fxParamId(s, FX_EDIT3)));
		storeEditorSnapshot();
	}

	void storeEditorSnapshot() {
		lastEditorVals[0] = paramVal(EDITOR_FX_TYPE_PARAM);
		lastEditorVals[1] = paramVal(EDITOR_FX_MIX_PARAM);
		lastEditorVals[2] = paramVal(EDITOR_FX_MIX_CV_MODE_PARAM);
		lastEditorVals[3] = paramVal(EDITOR_FX_MIX_CV_AMOUNT_PARAM);
		lastEditorVals[4] = paramVal(EDITOR_FX_EDIT1_PARAM);
		lastEditorVals[5] = paramVal(EDITOR_FX_EDIT1_CV_MODE_PARAM);
		lastEditorVals[6] = paramVal(EDITOR_FX_EDIT1_CV_AMOUNT_PARAM);
		lastEditorVals[7] = paramVal(EDITOR_FX_EDIT2_PARAM);
		lastEditorVals[8] = paramVal(EDITOR_FX_EDIT2_CV_MODE_PARAM);
		lastEditorVals[9] = paramVal(EDITOR_FX_EDIT2_CV_AMOUNT_PARAM);
		lastEditorVals[10] = paramVal(EDITOR_FX_EDIT3_PARAM);
	}

	bool editorChanged() {
		return lastEditorVals[0] != paramVal(EDITOR_FX_TYPE_PARAM)
			|| lastEditorVals[1] != paramVal(EDITOR_FX_MIX_PARAM)
			|| lastEditorVals[2] != paramVal(EDITOR_FX_MIX_CV_MODE_PARAM)
			|| lastEditorVals[3] != paramVal(EDITOR_FX_MIX_CV_AMOUNT_PARAM)
			|| lastEditorVals[4] != paramVal(EDITOR_FX_EDIT1_PARAM)
			|| lastEditorVals[5] != paramVal(EDITOR_FX_EDIT1_CV_MODE_PARAM)
			|| lastEditorVals[6] != paramVal(EDITOR_FX_EDIT1_CV_AMOUNT_PARAM)
			|| lastEditorVals[7] != paramVal(EDITOR_FX_EDIT2_PARAM)
			|| lastEditorVals[8] != paramVal(EDITOR_FX_EDIT2_CV_MODE_PARAM)
			|| lastEditorVals[9] != paramVal(EDITOR_FX_EDIT2_CV_AMOUNT_PARAM)
			|| lastEditorVals[10] != paramVal(EDITOR_FX_EDIT3_PARAM);
	}

	void storeEditorToSlot(int s) {
		s = fxClampi(s, 0, SLOTS - 1);
		params[fxParamId(s, FX_TYPE)].setValue(paramVal(EDITOR_FX_TYPE_PARAM));
		params[fxParamId(s, FX_MIX)].setValue(paramVal(EDITOR_FX_MIX_PARAM));
		params[fxParamId(s, FX_MIX_CV_MODE)].setValue(paramVal(EDITOR_FX_MIX_CV_MODE_PARAM));
		params[fxParamId(s, FX_MIX_CV_AMOUNT)].setValue(paramVal(EDITOR_FX_MIX_CV_AMOUNT_PARAM));
		params[fxParamId(s, FX_EDIT1)].setValue(paramVal(EDITOR_FX_EDIT1_PARAM));
		params[fxParamId(s, FX_EDIT1_CV_MODE)].setValue(paramVal(EDITOR_FX_EDIT1_CV_MODE_PARAM));
		params[fxParamId(s, FX_EDIT1_CV_AMOUNT)].setValue(paramVal(EDITOR_FX_EDIT1_CV_AMOUNT_PARAM));
		params[fxParamId(s, FX_EDIT2)].setValue(paramVal(EDITOR_FX_EDIT2_PARAM));
		params[fxParamId(s, FX_EDIT2_CV_MODE)].setValue(paramVal(EDITOR_FX_EDIT2_CV_MODE_PARAM));
		params[fxParamId(s, FX_EDIT2_CV_AMOUNT)].setValue(paramVal(EDITOR_FX_EDIT2_CV_AMOUNT_PARAM));
		params[fxParamId(s, FX_EDIT3)].setValue(paramVal(EDITOR_FX_EDIT3_PARAM));
		storeEditorSnapshot();
	}

	void syncEditor() {
		int sel = selectedEffect();
		if (lastSelectedEffect < 0) {
			loadEditorFromSlot(sel);
			lastSelectedEffect = sel;
			return;
		}
		if (sel != lastSelectedEffect) {
			// store current editor to previous slot, then load new
			storeEditorToSlot(lastSelectedEffect);
			loadEditorFromSlot(sel);
			lastSelectedEffect = sel;
			return;
		}
		if (editorChanged()) {
			storeEditorToSlot(sel);
		}
	}

	void resetSnapshotsLocked() {
		for (int s = 0; s < SLOTS; s++) {
			snapshots[s].effType = fxClampi((int) std::round(paramVal(fxParamId(s, FX_TYPE))), 0, 18);
			snapshots[s].effMix = fxClamp(paramVal(fxParamId(s, FX_MIX)), 0.f, 1.f);
			snapshots[s].effE1 = fxClamp(paramVal(fxParamId(s, FX_EDIT1)), 0.f, 1.f);
			snapshots[s].effE2 = fxClamp(paramVal(fxParamId(s, FX_EDIT2)), 0.f, 1.f);
			snapshots[s].effE3 = fxClamp(paramVal(fxParamId(s, FX_EDIT3)), 0.f, 1.f);
		}
		derivedValidSnapshot = false;
		heldBpmSnapshot = fxClamp(paramVal(BPM_PARAM), 30.f, 300.f);
	}

	float cvDeltaFor(int inputId, int modeId, int amountId) {
		bool connected = inputs[inputId].isConnected();
		if (!connected)
			return 0.f;
		int mode = fxClampi((int) std::round(paramVal(modeId)), 0, 2);
		return fxCvDelta(inputs[inputId].getVoltage(0), true, mode, paramVal(amountId));
	}

	void processPortPrepares() {
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		double sr = quantitySampleRate();
		for (int s = 0; s < SLOTS; s++) {
			if (!pendingPrepare[s])
				continue;
			processors[s].prepare(desiredPort[s], sr);
			preparedPort[s] = desiredPort[s];
			pendingPrepare[s] = false;
		}
	}

	void onSampleRateChange(const SampleRateChangeEvent& e) override {
		(void) e;
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		for (int s = 0; s < SLOTS; s++) {
			if (trackedType[s] >= 1)
				desiredPort[s] = trackedType[s] - 1;
			else if (trackedType[s] == 0)
				desiredPort[s] = efxrack::FX_ChorusFlanger;
			pendingPrepare[s] = true;
		}
	}

	bool callSlot(int s, float inL, float inR, float& wetL, float& wetR, double effBpm) {
		int eff = snapshots[s].effType;
		if (eff == 0 || pendingPrepare[s])
			return false;
		int port = eff - 1;
		wetL = inL;
		wetR = inR;
		processors[s].setTempo(effBpm);
		float e3 = eff == 17 ? snapshots[s].effE3 : 0.5f;
		processors[s].setParams(port, snapshots[s].effE1, snapshots[s].effE2, e3);
		processors[s].processSample(inL, inR, wetL, wetR);
		return true;
	}

	void blendedSlot(int s, float inL, float inR, float& outL, float& outR, double effBpm) {
		float wetL = inL, wetR = inR;
		if (callSlot(s, inL, inR, wetL, wetR, effBpm)) {
			float m = fxClamp(snapshots[s].effMix, 0.f, 1.f);
			outL = fxSanitize(inL * (1.f - m) + wetL * m);
			outR = fxSanitize(inR * (1.f - m) + wetR * m);
		}
		else {
			outL = inL;
			outR = inR;
		}
	}

	void process(const ProcessArgs& args) override {
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		syncEditor();
		time += (double) args.sampleTime;
		float smooth = fxClamp(args.sampleTime * 50.f, 0.f, 1.f);

		int routing = fxClampi((int) std::round(paramVal(ROUTING_PARAM)), 0, 4);

		bool tempoConnected = inputs[TEMPO_CLOCK_INPUT].isConnected();
		bool tempoEdge = tempoTrigger.process(tempoConnected ? fxSanitize(inputs[TEMPO_CLOCK_INPUT].getVoltage(0)) : 0.f);
		int divNow = fxClampi((int) std::round(paramVal(TEMPO_CLOCK_DIVISION_PARAM)), 0, 7);
		if (!tempoConnected)
			tempo.clear();
		else
			tempo.update(tempoEdge, time, divNow);
		if (divNow != lastTempoDivision) {
			if (lastTempoDivision >= 0)
				tempo.recompute(divNow, time);
			lastTempoDivision = divNow;
		}
		double effBpm = fxEffectiveBpm(tempo, time, (double) paramVal(BPM_PARAM));
		derivedValidSnapshot = tempo.validNow(time);
		heldBpmSnapshot = tempo.heldBpm;

		float inL = 0.f, inR = 0.f;
		fxReadStereoInputs(inputs[INPUT_LEFT], inputs[INPUT_RIGHT], inL, inR);

		if (paramVal(MASTER_BYPASS_PARAM) > 0.5f) {
			// Global dry-through bypass: original unaffected signal passes through.
			outputs[OUTPUT_LEFT].setVoltage(fxSanitize(inL));
			outputs[OUTPUT_RIGHT].setVoltage(fxSanitize(inR));
			return;
		}

		for (int s = 0; s < SLOTS; s++) {
			int knobType = fxClampi((int) std::round(paramVal(fxParamId(s, FX_TYPE))), 0, 18);
			int eff = knobType;
			if (inputs[fxInputId(s, FX_TYPE_CV)].isConnected())
				eff = fxTypeCvSelector(inputs[fxInputId(s, FX_TYPE_CV)].getVoltage(0));
			if (eff != trackedType[s]) {
				trackedType[s] = eff;
				desiredPort[s] = eff == 0 ? efxrack::FX_ChorusFlanger : eff - 1;
				pendingPrepare[s] = true;
			}
			snapshots[s].effType = eff;
			snapshots[s].effMix = fxClamp(paramVal(fxParamId(s, FX_MIX)) + cvDeltaFor(fxInputId(s, FX_MIX_CV), fxParamId(s, FX_MIX_CV_MODE), fxParamId(s, FX_MIX_CV_AMOUNT)), 0.f, 1.f);
			snapshots[s].effE1 = fxClamp(paramVal(fxParamId(s, FX_EDIT1)) + cvDeltaFor(fxInputId(s, FX_EDIT1_CV), fxParamId(s, FX_EDIT1_CV_MODE), fxParamId(s, FX_EDIT1_CV_AMOUNT)), 0.f, 1.f);
			snapshots[s].effE2 = fxClamp(paramVal(fxParamId(s, FX_EDIT2)) + cvDeltaFor(fxInputId(s, FX_EDIT2_CV), fxParamId(s, FX_EDIT2_CV_MODE), fxParamId(s, FX_EDIT2_CV_AMOUNT)), 0.f, 1.f);
			snapshots[s].effE3 = fxClamp(paramVal(fxParamId(s, FX_EDIT3)), 0.f, 1.f);
		}

		float outL = inL, outR = inR;
		if (routing == 0) {
			float curL = inL, curR = inR;
			for (int s = 0; s < SLOTS; s++) {
				float nL = curL, nR = curR;
				blendedSlot(s, curL, curR, nL, nR, effBpm);
				curL = nL;
				curR = nR;
			}
			outL = curL;
			outR = curR;
		}
		else if (routing == 1) {
			int active = 0;
			for (int s = 0; s < SLOTS; s++) {
				if (snapshots[s].effType != 0 && !pendingPrepare[s])
					active++;
			}
			if (active == 0) {
				outL = inL;
				outR = inR;
			}
			else {
				float sumL = 0.f, sumR = 0.f;
				for (int s = 0; s < SLOTS; s++) {
					if (snapshots[s].effType == 0 || pendingPrepare[s])
						continue;
					float oL = inL, oR = inR;
					blendedSlot(s, inL, inR, oL, oR, effBpm);
					sumL += oL;
					sumR += oR;
				}
				outL = fxSanitize(sumL / (float) active);
				outR = fxSanitize(sumR / (float) active);
			}
		}
		else {
			int s = routing - 1;
			blendedSlot(s, inL, inR, outL, outR, effBpm);
		}

		masterGainSmooth += (masterGainTarget() - masterGainSmooth) * smooth;
		outL *= masterGainSmooth;
		outR *= masterGainSmooth;
		if (paramVal(MASTER_PROTECTION_PARAM) > 0.5f) {
			outL = 10.f * std::tanh(outL / 10.f);
			outR = 10.f * std::tanh(outR / 10.f);
		}
		outputs[OUTPUT_LEFT].setVoltage(fxSanitize(outL));
		outputs[OUTPUT_RIGHT].setVoltage(fxSanitize(outR));
	}

	void resetAllDefaults() {
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		Module::onReset();
		for (int s = 0; s < SLOTS; s++) {
			trackedType[s] = -1;
			desiredPort[s] = efxrack::FX_ChorusFlanger;
			pendingPrepare[s] = true;
		}
		tempo.clear();
		tempoTrigger.reset();
		lastTempoDivision = -1;
		resetSnapshotsLocked();
		masterGainSmooth = masterGainTarget();
	}

	void onReset() override {
		resetAllDefaults();
	}

	void dataFromJson(json_t* rootJ) override {
		(void) rootJ;
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		for (int s = 0; s < SLOTS; s++)
			trackedType[s] = -1;
		tempo.clear();
		tempoTrigger.reset();
		lastTempoDivision = -1;
		resetSnapshotsLocked();
		masterGainSmooth = masterGainTarget();
		lastSelectedEffect = -1;
		for (int i = 0; i < 11; i++) lastEditorVals[i] = NAN;
		syncEditor();
	}
};

struct EffectsMissionWidget : ModuleWidget {
	EffectsMissionWidget(EffectsMission* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/EffectsMission.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		// 1) Global input/routing
		addInput(createInputCentered<PJ301MPort>(Vec(50.f, 44.f), module, EffectsMission::INPUT_LEFT));
		addInput(createInputCentered<PJ301MPort>(Vec(110.f, 44.f), module, EffectsMission::INPUT_RIGHT));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(190.f, 44.f), module, EffectsMission::ROUTING_PARAM));

		// 2) Tempo + master band (contiguous tab order)
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(40.f, 92.f), module, EffectsMission::BPM_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(200.f, 92.f), module, EffectsMission::TEMPO_CLOCK_DIVISION_PARAM));
		addInput(createInputCentered<PJ301MPort>(Vec(120.f, 92.f), module, EffectsMission::TEMPO_CLOCK_INPUT));
		addParam(createParamCentered<RoundBlackKnob>(Vec(280.f, 92.f), module, EffectsMission::MASTER_LEVEL_PARAM));
		addParam(createParamCentered<CKSS>(Vec(360.f, 92.f), module, EffectsMission::MASTER_MUTE_PARAM));
		addParam(createParamCentered<CKSS>(Vec(440.f, 92.f), module, EffectsMission::MASTER_PROTECTION_PARAM));
		addParam(createParamCentered<CKSS>(Vec(280.f, 132.f), module, EffectsMission::MASTER_BYPASS_PARAM));

		// 3) Focused effect editor
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(70.f, 170.f), module, EffectsMission::SELECTED_EFFECT_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(190.f, 170.f), module, EffectsMission::EDITOR_FX_TYPE_PARAM));

		addParam(createParamCentered<RoundBlackKnob>(Vec(70.f, 225.f), module, EffectsMission::EDITOR_FX_MIX_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(190.f, 225.f), module, EffectsMission::EDITOR_FX_MIX_CV_MODE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(300.f, 225.f), module, EffectsMission::EDITOR_FX_MIX_CV_AMOUNT_PARAM));

		addParam(createParamCentered<RoundBlackKnob>(Vec(70.f, 285.f), module, EffectsMission::EDITOR_FX_EDIT1_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(190.f, 285.f), module, EffectsMission::EDITOR_FX_EDIT1_CV_MODE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(300.f, 285.f), module, EffectsMission::EDITOR_FX_EDIT1_CV_AMOUNT_PARAM));

		addParam(createParamCentered<RoundBlackKnob>(Vec(70.f, 345.f), module, EffectsMission::EDITOR_FX_EDIT2_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(190.f, 345.f), module, EffectsMission::EDITOR_FX_EDIT2_CV_MODE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(300.f, 345.f), module, EffectsMission::EDITOR_FX_EDIT2_CV_AMOUNT_PARAM));

		addParam(createParamCentered<RoundBlackKnob>(Vec(70.f, 400.f), module, EffectsMission::EDITOR_FX_EDIT3_PARAM));

		// 4) Per-slot CV inputs (kept visible for patching)
		for (int s = 0; s < EffectsMission::SLOTS; s++) {
			float y = 470.f + s * 60.f;
			addInput(createInputCentered<PJ301MPort>(Vec(70.f, y), module, EffectsMission::fxInputId(s, EffectsMission::FX_TYPE_CV)));
			addInput(createInputCentered<PJ301MPort>(Vec(150.f, y), module, EffectsMission::fxInputId(s, EffectsMission::FX_MIX_CV)));
			addInput(createInputCentered<PJ301MPort>(Vec(230.f, y), module, EffectsMission::fxInputId(s, EffectsMission::FX_EDIT1_CV)));
			addInput(createInputCentered<PJ301MPort>(Vec(310.f, y), module, EffectsMission::fxInputId(s, EffectsMission::FX_EDIT2_CV)));
		}

		// 5) Outputs
		addOutput(createOutputCentered<PJ301MPort>(Vec(180.f, 676.f), module, EffectsMission::OUTPUT_LEFT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(300.f, 676.f), module, EffectsMission::OUTPUT_RIGHT));
	}

	void step() override {
		ModuleWidget::step();
		if (module) {
			auto* m = dynamic_cast<EffectsMission*>(module);
			if (m)
				m->processPortPrepares();
		}
	}

	void withHistory(EffectsMission* m, std::function<void()> fn) {
		json_t* oldJ = m->toJson();
		fn();
		history::ModuleChange* h = new history::ModuleChange;
		h->moduleId = m->id;
		h->oldModuleJ = oldJ;
		h->newModuleJ = m->toJson();
		APP->history->push(h);
	}

	void appendContextMenu(Menu* menu) override {
		EffectsMission* m = dynamic_cast<EffectsMission*>(module);
		if (!m)
			return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Reset module to defaults", "", [=]() {
			withHistory(m, [=]() { m->resetAllDefaults(); });
		}));
	}
};

Model* modelEffectsMission = createModel<EffectsMission, EffectsMissionWidget>("EffectsMission");
