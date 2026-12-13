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

#include "memory/general_memory_allocator.h"
#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>

namespace deluge::memory {

constexpr size_t kSlowBlockSpareSize = 512;
/// SlowBlock's last-resort storage, in SDRAM (general_memory_allocator.cpp)
extern uint8_t slowBlockSpare[kSlowBlockSpareSize];
/// The SlowBlock whose state the spare holds now; nullptr for none (general_memory_allocator.cpp)
extern void const* slowBlockSpareOwner;

/// A T owned by pointer and kept on the slow (SDRAM) heap, made along with its owner. For state that only loading,
/// saving and editing touch: keeping it out of the object keeps the owner (and its allocation size class) small in fast
/// RAM. Always valid: if SDRAM can't be had it falls back to fast RAM. If that fails too (no memory, or the allocator
/// busy) it tries again at each later access, and meanwhile lends out one spare: it holds one owner's state at a time,
/// so another owner touching it starts from fresh defaults and never sees (or changes) the first one's settings. Only
/// for code outside the audio render, as an access can allocate.
template <typename T>
class SlowBlock {
public:
	SlowBlock() { make(); }
	~SlowBlock() { free(); }
	SlowBlock(const SlowBlock&) = delete;
	SlowBlock& operator=(const SlowBlock&) = delete;

	[[nodiscard]] T* get() const {
		if (block_ == nullptr) [[unlikely]] {
			return makeOrLendSpare();
		}
		return block_;
	}
	T* operator->() const { return get(); }
	T& operator*() const { return *get(); }

private:
	static_assert(sizeof(T) <= kSlowBlockSpareSize && alignof(T) <= 8, "SlowBlock spare too small for this type");
	static_assert(std::is_trivially_destructible_v<T>, "the spare is handed over without destroying what it held");

	[[gnu::noinline, gnu::cold]] static void* allocate() {
		void* address = GeneralMemoryAllocator::get().allocLowSpeed(sizeof(T));
		if (address == nullptr) [[unlikely]] {
			address = GeneralMemoryAllocator::get().allocMaxSpeed(sizeof(T));
		}
		return address;
	}

	[[gnu::noinline, gnu::cold]] void make() {
		void* address = allocate();
		if (address != nullptr) {
			block_ = new (address) T();
		}
	}

	/// No block yet: try to make one again. Failing that, the spare, emptied back to defaults first unless it already
	/// holds this owner's state. A block made while the spare holds this owner's state takes that state with it.
	[[gnu::noinline, gnu::cold]] T* makeOrLendSpare() const {
		T* spareBlock = reinterpret_cast<T*>(slowBlockSpare);
		const bool spareIsMine = (slowBlockSpareOwner == this);
		void* address = allocate();
		if (address != nullptr) {
			block_ = spareIsMine ? new (address) T(*spareBlock) : new (address) T();
			if (spareIsMine) {
				slowBlockSpareOwner = nullptr;
			}
			return block_;
		}
		if (!spareIsMine) {
			new (spareBlock) T();
			slowBlockSpareOwner = this;
		}
		return spareBlock;
	}

	[[gnu::noinline, gnu::cold]] void free() {
		if (block_ != nullptr) {
			block_->~T();
			GeneralMemoryAllocator::get().dealloc(block_);
			block_ = nullptr;
		}
		if (slowBlockSpareOwner == this) {
			slowBlockSpareOwner = nullptr;
		}
	}

	/// nullptr only while no memory could be had for it (get() then lends the spare)
	mutable T* block_ = nullptr;
};

} // namespace deluge::memory
