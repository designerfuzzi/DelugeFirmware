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
#include "processing/sound/bribe_schema.h"

#include "dsp/drum_synth/drum_synth.h"
#include "gui/menu_item/integer.h"
#include "gui/menu_item/patched_param/integer.h"
#include "gui/menu_item/selection.h"
#include "gui/ui/sound_editor.h"
#include "gui/views/view.h"
#include "hid/display/display.h"
#include "hid/display/oled.h"
#include "model/model_stack.h"
#include "model/song/song.h"
#include "modulation/automation/auto_param.h"
#include "modulation/params/param.h"
#include "processing/sound/drum_synth_params.h"
#include "processing/sound/sound.h"
#include "util/functions.h"

namespace deluge::gui::menu_item::drum_synth {

using deluge::dsp::drum_synth::Engine;
using deluge::dsp::drum_synth::Patch;

/// The drum synth always lives on osc 1
inline Patch& currentPatch() {
	return soundEditor.currentSound->sources[0].editDrumPatch();
}

/// Shown only when the sound's drum synth engine reads this setting
inline bool usedBySound(ModControllableAudio* modControllable, Patch::Param param) {
	// Patched sound menus are only ever opened on a Sound
	const auto* sound = static_cast<Sound*>(modControllable);
	return Patch::isUsedBy(param, sound->sources[0].drumPatch().engine());
}

using deluge::dsp::drum_synth::DrumControls;

using deluge::dsp::drum_synth::cycEngineName;
using deluge::dsp::drum_synth::cycKnobName;

/// Set a patched param of the sound being edited, as turning its knob would (so it can be undone and automated)
inline void setSoundParam(int32_t p, int32_t value) {
	char memory[MODEL_STACK_MAX_SIZE];
	ModelStackWithAutoParam* modelStack = soundEditor.getCurrentModelStack(memory)->getPatchedAutoParamFromId(p);
	modelStack->autoParam->setCurrentValueInResponseToUserInput(value, modelStack);
}

/// Custom 2 / Custom 3 (the last gold knob pair) carry the engine's two key settings. NUM_ENGINES puts the Deluge's
/// defaults back.
inline void setDrumKnobs(Sound& sound, Engine engine) {
	sound.setDrumSynthKnobs(engine);
	view.setKnobIndicatorLevels();
}

inline DrumControls currentControls() {
	return deluge::dsp::drum_synth::readDrumControls(*soundEditor.currentParamManager->getPatchedParamSet());
}

inline void setControls(const DrumControls& controls) {
	for (int32_t i = 0; i < DrumControls::NUM_SLOTS; i++) {
		setSoundParam(deluge::dsp::drum_synth::kDrumControlParams[i], controls.values[i]);
	}
}

/// A patch cable on the sound being edited, as a user value. 0 takes the cable away.
inline void setCable(int32_t p, PatchSource source, int32_t userValue) {
	namespace params = deluge::modulation::params;
	ParamDescriptor descriptor;
	descriptor.setToHaveParamAndSource(p, source);
	char memory[MODEL_STACK_MAX_SIZE];
	ModelStackWithThreeMainThings* modelStack = soundEditor.getCurrentModelStack(memory);
	ParamCollectionSummary* summary = modelStack->paramManager->getPatchCableSetSummary();
	ModelStackWithParamId* modelStackWithParamId =
	    modelStack->addParamCollectionSummary(summary)->addParamId(descriptor.data);
	ModelStackWithAutoParam* modelStackWithParam =
	    summary->paramCollection->getAutoParamFromId(modelStackWithParamId, userValue != 0);
	if (modelStackWithParam->autoParam != nullptr) {
		modelStackWithParam->autoParam->setCurrentValueInResponseToUserInput(
		    getParamFromUserValue(params::PATCH_CABLE, userValue), modelStackWithParam);
	}
}

/// Envelope 2 to pitch on the sound being edited, as a patch cable user value. 0 takes the cable away.
inline void setPitchCable(int32_t userValue) {
	setCable(deluge::modulation::params::LOCAL_PITCH_ADJUST, PatchSource::ENVELOPE_1, userValue);
}

/// BROPHET is a synth, not a hit: once its row setup is in, the sound gets a polysynth's filter and envelopes. The
/// BROPHET filter (Pro-54's own) a little closed, a touch of resonance, envelope 2 opening it, and a held envelope 1.
inline void setupBrophetSound() {
	namespace params = deluge::modulation::params;
	Sound& sound = *soundEditor.currentSound;
	auto user = [](int32_t p, int32_t value) { setSoundParam(p, getParamFromUserValue(p, value)); };
	sound.lpfMode = FilterMode::BROPHET;
	user(params::LOCAL_LPF_FREQ, 28);
	user(params::LOCAL_LPF_RESONANCE, 12);
	user(params::LOCAL_ENV_1_ATTACK, 0);
	user(params::LOCAL_ENV_1_DECAY, 22);
	user(params::LOCAL_ENV_1_SUSTAIN, 12);
	user(params::LOCAL_ENV_1_RELEASE, 15);
	setCable(params::LOCAL_LPF_FREQ, PatchSource::ENVELOPE_1, 18);
}

/// BRUNO106 is a synth too: the BRUNO106 filter (KR-106's IR3109) a little closed, a touch of resonance, envelope 2
/// opening it, and a held envelope 1, as BROPHET
inline void setupBruno106Sound() {
	namespace params = deluge::modulation::params;
	Sound& sound = *soundEditor.currentSound;
	auto user = [](int32_t p, int32_t value) { setSoundParam(p, getParamFromUserValue(p, value)); };
	sound.lpfMode = FilterMode::BRUNO106;
	user(params::LOCAL_LPF_FREQ, 28);
	user(params::LOCAL_LPF_RESONANCE, 12);
	user(params::LOCAL_ENV_1_ATTACK, 0);
	user(params::LOCAL_ENV_1_DECAY, 22);
	user(params::LOCAL_ENV_1_SUSTAIN, 12);
	user(params::LOCAL_ENV_1_RELEASE, 15);
	setCable(params::LOCAL_LPF_FREQ, PatchSource::ENVELOPE_1, 18);
}

/// BROOG is a monosynth: the BROOG filter (CA-72's ladder) half closed, envelope 2 opening it as the filter contour,
/// envelope 1 as the loudness contour, mono (poly is a switch away), and the mod wheel on its MODULATION wheel
inline void setupBroogSound() {
	namespace params = deluge::modulation::params;
	Sound& sound = *soundEditor.currentSound;
	auto user = [](int32_t p, int32_t value) { setSoundParam(p, getParamFromUserValue(p, value)); };
	sound.lpfMode = FilterMode::BROOG;
	if (!soundEditor.editingKitRow()) {
		sound.polyphonic = PolyphonyMode::MONO;
	}
	user(params::LOCAL_LPF_FREQ, 24);
	user(params::LOCAL_LPF_RESONANCE, 10);
	user(params::LOCAL_ENV_0_ATTACK, 0);
	user(params::LOCAL_ENV_0_DECAY, 20);
	user(params::LOCAL_ENV_0_SUSTAIN, 50);
	user(params::LOCAL_ENV_0_RELEASE, 6);
	user(params::LOCAL_ENV_1_ATTACK, 0);
	user(params::LOCAL_ENV_1_DECAY, 22);
	user(params::LOCAL_ENV_1_SUSTAIN, 14);
	user(params::LOCAL_ENV_1_RELEASE, 6);
	setCable(params::LOCAL_LPF_FREQ, PatchSource::ENVELOPE_1, 20);
	setCable(deluge::dsp::drum_synth::kDrumControlParams[DrumControls::BROOG_MOD_AMOUNT], PatchSource::Y, 50);
}

/// BRASH101 is a monosynth after the SH-101: the BRASH101 filter (the IR3109 with the 101's resonance loop) half
/// closed, envelope 2 opening it (VCF ENV), envelope 1 the same shape as the 101's one ENV running the VCA, mono, no
/// glide. The LFO is LFO 1, its VCO MOD the mod depth knob (LFO 1 to pitch), as on any synth.
inline void setupBrash101Sound() {
	namespace params = deluge::modulation::params;
	Sound& sound = *soundEditor.currentSound;
	auto user = [](int32_t p, int32_t value) { setSoundParam(p, getParamFromUserValue(p, value)); };
	sound.lpfMode = FilterMode::BRASH101;
	if (!soundEditor.editingKitRow()) {
		sound.polyphonic = PolyphonyMode::MONO;
	}
	user(params::LOCAL_LPF_FREQ, 22);
	user(params::LOCAL_LPF_RESONANCE, 14);
	user(params::LOCAL_ENV_0_ATTACK, 0);
	user(params::LOCAL_ENV_0_DECAY, 20);
	user(params::LOCAL_ENV_0_SUSTAIN, 30);
	user(params::LOCAL_ENV_0_RELEASE, 8);
	user(params::LOCAL_ENV_1_ATTACK, 0);
	user(params::LOCAL_ENV_1_DECAY, 20);
	user(params::LOCAL_ENV_1_SUSTAIN, 30);
	user(params::LOCAL_ENV_1_RELEASE, 8);
	setCable(params::LOCAL_LPF_FREQ, PatchSource::ENVELOPE_1, 22);
}

/// Set the sound being edited up as a drum synth row sits in its kit: transpose, both envelopes as percussive
/// one-shots, envelope 2 on pitch where the engine wants a drop, polyphony, filters open (the high pass on for hats and
/// cymbals), osc 2 and noise off, tune centred. Whatever the row was before (a sample, an LXR kick tuned down 29
/// semitones, a hat behind a high pass), the engine then sounds as it does in its kit.
inline void applyRowSetup(const deluge::dsp::drum_synth::RowSetup& row) {
	namespace params = deluge::modulation::params;
	Sound& sound = *soundEditor.currentSound;
	sound.killAllVoices();
	sound.polyphonic = row.choke ? PolyphonyMode::CHOKE : PolyphonyMode::AUTO;
	sound.sources[0].transpose = row.transpose;
	sound.sources[0].setCents(row.cents);
	// Kicks send full to the sidechain; anything else lets go of a full send a kick left behind
	if (row.kick) {
		sound.sideChainSendLevel = Sound::kSideChainSendFull;
	}
	else if (sound.sideChainSendLevel == Sound::kSideChainSendFull) {
		sound.sideChainSendLevel = 0;
	}

	auto user = [](int32_t p, int32_t value) { setSoundParam(p, getParamFromUserValue(p, value)); };
	user(params::LOCAL_ENV_0_ATTACK, 0);
	user(params::LOCAL_ENV_0_DECAY, row.decay);
	user(params::LOCAL_ENV_0_SUSTAIN, row.sustain);
	user(params::LOCAL_ENV_0_RELEASE, row.release);
	user(params::LOCAL_ENV_1_ATTACK, 0);
	user(params::LOCAL_ENV_1_DECAY, row.env2Decay);
	user(params::LOCAL_ENV_1_SUSTAIN, 0);
	user(params::LOCAL_ENV_1_RELEASE, 0);
	setPitchCable(row.pitchCable);
	setSoundParam(params::LOCAL_LPF_FREQ, 2147483647);
	setSoundParam(params::LOCAL_LPF_RESONANCE, -2147483648);
	if (row.hpf >= 0) {
		user(params::LOCAL_HPF_FREQ, row.hpf);
	}
	else {
		setSoundParam(params::LOCAL_HPF_FREQ, -2147483648);
	}
	setSoundParam(params::LOCAL_HPF_RESONANCE, -2147483648);
	setSoundParam(params::LOCAL_OSC_A_VOLUME, 2147483647);
	setSoundParam(params::LOCAL_OSC_B_VOLUME, -2147483648);
	setSoundParam(params::LOCAL_NOISE_VOLUME, -2147483648);
	setSoundParam(params::LOCAL_OSC_A_PITCH_ADJUST, 0);
	setSoundParam(params::LOCAL_PITCH_ADJUST, 0);
}

/// The LXR voices' own decay, which a row setup sets after their controls
inline void setEngineDecay(const deluge::dsp::drum_synth::RowSetup& row) {
	if (row.engineDecay >= 0) {
		setSoundParam(deluge::dsp::drum_synth::kDrumControlParams[DrumControls::COMMON_DECAY],
		              DrumControls::fromValue(row.engineDecay));
	}
}

/// RINGS' sympathetic strings and chords share eight strings between their voices, as Rings does: 4 voices of 2 strings
/// (POLY 4) or 2 voices of 4 (POLY 2), set through Max voices so a note past the limit lets the oldest go. Max voices
/// can still be changed after. Moving to a model without strings puts the Deluge's 8 back.
inline void setRingsVoiceLimit(Sound& sound, const Patch& patch) {
	namespace rings = deluge::dsp::drum_synth::rings;
	const auto m = static_cast<rings::Model>(patch.get(Patch::RINGS_MODEL));
	if (m == rings::Model::SYMPATHETIC || m == rings::Model::CHORD) {
		sound.maxVoiceCount = (patch.get(Patch::RINGS_POLY) != 0) ? 2 : 4;
	}
	else if (sound.maxVoiceCount == 2 || sound.maxVoiceCount == 4) {
		sound.maxVoiceCount = 8;
	}
}

/// Put the sound being edited onto a drum synth engine, or move it between engines. Each new engine starts from its
/// defaults, set up as its kit row is (applyRowSetup), so what SYNTH MODE previews is what the kit plays: the Cyc
/// engines as in the Cycles kit, the LXR voices as their kick, snare and cymbal rows. A sound that wasn't a drum synth
/// also gets envelope 2 as a short blip to patch to pitch for a snap. Moving between variants of DXIA or DIIA keeps
/// their settings. fresh: start the engine from its defaults even if it's already playing.
inline void setDrumEngine(Engine engine, uint8_t variant = 0, bool fresh = false) {
	using deluge::dsp::drum_synth::isCyc;
	using deluge::dsp::drum_synth::isGin;
	using deluge::dsp::drum_synth::isXia;
	Sound& sound = *soundEditor.currentSound;
	Source& source = sound.sources[0];
	Patch& patch = source.editDrumPatch();
	const bool wasDrumSynth = source.oscType == OscType::DRUM_SYNTH;
	const Engine from = patch.engine();
	using deluge::dsp::drum_synth::isRings;
	namespace rings = deluge::dsp::drum_synth::rings;
	// Another RINGS model keeps the knobs and the envelope, as turning Rings' model switch does
	if (wasDrumSynth && isRings(engine) && isRings(from) && !fresh) {
		if (variant != patch.get(Patch::RINGS_MODEL)) {
			sound.killAllVoices();
			patch.set(Patch::RINGS_MODEL, variant);
			setRingsVoiceLimit(sound, patch);
			soundEditor.markInstrumentAsEdited();
		}
		return;
	}

	if (!wasDrumSynth) {
		sound.killAllVoices();
		if (sound.getSynthMode() != SynthMode::SUBTRACTIVE) {
			sound.setSynthMode(SynthMode::SUBTRACTIVE, currentSong);
		}
		source.setOscType(OscType::DRUM_SYNTH);
		for (const auto& [p, userValue] : deluge::dsp::drum_synth::kDrumSynthEnvelope2) {
			setSoundParam(p, getParamFromUserValue(p, userValue));
		}
		// Patch cables can reach the drum controls now
		sound.setupPatchingForAllParamManagers(currentSong);
	}
	// Moving to another variant of DXIA or DIIA starts that variant's own preset too
	const bool sameVariant = !isXia(engine) || variant == patch.get(Patch::XIA_VARIANT);
	if (wasDrumSynth && engine == from && sameVariant && !fresh) {
		return;
	}

	deluge::dsp::drum_synth::RowSetup row = deluge::dsp::drum_synth::rowSetupForEngine(engine, variant);
	// ULTRAKIK and TRIBE on a synth play at the note, for 808 lines (and glides with portamento); a kit row drops
	// them to their place in a kit
	if ((deluge::dsp::drum_synth::isUltrakik(engine) || deluge::dsp::drum_synth::isTribe(engine))
	    && !soundEditor.editingKitRow()) {
		row.transpose = 0;
	}
	applyRowSetup(row);
	if (isXia(engine)) {
		patch.setXiaPreset(engine, variant);
	}
	else if (isCyc(engine)) {
		patch.setCycPreset(engine);
	}
	else if (isGin(engine)) {
		patch.setGinSound(deluge::dsp::drum_synth::gin::defaultSound());
	}
	else if (deluge::dsp::drum_synth::isUltrakik(engine)) {
		patch.setUltrakikPreset();
	}
	else if (deluge::dsp::drum_synth::isTribe(engine)) {
		patch.setTribe(deluge::dsp::drum_synth::tribeRow(engine));
	}
	else if (isRings(engine)) {
		patch.setRingsModel(static_cast<rings::Model>(variant));
		setRingsVoiceLimit(sound, patch);
	}
	else if (deluge::dsp::drum_synth::isBrophet(engine)) {
		patch.setBrophet();
	}
	else if (deluge::dsp::drum_synth::isBruno106(engine)) {
		patch.setBruno106();
	}
	else if (deluge::dsp::drum_synth::isBroog(engine)) {
		patch.setBroog();
	}
	else if (deluge::dsp::drum_synth::isBrash101(engine)) {
		patch.setBrash101();
	}
	else {
		patch.setPreset(deluge::dsp::drum_synth::presetForLxrEngine(engine));
	}
	patch.set(Patch::SNAPPY_DECAY, deluge::dsp::drum_synth::snappyByDefault(engine) ? 1 : 0);
	setControls(deluge::dsp::drum_synth::controlsFromPatch(patch));
	setEngineDecay(row);
	if (deluge::dsp::drum_synth::isBrophet(engine)) {
		setupBrophetSound();
	}
	if (deluge::dsp::drum_synth::isBruno106(engine)) {
		setupBruno106Sound();
	}
	if (deluge::dsp::drum_synth::isBroog(engine)) {
		setupBroogSound();
	}
	if (deluge::dsp::drum_synth::isBrash101(engine)) {
		setupBrash101Sound();
	}
	// TRIBE's accent: velocity strikes harder
	if (deluge::dsp::drum_synth::isTribe(engine)) {
		setCable(deluge::dsp::drum_synth::kDrumControlParams[DrumControls::TR_ATTACK], PatchSource::VELOCITY,
		         deluge::dsp::drum_synth::kTribeAccentCable);
	}
	setDrumKnobs(sound, engine);
	soundEditor.markInstrumentAsEdited();
}

/// Back from a drum synth to the Deluge's own oscillators: a sample on a kit row, a saw on a synth
inline void leaveDrumSynth() {
	Sound& sound = *soundEditor.currentSound;
	Source& source = sound.sources[0];
	if (source.oscType != OscType::DRUM_SYNTH) {
		return;
	}
	deluge::dsp::drum_synth::storeControlsInPatch(currentControls(), source.editDrumPatch());
	sound.killAllVoices();
	source.setOscType(soundEditor.editingKitRow() ? OscType::SAMPLE : OscType::SAW);
	// GIN's EQ frequency sits on the sample start offset
	setSoundParam(modulation::params::LOCAL_OSC_A_START_OFFSET, 0);
	// Cables to the drum controls only work on a drum synth
	sound.setupPatchingForAllParamManagers(currentSong);
	setDrumKnobs(sound, Engine::NUM_ENGINES);
	soundEditor.markInstrumentAsEdited();
}

/// One drum synth control, edited 0-127 like the LXR's and the Cycles' knobs. It is a real patched param underneath, so
/// it can be parameter locked, automated, MIDI learned and put on a gold knob.
class Control : public patched_param::Integer {
public:
	Control(l10n::String name, int32_t slot)
	    : patched_param::Integer(name, deluge::dsp::drum_synth::kDrumControlParams[slot]) {}

