// Per-slot bot lock flags.

#include "BotControllerState.h"

#include <atomic>
#include <bit>
#include <cstdint>

namespace cs2bc {
namespace bot_controller_state {

namespace {
std::atomic<uint64_t> g_allLocks{ 0 };
std::atomic<uint64_t> g_aimLocks{ 0 };
std::atomic<uint64_t> g_views{ 0 };

void SetFlag(std::atomic<uint64_t>& mask, int slot, bool active)
{
    const uint64_t bit = uint64_t{ 1 } << slot;
    if (active) mask.fetch_or(bit, std::memory_order_release);
    else
        mask.fetch_and(~bit, std::memory_order_release);
}

uint64_t AimSlots() { return g_aimLocks.load(std::memory_order_relaxed) | ViewSlots(); }

} // namespace

bool HasAnyAllLock() { return g_allLocks.load(std::memory_order_relaxed) != 0; }

bool HasAnyLock() { return HasAnyAllLock() || AimSlots() != 0; }

bool GetAll(int slot) { return (g_allLocks.load(std::memory_order_relaxed) & (uint64_t{ 1 } << slot)) != 0; }

void SetAll(int slot, bool locked) { SetFlag(g_allLocks, slot, locked); }

void ClearAllAll() { g_allLocks.store(0, std::memory_order_relaxed); }

int CountAll() { return std::popcount(g_allLocks.load(std::memory_order_relaxed)); }

uint64_t ViewSlots() { return g_views.load(std::memory_order_acquire); }

void SetView(int slot, bool active) { SetFlag(g_views, slot, active); }

bool GetAim(int slot) { return (AimSlots() & (uint64_t{ 1 } << slot)) != 0; }

void SetAim(int slot, bool locked) { SetFlag(g_aimLocks, slot, locked); }

void ClearAllAim() { g_aimLocks.store(0, std::memory_order_relaxed); }

int CountAim() { return std::popcount(AimSlots()); }
} // namespace bot_controller_state
} // namespace cs2bc
