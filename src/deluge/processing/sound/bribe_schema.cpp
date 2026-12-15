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

#include "processing/sound/bribe_schema.h"
#include "definitions.h"
#include "dsp/drum_synth/drum_synth.h"
#include "model/model_stack.h"
#include "modulation/params/param_collection_summary.h"
#include "modulation/params/param_manager.h"
#include "modulation/params/param_set.h"
#include "modulation/patch/patch_cable_set.h"
#include "processing/sound/drum_synth_params.h"
#include "processing/sound/sound.h"
#include <algorithm>

namespace deluge::bribe {

PLACE_SDRAM_TEXT int32_t cableAmount(ParamManager* params, PatchSource source, int32_t param) {
	if (params == nullptr) {
		return 0;
	}
	ParamCollectionSummary* summary = params->getPatchCableSetSummary();
	if (summary == nullptr || summary->paramCollection == nullptr) {
		return 0;
	}
	auto* cables = static_cast<PatchCableSet*>(summary->paramCollection);
	ParamDescriptor destination;
	destination.setToHaveParamOnly(param);
	const uint8_t c = cables->getPatchCableIndex(source, destination);
	return c == 255 ? 0 : cables->patchCables[c].param.getCurrentValue();
}

PLACE_SDRAM_TEXT void setCable(ModelStackWithThreeMainThings* modelStack, PatchSource source, int32_t param,
                               int32_t amount) {
	ParamCollectionSummary* summary = modelStack->paramManager->getPatchCableSetSummary();
	if (summary == nullptr || summary->paramCollection == nullptr) {
		return;
	}
	ParamDescriptor destination;
	destination.setToHaveParamOnly(param);
	ModelStackWithParamCollection* withCollection = modelStack->addParamCollectionSummary(summary);
	ModelStackWithParamId* withId = withCollection->addParamId(PatchCableSet::getParamId(destination, source));
	auto* cables = static_cast<PatchCableSet*>(summary->paramCollection);
	const bool existed = cables->getPatchCableIndex(source, destination) != 255;
	if (!existed && amount == 0) {
		return;
	}
	ModelStackWithAutoParam* withParam = summary->paramCollection->getAutoParamFromId(withId, amount != 0);
	if (withParam->autoParam == nullptr) {
		return;
	}
	if (!existed) {
		const uint8_t c = cables->getPatchCableIndex(source, destination);
		if (c != 255 && PatchCable::hasPolarity(source)) {
			const bool envelope = source == PatchSource::ENVELOPE_1 || source == PatchSource::ENVELOPE_2;
			cables->patchCables[c].polarity = envelope ? Polarity::UNIPOLAR : Polarity::BIPOLAR;
		}
	}
	if (withParam->autoParam->getCurrentValue() != amount) {
		withParam->autoParam->setCurrentValueInResponseToUserInput(amount, withParam);
	}
}

PLACE_SDRAM_TEXT void setPatched(ModelStackWithThreeMainThings* modelStack, int32_t param, int32_t value) {
	ModelStackWithAutoParam* withParam = modelStack->getPatchedAutoParamFromId(param);
	if (withParam->autoParam != nullptr && withParam->autoParam->getCurrentValue() != value) {
		withParam->autoParam->setCurrentValueInResponseToUserInput(value, withParam);
	}
}

PLACE_SDRAM_TEXT void broogSetDecaySwitch(ModelStackWithThreeMainThings* modelStack, Sound* sound, bool on) {
	namespace P = deluge::modulation::params;
	sound->sources[0].editDrumPatch().set(deluge::dsp::drum_synth::Patch::BROOG_DECAY_SW, on);
	PatchedParamSet* patched = modelStack->paramManager->getPatchedParamSet();
	// Off: the quick fall the instrument's switch gives (the Glass panel's slider at 1 of 50)
	constexpr int32_t kQuickRelease = (16383 / 50 - 8192) * (1 << 18);
	for (int32_t e = 0; e < 2; e++) {
		const int32_t value = on ? patched->getValue(P::LOCAL_ENV_0_DECAY + e) : kQuickRelease;
		ModelStackWithAutoParam* withParam = modelStack->getPatchedAutoParamFromId(P::LOCAL_ENV_0_RELEASE + e);
		if (withParam->autoParam != nullptr && withParam->autoParam->getCurrentValue() != value) {
			withParam->autoParam->setCurrentValueInResponseToUserInput(value, withParam);
		}
	}
}

// Engine switches on params
// ---------------------------------------------------------------------------------------------

namespace {
using dsp::drum_synth::DrumControls;
using dsp::drum_synth::kDrumControlParams;
using dsp::drum_synth::Patch;

int32_t valueOf(int32_t raw) {
	return std::clamp<int32_t>((DrumControls::toKnob(raw) + 0x80) >> 8, 0, 127);
}
} // namespace

PLACE_SDRAM_TEXT int32_t switchRead(ParamManager* params, const Patch& patch, Patch::Param p) {
	const int32_t slot = dsp::drum_synth::switchSlot(p);
	if (slot >= 0 && params != nullptr && params->containsAnyMainParamCollections()) {
		const int32_t option = dsp::drum_synth::switchFromValue(
		    valueOf(params->getPatchedParamSet()->getValue(kDrumControlParams[slot])), Patch::maxValue(p) + 1);
		if (option >= 0) {
			return option;
		}
	}
	return patch.get(p);
}

PLACE_SDRAM_TEXT void switchWrite(ModelStackWithThreeMainThings* modelStack, Sound* sound, Patch::Param p,
                                  int32_t option) {
	const int32_t options = Patch::maxValue(p) + 1;
	option = std::clamp<int32_t>(option, 0, options - 1);
	sound->sources[0].editDrumPatch().set(p, static_cast<uint8_t>(option));
	const int32_t slot = dsp::drum_synth::switchSlot(p);
	if (slot >= 0 && modelStack != nullptr) {
		setPatched(modelStack, kDrumControlParams[slot],
		           DrumControls::fromValue(dsp::drum_synth::switchToValue(option, options)));
	}
}

// PWM source
// ------------------------------------------------------------------------------------------------------------

namespace {
using dsp::drum_synth::DrumControls;
/// A slider value (0 to 127) as the sweep's cable amount: the width's knob units, shifted as the Glass panels do
constexpr int32_t pwmCableFor(int32_t width) {
	return width << 23;
}
constexpr int32_t pwmWidthFromCable(int32_t cable) {
	return std::clamp<int32_t>((cable + (1 << 22)) >> 23, 0, 127);
}
PatchSource sourceCable(PwmSource source) {
	return source == PwmSource::ENV ? PatchSource::ENVELOPE_1 : PatchSource::LFO_GLOBAL_1;
}
/// Where the slider's param sits under a source, as Glass sets it: both sweep from square up to the width, the LFO
/// (bipolar) around half of it, ENV (unipolar) up from square
int32_t pwmBaseFor(PwmSource source, int32_t width) {
	return DrumControls::fromKnob(source == PwmSource::LFO ? (width << 8) / 2 : 0);
}
} // namespace

PLACE_SDRAM_TEXT PwmSource pwmSource(ParamManager* params, int32_t param) {
	if (cableAmount(params, PatchSource::LFO_GLOBAL_1, param) != 0) {
		return PwmSource::LFO;
	}
	if (cableAmount(params, PatchSource::ENVELOPE_1, param) != 0) {
		return PwmSource::ENV;
	}
	return PwmSource::MAN;
}

PLACE_SDRAM_TEXT int32_t pwmWidth(ParamManager* params, int32_t param) {
	const PwmSource source = pwmSource(params, param);
	if (source == PwmSource::MAN) {
		return std::clamp<int32_t>((DrumControls::toKnob(params->getPatchedParamSet()->getValue(param)) + 0x80) >> 8, 0,
		                           127);
	}
	return pwmWidthFromCable(cableAmount(params, sourceCable(source), param));
}

PLACE_SDRAM_TEXT int32_t setPwmWidth(ModelStackWithThreeMainThings* modelStack, int32_t param, int32_t width) {
	width = std::clamp<int32_t>(width, 0, 127);
	const PwmSource source = pwmSource(modelStack->paramManager, param);
	if (source == PwmSource::MAN) {
		return DrumControls::fromValue(width);
	}
	// The source sweeps from square to the slider. Never 0 there, which would delete the cable and with it the source
	setCable(modelStack, sourceCable(source), param, pwmCableFor(std::max<int32_t>(width, 1)));
	return pwmBaseFor(source, width);
}

PLACE_SDRAM_TEXT void setPwmSource(ModelStackWithThreeMainThings* modelStack, int32_t param, PwmSource to) {
	ParamManager* params = modelStack->paramManager;
	const PwmSource from = pwmSource(params, param);
	if (from == to) {
		return;
	}
	const int32_t width = pwmWidth(params, param);
	setCable(modelStack, PatchSource::LFO_GLOBAL_1, param, 0);
	setCable(modelStack, PatchSource::ENVELOPE_1, param, 0);
	if (to == PwmSource::MAN) {
		setPatched(modelStack, param, DrumControls::fromValue(width));
		return;
	}
	setPatched(modelStack, param, pwmBaseFor(to, width));
	setCable(modelStack, sourceCable(to), param, pwmCableFor(std::max<int32_t>(width, 1)));
}

} // namespace deluge::bribe