	[[nodiscard]] int32_t getMaxValue() const override { return 127; }
	[[nodiscard]] int32_t getMinValue() const override { return 0; }

protected:
	void readCurrentValue() override {
		const int32_t raw = soundEditor.currentParamManager->getPatchedParamSet()->getValue(getP());
		setValue(std::clamp<int32_t>((DrumControls::toKnob(raw) + 0x80) >> 8, 0, 127));
	}
	int32_t getFinalValue() override { return DrumControls::fromValue(getValue()); }
};

/// A control of the XIA engines. engine NUM_ENGINES: shown for both.
class XiaControl final : public Control {
public:
	XiaControl(l10n::String name, Engine engine, DrumControls::Slot slot) : Control(name, slot), engine_(engine) {}

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		const Engine engine = sound->sources[0].drumPatch().engine();
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && ((engine_ == Engine::NUM_ENGINES) ? deluge::dsp::drum_synth::isXia(engine) : engine == engine_);
	}

private:
	Engine engine_;
};

/// A knob of the Cyc engines: one of the four macros, or the amp decay. Named the way the current engine names it.
class CycControl final : public Control {
public:
	CycControl(l10n::String name, DrumControls::Slot slot) : Control(name, slot), slot_(slot) {}

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isCyc(sound->sources[0].drumPatch().engine());
	}
	[[nodiscard]] std::string_view getName() const override { return l10n::getView(currentName()); }
	[[nodiscard]] std::string_view getTitle() const override { return l10n::getView(currentName()); }

