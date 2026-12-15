#include "PawnBinding.h"
#include "InputInjector.h"
#include "MotionRecorder.h"
#include "ccsbot_slot.h"
#include <cs2_sdk/schema.h>
#include "core/log.h"
#include "offsets.h"
#include "dispatch.h"
#include "playercommand.h"

#include <engine2/ivengineserver2.h>
#include <engine2/gameshareddefs.h>
#include <cs2_sdk/slot_mask.h>

#include <array>
#include <atomic>
#include <limits>
#include <mutex>

namespace tg = cs2bc::offsets;

namespace cs2bc::input_injector {
namespace {
struct Binding
{
    void* pawn = nullptr;
    void* services = nullptr;
    uint32_t pawnHandle = 0;
    uint32_t controllerHandle = 0;
    void* controller = nullptr;
    bool operator==(const Binding&) const = default;
};
std::array<Binding, kMaxSlots> g_bindings{};
std::array<std::mutex, kMaxSlots> g_bindingMutexes;
std::atomic<uint64_t> g_registeredSlots{ 0 };
static_assert(kMaxSlots <= cs2_sdk::SlotMask::kCapacity);
int g_controllerPawn = -1;
int g_lifeState = -1;
int g_controllerTickBase = -1;

// Checks the fixed slot table.
bool ValidSlot(int slot) { return slot >= 0 && slot < kMaxSlots; }

// Resolves the live controller, Pawn, and services.
Binding CurrentBinding(int slot, const char** failure = nullptr)
{
    const auto fail = [failure](const char* reason) {
        if (failure) *failure = reason;
        return Binding{};
    };
    PlayerEntities player;
    if (const auto* reason = ResolvePlayerEntities(slot, g_controllerPawn, player)) return fail(reason);
    const auto handles = ReadPawnControllerHandles(player.pawn);
    const uint32_t owner = handles.controllerSlot >= 0 ? handles.controllerHandle : handles.originalControllerHandle;
    if (handles.ownerSlot != slot || owner != player.controllerHandle) return fail("pawn owner mismatch");
    void* services = nullptr;
    void* fieldPawn = nullptr;
    if (!GuardedRead(player.pawn, tg::g_pawnMovementServices, services) || !services ||
        !GuardedRead(services, tg::g_servicesPawn, fieldPawn) || fieldPawn != player.pawn)
        return fail("movement services mismatch");
    return { player.pawn, services, player.pawnHandle, player.controllerHandle, player.controller };
}

// Invalidates changed Pawn registrations.
Binding RegisteredBinding(int slot)
{
    if (!ValidSlot(slot)) return {};
    Binding registered;
    {
        std::scoped_lock lock(g_bindingMutexes[slot]);
        registered = g_bindings[slot];
    }
    if (!registered.pawn) return {};
    if (CurrentBinding(slot) == registered) return registered;
    motion_recorder::InvalidateSlot(slot);
    BC_LOG_WARN("slot %d: pawn changed; stopped", slot);
    return {};
}

bool IsAlive(const Binding& binding)
{
    uint8_t lifeState = 0xFF;
    return binding.pawn && GuardedRead(binding.pawn, g_lifeState, lifeState) && lifeState == 0;
}

bool IsLiveBot(const Binding& binding) { return IsAlive(binding) && ResolvePawnBot(binding.pawn, binding.controllerHandle); }

// Reads a living Pawn's weapon services.
void* ReadWeaponServices(const Binding& binding)
{
    void* weapons = nullptr;
    void* owner = nullptr;
    if (!IsAlive(binding) || !GuardedRead(binding.pawn, tg::g_pawnWeaponServices, weapons) || !weapons ||
        !GuardedRead(weapons, tg::g_servicesPawn, owner) || owner != binding.pawn)
        return nullptr;
    return weapons;
}

// Input binds the current pawn; explicit registrations must also match the caller's pointer.
bool BindPawn(int slot, void* expectedPawn, bool botOnly = false)
{
    if (!ValidSlot(slot)) return false;
    const Binding registered = RegisteredBinding(slot);
    if (registered.pawn)
    {
        if (!expectedPawn || registered.pawn == expectedPawn) return !botOnly || IsLiveBot(registered);
        BC_LOG_WARN("slot %d: registration failed (player pawn mismatch)", slot);
        return false;
    }
    if (motion_recorder::IsRecording(slot) || motion_recorder::IsReplaying(slot))
    {
        BC_LOG_WARN("slot %d: registration failed (session active)", slot);
        return false;
    }
    const char* failure = "player pawn mismatch";
    const Binding current = CurrentBinding(slot, &failure);
    if (!current.pawn || (expectedPawn && current.pawn != expectedPawn))
    {
        BC_LOG_WARN("slot %d: registration failed (%s)", slot, failure);
        return false;
    }
    if (botOnly && !IsLiveBot(current)) return false;
    motion_recorder::InvalidateSlot(slot);
    {
        std::scoped_lock lock(g_bindingMutexes[slot]);
        g_bindings[slot] = current;
    }
    g_registeredSlots.fetch_or(uint64_t{ 1 } << slot, std::memory_order_release);
    return true;
}
} // namespace

bool SetReplayPawn(int slot, void* pawn) { return pawn && BindPawn(slot, pawn); }

// Clears Pawn registration; retains recordings.
void ClearReplayPawn(int slot)
{
    if (!ValidSlot(slot)) return;
    std::scoped_lock lock(g_bindingMutexes[slot]);
    g_bindings[slot] = {};
    g_registeredSlots.fetch_and(~(uint64_t{ 1 } << slot), std::memory_order_release);
}

// Resolves the registered Pawn.
void* ResolveReplayPawn(int slot, void* services)
{
    const Binding binding = RegisteredBinding(slot);
    return services && binding.services == services ? binding.pawn : nullptr;
}

namespace pawn_binding {
// Caches controller and Pawn offsets.
bool Init(char* error, std::size_t maxlen)
{
    const cs2_sdk::schema::FieldBinding fields[] = {
        { &g_controllerPawn, "CCSPlayerController", "m_hPlayerPawn" },
        { &g_lifeState, "CBaseEntity", "m_lifeState" },
        { &g_controllerTickBase, "CBasePlayerController", "m_nTickBase" },
    };
    return cs2_sdk::schema::ResolveFields(fields, error, maxlen);
}

// Returns only the registered, live services.
void* ServicesForSlot(int slot) { return RegisteredBinding(slot).services; }

// Reads live weapon services.
void* CurrentWeaponServices(int slot) { return ReadWeaponServices(CurrentBinding(slot)); }

// Reads registered weapon services.
void* RegisteredWeaponServices(int slot) { return ReadWeaponServices(RegisteredBinding(slot)); }

// New input requests explicitly bind the current pawn.
bool BindCurrentPawn(int slot, bool botOnly) { return BindPawn(slot, nullptr, botOnly); }

// Reads the service's owner slot.
int ServicesToSlot(void* services)
{
    void* pawn = nullptr;
    if (services) GuardedRead(services, tg::g_servicesPawn, pawn);
    return ControllerSlotForPawn(pawn);
}

// Resolves the registered callback's weapon services.
void* ServicesToWeaponServices(int slot, void* services)
{
    const Binding binding = RegisteredBinding(slot);
    return services && binding.services == services ? ReadWeaponServices(binding) : nullptr;
}

// Full commands advance tickbase before simulation.
bool CommandSimulationTick(int slot, void* services, const PlayerCommand& command, int& tick)
{
    const Binding binding = RegisteredBinding(slot);
    auto* globals = dispatch::g_engine ? dispatch::g_engine->GetServerGlobals() : nullptr;
    if (!services || binding.services != services || !globals || !GuardedRead(binding.controller, g_controllerTickBase, tick) || tick < 0)
        return false;
    if (!command.parentcmd && globals->frametime != 0.0F)
    {
        if (tick == std::numeric_limits<int>::max()) return false;
        ++tick;
    }
    return true;
}

// Checks registered Pawn sessions.
void Refresh()
{
    for (int slot : cs2_sdk::SlotMask{ g_registeredSlots.load(std::memory_order_acquire) })
        RegisteredBinding(slot);
}

// Ends sessions on map change or provider unload.
void Reset()
{
    for (int slot = 0; slot < kMaxSlots; ++slot)
        motion_recorder::InvalidateSlot(slot);
}

// Clears registrations after callbacks drain.
void ClearAll()
{
    for (int slot = 0; slot < kMaxSlots; ++slot)
        ClearReplayPawn(slot);
    g_controllerPawn = -1;
    g_lifeState = -1;
    g_controllerTickBase = -1;
}
} // namespace pawn_binding
} // namespace cs2bc::input_injector
