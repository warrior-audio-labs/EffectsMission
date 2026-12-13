#include "plugin.hpp"

Plugin* pluginInstance;

void init(Plugin* p) {
	pluginInstance = p;

	// Add modules here
	p->addModel(modelEffectsMission);
	p->addModel(modelChorusFlanger);
	p->addModel(modelPhaser);
	p->addModel(modelRingModulator);
	p->addModel(modelCompressor);
	p->addModel(modelDecimator);
	p->addModel(modelEQ);
	p->addModel(modelLowPassFilter);
	p->addModel(modelHighPassFilter);
	p->addModel(modelReverb);
	p->addModel(modelModulationDelay);
	p->addModel(modelGrainShifter);
	p->addModel(modelTalkingModulator);
	p->addModel(modelPitchShifter);
	p->addModel(modelDistortion);
	p->addModel(modelBpmSyncDelay);
	p->addModel(modelShortDelay);
	p->addModel(modelStutter);
	p->addModel(modelReverse);

	// Any other plugin initialization may go here.
}
