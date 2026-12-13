#pragma once
#include <rack.hpp>

using namespace rack;

// Declare the Plugin, defined in plugin.cpp
extern Plugin* pluginInstance;

// Declare each Model, defined in each module source file
extern Model* modelEffectsMission;
extern Model* modelChorusFlanger;
extern Model* modelPhaser;
extern Model* modelRingModulator;
extern Model* modelCompressor;
extern Model* modelDecimator;
extern Model* modelEQ;
extern Model* modelLowPassFilter;
extern Model* modelHighPassFilter;
extern Model* modelReverb;
extern Model* modelModulationDelay;
extern Model* modelGrainShifter;
extern Model* modelTalkingModulator;
extern Model* modelPitchShifter;
extern Model* modelDistortion;
extern Model* modelBpmSyncDelay;
extern Model* modelShortDelay;
extern Model* modelStutter;
extern Model* modelReverse;
