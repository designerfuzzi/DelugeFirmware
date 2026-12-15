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
#include "gui/colour/rgb.h"
#include "gui/menu_item/menu_item.h"
#include "gui/menu_item/value.h"
#include "util/misc.h"
#include <array>
#include <span>

namespace deluge::gui::menu_item::drum_synth {

/// One column of the drum synth pad editor: a menu item edited by tapping a pad for its level
struct Column {
	/// SWITCH: a Bribe engine switch on its param (SwitchParam), a number range drawn as its options
	enum class Kind : uint8_t { NUMBER, CHOICE, SWITCH };
	enum class Group : uint8_t { OSC, PITCH, MOD, MOD2, NOISE, TRANSIENT, SOUND, XIA_ENVELOPE };

	Value<int32_t>* item;
	Kind kind;
	Group group;
	/// Value range the 8 pad rows cover. When padMin == padMax the item's own range is used.
	int32_t padMin = 0;
	int32_t padMax = 0;
	/// How far one click of SELECT moves the value
	int32_t step = 1;
	/// Shown value = value / displayDivisor (transpose is stored in cents)
	int32_t displayDivisor = 1;
	/// The column's name on the 7SEG popup and the OLED, when the item's own isn't clear out of its menu (the Deluge's
	/// FREQUENCY is the LPF's on one column and the HPF's on another). EMPTY_STRING: the item's own.
	l10n::String label = l10n::String::EMPTY_STRING;
};

/// The drum synth's and every Bribesynth's fast editor. While it's open the 16 x 8 pad grid shows one setting per
/// column as a level meter: tap a pad to set that level, turn SELECT to fine tune the last column touched, and turn the
/// horizontal encoder to move between columns. The audition pads still play the row. A layout longer than 16 columns
/// is paged: the grid shows the page of the column selected, and SCALE / CROSS SCREEN (lit while it's open) flip pages
/// (on a one-page layout they step columns). A Bribesynth's layout is its engine's controls, in its Glass panel's
/// order. A column with no item (padding a page out) or one not relevant to the sound is dark and
/// skipped. SELECT press opens the full drum synth menu (the 303's menu on a 303), BACK goes up to the sound menu.
class Editor final : public MenuItem {
public:
	using Layout = std::span<const Column>;

	Editor(l10n::String name, Layout drumLayout, Layout snareLayout, Layout metalLayout, Layout tiaLayout,
	       Layout iiaLayout, Layout cycLayout, Layout ginLayout, Layout ultrakikLayout, Layout ringsLayout,
	       Layout brophetLayout, Layout bruno106Layout, Layout tribeLayout, Layout broogLayout, Layout brash101Layout,
	       Layout tb303Layout, Layout bribersawLayout, Layout chipLayout, MenuItem* fullMenu, MenuItem* tb303Menu)
	    : MenuItem(name),
	      layouts_{drumLayout,  snareLayout,    metalLayout, tiaLayout,       iiaLayout,      cycLayout,
	               ginLayout,   ultrakikLayout, ringsLayout, brophetLayout,   bruno106Layout, tribeLayout,
	               broogLayout, brash101Layout, tb303Layout, bribersawLayout, chipLayout},
	      fullMenu_(fullMenu), tb303Menu_(tb303Menu) {}

	void beginSession(MenuItem* navigatedBackwardFrom) override;
	void endSession() override;
	void readValueAgain() override;
	void selectEncoderAction(int32_t offset) override;
	void horizontalEncoderAction(int32_t offset) override;
	/// SCALE and CROSS SCREEN step to the control on the left and right, as they page through the OLED's menus
	ActionResult buttonAction(deluge::hid::Button b, bool on, bool inCardRoutine) override;
	bool selectEncoderActionEditsInstrument() override { return true; }
	MenuItem* selectButtonPress() override;
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override;
	[[nodiscard]] std::string_view getTitle() const override;
	/// "Drum synth" on a drum engine, "Synth editor" on a Bribesynth
	[[nodiscard]] std::string_view getName() const override;

	void drawPixelsForOled() override;
	void drawValue();

	/// Called by the SoundEditor while this is the current menu item
	void padAction(int32_t x, int32_t y);
	void renderPads(uint32_t whichRows, RGB image[][kDisplayWidth + kSideBarWidth],
	                uint8_t occupancyMask[][kDisplayWidth + kSideBarWidth]);

private:
	[[nodiscard]] Layout layout() const;
	void clampSelectedColumn();
	void showSelectedColumn();
	int32_t readColumn(const Column& column);
	void writeColumn(const Column& column, int32_t value);
	static int32_t lowest(const Column& column);
	static int32_t highest(const Column& column);
	static int32_t padLow(const Column& column);
	static int32_t padHigh(const Column& column);
	void changed();
	/// A column with an item the sound uses
	static bool usable(const Column& column);
	/// The next usable column from `from` going `direction` (+1 / -1), or `from` if there is none
	int32_t stepColumn(int32_t from, int32_t direction) const;
	/// The first usable column of a page, or -1
	int32_t firstUsableOn(int32_t page) const;
	static std::string_view columnName(const Column& column);
	/// The page the selected column is on, and how many there are
	[[nodiscard]] int32_t page() const { return selectedColumn_ / kDisplayWidth; }
	[[nodiscard]] int32_t numPages() const;
	static bool bipolar(const Column& column);

	/// LXR drum, snare and metal, TIA, IIA, one shared by all the Cyc engines, then GIN, ULTRAKIK, RINGS, BROPHET,
	/// BRUNO106, one shared by TRIBE's voices, then BROOG, BRASH101, the 303, BRIBERSAW and CHIP
	std::array<Layout, 17> layouts_;
	MenuItem* fullMenu_;
	MenuItem* tb303Menu_;
	int32_t selectedColumn_ = 0;
};

extern Editor drumSynthEditor;

} // namespace deluge::gui::menu_item::drum_synth