private:
	[[nodiscard]] l10n::String currentName() const {
		const Sound* sound = soundEditor.currentSound;
		return cycKnobName((sound != nullptr) ? sound->sources[0].drumPatch().engine() : Engine::CYC_KIK, slot_);
	}
	DrumControls::Slot slot_;
};

/// A continuous setting of GIN
class GinControl final : public Control {
public:
	using Control::Control;

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isGin(sound->sources[0].drumPatch().engine());
	}
};

/// A continuous setting of ULTRAKIK
class UltrakikControl final : public Control {
public:
	using Control::Control;

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isUltrakik(sound->sources[0].drumPatch().engine());
	}
};

/// A knob of TRIBE, named the way the current voice names it
class TribeControl final : public Control {
public:
	TribeControl(l10n::String name, DrumControls::Slot slot) : Control(name, slot), slot_(slot) {}

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isTribe(sound->sources[0].drumPatch().engine());
	}
	[[nodiscard]] std::string_view getName() const override { return l10n::getView(currentName()); }
	[[nodiscard]] std::string_view getTitle() const override { return l10n::getView(currentName()); }

private:
	[[nodiscard]] l10n::String currentName() const {
		const Sound* sound = soundEditor.currentSound;
		return deluge::dsp::drum_synth::tribeKnobName(
		    (sound != nullptr) ? sound->sources[0].drumPatch().engine() : Engine::TR_KICK, slot_);
	}
	DrumControls::Slot slot_;
};

