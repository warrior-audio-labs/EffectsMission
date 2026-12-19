#include "plugin.hpp"
#include "EffectsMissionCommon.hpp"
#include <algorithm>
#include <cmath>
#include <mutex>

// One shared single-effect implementation parameterized by fixed port type.
// TEMPO adds the BPM/Tempo Clock controls; EDIT3 (Stutter only) adds the
// Amount knob with no CV trio. Widget coordinates are identical across
// singles (Stutter's Amount knob sits in the tempo row's reserved slot).
template <int PORT, bool TEMPO, bool EDIT3>
struct SingleEffectModuleT : Module {
	enum ParamId {
		MIX_PARAM = 0,
		MIX_CV_MODE_PARAM,
		MIX_CV_AMOUNT_PARAM,
		EDIT1_PARAM,
		EDIT1_CV_MODE_PARAM,
		EDIT1_CV_AMOUNT_PARAM,
		EDIT2_PARAM,
		EDIT2_CV_MODE_PARAM,
		EDIT2_CV_AMOUNT_PARAM,
	};
	static constexpr int EDIT3_PARAM_ID = 9;
	static constexpr int BPM_PARAM_ID = EDIT3 ? 10 : 9;
	static constexpr int DIV_PARAM_ID = EDIT3 ? 11 : 10;
	static constexpr int BYPASS_PARAM_ID = EDIT3 ? 12 : (TEMPO ? 11 : 9);
	static constexpr int PARAMS_LEN_VALUE = EDIT3 ? 13 : (TEMPO ? 12 : 10);

	enum InputId {
		INPUT_LEFT = 0,
		INPUT_RIGHT,
		MIX_CV_INPUT,
		EDIT1_CV_INPUT,
		EDIT2_CV_INPUT,
		TEMPO_CLOCK_INPUT_ID,
	};
	static constexpr int INPUTS_LEN_VALUE = TEMPO ? 6 : 5;
	enum OutputId { OUTPUT_LEFT = 0, OUTPUT_RIGHT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	efxrack::FxProcessor processor;
	bool pendingPrepare = false;
	FxTempoTracker tempo;
	dsp::SchmittTrigger tempoTrigger;
	int lastTempoDivision = -1;
	double time = 0.0;

	float effMix = 0.5f;
	float effE1 = 0.5f;
	float effE2 = 0.5f;
	float effE3 = 0.5f;
	bool derivedValidSnapshot = false;
	double heldBpmSnapshot = 120.0;

	std::recursive_mutex dataMutex;

	double quantitySampleRate() const {
		return (APP && APP->engine) ? (double) APP->engine->getSampleRate() : 44100.0;
	}
	float paramVal(int id) {
		return fxSanitize(params[id].getValue());
	}

