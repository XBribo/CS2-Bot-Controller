#include "dispatch.h"
#include "WeaponLockerState.h"
#include "WeaponLocker.h"
#include "BotControllerState.h"
#include "MotionRecorder.h"
#include "PawnBinding.h"
#include "BuyControllerState.h"

#include <engine2/isource2server.h>
#include <engine2/ivengineserver2.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>
#include <vector>

namespace cs2bc {
namespace dispatch {
IVEngineServer2* g_engine = nullptr;
ISource2GameClients* g_gameClients = nullptr;

namespace {
struct LockRequest
{
    int64_t token; // Zero denotes a shared lock.
    LockKind kind;
    LockTarget target;
};

std::array<std::vector<LockRequest>, bot_controller_state::kMaxSlots> g_locks;
std::mutex g_lockMutex;

bool ValidSlot(int slot) { return slot >= 0 && slot < bot_controller_state::kMaxSlots; }
bool ValidKind(LockKind kind) { return kind >= LockKind::All && kind <= LockKind::Weapon; }
auto SharedLock(LockKind kind)
{
    return [kind](const LockRequest& r) {
        return !r.token && r.kind == kind;
    };
}

// Hooks read only the effective lock.
bool Publish(int slot, LockKind kind)
{
    const auto& requests = g_locks[slot];
    const auto last = std::find_if(requests.rbegin(), requests.rend(), [kind](const auto& r) {
        return r.kind == kind;
    });
    const bool held = last != requests.rend();
    switch (kind)
    {
        case LockKind::All:
            bot_controller_state::SetAll(slot, held);
            break;
        case LockKind::Aim:
            bot_controller_state::SetAim(slot, held);
            break;
        case LockKind::Weapon:
        {
            const auto target = held ? last->target : LockTarget::None;
            if (target == weapon_locker_state::Get(slot)) return false;
            weapon_locker_state::Set(slot, target);
            return held;
        }
    }
    return false;
}

bool RemoveLock(int slot, auto matches)
{
    bool restore;
    {
        std::scoped_lock lock(g_lockMutex);
        auto& requests = g_locks[slot];
        const auto it = std::ranges::find_if(requests, matches);
        if (it == requests.end()) return false;
        const auto kind = it->kind;
        requests.erase(it);
        restore = Publish(slot, kind);
    }
    if (restore) weapon_locker_hooks::SwitchToLockTarget(slot);
    return true;
}
} // namespace

int64_t NextControlToken()
{
    static std::atomic<int64_t> next{ 1 };
    return next.fetch_add(1, std::memory_order_relaxed);
}

void ResetSlot(int slot)
{
    if (!ValidSlot(slot)) return;
    motion_recorder::InvalidateSlot(slot);
    buy_controller_state::Reset(slot);
    std::scoped_lock lock(g_lockMutex);
    g_locks[slot].clear();
    bot_controller_state::SetAll(slot, false);
    bot_controller_state::SetAim(slot, false);
    weapon_locker_state::Clear(slot);
}

void ResetAll()
{
    input_injector::pawn_binding::Reset();
    buy_controller_state::ResetAll();
    std::scoped_lock lock(g_lockMutex);
    for (auto& requests : g_locks)
        requests.clear();
    bot_controller_state::ClearAllAll();
    bot_controller_state::ClearAllAim();
    weapon_locker_state::ClearAll();
}

int Lock(int slot, LockKind kind, int arg, int64_t token)
{
    if (!ValidSlot(slot) || !ValidKind(kind)) return -2;
    if (motion_recorder::IsReplaying(slot)) return -3;
    const auto target = static_cast<LockTarget>(arg);
    if (kind == LockKind::Weapon && (target < LockTarget::Slot1 || target > LockTarget::Slot5)) return -2;
    try
    {
        std::scoped_lock lock(g_lockMutex);
        auto& requests = g_locks[slot];
        if (!token) std::erase_if(requests, SharedLock(kind));
        requests.push_back({ token, kind, target });
        Publish(slot, kind);
    }
    catch (const std::bad_alloc&)
    {
        return -1;
    }
    if (kind == LockKind::Weapon) weapon_locker_hooks::SwitchToLockTarget(slot);
    return 0;
}

bool ReleaseLock(int slot, int64_t token)
{
    return ValidSlot(slot) && token > 0 && RemoveLock(slot, [token](const auto& r) {
        return r.token == token;
    });
}

int Unlock(int slot, LockKind kind)
{
    if (!ValidSlot(slot) || !ValidKind(kind)) return -2;
    RemoveLock(slot, SharedLock(kind));
    return 0;
}

int UnlockAll(LockKind kind)
{
    if (!ValidKind(kind)) return -2;
    for (int slot = 0; slot < bot_controller_state::kMaxSlots; ++slot)
        RemoveLock(slot, SharedLock(kind));
    return 0;
}

// Queries the slot's lock.
int IsLocked(int slot, LockKind kind)
{
    if (!ValidSlot(slot)) return 0;
    switch (kind)
    {
        case LockKind::All:
            return bot_controller_state::GetAll(slot) ? 1 : 0;
        case LockKind::Aim:
            return bot_controller_state::GetAim(slot) ? 1 : 0;
        case LockKind::Weapon:
            return static_cast<int>(weapon_locker_state::Get(slot));
    }
    return 0;
}
} // namespace dispatch
} // namespace cs2bc
