#pragma once

#include <rack.hpp>
#include "FxRackPort.hpp"
#include <algorithm>
#include <cmath>

using namespace rack;

inline float fxSanitize(float x) {
	return std::isfinite(x) ? x : 0.f;
}
inline float fxClamp(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}
inline int fxClampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}
inline float fxDbToLinear(float db) {
	return db <= -90.f ? 0.f : std::pow(10.f, db / 20.f);
}
inline float fxLerp(float p, float lo, float hi) {
	return lo + fxClamp(p, 0.f, 1.f) * (hi - lo);
}

inline const char* fxTypeName(int selector) {
	static const char* names[19] = {
		"Off", "Chorus/Flanger", "Phaser", "Ring Modulator", "Compressor",
		"Decimator", "EQ", "Low Pass Filter", "High Pass Filter", "Reverb",
		"Modulation Delay", "Grain Shifter", "Talking Modulator", "Pitch Shifter",
		"Distortion", "BPM Sync Delay", "Short Delay", "Stutter", "Reverse"};
	return names[fxClampi(selector, 0, 18)];
}

// Crossfire-style CV contribution: mode 0 Off, 1 Attenuator, 2 Attenuverter.
inline float fxCvDelta(float voltage, bool connected, int mode, float amount) {
	if (!connected || mode == 0)
		return 0.f;
	float s = fxClamp(fxSanitize(voltage) / 10.f, -1.f, 1.f);
	float depth = fxClamp(fxSanitize(amount), 0.f, 1.f);
	return mode == 1 ? std::max(s, 0.f) * depth : s * depth;
}

// Direct stepped Type CV: selector k covers [10k/19, 10(k+1)/19) volts.
inline int fxTypeCvSelector(float voltage) {
	float v = std::isfinite(voltage) ? voltage : 0.f;
	return fxClampi((int) std::floor((v / 10.f) * 19.f), 0, 18);
}

inline void fxReadStereoInputs(Input& leftIn, Input& rightIn, float& left, float& right) {
	bool l = leftIn.isConnected();
	bool r = rightIn.isConnected();
	if (l && r) {
		left = fxSanitize(leftIn.getVoltage(0));
		right = fxSanitize(rightIn.getVoltage(0));
	}
	else if (l) {
		left = right = fxSanitize(leftIn.getVoltage(0));
	}
	else if (r) {
		left = right = fxSanitize(rightIn.getVoltage(0));
	}
	else {
		left = right = 0.f;
	}
}

// Suite tempo state machine (shared by the multi module and tempo singles).
struct FxTempoTracker {
	bool hasEdge = false;
	bool valid = false;
	double lastEdgeTime = 0.0;
	double lastInterval = 0.0;
	double heldBpm = 120.0;

	bool validNow(double now) const {
		return valid && lastInterval > 0.0 && (now - lastEdgeTime) <= 2.0 * lastInterval;
	}
	void clear() {
		hasEdge = false;
		valid = false;
		lastEdgeTime = 0.0;
		lastInterval = 0.0;
		heldBpm = 120.0;
	}
	static double bpmForInterval(double interval, int divIdx) {
		static const double ppb[8] = {1, 2, 3, 4, 6, 8, 12, 16};
		int d = fxClampi(divIdx, 0, 7);
		if (!(interval > 0.0))
			return 120.0;
		return fxClamp((float) (60.0 / (interval * ppb[d])), 30.f, 300.f);
	}
	void update(bool edge, double now, int divIdx) {
		if (!edge)
			return;
		if (hasEdge) {
			double interval = now - lastEdgeTime;
			if (interval > 0.0) {
				if (lastInterval > 0.0 && interval > 2.0 * lastInterval) {
					valid = false;
					lastInterval = 0.0;
				}
				else {
					lastInterval = interval;
					heldBpm = bpmForInterval(interval, divIdx);
					valid = true;
				}
			}
		}
		lastEdgeTime = now;
		hasEdge = true;
	}
	void recompute(int divIdx, double now) {
		if (lastInterval > 0.0 && validNow(now))
			heldBpm = bpmForInterval(lastInterval, divIdx);
	}
};