	struct BpmQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<SingleEffectModuleT*>(module);
			if (!m)
				return string::f("%d BPM", (int) std::lround(fxSanitize(getValue())));
			std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
			if (m->derivedValidSnapshot)
				return string::f("%d BPM (clock)", (int) std::lround(m->heldBpmSnapshot));
			return string::f("%d BPM", (int) std::lround(fxSanitize(getValue())));
		}
		float getDisplayValue() override {
			auto* m = dynamic_cast<SingleEffectModuleT*>(module);
			if (!m)
				return fxSanitize(getValue());
			std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
			return m->derivedValidSnapshot ? (float) m->heldBpmSnapshot : fxSanitize(getValue());
		}
		void setDisplayValue(float displayValue) override {
			setValue(fxClamp(fxSanitize(displayValue), 30.f, 300.f));
		}
	};

	struct MixQuantity : ParamQuantity {
		float displayPos() {
			auto* m = dynamic_cast<SingleEffectModuleT*>(module);
			if (!m)
				return fxClamp(fxSanitize(getValue()), 0.f, 1.f);
			std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
			if (m->inputs[MIX_CV_INPUT].isConnected())
				return fxClamp(m->effMix, 0.f, 1.f);
			return fxClamp(m->paramVal(MIX_PARAM), 0.f, 1.f);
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
		int editIndex() const {
			if (paramId == EDIT1_PARAM)
				return 0;
			if (paramId == EDIT2_PARAM)
				return 1;
			return 2;
		}
		float displayPos() {
			auto* m = dynamic_cast<SingleEffectModuleT*>(module);
			if (!m)
				return fxClamp(fxSanitize(getValue()), 0.f, 1.f);
			std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
			int e = editIndex();
			if (e == 0 && m->inputs[EDIT1_CV_INPUT].isConnected())
				return fxClamp(m->effE1, 0.f, 1.f);
			if (e == 1 && m->inputs[EDIT2_CV_INPUT].isConnected())
				return fxClamp(m->effE2, 0.f, 1.f);
			return fxClamp(m->paramVal(paramId), 0.f, 1.f);
		}
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<SingleEffectModuleT*>(module);
			double sr = m ? m->quantitySampleRate() : 44100.0;
			return formatFxEdit(PORT + 1, editIndex(), displayPos(), sr);
		}
		float getDisplayValue() override {
			auto* m = dynamic_cast<SingleEffectModuleT*>(module);
			double sr = m ? m->quantitySampleRate() : 44100.0;
			return fxEditDisplayValue(PORT + 1, editIndex(), displayPos(), sr);
		}
		void setDisplayValue(float displayValue) override {
			auto* m = dynamic_cast<SingleEffectModuleT*>(module);
			double sr = m ? m->quantitySampleRate() : 44100.0;
			setValue(fxEditNormalizedFromDisplay(PORT + 1, editIndex(), displayValue, sr));
		}
	};

	SingleEffectModuleT() {
		config(PARAMS_LEN_VALUE, INPUTS_LEN_VALUE, OUTPUTS_LEN, LIGHTS_LEN);
		const FxSingleInfo& info = fxSingleInfos()[PORT];

		configParam<MixQuantity>(MIX_PARAM, 0.f, 1.f, 0.5f, "Mix");
		configSwitch(MIX_CV_MODE_PARAM, 0.f, 2.f, 0.f, "Mix CV Mode", {"Off", "Attenuator", "Attenuverter"});
		configParam(MIX_CV_AMOUNT_PARAM, 0.f, 1.f, 1.f, "Mix CV Amount", "%", 0.f, 100.f);
		configParam<EditQuantity>(EDIT1_PARAM, 0.f, 1.f, info.edit1Default, info.edit1Name);
		configSwitch(EDIT1_CV_MODE_PARAM, 0.f, 2.f, 0.f, string::f("%s CV Mode", info.edit1Name), {"Off", "Attenuator", "Attenuverter"});
		configParam(EDIT1_CV_AMOUNT_PARAM, 0.f, 1.f, 1.f, string::f("%s CV Amount", info.edit1Name), "%", 0.f, 100.f);
		configParam<EditQuantity>(EDIT2_PARAM, 0.f, 1.f, info.edit2Default, info.edit2Name);
		configSwitch(EDIT2_CV_MODE_PARAM, 0.f, 2.f, 0.f, string::f("%s CV Mode", info.edit2Name), {"Off", "Attenuator", "Attenuverter"});
		configParam(EDIT2_CV_AMOUNT_PARAM, 0.f, 1.f, 1.f, string::f("%s CV Amount", info.edit2Name), "%", 0.f, 100.f);
		if (EDIT3) {
			configParam<EditQuantity>(EDIT3_PARAM_ID, 0.f, 1.f, 1.f, "Amount");
		}
		if (TEMPO) {
			configParam<BpmQuantity>(BPM_PARAM_ID, 30.f, 300.f, 120.f, "BPM");
			paramQuantities[BPM_PARAM_ID]->snapEnabled = true;
			configSwitch(DIV_PARAM_ID, 0.f, 7.f, 3.f, "Tempo Clock Division", {"Quarter", "8ths", "8th triplet", "16ths", "16th triplet", "32nds", "32nd triplet", "64ths"});
			paramQuantities[DIV_PARAM_ID]->snapEnabled = true;
		}
		configSwitch(BYPASS_PARAM_ID, 0.f, 1.f, 0.f, "Bypass", {"Off", "On"});

		configInput(INPUT_LEFT, "Left Input");
		configInput(INPUT_RIGHT, "Right Input");
		configInput(MIX_CV_INPUT, "Mix CV Input");
		configInput(EDIT1_CV_INPUT, string::f("%s CV Input", info.edit1Name));
		configInput(EDIT2_CV_INPUT, string::f("%s CV Input", info.edit2Name));
		if (TEMPO)
			configInput(TEMPO_CLOCK_INPUT_ID, "Tempo Clock Input");
		configOutput(OUTPUT_LEFT, "Left Output");
		configOutput(OUTPUT_RIGHT, "Right Output");

		processor.prepare(PORT, 44100.0);
		pendingPrepare = false;
		resetSnapshotsLocked();
	}

	float cvDeltaFor(int inputId, int modeId, int amountId) {
		bool connected = inputs[inputId].isConnected();
		if (!connected)
			return 0.f;
		int mode = fxClampi((int) std::round(paramVal(modeId)), 0, 2);
		return fxCvDelta(inputs[inputId].getVoltage(0), true, mode, paramVal(amountId));
	}

	void resetSnapshotsLocked() {
		effMix = fxClamp(paramVal(MIX_PARAM), 0.f, 1.f);
		effE1 = fxClamp(paramVal(EDIT1_PARAM), 0.f, 1.f);
		effE2 = fxClamp(paramVal(EDIT2_PARAM), 0.f, 1.f);
		effE3 = EDIT3 ? fxClamp(paramVal(EDIT3_PARAM_ID), 0.f, 1.f) : 0.5f;
		derivedValidSnapshot = false;
		heldBpmSnapshot = TEMPO ? fxClamp(paramVal(BPM_PARAM_ID), 30.f, 300.f) : 120.0;
	}

	void processPortPrepares() {
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		if (!pendingPrepare)
			return;
		processor.prepare(PORT, quantitySampleRate());
		pendingPrepare = false;
	}

	void onSampleRateChange(const SampleRateChangeEvent& e) override {
		(void) e;
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		pendingPrepare = true;
	}

	void process(const ProcessArgs& args) override {
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		time += (double) args.sampleTime;

		double effBpm = 120.0;
		if (TEMPO) {
			bool tempoConnected = inputs[TEMPO_CLOCK_INPUT_ID].isConnected();
			bool tempoEdge = tempoTrigger.process(tempoConnected ? fxSanitize(inputs[TEMPO_CLOCK_INPUT_ID].getVoltage(0)) : 0.f);
			int divNow = fxClampi((int) std::round(paramVal(DIV_PARAM_ID)), 0, 7);
			if (!tempoConnected)
				tempo.clear();
			else
				tempo.update(tempoEdge, time, divNow);
			if (divNow != lastTempoDivision) {
				if (lastTempoDivision >= 0)
					tempo.recompute(divNow, time);
				lastTempoDivision = divNow;
			}
			effBpm = fxEffectiveBpm(tempo, time, (double) paramVal(BPM_PARAM_ID));
			derivedValidSnapshot = tempo.validNow(time);
			heldBpmSnapshot = tempo.heldBpm;
		}

		effMix = fxClamp(paramVal(MIX_PARAM) + cvDeltaFor(MIX_CV_INPUT, MIX_CV_MODE_PARAM, MIX_CV_AMOUNT_PARAM), 0.f, 1.f);
		effE1 = fxClamp(paramVal(EDIT1_PARAM) + cvDeltaFor(EDIT1_CV_INPUT, EDIT1_CV_MODE_PARAM, EDIT1_CV_AMOUNT_PARAM), 0.f, 1.f);
		effE2 = fxClamp(paramVal(EDIT2_PARAM) + cvDeltaFor(EDIT2_CV_INPUT, EDIT2_CV_MODE_PARAM, EDIT2_CV_AMOUNT_PARAM), 0.f, 1.f);
		effE3 = EDIT3 ? fxClamp(paramVal(EDIT3_PARAM_ID), 0.f, 1.f) : 0.5f;

		float inL = 0.f, inR = 0.f;
		fxReadStereoInputs(inputs[INPUT_LEFT], inputs[INPUT_RIGHT], inL, inR);

		if (paramVal(BYPASS_PARAM_ID) > 0.5f) {
			// Global dry-through bypass: original unaffected signal passes through.
			outputs[OUTPUT_LEFT].setVoltage(fxSanitize(inL));
			outputs[OUTPUT_RIGHT].setVoltage(fxSanitize(inR));
			return;
		}

		processor.setTempo(effBpm);
		processor.setParams(PORT, effE1, effE2, effE3);
		float wetL = inL, wetR = inR;
		processor.processSample(inL, inR, wetL, wetR);

		float m = fxClamp(effMix, 0.f, 1.f);
		outputs[OUTPUT_LEFT].setVoltage(fxSanitize(inL * (1.f - m) + wetL * m));
		outputs[OUTPUT_RIGHT].setVoltage(fxSanitize(inR * (1.f - m) + wetR * m));
	}

	void resetAllDefaults() {
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		Module::onReset();
		processor.reset();
		pendingPrepare = true;
		tempo.clear();
		tempoTrigger.reset();
		lastTempoDivision = -1;
		resetSnapshotsLocked();
	}

	void onReset() override {
		resetAllDefaults();
	}

	void dataFromJson(json_t* rootJ) override {
		(void) rootJ;
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		processor.reset();
		pendingPrepare = true;
		tempo.clear();
		tempoTrigger.reset();
		lastTempoDivision = -1;
		resetSnapshotsLocked();
	}
};

