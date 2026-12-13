/*
 * BRASH101: an SH-101 style oscillator section as a Deluge synth engine.
 *
 * Copyright © 2026 the Deluge community.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * One VCO making a saw, a pulse and a sub (one or two octaves down, or two down as a 25% pulse) from the same phase,
 * so the sub is locked to it as the SH-101's 4013 flip-flops are, plus white noise, on four mixer levels. Built on
 * BRUNO106's PolyBLEP oscillator (after Ultramaster KR-106, Karl LaRocca, GPL-3.0). The SH-101's facts (sub modes,
 * PWM, mixer) are from its service manual; joebritt/SH101_Disassembled, simozzer/Mz101 and charCulbert/picoh-101 were
 * read as references. The filter is the IR3109 in dsp/filter/bruno106.h with the SH-101's resonance loop
 * (FilterMode::BRASH101); envelopes, LFO, glide and the rest are the Deluge's own. Not affiliated with or endorsed by
 * Roland.
 */

#pragma once

#include <cstdint>

namespace deluge::dsp::drum_synth::brash101 {

/// The SUB OSC switch
enum class SubMode : uint8_t {
	OCT1, ///< One octave down, square
	OCT2, ///< Two octaves down, square
	THIN, ///< Two octaves down, a 25% pulse (low one cycle of the VCO's four)
	NUM,
};

/// Everything a render needs, worked out from the patch and controls once per buffer
struct Settings {
	float pulse, saw, sub, noise; ///< The source mixer's levels
	float pw;                     ///< Width knob (after any PWM cable), 0 = square, 1 = narrowest
	SubMode subMode;
};

/// One voice's running state. All zeros, then trigger(), is a valid start.
struct Voice {
	uint32_t phase;               ///< A cycle is 2^32, as the Deluge's oscillators
	uint32_t count;               ///< VCO cycles, the sub's flip-flops (2 bits used)
	uint32_t pwPhase;             ///< Where the pulse falls, in phase; where the last buffer ended
	float pitchMul;               ///< This note's tuning, from Slop
	float level;                  ///< This note's level, from Slop
	float pulse, saw, sub, noise; ///< Mixer levels where the last buffer ended, to ramp from
	float dc;                     ///< The coupling cap into the filter
	uint32_t seed;
	bool started;
};

/// A new note. The VCO runs free, as the SH-101's: a voice carrying on keeps its phase; only a fresh one starts
/// somewhere random. slop (0 to 1) spreads this note's tuning and level.
void trigger(Voice& v, float slop, uint32_t seed);

/// Render n samples into out (overwriting), a full saw being 1. baseIncrement is the Deluge's pitch.
void render(Voice& v, const Settings& s, uint32_t baseIncrement, float* out, int32_t n);

} // namespace deluge::dsp::drum_synth::brash101
