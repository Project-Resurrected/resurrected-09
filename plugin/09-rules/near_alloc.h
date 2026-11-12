// A code page within rel32 reach of the exe, for the parts that patch a call site (hire_gear.cpp). umod_timer.cpp keeps its
// own copy of the same probe.
#pragma once

#define NOMINMAX
#include <windows.h>

#include <cstdint>

namespace near_alloc {

constexpr size_t PageSize = 0x1000;

// Allocates a read-write page within rel32 reach of the whole image (both a call into the page and a jump back out of it):
// probes upward from the end of the image in 64 KB steps. Null when none is free or the image header is not a PE's.
inline auto Allocate(uintptr_t image) noexcept -> uint8_t* {
	const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) {
		return nullptr;
	}
	const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + static_cast<uint32_t>(dos->e_lfanew));
	if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.SizeOfImage == 0) {
		return nullptr;
	}
	constexpr uint64_t Step = 0x10000;
	constexpr uint64_t Reach = 0x7ff00000;  // keeps every rel32 inside +-2 GB with room for the image itself
	const uint64_t first = (image + nt->OptionalHeader.SizeOfImage + Step - 1) & ~(Step - 1);
	for (uint64_t at = first; at - image < Reach; at += Step) {
		void* page = VirtualAlloc(reinterpret_cast<void*>(at), PageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		if (page != nullptr) {
			return static_cast<uint8_t*>(page);
		}
	}
	return nullptr;
}

}  // namespace near_alloc
