/*
 * Copyright © 2026 the Deluge community.
 *
 * This file is part of The Synthstrom Audible Deluge Firmware.
 *
 * The Synthstrom Audible Deluge Firmware is free software: you can redistribute it and/or modify it under the
 * terms of the GNU General Public License as published by the Free Software Foundation,
 * either version 3 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 * without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with this program.
 * If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include "definitions_cxx.hpp"
#include "dsp/drum_synth/drum_synth.h"
#include <cstdint>

class ModelStackWithThreeMainThings;
class ParamManager;
class Sound;

/// The Bribesynth control schema's shared settings: patch cables as controls (Glass panels and the Deluge set them the
/// same way), the engine switches that live on params (so cables, automation and parameter locks reach them), PWM's
/// source, and BROOG's DECAY switch.
namespace deluge::bribe {

/// The cable's amount from source to a patched param, 0 if there is none
int32_t cableAmount(ParamManager* params, PatchSource source, int32_t param);

/// Set a cable's amount as its menu does: made if needed (envelopes unipolar, the rest bipolar, as the synths' presets
/// make them), and deleted by the Deluge at 0
void setCable(ModelStackWithThreeMainThings* modelStack, PatchSource source, int32_t param, int32_t amount);

/// Set a patched param as a user's turn does (automation and parameter locks record it)
void setPatched(ModelStackWithThreeMainThings* modelStack, int32_t param, int32_t value);

/// BROOG's DECAY switch. On: each envelope releases at its decay's time (and decay edits from Glass move the release
/// too). Off: a quick fall.
void broogSetDecaySwitch(ModelStackWithThreeMainThings* modelStack, Sound* sound, bool on);

// Engine switches on params
// -------------------------------------------------------------------------------------------- See
// dsp::drum_synth::switchSlot: a switch's param at 0 follows the saved byte, above 0 picks the option itself.

/// The switch as it is now: the param's option, or the byte
int32_t switchRead(ParamManager* params, const dsp::drum_synth::Patch& patch, dsp::drum_synth::Patch::Param p);
/// Set a switch: the byte, and its param where it has one
void switchWrite(ModelStackWithThreeMainThings* modelStack, Sound* sound, dsp::drum_synth::Patch::Param p,
                 int32_t option);

// PWM source
// ----------------------------------------------------------------------------------------------------------- As the
// KR-106 and SH-101: the PW control is the slider. On MAN it is the width; on LFO (LFO 1) or ENV (envelope 2) the
// source sweeps the width from square to the slider: a cable to the PW param (LFO bipolar with the param at half, ENV
// unipolar with the param at square), as Glass sets them.

enum class PwmSource : uint8_t { MAN, LFO, ENV };
PwmSource pwmSource(ParamManager* params, int32_t param);
/// The slider, 0 to 127
int32_t pwmWidth(ParamManager* params, int32_t param);
/// The raw value the PW param takes for a slider value, setting the source's cable on the way
int32_t setPwmWidth(ModelStackWithThreeMainThings* modelStack, int32_t param, int32_t width);
void setPwmSource(ModelStackWithThreeMainThings* modelStack, int32_t param, PwmSource source);

} // namespace deluge::bribe
