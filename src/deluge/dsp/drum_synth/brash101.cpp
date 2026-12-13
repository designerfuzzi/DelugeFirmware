/*
 * BRASH101: an SH-101 style oscillator section as a Deluge synth engine.
 *
 * Copyright © 2026 the Deluge community.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The PolyBLEP is KR-106's (Ultramaster KR-106, Karl LaRocca, GPL-3.0), as BRUNO106 uses it. Not affiliated with or
 * endorsed by Roland.
 */

#include "dsp/drum_synth/brash101.h"
#include <algorithm>
#include <bit>
#include <cmath>

namespace deluge::dsp::drum_synth::brash101 {

namespace {

// Mixer levels at the top of each slider, a full saw being 1. The sub sits a touch under the saw and the noise under
// that, so all four up together lands about where BROOG's three oscillators do.
constexpr float kSawAmp = 1.f;
constexpr float kPulseAmp = 1.f;
constexpr float kSubAmp = 0.85f;
constexpr float kNoiseAmp = 0.7f;

// The coupling cap into the filter (5 Hz at 44.1 kHz, a TPT one pole's 2g / (1 + g)): the 25% sub and a narrow pulse
// carry DC
constexpr float kDcG = 3.562e-4f / (1.f + 3.562e-4f);

// The pulse's width: 50% at the knob's bottom, down to 4% high at its top
constexpr float kPwSpan = 0.46f;

/// The sub's value for each count of the VCO's cycles (2 bits): the 4013's outputs, the THIN mode their diode OR (low
/// for one cycle in four)
constexpr float kSub[3][4] = {
    {1.f, -1.f, 1.f, -1.f}, // OCT1: flips every cycle
    {1.f, 1.f, -1.f, -1.f}, // OCT2: every two
    {-1.f, 1.f, 1.f, 1.f},  // THIN
};

/// KR-106's PolyBLEP: a 4th order correction over two samples each side of a step of -2 (a saw's reset). t is the
/// phase, dt the step per sample, invDt its inverse.
[[gnu::noinline]] float polyBlep(float t, float dt, float invDt) {
	const float dt2 = dt + dt;
	if (t < dt) {
		const float x = t * invDt;
		const float x2 = x * x;
		return 0.25f * x2 * x2 - 0.66666667f * x2 * x + 1.33333333f * x - 1.f;
	}
	if (t < dt2) {
		const float u = 1.f - (t - dt) * invDt;
		const float u2 = u * u;
		return -0.08333333f * u2 * u2;
	}
	if (t > 1.f - dt) {
		const float x = (t - 1.f) * invDt;
		const float x2 = x * x;
		return -0.25f * x2 * x2 - 0.66666667f * x2 * x + 1.33333333f * x + 1.f;
	}
	if (t > 1.f - dt2) {
		const float u = 1.f + (t - 1.f + dt) * invDt;
		const float u2 = u * u;
		return 0.08333333f * u2 * u2;
	}
	return 0.f;
}

/// -1 to 1 from the seed
inline float uniform(uint32_t& seed) {
	seed = seed * 196314165u + 907633515u;
	return static_cast<float>(static_cast<int32_t>(seed)) * (1.f / 2147483648.f);
}

inline uint32_t bitsOf(float x) {
	return std::bit_cast<uint32_t>(x);
}

/// std::clamp(x, lo, hi) for 0 <= lo < hi, compared as integers (no wait on the FPU's flags)
inline float clampPos(float x, float lo, float hi) {
	const int32_t xi = std::bit_cast<int32_t>(x);
	return (xi < std::bit_cast<int32_t>(lo)) ? lo : (xi > std::bit_cast<int32_t>(hi)) ? hi : x;
}

} // namespace

void trigger(Voice& v, float slop, uint32_t seed) {
	auto rnd = [&]() { return uniform(seed); };
	slop = std::clamp(slop, 0.f, 1.f);
	// A real VCO's note to note spread at full slop: tuning sigma about 12 cents, level 2.4%
	const float cents = (rnd() + rnd() + rnd()) * 12.f * slop;
	v.pitchMul = exp2f(cents * (1.f / 1200.f));
	v.level = 1.f + rnd() * 0.024f * slop;
	if (!v.started) {
		// A fresh voice: the VCO was running all along, somewhere in its cycle
		v.phase = static_cast<uint32_t>((rnd() + 1.f) * 2147483647.f);
		v.count = static_cast<uint32_t>((rnd() + 1.f) * 2.f) & 3u; // rnd() is -1..1: 0..3 evenly, never negative
		v.seed = seed | 1u;
	}
}

void render(Voice& v, const Settings& s, uint32_t baseIncrement, float* out, int32_t n) {
	if (n <= 0) {
		return;
	}
	const float incF = clampPos(static_cast<float>(baseIncrement) * v.pitchMul, 4295.f, 0.45f * 4294967296.f);
	const uint32_t inc = static_cast<uint32_t>(incF);
	const uint32_t inc2 = inc + inc; // PolyBLEP corrects within two samples of a step...
	const uint32_t nearTop = ~inc2;  // ...on either side
	const float cps = static_cast<float>(inc) * (1.f / 4294967296.f);
	const float invDt = 1.f / cps;

	const float pwKnob = clampPos(s.pw, 0.f, 1.f);
	const uint32_t pwTarget = static_cast<uint32_t>((0.5f - kPwSpan * pwKnob) * 4294967296.f);
	const float lvl = v.level;
	const float pulseT = s.pulse * kPulseAmp * lvl;
	const float sawT = s.saw * kSawAmp * lvl;
	const float subT = s.sub * kSubAmp * lvl;
	const float noiseT = s.noise * kNoiseAmp * lvl;
	if (!v.started) {
		v.pwPhase = pwTarget;
		v.pulse = pulseT;
		v.saw = sawT;
		v.sub = subT;
		v.noise = noiseT;
		v.started = true;
	}
	const float inv = 1.f / static_cast<float>(n);
	const int32_t dPw = static_cast<int32_t>((static_cast<int64_t>(pwTarget) - v.pwPhase) / n);
	const float dPulse = (pulseT - v.pulse) * inv;
	const float dSaw = (sawT - v.saw) * inv;
	const float dSub = (subT - v.sub) * inv;
	const float dNoise = (noiseT - v.noise) * inv;
	const float* sub = kSub[std::min<uint8_t>(static_cast<uint8_t>(s.subMode), 2)];
	static constexpr float kSign[2] = {1.f, -1.f};

	// Pass 1: the VCO. Every compare is an integer one. The saw resets, the pulse rises and the sub steps on the
	// phase's wrap (one PolyBLEP serves all three, the sub's scaled by its own step); the pulse falls at pwPhase.
	uint32_t phase = v.phase, count = v.count, pwPhase = v.pwPhase;
	float aPulse = v.pulse, aSaw = v.saw, aSub = v.sub;
	for (int32_t i = 0; i < n; i++) {
		phase += inc;
		count += static_cast<uint32_t>(phase < inc);
		pwPhase += dPw;
		aPulse += dPulse;
		aSaw += dSaw;
		aSub += dSub;
		const float pos = static_cast<float>(phase) * (1.f / 4294967296.f);
		float saw = 2.f * pos - 1.f;
		float pulse = kSign[phase >= pwPhase]; // high for the first part of the cycle
		float sb = sub[count & 3u];
		if (phase < inc2 || phase > nearTop) [[unlikely]] {
			const float b = polyBlep(pos, cps, invDt);
			saw -= b;
			pulse += b;
			// The sub's step at this wrap: the one just taken, or the one coming
			const float step = (phase < inc2) ? sb - sub[(count - 1u) & 3u] : sub[(count + 1u) & 3u] - sb;
			sb += 0.5f * step * b;
		}
		const uint32_t sinceFall = phase - pwPhase;
		if (sinceFall < inc2 || sinceFall > nearTop) [[unlikely]] {
			pulse -= polyBlep(static_cast<float>(sinceFall) * (1.f / 4294967296.f), cps, invDt);
		}
		out[i] = saw * aSaw + pulse * aPulse + sb * aSub;
	}

	// Pass 2: the noise (white, as the SH-101's selected transistor)
	uint32_t seed = v.seed;
	float aNoise = v.noise;
	if (bitsOf(noiseT) != 0u || bitsOf(aNoise) != 0u) {
		for (int32_t i = 0; i < n; i++) {
			aNoise += dNoise;
			out[i] += uniform(seed) * aNoise;
		}
	}

	// Pass 3: the coupling cap. TPT one pole high pass: out = (x - dc)(1 - g'), dc = dc(1 - 2g') + 2g' x.
	constexpr float kDcKeep = 1.f - 2.f * kDcG, kDcIn = 2.f * kDcG, kDcOut = 1.f - kDcG;
	float dc = v.dc;
	for (int32_t i = 0; i < n; i++) {
		const float x = out[i];
		out[i] = (x - dc) * kDcOut;
		dc = dc * kDcKeep + kDcIn * x;
	}

	v.phase = phase;
	v.count = count & 3u;
	v.pwPhase = pwTarget;
	v.pulse = pulseT;
	v.saw = sawT;
	v.sub = subT;
	v.noise = noiseT;
	v.dc = dc;
	v.seed = seed;
}

} // namespace deluge::dsp::drum_synth::brash101