inline double fxEffectiveBpm(const FxTempoTracker& tracker, double now, double knobBpm) {
	double bpm = tracker.validNow(now) ? tracker.heldBpm : knobBpm;
	if (!std::isfinite(bpm) || bpm <= 0.0)
		bpm = 120.0;
	return fxClamp((float) bpm, 30.f, 300.f);
}

// FD16 gain quantity copy (multi master level only; singles have no level).
struct FxGainDbParamQuantity : ParamQuantity {
	float getDisplayValue() override {
		return getValue();
	}
	void setDisplayValue(float displayValue) override {
		setValue(clamp(fxSanitize(displayValue), getMinValue(), getMaxValue()));
	}
	std::string getUnit() override {
		return " dB";
	}
	std::string getDisplayValueString() override {
		float v = getValue();
		if (v <= getMinValue() + 0.01f)
			return "-inf";
		return string::f("%.1f", v);
	}
};

// ---------------- Edit formatting (locked suite Edit Quantity Table) ----------------

inline bool fxEditCanonical(int selector, int edit) {
	return selector == 0 || (edit == 2 && selector != 17);
}
inline float fxShortDelayMs(float p, double sr) {
	if (!(sr > 0.0) || !std::isfinite(sr))
		sr = 44100.0;
	double samples = 10.0 + (double) fxClamp(p, 0.f, 1.f) * (0.2 * sr - 10.0);
	return (float) (samples / sr * 1000.0);
}
inline std::string fxPct(float p) {
	return string::f("%d%%", (int) std::lround(fxClamp(p, 0.f, 1.f) * 100.f));
}