template <int PORT, bool TEMPO, bool EDIT3>
struct SingleEffectWidgetT : ModuleWidget {
	using Mod = SingleEffectModuleT<PORT, TEMPO, EDIT3>;

	SingleEffectWidgetT(Mod* module) {
		setModule(module);
		std::string slug = fxSingleInfos()[PORT].slug;
		setPanel(createPanel(asset::plugin(pluginInstance, "res/singles/" + slug + ".svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		addInput(createInputCentered<PJ301MPort>(Vec(45.f, 44.f), module, Mod::INPUT_LEFT));
		addInput(createInputCentered<PJ301MPort>(Vec(135.f, 44.f), module, Mod::INPUT_RIGHT));

		addParam(createParamCentered<RoundBlackKnob>(Vec(28.f, 92.f), module, Mod::MIX_PARAM));
		addInput(createInputCentered<PJ301MPort>(Vec(72.f, 92.f), module, Mod::MIX_CV_INPUT));
		addParam(createParamCentered<CKSSThree>(Vec(112.f, 92.f), module, Mod::MIX_CV_MODE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(152.f, 92.f), module, Mod::MIX_CV_AMOUNT_PARAM));

		addParam(createParamCentered<RoundBlackKnob>(Vec(28.f, 148.f), module, Mod::EDIT1_PARAM));
		addInput(createInputCentered<PJ301MPort>(Vec(72.f, 148.f), module, Mod::EDIT1_CV_INPUT));
		addParam(createParamCentered<CKSSThree>(Vec(112.f, 148.f), module, Mod::EDIT1_CV_MODE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(152.f, 148.f), module, Mod::EDIT1_CV_AMOUNT_PARAM));

		addParam(createParamCentered<RoundBlackKnob>(Vec(28.f, 204.f), module, Mod::EDIT2_PARAM));
		addInput(createInputCentered<PJ301MPort>(Vec(72.f, 204.f), module, Mod::EDIT2_CV_INPUT));
		addParam(createParamCentered<CKSSThree>(Vec(112.f, 204.f), module, Mod::EDIT2_CV_MODE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(152.f, 204.f), module, Mod::EDIT2_CV_AMOUNT_PARAM));

		if (TEMPO) {
			addParam(createParamCentered<RoundBlackSnapKnob>(Vec(28.f, 260.f), module, Mod::BPM_PARAM_ID));
			addParam(createParamCentered<RoundBlackSnapKnob>(Vec(112.f, 260.f), module, Mod::DIV_PARAM_ID));
			addInput(createInputCentered<PJ301MPort>(Vec(72.f, 260.f), module, Mod::TEMPO_CLOCK_INPUT_ID));
		}
		if (EDIT3) {
			addParam(createParamCentered<RoundBlackKnob>(Vec(152.f, 260.f), module, Mod::EDIT3_PARAM_ID));
		}

		addParam(createParamCentered<CKSS>(Vec(90.f, 292.f), module, Mod::BYPASS_PARAM_ID));
		addOutput(createOutputCentered<PJ301MPort>(Vec(45.f, 316.f), module, Mod::OUTPUT_LEFT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(135.f, 316.f), module, Mod::OUTPUT_RIGHT));
	}

	void step() override {
		ModuleWidget::step();
		if (module) {
			auto* m = dynamic_cast<Mod*>(module);
			if (m)
				m->processPortPrepares();
		}
	}

	void withHistory(Mod* m, std::function<void()> fn) {
		json_t* oldJ = m->toJson();
		fn();
		history::ModuleChange* h = new history::ModuleChange;
		h->moduleId = m->id;
		h->oldModuleJ = oldJ;
		h->newModuleJ = m->toJson();
		APP->history->push(h);
	}

	void appendContextMenu(Menu* menu) override {
		Mod* m = dynamic_cast<Mod*>(module);
		if (!m)
			return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Reset module to defaults", "", [=]() {
			withHistory(m, [=]() { m->resetAllDefaults(); });
		}));
	}
};

