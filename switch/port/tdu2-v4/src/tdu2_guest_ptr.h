// Guest address to host pointer, also in the arena memory of the Switch 2 build, where the
// aliased views are folded in software (rex_arena_delta) and stores must mark their pages.
#pragma once
#include <cstdint>
#include <rex/system/xmemory.h>

namespace tdu2 {

inline uint8_t* GuestPtr(uint8_t* base, uint32_t address) {
  return base + address + rex::memory::detail::PhysicalHostOffset(address);
}
inline const uint8_t* GuestPtr(const uint8_t* base, uint32_t address) {
  return base + address + rex::memory::detail::PhysicalHostOffset(address);
}

// After a native store of at most 4 KiB.
inline void MarkGuestWrite([[maybe_unused]] uint32_t address, [[maybe_unused]] uint32_t size) {
#if defined(REX_ARENA_BARRIER)
  rex_dirty[address >> 12] = 1;
  rex_dirty[(address + size - 1) >> 12] = 1;
#endif
}

}  // namespace tdu2