/// A continuous setting of RINGS
class RingsControl final : public Control {
public:
	using Control::Control;

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isRings(sound->sources[0].drumPatch().engine());
	}
};

/// A continuous setting of BROPHET
class BrophetControl final : public Control {
public:
	using Control::Control;

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isBrophet(sound->sources[0].drumPatch().engine());
	}
};

/// A continuous setting of BRUNO106
class Bruno106Control final : public Control {
public:
	using Control::Control;

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isBruno106(sound->sources[0].drumPatch().engine());
	}
};

/// A continuous setting of BROOG. Turning a mixer volume up on the Deluge also switches that source's rocker back on
/// (Glass's rockers now only set the volume to 0; songs saved with a rocker off keep it until the volume moves).
class BroogControl final : public Control {
public:
	BroogControl(l10n::String name, int32_t slot) : Control(name, slot), slot_(slot) {}

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isBroog(sound->sources[0].drumPatch().engine());
	}

protected:
	/// Called by the write (patched_param::Integer's writeCurrentValue is final): a volume above 0 is its rocker on
	int32_t getFinalValue() override {
		const int32_t bit = rockerBit();
		if (bit != 0 && getValue() > 0) {
			Patch& patch = currentPatch();
			patch.set(Patch::BROOG_MIX_OFF, patch.get(Patch::BROOG_MIX_OFF) & ~bit);
		}
		return Control::getFinalValue();
	}

private:
	[[nodiscard]] int32_t rockerBit() const {
		switch (slot_) {
		case DrumControls::BROOG_MIX1:
			return 1;
		case DrumControls::BROOG_MIX2:
			return 2;
		case DrumControls::BROOG_MIX3:
			return 4;
		case DrumControls::BROOG_NOISE:
			return 8;
		default:
			return 0;
		}
	}
	int32_t slot_;
};

/// A continuous setting of BRASH101
class Brash101Control final : public Control {
public:
	using Control::Control;

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isBrash101(sound->sources[0].drumPatch().engine());
	}
};

/// A Bribe engine's switch on its param (see dsp::drum_synth::switchSlot): a patched param, so patch cables,
/// automation, parameter locks and learning reach it, shown and turned as its options. options gives their names (its
/// value is never used); remap, if given, is the menu's order to the saved order and back.
class SwitchParam final : public patched_param::Integer {
public:
	SwitchParam(l10n::String name, Patch::Param param, Selection& options, const uint8_t* remap = nullptr)
	    : patched_param::Integer(name, deluge::dsp::drum_synth::kDrumControlParams[slotOf(param)]), param_(param),
	      options_(options), remap_(remap) {}