inline std::string formatFxEdit(int selector, int edit, float pIn, double sr) {
	float p = fxClamp(fxSanitize(pIn), 0.f, 1.f);
	if (fxEditCanonical(selector, edit))
		return string::f("%d", (int) std::lround(p * 127.f));
	int port = selector - 1;
	switch (port) {
		case efxrack::FX_ChorusFlanger:
			return edit == 0 ? string::f("%.1f Hz", (double) fxLerp(p, 0.1f, 5.f)) : fxPct(p);
		case efxrack::FX_Phaser:
			return edit == 0 ? string::f("%.1f Hz", (double) fxLerp(p, 0.1f, 10.f)) : fxPct(p);
		case efxrack::FX_RingMod:
			return edit == 0 ? string::f("%d Hz", (int) std::lround(fxLerp(p, 20.f, 2000.f))) : fxPct(p);
		case efxrack::FX_Compressor: {
			if (edit == 0) {
				float thr = -40.f * p;
				if (std::fabs(thr) < 0.05f)
					thr = 0.f;
				return string::f("%.1f dB, %.1f:1", (double) thr, (double) fxLerp(p, 1.2f, 8.f));
			}
			return string::f("%.1f ms", (double) fxLerp(p, 1.f, 100.f));
		}
		case efxrack::FX_Decimator:
			if (edit == 0)
				return string::f("%d samples", (int) std::lround(1.f + 63.f * p));
			return string::f("%d bits", (int) std::lround(16.f - 13.f * p));
		case efxrack::FX_Eq:
			return string::f("%d dB", (int) std::lround(fxLerp(p, -18.f, 18.f)));
		case efxrack::FX_Lpf:
			if (edit == 0)
				return string::f("%d Hz", (int) std::lround(fxLerp(p, 40.f, 18000.f)));
			return string::f("Q %.1f", (double) fxLerp(p, 0.3f, 12.f));
		case efxrack::FX_Hpf:
			if (edit == 0)
				return string::f("%d Hz", (int) std::lround(fxLerp(p, 20.f, 12000.f)));
			return string::f("Q %.1f", (double) fxLerp(p, 0.3f, 12.f));
		case efxrack::FX_Reverb:
			return fxPct(p);
		case efxrack::FX_ModDelay:
		case efxrack::FX_BpmSyncDelay:
			if (edit == 0)
				return std::string(efxrack::tempoSyncLabel(efxrack::tempoSyncStepIndex(p)));
			return fxPct(p);
		case efxrack::FX_GrainShifter:
			if (edit == 0)
				return string::f("%d ms", (int) std::lround(500.f - 480.f * p));
			return fxPct(p);
		case efxrack::FX_TalkingMod: {
			if (edit == 0) {
				static const char letters[5] = {'A', 'E', 'I', 'O', 'U'};
				int v = efxrack::formantVowelIndex(p);
				return string::f("%c %d", letters[fxClampi(v, 0, 4)], (int) std::lround(p * 127.f));
			}
			return string::f("%d%%", (int) std::lround((p - 0.5f) * 100.f));
		}
		case efxrack::FX_PitchShifter:
			if (edit == 0)
				return string::f("%d cents", (int) std::lround(fxLerp(p, -2400.f, 2400.f)));
			return fxPct(p);
		case efxrack::FX_Distortion:
			if (edit == 0)
				return string::f("×%.1f", (double) fxLerp(p, 1.f, 20.f));
			return string::f("%d%%", (int) std::lround(p * 120.f));
		case efxrack::FX_ShortDelay: {
			if (edit == 0) {
				float ms = fxShortDelayMs(p, sr);
				if (ms < 10.f)
					return string::f("%.1f ms", (double) ms);
				return string::f("%d ms", (int) std::lround(ms));
			}
			return fxPct(p);
		}
		case efxrack::FX_Stutter: {
			if (edit == 0) {
				static const char* labels[4] = {"1/4", "1/8", "1/16", "1/32"};
				int idx = fxClampi((int) std::lround(p * 3.f), 0, 3);
				return string::f("%s beat", labels[idx]);
			}
			if (edit == 1)
				return string::f("%.2f beats", (double) (0.25f * std::pow(16.f, p)));
			return fxPct(p);
		}
		case efxrack::FX_Reverse: {
			if (edit == 0) {
				static const char* labels[9] = {"1/16", "1/8", "1/4", "3/8", "1/2", "3/4", "1", "2", "4"};
				int idx = fxClampi((int) std::lround(p * 8.f), 0, 8);
				return string::f("%s %s", labels[idx], idx >= 7 ? "beats" : "beat");
			}
			if (edit == 1)
				return p < 0.5f ? "Buffer-based" : "Granular";
			return string::f("%d", (int) std::lround(p * 127.f));
		}
		default:
			return string::f("%d", (int) std::lround(p * 127.f));
	}
}

inline float fxEditDisplayValue(int selector, int edit, float pIn, double sr) {
	float p = fxClamp(fxSanitize(pIn), 0.f, 1.f);
	if (fxEditCanonical(selector, edit))
		return (float) std::lround(p * 127.f);
	int port = selector - 1;
	switch (port) {
		case efxrack::FX_ChorusFlanger:
			return edit == 0 ? fxLerp(p, 0.1f, 5.f) : p * 100.f;
		case efxrack::FX_Phaser:
			return edit == 0 ? fxLerp(p, 0.1f, 10.f) : p * 100.f;
		case efxrack::FX_RingMod:
			return edit == 0 ? fxLerp(p, 20.f, 2000.f) : p * 100.f;
		case efxrack::FX_Compressor:
			return edit == 0 ? -40.f * p : fxLerp(p, 1.f, 100.f);
		case efxrack::FX_Decimator:
			return edit == 0 ? 1.f + 63.f * p : 16.f - 13.f * p;
		case efxrack::FX_Eq:
			return fxLerp(p, -18.f, 18.f);
		case efxrack::FX_Lpf:
			return edit == 0 ? fxLerp(p, 40.f, 18000.f) : fxLerp(p, 0.3f, 12.f);
		case efxrack::FX_Hpf:
			return edit == 0 ? fxLerp(p, 20.f, 12000.f) : fxLerp(p, 0.3f, 12.f);
		case efxrack::FX_Reverb:
			return p * 100.f;
		case efxrack::FX_ModDelay:
		case efxrack::FX_BpmSyncDelay:
			return edit == 0 ? (float) efxrack::tempoSyncStepIndex(p) : p * 100.f;
		case efxrack::FX_GrainShifter:
			return edit == 0 ? 500.f - 480.f * p : p * 100.f;
		case efxrack::FX_TalkingMod:
			return edit == 0 ? (float) std::lround(p * 127.f) : (p - 0.5f) * 100.f;
		case efxrack::FX_PitchShifter:
			return edit == 0 ? fxLerp(p, -2400.f, 2400.f) : p * 100.f;
		case efxrack::FX_Distortion:
			return edit == 0 ? fxLerp(p, 1.f, 20.f) : p * 120.f;
		case efxrack::FX_ShortDelay:
			return edit == 0 ? fxShortDelayMs(p, sr) : p * 100.f;
		case efxrack::FX_Stutter:
			if (edit == 0)
				return (float) std::lround(p * 3.f);
			if (edit == 1)
				return 0.25f * std::pow(16.f, p);
			return p * 100.f;
		case efxrack::FX_Reverse:
			if (edit == 0)
				return (float) std::lround(p * 8.f);
			if (edit == 1)
				return p < 0.5f ? 0.f : 1.f;
			return (float) std::lround(p * 127.f);
		default:
			return (float) std::lround(p * 127.f);
	}
}

