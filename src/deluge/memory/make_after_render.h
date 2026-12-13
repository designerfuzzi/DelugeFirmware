/*
 * Copyright © 2026 thisisbribery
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

#include <array>
#include <cstddef>

namespace deluge::memory {

/// State the audio render wants but mustn't allocate there (the allocator can take long enough to cost the buffer).
/// The render asks with requestMakeAfterRender() and goes without it for this buffer; the audio engine calls
/// makeRequestedAfterRender() straight after the render, before anything else runs, so the owner is still there.
using MakeAfterRenderFn = void (*)(void* owner);

namespace make_after_render_detail {
struct Request {
	void* owner;
	MakeAfterRenderFn make;
};
inline std::array<Request, 16> requests{};
inline size_t count = 0;
} // namespace make_after_render_detail

/// From the render: make this owner's state once this render is done. Asking twice in one render is one request. A
/// full list drops it: the owner asks again in the next render.
inline void requestMakeAfterRender(void* owner, MakeAfterRenderFn make) {
	using namespace make_after_render_detail;
	for (size_t i = 0; i < count; i++) {
		if (requests[i].owner == owner && requests[i].make == make) {
			return;
		}
	}
	if (count < requests.size()) {
		requests[count++] = {owner, make};
	}
}

/// From the audio engine, straight after the render: make everything the render asked for
inline void makeRequestedAfterRender() {
	using namespace make_after_render_detail;
	for (size_t i = 0; i < count; i++) {
		requests[i].make(requests[i].owner);
	}
	count = 0;
}

} // namespace deluge::memory
