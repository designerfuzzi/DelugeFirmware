#include "display.h"
#include "drivers/pic/pic.h"
#include "gui/l10n/l10n.h"
#include "gui/ui/ui.h"
#include "hid/button.h"
#include "hid/display/oled.h"
#include "hid/display/seven_segment.h"
#include "processing/engines/audio_engine.h"

extern "C" {
#include "RZA1/uart/sio_char.h"
}

deluge::hid::Display* display = nullptr;
namespace deluge::hid::display {

std::string_view getErrorMessage(Error error) {
	using enum l10n::String;
	switch (error) {
	case Error::INSUFFICIENT_RAM:
		return l10n::getView(STRING_FOR_ERROR_INSUFFICIENT_RAM);

	case Error::INSUFFICIENT_RAM_FOR_FOLDER_CONTENTS_SIZE:
		return l10n::getView(STRING_FOR_ERROR_INSUFFICIENT_RAM_FOR_FOLDER_CONTENTS_SIZE);

	case Error::SD_CARD:
		return l10n::getView(STRING_FOR_ERROR_SD_CARD);

	case Error::SD_CARD_NOT_PRESENT:
		return l10n::getView(STRING_FOR_ERROR_SD_CARD_NOT_PRESENT);

	case Error::SD_CARD_NO_FILESYSTEM:
		return l10n::getView(STRING_FOR_ERROR_SD_CARD_NO_FILESYSTEM);

	case Error::FILE_CORRUPTED:
		return l10n::getView(STRING_FOR_ERROR_FILE_CORRUPTED);

	case Error::FILE_NOT_FOUND:
		return l10n::getView(STRING_FOR_ERROR_FILE_NOT_FOUND);

	case Error::FILE_UNREADABLE:
		return l10n::getView(STRING_FOR_ERROR_FILE_UNREADABLE);

	case Error::FILE_UNSUPPORTED:
		return l10n::getView(STRING_FOR_ERROR_FILE_UNSUPPORTED);

	case Error::FILE_FIRMWARE_VERSION_TOO_NEW:
		return l10n::getView(STRING_FOR_ERROR_FILE_FIRMWARE_VERSION_TOO_NEW);

	case Error::FOLDER_DOESNT_EXIST:
		return l10n::getView(STRING_FOR_ERROR_FOLDER_DOESNT_EXIST);

	case Error::BUG:
		return l10n::getView(STRING_FOR_ERROR_BUG);

	case Error::WRITE_FAIL:
		return l10n::getView(STRING_FOR_ERROR_WRITE_FAIL);

	case Error::FILE_TOO_BIG:
		return l10n::getView(STRING_FOR_ERROR_FILE_TOO_BIG);

	case Error::PRESET_IN_USE:
		return l10n::getView(STRING_FOR_ERROR_PRESET_IN_USE);

	case Error::NO_FURTHER_PRESETS:
	case Error::NO_FURTHER_FILES_THIS_DIRECTION:
		return l10n::getView(STRING_FOR_ERROR_NO_FURTHER_FILES_THIS_DIRECTION);

	case Error::MAX_FILE_SIZE_REACHED:
		return l10n::getView(STRING_FOR_ERROR_MAX_FILE_SIZE_REACHED);

	case Error::SD_CARD_FULL:
		return l10n::getView(STRING_FOR_ERROR_SD_CARD_FULL);
		break;
	case Error::FILE_NOT_LOADABLE_AS_WAVETABLE:
		return l10n::getView(STRING_FOR_ERROR_FILE_NOT_LOADABLE_AS_WAVETABLE);

	case Error::FILE_NOT_LOADABLE_AS_WAVETABLE_BECAUSE_STEREO:
		return l10n::getView(STRING_FOR_ERROR_FILE_NOT_LOADABLE_AS_WAVETABLE_BECAUSE_STEREO);

	case Error::WRITE_PROTECTED:
		return l10n::getView(STRING_FOR_ERROR_WRITE_PROTECTED);
	case Error::POS_PAST_STRING:
		return l10n::getView(STRING_FOR_STRING_ERROR);

	case Error::FILE_NOT_SAVED:
		return l10n::getView(STRING_FOR_ERROR_FILE_NOT_SAVED);

	default:
		return l10n::getView(STRING_FOR_ERROR_GENERIC);
	}
}

bool have_oled_screen = false;

void wait_for_select_encoder_press() {
	// The PIC reports press and release with the same button code, prefixing releases with NEXT_PAD_OFF. Ignoring
	// those means a freeze triggered from a select press isn't dismissed by that same press's release.
	bool next_is_release = false;

	while (true) {
		PIC::flush();
		uartFlushIfNotSending(UART_ITEM_MIDI);

		uint8_t value;
		if (!uartGetChar(UART_ITEM_PIC, (char*)&value)) {
			continue;
		}

		if (value == static_cast<uint8_t>(PIC::Response::NEXT_PAD_OFF)) {
			next_is_release = true;
			continue;
		}

		if (value == deluge::hid::button::SELECT_ENC && !next_is_release) {
			return;
		}
		next_is_release = false;
	}
}

void swapDisplayType() {
	using ::display; // this is c++
	bool was_oled = display->haveOLED();
	delete display;
	if (was_oled) {
		display = new deluge::hid::display::SevenSegment;
	}
	else {
		deluge::l10n::chosenLanguage = nullptr;
		display = new deluge::hid::display::OLED;
	}
	UI* ui = getCurrentUI();
	if (ui) {
		ui->displayOrLanguageChanged();

		// Most UIs implement their 7SEG redraw in focusRegained(), not
		// displayOrLanguageChanged(). When swapping from OLED to 7SEG, invoke
		// focusRegained() so the numeric display is populated immediately.
		if (!display->haveOLED()) {
			ui->focusRegained();
		}
	}

	// Apply any redraw request from displayOrLanguageChanged() immediately, so
	// emulated display toggles are visible consistently regardless of active UI.
	doAnyPendingUIRendering();
}

namespace shadow_oled {
namespace {
OLED* shadow = nullptr;
bool on = false;
bool dirty = true;
bool rendering = false;
uint32_t until = 0;
uint32_t lastRender = 0;
bool popupShown = false;

// Only a real 7SEG unit showing its own 7SEG. On OLED hardware (even emulating a 7SEG) the OLED canvas is the
// panel's, and while the display is swapped the real OLED object already renders.
bool possible() {
	return !have_oled_screen && ::display != nullptr && ::display->have7SEG();
}

// The 7SEG's popup, in English, on the OLED view; none when the 7SEG has none
void syncPopup(SevenSegment* hw) {
	int16_t index = -1;
	std::string_view text = hw->companionPopupText(index);
	if (text.empty()) {
		if (popupShown) {
			OLED::clearPopupKeepTimer();
			popupShown = false;
		}
		return;
	}
	if (index >= 0) {
		std::string_view english = l10n::getView(l10n::built_in::english, static_cast<l10n::String>(index));
		if (!english.empty()) {
			text = english;
		}
	}
	char buffer[64];
	size_t n = std::min(text.size(), sizeof(buffer) - 1);
	memcpy(buffer, text.data(), n);
	buffer[n] = '\0';
	OLED::drawPopupKeepTimer(buffer);
	popupShown = true;
}
} // namespace

bool active() {
	if (!on) {
		return false;
	}
	if (static_cast<int32_t>(AudioEngine::audioSampleTimer - until) > 0 || !possible()) {
		on = false;
		return false;
	}
	return true;
}

void keepAlive() {
	if (!possible()) {
		return;
	}
	if (shadow == nullptr) {
		// The OLED constructor moves the text language to English: keep the 7SEG's
		auto const* language = l10n::chosenLanguage;
		shadow = new OLED;
		l10n::chosenLanguage = language;
		if (shadow == nullptr) {
			return;
		}
	}
	if (!on) {
		dirty = true;
		popupShown = false;
	}
	on = true;
	until = AudioEngine::audioSampleTimer + 2 * kSampleRate;
}

void stop() {
	on = false;
}

bool inRender() {
	return rendering;
}

void markDirty() {
	dirty = true;
}

void runAs(void (*fn)()) {
	if (shadow == nullptr || rendering) {
		return;
	}
	Display* hw = ::display;
	auto const* language = l10n::chosenLanguage;
	::display = shadow;
	l10n::chosenLanguage = &l10n::built_in::english;
	rendering = true;
	fn();
	rendering = false;
	::display = hw;
	l10n::chosenLanguage = language;
}

void routine(bool requested, void (*renderBody)()) {
	const uint32_t now = AudioEngine::audioSampleTimer;
	const uint32_t since = now - lastRender;
	if (!(dirty || requested || since >= kSampleRate / 10)) {
		return;
	}
	if (since < kSampleRate / 40) {
		dirty = true; // too soon: the next pass picks it up
		return;
	}
	dirty = false;
	lastRender = now;
	static SevenSegment* hw;
	static void (*body)();
	hw = static_cast<SevenSegment*>(::display);
	body = renderBody;
	runAs([] {
		body();
		syncPopup(hw);
		OLED::markChanged();
		OLED::sendMainImage();
	});
}
} // namespace shadow_oled

} // namespace deluge::hid::display

extern "C" void freezeWithError(char const* error) {
	display->freezeWithError(error);
}

extern "C" void displayPopup(char const* text) {
	display->displayPopup(text);
}

extern uint8_t usbInitializationPeriodComplete;

extern "C" void consoleTextIfAllBootedUp(char const* text) {
	if (usbInitializationPeriodComplete != 0u) {
		display->consoleText(text);
	}
}