// Inverse of fxEditDisplayValue: typed display entries set the base knob
// position, ignoring any current CV contribution.
inline float fxEditNormalizedFromDisplay(int selector, int edit, float displayValue, double sr) {
	float v = fxSanitize(displayValue);
	if (fxEditCanonical(selector, edit))
		return fxClamp(v / 127.f, 0.f, 1.f);
	int port = selector - 1;
	auto inv = [&](float lo, float hi) {
		return fxClamp((v - lo) / (hi - lo), 0.f, 1.f);
	};
	auto pctInv = [&]() {
		return fxClamp(v / 100.f, 0.f, 1.f);
	};
	switch (port) {
		case efxrack::FX_ChorusFlanger:
			return edit == 0 ? inv(0.1f, 5.f) : pctInv();
		case efxrack::FX_Phaser:
			return edit == 0 ? inv(0.1f, 10.f) : pctInv();
		case efxrack::FX_RingMod:
			return edit == 0 ? inv(20.f, 2000.f) : pctInv();
		case efxrack::FX_Compressor:
			return edit == 0 ? fxClamp(-v / 40.f, 0.f, 1.f) : inv(1.f, 100.f);
		case efxrack::FX_Decimator:
			return edit == 0 ? fxClamp((v - 1.f) / 63.f, 0.f, 1.f) : fxClamp((16.f - v) / 13.f, 0.f, 1.f);
		case efxrack::FX_Eq:
			return inv(-18.f, 18.f);
		case efxrack::FX_Lpf:
			return edit == 0 ? inv(40.f, 18000.f) : inv(0.3f, 12.f);
		case efxrack::FX_Hpf:
			return edit == 0 ? inv(20.f, 12000.f) : inv(0.3f, 12.f);
		case efxrack::FX_Reverb:
			return pctInv();
		case efxrack::FX_ModDelay:
		case efxrack::FX_BpmSyncDelay:
			return edit == 0 ? fxClamp(v / 9.f, 0.f, 1.f) : pctInv();
		case efxrack::FX_GrainShifter:
			return edit == 0 ? fxClamp((500.f - v) / 480.f, 0.f, 1.f) : pctInv();
		case efxrack::FX_TalkingMod:
			return edit == 0 ? fxClamp(v / 127.f, 0.f, 1.f) : fxClamp(v / 100.f + 0.5f, 0.f, 1.f);
		case efxrack::FX_PitchShifter:
			return edit == 0 ? inv(-2400.f, 2400.f) : pctInv();
		case efxrack::FX_Distortion:
			return edit == 0 ? inv(1.f, 20.f) : fxClamp(v / 120.f, 0.f, 1.f);
		case efxrack::FX_ShortDelay: {
			if (edit == 0) {
				double s = sr;
				if (!(s > 0.0) || !std::isfinite(s))
					s = 44100.0;
				double samples = (double) v * 0.001 * s;
				double denom = 0.2 * s - 10.0;
				return denom > 0.0 ? fxClamp((float) ((samples - 10.0) / denom), 0.f, 1.f) : 0.f;
			}
			return pctInv();
		}
		case efxrack::FX_Stutter:
			if (edit == 0)
				return fxClamp(v / 3.f, 0.f, 1.f);
			if (edit == 1)
				return fxClamp(std::log(fxClamp(v, 0.25f, 4.f) / 0.25f) / std::log(16.f), 0.f, 1.f);
			return pctInv();
		case efxrack::FX_Reverse:
			if (edit == 0)
				return fxClamp(v / 8.f, 0.f, 1.f);
			if (edit == 1)
				return v >= 0.5f ? 1.f : 0.f;
			return fxClamp(v / 127.f, 0.f, 1.f);
		default:
			return fxClamp(v / 127.f, 0.f, 1.f);
	}
}