	[[nodiscard]] int32_t getMinValue() const override { return 0; }
	[[nodiscard]] int32_t getMaxValue() const override { return Patch::maxValue(param_); }
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH && usedBySound(modControllable, param_);
	}
	deluge::vector<std::string_view> options(Selection::OptType type) { return options_.getOptions(type); }
	void drawValue() override {
		if (display->haveOLED()) {
			renderUIsForOled();
			return;
		}
		const auto options = options_.getOptions();
		display->setScrollingText(options[std::clamp<int32_t>(getValue(), 0, options.size() - 1)].data());
	}
	void drawPixelsForOled() override {
		const auto options = options_.getOptions();
		const std::string text{options[std::clamp<int32_t>(getValue(), 0, options.size() - 1)]};
		deluge::hid::display::OLED::main.drawStringCentred(text.c_str(), 18 + OLED_MAIN_TOPMOST_PIXEL, kTextBigSpacingX,
		                                                   kTextBigSizeY);
	}

protected:
	void readCurrentValue() override {
		const int32_t saved = deluge::bribe::switchRead(soundEditor.currentParamManager, currentPatch(), param_);
		setValue(remap_ != nullptr ? remap_[saved] : saved);
	}
	/// Called by the write (patched_param::Integer's writeCurrentValue is final): the switch's byte too
	int32_t getFinalValue() override {
		const int32_t option = std::clamp<int32_t>(getValue(), 0, getMaxValue());
		const int32_t saved = remap_ != nullptr ? remap_[option] : option;
		currentPatch().set(param_, saved);
		return DrumControls::fromValue(deluge::dsp::drum_synth::switchToValue(saved, Patch::maxValue(param_) + 1));
	}

private:
	static int32_t slotOf(Patch::Param p) { return std::max<int32_t>(deluge::dsp::drum_synth::switchSlot(p), 0); }
	Patch::Param param_;
	Selection& options_;
	const uint8_t* remap_;
};

/// BRUNO106's and BRASH101's PWM source, as their switch: MAN, LFO (LFO 1) or, on BRASH101, ENV (envelope 2). The
/// source sweeps the width from square to the PW slider: see deluge::bribe::setPwmSource.
class PwmSource final : public Selection {
public:
	PwmSource(l10n::String name, Engine engine, int32_t slot) : Selection(name), engine_(engine), slot_(slot) {}

	void readCurrentValue() override {
		const auto source = deluge::bribe::pwmSource(soundEditor.currentParamManager, param());
		setValue(std::min<int32_t>(static_cast<int32_t>(source), withEnv() ? 2 : 1));
	}
	void writeCurrentValue() override {
		char memory[MODEL_STACK_MAX_SIZE];
		deluge::bribe::setPwmSource(soundEditor.getCurrentModelStack(memory), param(),
		                            static_cast<deluge::bribe::PwmSource>(getValue()));
	}
	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		if (withEnv()) {
			return {l10n::getView(STRING_FOR_PWM_MAN), l10n::getView(STRING_FOR_PWM_LFO),
			        l10n::getView(STRING_FOR_PWM_ENV)};
		}
		return {l10n::getView(STRING_FOR_PWM_MAN), l10n::getView(STRING_FOR_PWM_LFO)};
	}
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH && sound->sources[0].drumPatch().engine() == engine_;
	}

private:
	[[nodiscard]] bool withEnv() const { return engine_ == Engine::BRASH101; }
	[[nodiscard]] int32_t param() const { return deluge::dsp::drum_synth::kDrumControlParams[slot_]; }
	Engine engine_;
	int32_t slot_;
};

/// BRUNO106's and BRASH101's PW slider: the width on MAN; on LFO or ENV, how far the source sweeps it
class PwControl final : public Control {
public:
	PwControl(l10n::String name, int32_t slot, Engine engine) : Control(name, slot), engine_(engine) {}

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH && sound->sources[0].drumPatch().engine() == engine_;
	}

protected:
	void readCurrentValue() override { setValue(deluge::bribe::pwmWidth(soundEditor.currentParamManager, getP())); }
	int32_t getFinalValue() override {
		char memory[MODEL_STACK_MAX_SIZE];
		return deluge::bribe::setPwmWidth(soundEditor.getCurrentModelStack(memory), getP(), getValue());
	}

private:
	Engine engine_;
};

/// A drum synth setting kept in the patch as a number, 0-127: GIN's EQ gain and level, ULTRAKIK's crush, bend time and
/// snap. Menu edits only: not a patched param.
class PatchNumber final : public Integer {
public:
	PatchNumber(l10n::String name, Patch::Param param) : Integer(name), param_(param) {}

	[[nodiscard]] int32_t getMaxValue() const override { return 127; }
	[[nodiscard]] int32_t getMinValue() const override { return 0; }
	void readCurrentValue() override { setValue(currentPatch().get(param_)); }
	void writeCurrentValue() override { currentPatch().set(param_, getValue()); }
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		return usedBySound(modControllable, param_);
	}

private:
	Patch::Param param_;
};

using GinNumber = PatchNumber;

/// The LXR voices' drive and decay, which they share with every other engine's on the same pads and gold knobs
class LxrCommonControl final : public Control {
public:
	using Control::Control;

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isLxr(sound->sources[0].drumPatch().engine());
	}
};

/// A continuous LXR setting, shown for the LXR engines that use it
class LxrControl final : public Control {
public:
	LxrControl(l10n::String name, Patch::Param param)
	    : Control(name, deluge::dsp::drum_synth::lxrControlSlot(param)), param_(param) {}

	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		const Engine engine = sound->sources[0].drumPatch().engine();
		return sound->sources[0].oscType == OscType::DRUM_SYNTH && !deluge::dsp::drum_synth::isXia(engine)
		       && Patch::isUsedBy(param_, engine);
	}

private:
	Patch::Param param_;
};

/// A drum synth setting picked from named options
class Choice : public Selection {
public:
	Choice(l10n::String name, Patch::Param param) : Selection(name), param_(param) {}

	void readCurrentValue() override { setValue(currentPatch().get(param_)); }
	void writeCurrentValue() override { currentPatch().set(param_, getValue()); }
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		return usedBySound(modControllable, param_);
	}

protected:
	Patch::Param param_;
};

class Wave final : public Choice {
public:
	using Choice::Choice;

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_SINE), l10n::getView(STRING_FOR_TRIANGLE), l10n::getView(STRING_FOR_SAW),
		        l10n::getView(STRING_FOR_SQUARE), l10n::getView(STRING_FOR_NOISE)};
	}
};

