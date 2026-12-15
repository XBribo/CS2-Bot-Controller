#pragma once

#include "WeaponLockerState.h"
#include <cstdint>

class IVEngineServer2;
class ISource2GameClients;

namespace cs2bc {
// Values match BotControllerApi.LockKind.
enum class LockKind : int // NOLINT(performance-enum-size)
{
    All = 0,
    Aim = 1,
    Weapon = 2,
};

namespace dispatch {
extern IVEngineServer2* g_engine;
// Bot buy command executor.
extern ISource2GameClients* g_gameClients;

// Tokens stay unique across slot reuse.
int64_t NextControlToken();

// Weapon locks use arg as the target slot.
int Lock(int slot, LockKind kind, int arg, int64_t token = 0);
bool ReleaseLock(int slot, int64_t token);

int Unlock(int slot, LockKind kind);

int UnlockAll(LockKind kind);

// Weapon queries return the active target.
int IsLocked(int slot, LockKind kind);

// Disconnects and map changes clear all owners.
void ResetSlot(int slot);
void ResetAll();
} // namespace dispatch
} // namespace cs2bc