// ---------------- Single-effect info table ----------------

struct FxSingleInfo {
	const char* slug;
	const char* moduleName;
	const char* edit1Name;
	const char* edit2Name;
	bool tempo;
	float edit1Default;
	float edit2Default;
};

inline const FxSingleInfo* fxSingleInfos() {
	static const FxSingleInfo infos[18] = {
		{"ChorusFlanger", "Effects Mission Chorus/Flanger", "Speed", "Depth", false, 64.f / 127.f, 64.f / 127.f},
		{"Phaser", "Effects Mission Phaser", "Speed", "Depth", false, 64.f / 127.f, 64.f / 127.f},
		{"RingModulator", "Effects Mission Ring Modulator", "OSC Freq", "Balance", false, 64.f / 127.f, 64.f / 127.f},
		{"Compressor", "Effects Mission Compressor", "Sensitivity", "Attack", false, 64.f / 127.f, 32.f / 127.f},
		{"Decimator", "Effects Mission Decimator", "Frequency", "Bit Depth", false, 64.f / 127.f, 64.f / 127.f},
		{"EQ", "Effects Mission EQ", "Low Gain", "High Gain", false, 0.5f, 0.5f},
		{"LowPassFilter", "Effects Mission Low Pass Filter", "Cutoff", "Resonance", false, 100.f / 127.f, 10.f / 127.f},
		{"HighPassFilter", "Effects Mission High Pass Filter", "Cutoff", "Resonance", false, 10.f / 127.f, 10.f / 127.f},
		{"Reverb", "Effects Mission Reverb", "Time", "Level", false, 64.f / 127.f, 64.f / 127.f},
		{"ModulationDelay", "Effects Mission Modulation Delay", "Time", "Depth", true, 32.f / 127.f, 64.f / 127.f},
		{"GrainShifter", "Effects Mission Grain Shifter", "Speed", "Balance", false, 0.5f, 64.f / 127.f},
		{"TalkingModulator", "Effects Mission Talking Modulator", "Formant", "Offset", false, 64.f / 127.f, 0.5f},
		{"PitchShifter", "Effects Mission Pitch Shifter", "Pitch", "Balance", false, 0.5f, 64.f / 127.f},
		{"Distortion", "Effects Mission Distortion", "Gain", "Level", false, 64.f / 127.f, 64.f / 127.f},
		{"BpmSyncDelay", "Effects Mission BPM Sync Delay", "Time", "Depth", true, 32.f / 127.f, 64.f / 127.f},
		{"ShortDelay", "Effects Mission Short Delay", "Time", "Depth", false, 32.f / 127.f, 64.f / 127.f},
		{"Stutter", "Effects Mission Stutter", "Division", "Length", true, 2.f / 3.f, 64.f / 127.f},
		{"Reverse", "Effects Mission Reverse", "Length", "Mode", true, 0.75f, 0.f},
	};
	return infos;
}