class OffOn final : public Choice {
public:
	using Choice::Choice;

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_OFF), l10n::getView(STRING_FOR_ON)};
	}
};

/// BROOG's DECAY switch: on, each envelope releases at its decay's time, as the instrument's contours do; off, a quick
/// fall. The same as the switch on its Glass panel.
class BroogDecaySwitch final : public Choice {
public:
	explicit BroogDecaySwitch(l10n::String name) : Choice(name, Patch::BROOG_DECAY_SW) {}

	void writeCurrentValue() override {
		char memory[MODEL_STACK_MAX_SIZE];
		deluge::bribe::broogSetDecaySwitch(soundEditor.getCurrentModelStack(memory), soundEditor.currentSound,
		                                   getValue() != 0);
	}
	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_OFF), l10n::getView(STRING_FOR_ON)};
	}
};

/// BRUNO106's HPF slider, shown in the slider's order (bass boost, flat, 236 Hz, 754 Hz) though saved FLAT first
class Bruno106Hpf final : public Choice {
public:
	explicit Bruno106Hpf(l10n::String name) : Choice(name, Patch::BRUNO_HPF) {}

	void readCurrentValue() override { setValue(kToMenu[std::min<uint8_t>(currentPatch().get(param_), 3)]); }
	void writeCurrentValue() override { currentPatch().set(param_, kToSaved[std::clamp<int32_t>(getValue(), 0, 3)]); }
	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_BRUNO_HPF_BOOST), l10n::getView(STRING_FOR_BRUNO_HPF_FLAT),
		        l10n::getView(STRING_FOR_BRUNO_HPF_236), l10n::getView(STRING_FOR_BRUNO_HPF_754)};
	}

private:
	static constexpr uint8_t kToMenu[4] = {1, 0, 2, 3};  ///< Saved FLAT, BOOST, 236, 754 to the slider's order
	static constexpr uint8_t kToSaved[4] = {1, 0, 2, 3}; ///< and back
};

class MixMode final : public Choice {
public:
	explicit MixMode(l10n::String name) : Choice(name, Patch::MIX_MODE) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_FM), l10n::getView(STRING_FOR_DRUM_MIX)};
	}
};

class NoiseFilterType final : public Choice {
public:
	explicit NoiseFilterType(l10n::String name) : Choice(name, Patch::NOISE_FILTER_TYPE) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_LPF), l10n::getView(STRING_FOR_HPF),
		        l10n::getView(STRING_FOR_DRUM_FILTER_BAND), l10n::getView(STRING_FOR_OFF)};
	}
};

/// GIN's oscillator wave
class GinWave final : public Choice {
public:
	explicit GinWave(l10n::String name) : Choice(name, Patch::GIN_WAVE) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_SINE), l10n::getView(STRING_FOR_TRIANGLE), l10n::getView(STRING_FOR_SAW)};
	}
};

/// ULTRAKIK's body wave
class UltrakikWave final : public Choice {
public:
	explicit UltrakikWave(l10n::String name) : Choice(name, Patch::UK_WAVE) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_SINE), l10n::getView(STRING_FOR_UK_ROUND), l10n::getView(STRING_FOR_UK_TRI),
		        l10n::getView(STRING_FOR_SAW)};
	}
};

/// ULTRAKIK's drive curve
class UltrakikDriveType final : public Choice {
public:
	explicit UltrakikDriveType(l10n::String name) : Choice(name, Patch::UK_DRIVE_TYPE) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_UK_WARM), l10n::getView(STRING_FOR_UK_HARD), l10n::getView(STRING_FOR_UK_TUBE),
		        l10n::getView(STRING_FOR_UK_FUZZ)};
	}
};

/// ULTRAKIK's click
class UltrakikClickType final : public Choice {
public:
	explicit UltrakikClickType(l10n::String name) : Choice(name, Patch::UK_CLICK_TYPE) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_UK_THUD), l10n::getView(STRING_FOR_UK_TICK), l10n::getView(STRING_FOR_NOISE),
		        l10n::getView(STRING_FOR_UK_ZAP)};
	}
};

/// RINGS' resonator model. Changing it keeps the knobs.
class RingsModel final : public Choice {
public:
	explicit RingsModel(l10n::String name) : Choice(name, Patch::RINGS_MODEL) {}

	void writeCurrentValue() override {
		soundEditor.currentSound->killAllVoices();
		Choice::writeCurrentValue();
		setRingsVoiceLimit(*soundEditor.currentSound, currentPatch());
	}
	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_RINGS_MODAL), l10n::getView(STRING_FOR_RINGS_SYMPATHETIC),
		        l10n::getView(STRING_FOR_RINGS_STRING), l10n::getView(STRING_FOR_FM),
		        l10n::getView(STRING_FOR_RINGS_CHORD)};
	}
};

/// RINGS' polyphony on the sympathetic and chord models: 4 voices of 2 strings, or 2 of 4, as Rings' own setting
class RingsPoly final : public Choice {
public:
	explicit RingsPoly(l10n::String name) : Choice(name, Patch::RINGS_POLY) {}

	void writeCurrentValue() override {
		soundEditor.currentSound->killAllVoices();
		Choice::writeCurrentValue();
		setRingsVoiceLimit(*soundEditor.currentSound, currentPatch());
	}
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		namespace rings = deluge::dsp::drum_synth::rings;
		const auto* sound = static_cast<Sound*>(modControllable);
		const auto& patch = sound->sources[0].drumPatch();
		const auto m = static_cast<rings::Model>(patch.get(Patch::RINGS_MODEL));
		return sound->sources[0].oscType == OscType::DRUM_SYNTH && deluge::dsp::drum_synth::isRings(patch.engine())
		       && (m == rings::Model::SYMPATHETIC || m == rings::Model::CHORD);
	}
	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_RINGS_POLY_4), l10n::getView(STRING_FOR_RINGS_POLY_2)};
	}
};

