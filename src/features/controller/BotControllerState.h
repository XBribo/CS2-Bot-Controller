// Per-slot bot lock flags.

#pragma once

#include <cstdint>

namespace cs2bc {
namespace bot_controller_state {
// Slots are validated by dispatch or entity resolution.
constexpr int kMaxSlots = 64;

// Checks for active locks before resolving entities.
bool HasAnyAllLock();
bool HasAnyLock();

// All lock: Update + Upkeep.
bool GetAll(int slot);
void SetAll(int slot, bool locked);
void ClearAllAll();
int CountAll();

uint64_t ViewSlots();
void SetView(int slot, bool active);

// View requests also hold aim.
bool GetAim(int slot);
void SetAim(int slot, bool locked);
void ClearAllAim();
int CountAim();
} // namespace bot_controller_state
} // namespace cs2bc
