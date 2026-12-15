#include <cs2_sdk/gameconfig.h>
#include "core/log.h"
// CCSBot Update/Upkeep detours

#include "BotController.h"
#include "BotControllerState.h"
#include "ViewControl.h"
#include "BuyController.h"
#include "ccsbot_slot.h"
#include "nlohmann/json.hpp"
#include <cs2_sdk/memory_module.h>
#include "MotionRecorder.h"
#include "offsets.h"
#include <cs2_sdk/hooks.h>

#include <tier0/dbg.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace tg = cs2bc::offsets;

namespace cs2bc {
namespace bot_controller_hooks {

namespace {
void* g_addrUpdate = nullptr;
void* g_addrUpkeep = nullptr;
void* g_addrUpdateLookAngles = nullptr;
void* g_addrSetEyeAngles = nullptr;
bool g_installed = false;
std::string g_status = "not_attempted"; // NOLINT(bugprone-throwing-static-initialization)

cs2_sdk::hooks::NativeHook<void, void*> g_hookUpdate;
cs2_sdk::hooks::NativeHook<void, void*> g_hookUpkeep;
cs2_sdk::hooks::NativeHook<void, void*> g_hookUpdateLookAngles;
cs2_sdk::hooks::NativeHook<void, void*, float*> g_hookSetEyeAngles;

// Skips AI during All locks or replay.
KHook::Return<void> HookedUpdate(void* bot) noexcept
{
    buy_controller_hooks::UpdatePending(bot);
    if (!bot_controller_state::HasAnyAllLock() && !motion_recorder::HasAnyReplay()) return { KHook::Action::Ignore };
    int slot = CCSBotToSlot(bot);
    if (slot >= 0 && (bot_controller_state::GetAll(slot) || motion_recorder::IsReplaying(slot)))
    {
        const uint8_t ticked = 1;
        WriteField(bot, tg::g_botAiTickedFlag, ticked);
        return { KHook::Action::Supersede };
    }
    return { KHook::Action::Ignore };
}

// Blocks AI view updates during locks or replay.
KHook::Return<void> HookedViewUpdate(void* bot) noexcept
{
    if (!bot_controller_state::HasAnyLock() && !motion_recorder::HasAnyReplay()) return { KHook::Action::Ignore };
    int slot = CCSBotContextToSlot(bot);
    if (slot >= 0 && (motion_recorder::IsReplaying(slot) || bot_controller_state::GetAll(slot) || bot_controller_state::GetAim(slot)))
        return { KHook::Action::Supersede };
    return { KHook::Action::Ignore };
}

// Replay publishes its own eye angles.
KHook::Return<void> HookedSetEyeAngles(void* pawn, float* angle) noexcept
{
    if (!motion_recorder::HasAnyReplay()) return { KHook::Action::Ignore };
    int slot = pawn ? ControllerSlotForPawn(pawn) : -1;
    if (slot >= 0 && motion_recorder::IsReplaying(slot)) return { KHook::Action::Supersede };
    return { KHook::Action::Ignore };
}
} // namespace

// Installs AI hooks and optional view hooks.
bool Install(const nlohmann::json& gd, const cs2_sdk::modules::ModuleInfo& serverModule, char* errorOut, size_t errorOutLen)
{
    g_addrUpdate = cs2_sdk::gameconfig::ResolveSig(gd, serverModule, "CCSBot::Update", errorOut, errorOutLen);
    if (!g_addrUpdate)
    {
        g_status = "failed: Update sig";
        return false;
    }

    g_addrUpkeep = cs2_sdk::gameconfig::ResolveSig(gd, serverModule, "CCSBot::Upkeep", errorOut, errorOutLen);
    if (!g_addrUpkeep)
    {
        g_status = "failed: Upkeep sig";
        return false;
    }

    // UpdateLookAngles is optional
    char ulaErr[256] = { 0 };
    g_addrUpdateLookAngles = cs2_sdk::gameconfig::ResolveSig(gd, serverModule, "CCSBot::UpdateLookAngles", ulaErr, sizeof(ulaErr));
    if (!g_addrUpdateLookAngles)
    {
        BC_LOG_WARN("UpdateLookAngles unresolved (%s)", ulaErr);
    }

    // Replay and view control require SetEyeAngles.
    char seaErr[256] = { 0 };
    g_addrSetEyeAngles = cs2_sdk::gameconfig::ResolveSig(gd, serverModule, "CCSPlayerPawn::SetEyeAngles", seaErr, sizeof(seaErr));
    if (!g_addrSetEyeAngles)
    {
        BC_LOG_WARN("view control and replay disabled: SetEyeAngles unresolved (%s)", seaErr);
    }

    // required: Update
    if (!g_hookUpdate.Install(g_addrUpdate, &HookedUpdate))
    {
        std::snprintf(errorOut, errorOutLen, "hook CCSBot::Update failed");
        g_hookUpdate.Remove();
        g_status = "failed: hook Update";
        return false;
    }

    // required: Upkeep
    if (!g_hookUpkeep.Install(g_addrUpkeep, &HookedViewUpdate))
    {
        std::snprintf(errorOut, errorOutLen, "hook CCSBot::Upkeep failed");
        g_hookUpkeep.Remove();
        g_hookUpdate.Remove();
        g_status = "failed: hook Upkeep";
        return false;
    }

    // optional: UpdateLookAngles
    if (g_addrUpdateLookAngles && !g_hookUpdateLookAngles.Install(g_addrUpdateLookAngles, &HookedViewUpdate))
    {
        BC_LOG_WARN("UpdateLookAngles hook failed");
        g_hookUpdateLookAngles.Remove();
        g_addrUpdateLookAngles = nullptr;
    }

    // optional: SetEyeAngles
    if (g_addrSetEyeAngles && !g_hookSetEyeAngles.Install(g_addrSetEyeAngles, &HookedSetEyeAngles))
    {
        BC_LOG_WARN("view control and replay disabled: SetEyeAngles hook failed");
        g_hookSetEyeAngles.Remove();
        g_addrSetEyeAngles = nullptr;
    }

    g_installed = true;
    if (!ViewReady()) g_status = "degraded: view control and replay unavailable";
    else if (tg::g_pawnBot < 0)
        g_status = "degraded: bot view control unavailable";
    else if (!tg::HasViewOffset())
        g_status = "degraded: world targets unavailable";
    else
        g_status = "ok";
    return true;
}

void Remove()
{
    if (!g_installed) return;
    g_hookSetEyeAngles.Remove();
    g_hookUpdateLookAngles.Remove();
    g_hookUpkeep.Remove();
    g_hookUpdate.Remove();
    g_installed = false;
    g_status = "not_attempted";
}

const char* Status() { return g_status.c_str(); }
void* UpdateAddress() { return g_addrUpdate; }
void* UpkeepAddress() { return g_addrUpkeep; }
void* UpdateLookAnglesAddress() { return g_addrUpdateLookAngles; }

// Checks the eye-angle hook.
bool ViewReady() { return g_hookSetEyeAngles.Active(); }

bool ApplyEyeAngles(void* pawn, float pitch, float yaw)
{
    if (!pawn || !ViewReady()) return false;
    float angle[3] = { pitch, view_control::NormalizeYaw(yaw), 0.0F };
    g_hookSetEyeAngles.CallOriginal(pawn, angle);
    return true;
}

// Stops the affected replay on view failure.
bool ApplyReplayEyeAngles(int slot, void* pawn, float pitch, float yaw)
{
    if (!motion_recorder::IsReplaying(slot)) return false;
    const uint64_t generation = motion_recorder::PawnGeneration(slot);
    const bool applied = ApplyEyeAngles(pawn, pitch, yaw);
    if (generation != motion_recorder::PawnGeneration(slot)) return false;
    if (!applied)
    {
        BC_LOG_WARN("slot %d: view failed; replay stopped", slot);
        motion_recorder::StopReplay(slot);
        return false;
    }
    return motion_recorder::IsReplaying(slot);
}
} // namespace bot_controller_hooks
} // namespace cs2bc