/// A BROOG oscillator's waveform switch: oscillator 3 has the reverse sawtooth in the shark tooth's place
class BroogWave final : public Choice {
public:
	BroogWave(l10n::String name, Patch::Param param, bool third) : Choice(name, param), third_(third) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		using enum l10n::String;
		const bool s = optType == OptType::SHORT;
		return {l10n::getView(s ? STRING_FOR_BROOG_TRI_SHORT : STRING_FOR_TRIANGLE),
		        l10n::getView(third_ ? (s ? STRING_FOR_BROOG_REVERSE_SHORT : STRING_FOR_BROOG_REVERSE)
		                             : (s ? STRING_FOR_BROOG_SHARK_SHORT : STRING_FOR_BROOG_SHARK)),
		        l10n::getView(STRING_FOR_SAW),
		        l10n::getView(s ? STRING_FOR_BROOG_SQUARE_SHORT : STRING_FOR_SQUARE),
		        l10n::getView(s ? STRING_FOR_BROOG_WIDE_SHORT : STRING_FOR_BROOG_WIDE),
		        l10n::getView(s ? STRING_FOR_BROOG_NARROW_SHORT : STRING_FOR_BROOG_NARROW)};
	}

private:
	bool third_;
};

/// A BROOG oscillator's range switch: LO (sub audio), then the footages
class BroogRange final : public Choice {
public:
	using Choice::Choice;

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_BROOG_LO), l10n::getView(STRING_FOR_BROOG_32),
		        l10n::getView(STRING_FOR_BROOG_16), l10n::getView(STRING_FOR_BROOG_8),
		        l10n::getView(STRING_FOR_BROOG_4),  l10n::getView(STRING_FOR_BROOG_2)};
	}
};

/// BRASH101's SUB OSC switch: one octave down, two octaves down, two octaves down as a 25% pulse
class Brash101SubMode final : public Choice {
public:
	explicit Brash101SubMode(l10n::String name) : Choice(name, Patch::BRASH_SUB_MODE) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_BRASH_SUB_1OCT), l10n::getView(STRING_FOR_BRASH_SUB_2OCT),
		        l10n::getView(STRING_FOR_BRASH_SUB_THIN)};
	}
};

/// BROOG's noise switch
class BroogNoiseColour final : public Choice {
public:
	explicit BroogNoiseColour(l10n::String name) : Choice(name, Patch::BROOG_PINK) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_BROOG_WHITE), l10n::getView(STRING_FOR_BROOG_PINK)};
	}
};

/// BROPHET's osc A waves, as its saw and pulse buttons
class BrophetWaveA final : public Choice {
public:
	explicit BrophetWaveA(l10n::String name) : Choice(name, Patch::BROPHET_WAVE_A) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_SAW), l10n::getView(STRING_FOR_BROPHET_PULSE),
		        l10n::getView(STRING_FOR_BROPHET_SAW_PULSE)};
	}
};

/// BROPHET's osc B waves, as its saw, triangle and pulse buttons combine
class BrophetWaveB final : public Choice {
public:
	explicit BrophetWaveB(l10n::String name) : Choice(name, Patch::BROPHET_WAVE_B) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_SAW),
		        l10n::getView(STRING_FOR_TRIANGLE),
		        l10n::getView(STRING_FOR_BROPHET_PULSE),
		        l10n::getView(STRING_FOR_BROPHET_SAW_TRI),
		        l10n::getView(STRING_FOR_BROPHET_SAW_PULSE),
		        l10n::getView(STRING_FOR_BROPHET_TRI_PULSE),
		        l10n::getView(STRING_FOR_BROPHET_ALL)};
	}
};

/// Whether osc B follows the keys. Saved the other way round (BROPHET_FIXED_B), so on is 0.
class BrophetKeysB final : public Choice {
public:
	explicit BrophetKeysB(l10n::String name) : Choice(name, Patch::BROPHET_FIXED_B) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_ON), l10n::getView(STRING_FOR_OFF)};
	}
};

/// Where BROPHET's poly mod goes
class BrophetPolyModDest final : public Choice {
public:
	explicit BrophetPolyModDest(l10n::String name) : Choice(name, Patch::BROPHET_PM_DEST) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_BROPHET_FREQ_A), l10n::getView(STRING_FOR_BROPHET_PWIDTH_A),
		        l10n::getView(STRING_FOR_BROPHET_BOTH)};
	}
};

/// What bends GIN's pitch: a decaying sweep, a sine LFO (FM at audio rates), or filtered noise
class GinModMode final : public Choice {
public:
	explicit GinModMode(l10n::String name) : Choice(name, Patch::GIN_MOD_MODE) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_GIN_DECAY), l10n::getView(STRING_FOR_SINE), l10n::getView(STRING_FOR_NOISE)};
	}
};

/// GIN's noise envelope: exponential, linear, or modulated (bursts, for claps)
class GinNoiseEnv final : public Choice {
public:
	explicit GinNoiseEnv(l10n::String name) : Choice(name, Patch::GIN_NOISE_ENV) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_GIN_ENV_EXP), l10n::getView(STRING_FOR_LINEAR),
		        l10n::getView(STRING_FOR_GIN_ENV_MOD)};
	}
};

/// Puts any sound of the GIN kits on this row, tuned and set up as in its kit
class GinSoundSelect final : public Selection {
public:
	using Selection::Selection;

	void readCurrentValue() override { setValue(0); }
	void writeCurrentValue() override {}
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isGin(sound->sources[0].drumPatch().engine());
	}
	MenuItem* selectButtonPress() override {
		namespace gin = deluge::dsp::drum_synth::gin;
		const int32_t choice = std::clamp<int32_t>(getValue(), 0, gin::kNumKits * gin::kNumKitSounds - 1);
		const int32_t row = choice % gin::kNumKitSounds;
		const gin::KitSound& sound = gin::kKits[choice / gin::kNumKitSounds].sounds[row];
		applyRowSetup(deluge::dsp::drum_synth::rowSetupForGinSound(sound, static_cast<gin::KitRow>(row)));
		currentPatch().setGinSound(sound);
		setControls(deluge::dsp::drum_synth::ginControlsFor(sound));
		setDrumKnobs(*soundEditor.currentSound, Engine::GIN);
		soundEditor.markInstrumentAsEdited();
		display->displayPopup(l10n::get(l10n::String::STRING_FOR_GIN_SOUND_LOADED));
		return nullptr; // Back up to the drum synth menu
	}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		namespace gin = deluge::dsp::drum_synth::gin;
		// "808 KICK" and so on: kit, then row
		static constexpr std::array<char const*, gin::kNumKitSounds> kRows{"KICK",  "SNR",   "HAT1", "HAT2",
		                                                                   "PERC1", "PERC2", "CLAP", "OTHER"};
		static std::array<std::array<char, 12>, gin::kNumKits * gin::kNumKitSounds> names{};
		deluge::vector<std::string_view> options;
		for (int32_t i = 0; i < gin::kNumKits * gin::kNumKitSounds; i++) {
			if (names[i][0] == 0) {
				snprintf(names[i].data(), names[i].size(), "%s %s", gin::kKits[i / gin::kNumKitSounds].name,
				         kRows[i % gin::kNumKitSounds]);
			}
			options.emplace_back(names[i].data());
		}
		return options;
	}
};

