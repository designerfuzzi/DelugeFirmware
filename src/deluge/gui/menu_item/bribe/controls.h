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

#include "dsp/drum_synth/drum_synth.h"
#include "gui/l10n/l10n.h"
#include "gui/menu_item/integer.h"
#include "gui/menu_item/selection.h"
#include "gui/ui/sound_editor.h"
#include "gui/ui/ui.h"
#include "hid/display/display.h"
#include "model/instrument/kit.h"
#include "model/mod_controllable/mod_controllable_audio.h"
#include "model/model_stack.h"
#include "model/song/song.h"
#include "processing/sound/bribe_schema.h"
#include "processing/sound/sound.h"
#include "processing/sound/sound_drum.h"
#include <algorithm>

// The Bribesynth control schema's own controls: BRUNO CHORUS's rate and depth, and osc 2 as osc 1's BRIBERSAW / CHIP
namespace deluge::gui::menu_item::bribe {

/// BRUNO CHORUS's rate or depth, 0 to 127, 64 = its mode's own (as the Glass panel). Only while BRUNO CHORUS is the
/// Mod FX type.
class BrunoChorusAmount final : public Integer {
public:
	BrunoChorusAmount(l10n::String name, bool depth) : Integer(name), depth_(depth) {}

	[[nodiscard]] int32_t getMinValue() const override { return 0; }
	[[nodiscard]] int32_t getMaxValue() const override { return 127; }
	void readCurrentValue() override { setValue(byte(soundEditor.currentModControllable)); }
	bool usesAffectEntire() override { return true; }
	void writeCurrentValue() override {
		const auto value = static_cast<uint8_t>(std::clamp<int32_t>(getValue(), 0, 127));
		// AFFECT ENTIRE in a kit: every row, as BRUNO CHORUS's mode does
		if (currentUIMode == UI_MODE_HOLDING_AFFECT_ENTIRE_IN_SOUND_EDITOR && soundEditor.editingKitRow()) {
			for (Drum* d = getCurrentKit()->firstDrum; d != nullptr; d = d->next) {
				if (d->type == DrumType::SOUND) {
					byte(static_cast<SoundDrum*>(d)) = value;
				}
			}
			return;
		}
		byte(soundEditor.currentModControllable) = value;
	}
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		return modControllable != nullptr && modControllable->getModFXType() == ModFXType::BRUNO_CHORUS;
	}

private:
	uint8_t& byte(ModControllableAudio* m) { return depth_ ? m->modfx.brunoChorusDepth : m->modfx.brunoChorusRate; }
	bool depth_;
};

/// Osc 2 as osc 1's BRIBERSAW or CHIP (on), or the Deluge's own square (off), as the Glass panels' OSC 2 switch
class Osc2Same final : public Selection {
public:
	using Selection::Selection;

	void readCurrentValue() override {
		const Sound* sound = soundEditor.currentSound;
		setValue(sound->sources[1].oscType == ownType(sound) ? 1 : 0);
	}
	void writeCurrentValue() override {
		Sound* sound = soundEditor.currentSound;
		Source& source = sound->sources[1];
		const OscType to = getValue() != 0 ? ownType(sound) : OscType::SQUARE;
		if (source.oscType == to) {
			return;
		}
		const OscType from = source.oscType;
		if (from > OscType::ANALOG_SAW_2 && from != OscType::BRIBERSAW && from != OscType::CHIP) {
			sound->killAllVoices();
		}
		source.setOscType(to);
		if (from == OscType::SQUARE || to == OscType::SQUARE) {
			sound->setupPatchingForAllParamManagers(currentSong);
		}
	}
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		const auto* sound = static_cast<const Sound*>(modControllable);
		return sound != nullptr
		       && (sound->sources[0].oscType == OscType::BRIBERSAW || sound->sources[0].oscType == OscType::CHIP);
	}
	deluge::vector<std::string_view> getOptions(OptType optType) override {
		(void)optType;
		using enum l10n::String;
		return {l10n::getView(STRING_FOR_OFF), l10n::getView(STRING_FOR_ON)};
	}

private:
	static OscType ownType(const Sound* sound) { return sound->sources[0].oscType; }
};

} // namespace deluge::gui::menu_item::bribe