Model* modelChorusFlanger = createModel<SingleEffectModuleT<0, false, false>, SingleEffectWidgetT<0, false, false>>("ChorusFlanger");
Model* modelPhaser = createModel<SingleEffectModuleT<1, false, false>, SingleEffectWidgetT<1, false, false>>("Phaser");
Model* modelRingModulator = createModel<SingleEffectModuleT<2, false, false>, SingleEffectWidgetT<2, false, false>>("RingModulator");
Model* modelCompressor = createModel<SingleEffectModuleT<3, false, false>, SingleEffectWidgetT<3, false, false>>("Compressor");
Model* modelDecimator = createModel<SingleEffectModuleT<4, false, false>, SingleEffectWidgetT<4, false, false>>("Decimator");
Model* modelEQ = createModel<SingleEffectModuleT<5, false, false>, SingleEffectWidgetT<5, false, false>>("EQ");
Model* modelLowPassFilter = createModel<SingleEffectModuleT<6, false, false>, SingleEffectWidgetT<6, false, false>>("LowPassFilter");
Model* modelHighPassFilter = createModel<SingleEffectModuleT<7, false, false>, SingleEffectWidgetT<7, false, false>>("HighPassFilter");
Model* modelReverb = createModel<SingleEffectModuleT<8, false, false>, SingleEffectWidgetT<8, false, false>>("Reverb");
Model* modelModulationDelay = createModel<SingleEffectModuleT<9, true, false>, SingleEffectWidgetT<9, true, false>>("ModulationDelay");
Model* modelGrainShifter = createModel<SingleEffectModuleT<10, false, false>, SingleEffectWidgetT<10, false, false>>("GrainShifter");
Model* modelTalkingModulator = createModel<SingleEffectModuleT<11, false, false>, SingleEffectWidgetT<11, false, false>>("TalkingModulator");
Model* modelPitchShifter = createModel<SingleEffectModuleT<12, false, false>, SingleEffectWidgetT<12, false, false>>("PitchShifter");
Model* modelDistortion = createModel<SingleEffectModuleT<13, false, false>, SingleEffectWidgetT<13, false, false>>("Distortion");
Model* modelBpmSyncDelay = createModel<SingleEffectModuleT<14, true, false>, SingleEffectWidgetT<14, true, false>>("BpmSyncDelay");
Model* modelShortDelay = createModel<SingleEffectModuleT<15, false, false>, SingleEffectWidgetT<15, false, false>>("ShortDelay");
Model* modelStutter = createModel<SingleEffectModuleT<16, true, true>, SingleEffectWidgetT<16, true, true>>("Stutter");
Model* modelReverse = createModel<SingleEffectModuleT<17, true, false>, SingleEffectWidgetT<17, true, false>>("Reverse");