/// Puts one of ULTRAKIK's presets on this row: tuned to it on a kit row, at the note on a synth. Each turn of SELECT
/// loads the next one, so the list can be played through while auditioning the row.
class UltrakikPresetSelect final : public Selection {
public:
	using Selection::Selection;

	void readCurrentValue() override { setValue(last_); }
	void writeCurrentValue() override {
		namespace uk = deluge::dsp::drum_synth::ultrakik;
		const int32_t choice = std::clamp<int32_t>(getValue(), 0, uk::kNumPresets - 1);
		last_ = choice;
		deluge::dsp::drum_synth::RowSetup row = deluge::dsp::drum_synth::rowSetupForUltrakik(choice);
		if (!soundEditor.editingKitRow()) {
			row.transpose = 0;
		}
		applyRowSetup(row);
		currentPatch().setUltrakikPreset(choice);
		setControls(deluge::dsp::drum_synth::ultrakikControlsFor(choice));
		setDrumKnobs(*soundEditor.currentSound, Engine::ULTRAKIK);
		soundEditor.markInstrumentAsEdited();
	}
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH
		       && deluge::dsp::drum_synth::isUltrakik(sound->sources[0].drumPatch().engine());
	}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		namespace uk = deluge::dsp::drum_synth::ultrakik;
		// "1 DEEP 808" and so on, so the place in the list shows
		static std::array<std::array<char, 16>, uk::kNumPresets> names{};
		deluge::vector<std::string_view> options;
		for (int32_t i = 0; i < uk::kNumPresets; i++) {
			if (names[i][0] == 0) {
				snprintf(names[i].data(), names[i].size(), "%d %s", static_cast<int>(i + 1), uk::kPresets[i].name);
			}
			options.emplace_back(names[i].data());
		}
		return options;
	}

private:
	static inline int32_t last_ = deluge::dsp::drum_synth::ultrakik::kDefaultPreset;
};

/// The steeper amp envelope, on any drum synth sound
class SnappyDecay final : public Choice {
public:
	explicit SnappyDecay(l10n::String name) : Choice(name, Patch::SNAPPY_DECAY) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_OFF), l10n::getView(STRING_FOR_ON)};
	}
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<Sound*>(modControllable);
		return sound->sources[0].oscType == OscType::DRUM_SYNTH;
	}
};

/// Snap, offset, or one of the twelve LXR transient samples
class TransientMode final : public Choice {
public:
	explicit TransientMode(l10n::String name) : Choice(name, Patch::TRANS_MODE) {}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		static constexpr std::array<char const*, deluge::dsp::drum_synth::kNumTransientModes> kNames{
		    "Snap",    "Offset",  "Click 1", "Click 2", "Click 3",  "Click 4",  "Click 5",
		    "Click 6", "Click 7", "Click 8", "Click 9", "Click 10", "Click 11", "Click 12",
		};
		static constexpr std::array<char const*, deluge::dsp::drum_synth::kNumTransientModes> kShortNames{
		    "SNAP", "OFFS", "CL1", "CL2", "CL3", "CL4", "CL5", "CL6", "CL7", "CL8", "CL9", "CL10", "CL11", "CL12",
		};
		const auto& names = display->haveOLED() ? kNames : kShortNames;
		deluge::vector<std::string_view> options;
		for (char const* name : names) {
			options.emplace_back(name);
		}
		return options;
	}
};

/// Replaces this row's drum synth settings with one of the starting points, set up as its kit row is (transpose,
/// envelope, filters). Leaves the FX alone.
class PresetSelect final : public Selection {
public:
	using Selection::Selection;

	void readCurrentValue() override { setValue(0); }
	void writeCurrentValue() override {}
	MenuItem* selectButtonPress() override {
		using deluge::dsp::drum_synth::Preset;
		constexpr int32_t kKitPresets = static_cast<int32_t>(Preset::NUM_PRESETS);
		const int32_t choice = getValue();
		if (choice < kKitPresets) {
			const deluge::dsp::drum_synth::RowSetup row =
			    deluge::dsp::drum_synth::rowSetupFor(static_cast<Preset>(choice));
			applyRowSetup(row);
			currentPatch().setPreset(static_cast<Preset>(choice));
			setControls(deluge::dsp::drum_synth::controlsFromPatch(currentPatch()));
			setEngineDecay(row);
			setDrumKnobs(*soundEditor.currentSound, currentPatch().engine());
			soundEditor.markInstrumentAsEdited();
		}
		else {
			// After the kit presets come the XIA engines' variants, with the Cycles' own defaults
			const int32_t xia = choice - kKitPresets;
			setDrumEngine((xia < 3) ? Engine::TIA : Engine::IIA, xia % 3, true);
		}
		display->displayPopup(l10n::get(l10n::String::STRING_FOR_DRUM_PRESET_LOADED));
		return nullptr; // Back up to the drum synth menu
	}

	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {
		    l10n::getView(STRING_FOR_DRUM_PRESET_KICK),       l10n::getView(STRING_FOR_DRUM_PRESET_SNARE),
		    l10n::getView(STRING_FOR_DRUM_PRESET_CLOSED_HAT), l10n::getView(STRING_FOR_DRUM_PRESET_OPEN_HAT),
		    l10n::getView(STRING_FOR_DRUM_PRESET_LOW_TOM),    l10n::getView(STRING_FOR_DRUM_PRESET_HIGH_TOM),
		    l10n::getView(STRING_FOR_DRUM_PRESET_CYMBAL),     l10n::getView(STRING_FOR_DRUM_PRESET_PERC),
		    l10n::getView(STRING_FOR_DRUM_PRESET_TIA_L),      l10n::getView(STRING_FOR_DRUM_PRESET_TIA_B),
		    l10n::getView(STRING_FOR_DRUM_PRESET_TIA_C),      l10n::getView(STRING_FOR_DRUM_PRESET_IIA_G),
		    l10n::getView(STRING_FOR_DRUM_PRESET_IIA_I),      l10n::getView(STRING_FOR_DRUM_PRESET_IIA_H),
		};
	}
};

} // namespace deluge::gui::menu_item::drum_synth
