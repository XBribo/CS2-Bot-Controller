#include <cs2_sdk/gameconfig.h>
#include "core/log.h"
// CS2 movement hooks
// OnSimulateUserCommands (controller batch context)
// ProcessMovement (live services discovery)
// PlayerRunCommand(subtick record + re-inject)

#include "networkbasetypes.pb.h"
#include "nlohmann/json.hpp" // NOLINT(misc-include-cleaner)
#include "playercommand.h"

#include "InputInjector.h"
#include "BotController.h"
#include "BotControllerState.h"
#include "CommandHistory.h"
#include "dispatch.h"
#include "PawnBinding.h"
#include "ccsbot_slot.h"
#include <cs2_sdk/memory_module.h>
#include "MotionRecorder.h"
#include "usercmd.pb.h"
#include "offsets.h"
#include <cs2_sdk/hooks.h>
#include "WeaponLocker.h"

#include <algorithm> // NOLINT(misc-include-cleaner)
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <utility>
#include <vector> // NOLINT(misc-include-cleaner)

#include <tier0/dbg.h>

namespace tg = cs2bc::offsets;

namespace cs2bc {
namespace input_injector {

namespace {
constexpr uint64_t kInForward = 1ULL << 3;
constexpr uint64_t kInBack = 1ULL << 4;
constexpr uint64_t kInMoveLeft = 1ULL << 9;
constexpr uint64_t kInMoveRight = 1ULL << 10;
constexpr uint64_t kMovementButtonMask = kInForward | kInBack | kInMoveLeft | kInMoveRight;

const char* g_installError = "not_attempted";
cs2_sdk::hooks::NativeHook<void, void*, void*> g_hookProcessMovement;
cs2_sdk::hooks::NativeHook<void, void*, void*> g_hookPlayerRunCommand;
cs2_sdk::hooks::NativeHook<void, void*> g_hookSimulateUserCommands;
cs2_sdk::hooks::NativeHook<void, void*> g_hookControllerCommandSetup;
std::atomic<bool> g_controllerHookTried{ false };

struct CommandBatch
{
    int slot;
    void* services;
    uint64_t generation = 0;
    uint64_t preparedGeneration = 0;
    bool preparing = false;
};
thread_local std::vector<CommandBatch> g_commandBatches;
struct CommandFrame
{
    int slot = -1;
    void* services = nullptr;
    uint64_t generation = 0;
    bool recording = false;
    bool replayApplied = false;
};
thread_local std::vector<CommandFrame> g_commandFrames;

enum class UsercmdInjectionPhase : uint8_t
{
    PendingPress,
    Holding,
    PendingRelease
};

struct UsercmdInjection
{
    int64_t id;
    uint64_t buttonMask;
    int64_t expiresAtMs;
    int durationMs;
    UsercmdInjectionPhase phase;
};

struct UsercmdMovement
{
    int64_t id;
    float forwardMove;
    float leftMove;
};

struct UsercmdView
{
    int64_t id;
    view_control::Target target;
};

struct UsercmdSuppression
{
    int64_t id;
    uint64_t buttonMask;
    int64_t expiresAtMs;
    bool persistent;
};

struct UsercmdControlState
{
    uint64_t mask = 0;
    uint64_t held = 0;
};

std::array<std::vector<UsercmdInjection>, kMaxSlots> g_usercmdInjections{};
std::array<std::vector<UsercmdSuppression>, kMaxSlots> g_usercmdSuppressions{};
std::array<std::vector<UsercmdMovement>, kMaxSlots> g_usercmdMovements{};
std::array<std::vector<UsercmdView>, kMaxSlots> g_usercmdViews{};
std::array<uint64_t, kMaxSlots> g_controlledButtons{};
std::mutex g_usercmdInjectionMutex;
std::atomic<uint64_t> g_usercmdWorkSlots{ 0 };

bool IsThrowableUtilityDef(int def) { return def >= 43 && def <= 48; }

// Checks slot bounds.
bool ValidSlotIndex(int slot) { return slot >= 0 && slot < kMaxSlots; }

// Updates the active-input mask under lock.
void RefreshButtonWorkSlot(int slot)
{
    const uint64_t bit = uint64_t{ 1 } << slot;
    if (!g_usercmdInjections[slot].empty() || !g_usercmdSuppressions[slot].empty() || !g_usercmdMovements[slot].empty() ||
        g_controlledButtons[slot] != 0)
        g_usercmdWorkSlots.fetch_or(bit, std::memory_order_release);
    else
        g_usercmdWorkSlots.fetch_and(~bit, std::memory_order_release);
}

void RefreshUsercmdWorkSlot(int slot)
{
    RefreshButtonWorkSlot(slot);
    bot_controller_state::SetView(slot, !g_usercmdViews[slot].empty());
}

// Monotonic milliseconds for input expiry.
int64_t MonotonicMilliseconds()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Binding may clear controls. Recheck replay after taking the queue lock.
int64_t QueueControl(int slot, auto enqueue, bool botOnly = false)
{
    if (!g_hookPlayerRunCommand.Active() || motion_recorder::IsReplaying(slot) || !pawn_binding::BindCurrentPawn(slot, botOnly)) return -1;

    std::scoped_lock lock(g_usercmdInjectionMutex);
    if (motion_recorder::IsReplaying(slot)) return -1;
    const auto id = enqueue();
    RefreshUsercmdWorkSlot(slot);
    return id;
}

template <typename Control> bool UpdateControl(int slot, Control value, std::array<std::vector<Control>, kMaxSlots>& queues)
{
    if (!ValidSlotIndex(slot) || value.id <= 0 || !pawn_binding::ServicesForSlot(slot)) return false;
    std::scoped_lock lock(g_usercmdInjectionMutex);
    auto& queue = queues[slot];
    const auto it = std::ranges::find(queue, value.id, &Control::id);
    if (it == queue.end()) return false;
    *it = value;
    return true;
}

bool CanControlView(view_control::Target target)
{
    return target.Valid() && bot_controller_hooks::ViewReady() && (!target.world || tg::HasViewOffset());
}

template <typename Control> bool CancelControl(int slot, int64_t id, std::array<std::vector<Control>, kMaxSlots>& queues)
{
    if (!ValidSlotIndex(slot) || id <= 0) return false;
    std::scoped_lock lock(g_usercmdInjectionMutex);
    auto& queue = queues[slot];
    const auto it = std::ranges::find(queue, id, &Control::id);
    if (it == queue.end()) return false;
    queue.erase(it);
    RefreshUsercmdWorkSlot(slot);
    return true;
}
} // namespace

// Starts button injection; returns a token.
int64_t InjectUsercmd(int slot, uint64_t buttonMask, int durationMs)
{
    if (!buttonMask || durationMs < 0) return -1;
    return QueueControl(slot, [&] {
        const auto id = dispatch::NextControlToken();
        g_usercmdInjections[slot].push_back({ .id = id,
                                              .buttonMask = buttonMask,
                                              .expiresAtMs = 0,
                                              .durationMs = durationMs,
                                              .phase = UsercmdInjectionPhase::PendingPress });
        return id;
    });
}

// Starts persistent movement; returns a token.
int64_t StartUsercmdMovement(int slot, float forwardMove, float leftMove)
{
    if (!std::isfinite(forwardMove) || !std::isfinite(leftMove)) return -1;
    return QueueControl(slot, [&] {
        const auto id = dispatch::NextControlToken();
        g_usercmdMovements[slot].push_back(
            { .id = id, .forwardMove = std::clamp(forwardMove, -1.0F, 1.0F), .leftMove = std::clamp(leftMove, -1.0F, 1.0F) });
        return id;
    });
}

// Updates a movement token.
bool UpdateUsercmdMovement(int slot, int64_t movementId, float forwardMove, float leftMove)
{
    if (!std::isfinite(forwardMove) || !std::isfinite(leftMove)) return false;
    return UpdateControl(slot, { movementId, std::clamp(forwardMove, -1.0F, 1.0F), std::clamp(leftMove, -1.0F, 1.0F) }, g_usercmdMovements);
}

// Cancels a movement token.
bool CancelUsercmdMovement(int slot, int64_t movementId) { return CancelControl(slot, movementId, g_usercmdMovements); }

int64_t StartViewControl(int slot, view_control::Target target)
{
    if (!CanControlView(target)) return -1;
    return QueueControl(slot, [&] {
        const auto id = dispatch::NextControlToken();
        g_usercmdViews[slot].push_back({ id, target });
        return id;
    }, true);
}

bool UpdateViewControl(int slot, int64_t id, view_control::Target target)
{
    return CanControlView(target) && UpdateControl(slot, { id, target }, g_usercmdViews);
}

bool StopViewControl(int slot, int64_t id) { return CancelControl(slot, id, g_usercmdViews); }

// Cancels a button-injection token.
bool CancelUsercmdInjection(int slot, int64_t injectionId)
{
    if (!ValidSlotIndex(slot) || injectionId <= 0) return false;

    std::scoped_lock lock(g_usercmdInjectionMutex);
    auto& injections = g_usercmdInjections[slot];
    for (auto it = injections.begin(); it != injections.end(); ++it)
    {
        if (it->id != injectionId) continue;

        if (it->phase == UsercmdInjectionPhase::PendingPress) injections.erase(it);
        else
            it->phase = UsercmdInjectionPhase::PendingRelease;
        RefreshButtonWorkSlot(slot);
        return true;
    }
    return false;
}

// Suppresses buttons for a fixed duration.
bool SuppressUsercmd(int slot, uint64_t buttonMask, int durationMs)
{
    if (!buttonMask || durationMs <= 0) return false;
    return QueueControl(slot, [&] {
        g_usercmdSuppressions[slot].push_back(
            { .id = 0, .buttonMask = buttonMask, .expiresAtMs = MonotonicMilliseconds() + durationMs, .persistent = false });
        return 0;
    }) == 0;
}

// Starts persistent suppression; returns a token.
int64_t StartUsercmdSuppression(int slot, uint64_t buttonMask)
{
    if (!buttonMask) return -1;
    return QueueControl(slot, [&] {
        const auto id = dispatch::NextControlToken();
        g_usercmdSuppressions[slot].push_back({ .id = id, .buttonMask = buttonMask, .expiresAtMs = 0, .persistent = true });
        return id;
    });
}

// Cancels a suppression token.
bool CancelUsercmdSuppression(int slot, int64_t suppressionId) { return CancelControl(slot, suppressionId, g_usercmdSuppressions); }

// Clears all pending input controls.
void ClearUsercmdInjections(int slot)
{
    if (!ValidSlotIndex(slot)) return;

    std::scoped_lock lock(g_usercmdInjectionMutex);
    g_usercmdInjections[slot].clear();
    g_usercmdSuppressions[slot].clear();
    g_usercmdMovements[slot].clear();
    g_usercmdViews[slot].clear();
    g_controlledButtons[slot] = 0;
    RefreshUsercmdWorkSlot(slot);
}

namespace {

// Keep the simulated command and its history on the same view.
void ApplyViewControl(int slot, void* pawn, PlayerCommand& pc, CBaseUserCmdPB& base)
{
    view_control::Target target;
    {
        std::scoped_lock lock(g_usercmdInjectionMutex);
        if (g_usercmdViews[slot].empty()) return;
        target = g_usercmdViews[slot].back().target;
    }

    view_control::Angles angles;
    if (target.world)
    {
        float eye[3];
        if (!SafeRead(ResolveSceneNode(pawn), tg::g_nodeAbsOrigin, eye)) return;
        for (int i = 0; i < 3; ++i)
        {
            float offset;
            if (!SafeRead(pawn, tg::g_viewOffset[i], offset)) return;
            eye[i] += offset;
        }
        if (!view_control::LookAt(target, eye, base.viewangles().y(), angles)) return;
    }
    else
        angles = view_control::Fixed(target.x, target.y);

    auto* view = base.mutable_viewangles();
    view->set_x(angles.pitch);
    view->set_y(angles.yaw);
    view->set_z(0.0F);
    for (auto& entry : *pc.mutable_input_history())
        entry.mutable_view_angles()->CopyFrom(*view);
    for (auto& step : *base.mutable_subtick_moves())
    {
        step.clear_pitch_delta();
        step.clear_yaw_delta();
    }
    base.clear_mousedx();
    base.clear_mousedy();
    bot_controller_hooks::ApplyEyeAngles(pawn, angles.pitch, angles.yaw);
}

// Composes command input under one state lock.
void ApplyUsercmdControls(int slot, PlayerCommand& pc, CBaseUserCmdPB& base, uint64_t previousHeld)
{
    uint64_t states[3] = { pc.buttonstates.m_pButtonStates[0], pc.buttonstates.m_pButtonStates[1], pc.buttonstates.m_pButtonStates[2] };
    UsercmdControlState forced{};
    UsercmdMovement movement{};
    uint64_t suppressed = 0;
    bool moving = false;
    {
        std::scoped_lock lock(g_usercmdInjectionMutex);
        const int64_t nowMs = MonotonicMilliseconds();
        auto& injections = g_usercmdInjections[slot];
        for (auto it = injections.begin(); it != injections.end();)
        {
            if (it->phase == UsercmdInjectionPhase::PendingRelease ||
                (it->phase == UsercmdInjectionPhase::Holding && nowMs >= it->expiresAtMs))
            {
                it = injections.erase(it);
                continue;
            }
            forced.mask |= it->buttonMask;
            forced.held |= it->buttonMask;
            if (it->phase == UsercmdInjectionPhase::PendingPress)
            {
                it->expiresAtMs = nowMs + it->durationMs;
                it->phase = it->durationMs == 0 ? UsercmdInjectionPhase::PendingRelease : UsercmdInjectionPhase::Holding;
            }
            ++it;
        }

        const auto& movements = g_usercmdMovements[slot];
        moving = !movements.empty();
        if (moving)
        {
            movement = movements.back();
            uint64_t held = 0;
            if (movement.forwardMove > 0.0F) held |= kInForward;
            else if (movement.forwardMove < 0.0F)
                held |= kInBack;
            if (movement.leftMove > 0.0F) held |= kInMoveLeft;
            else if (movement.leftMove < 0.0F)
                held |= kInMoveRight;
            forced.mask |= kMovementButtonMask;
            forced.held = (forced.held & ~kMovementButtonMask) | held;
        }

        auto& suppressions = g_usercmdSuppressions[slot];
        std::erase_if(suppressions, [nowMs](const auto& suppression) {
            return !suppression.persistent && nowMs >= suppression.expiresAtMs;
        });
        for (const auto& suppression : suppressions)
            suppressed |= suppression.buttonMask;
        forced.mask |= suppressed;
        forced.held &= ~suppressed;

        auto& previousMask = g_controlledButtons[slot];
        const uint64_t rawInitial = states[0] ^ states[1];
        const uint64_t rejoin = (rawInitial ^ previousHeld) & previousMask & ~forced.mask;
        // Button planes encode final hold and a two-bit transition count.
        states[2] |= states[1] & rejoin;
        states[1] ^= rejoin;
        states[0] = (states[0] & ~forced.mask) | forced.held;
        states[1] = (states[1] & ~forced.mask) | ((previousHeld ^ forced.held) & forced.mask);
        states[2] &= ~forced.mask;
        previousMask = forced.mask;
        RefreshButtonWorkSlot(slot);
    }

    CInButtonStatePB* buttons = base.mutable_buttons_pb();
    buttons->set_buttonstate1(states[0]);
    buttons->set_buttonstate2(states[1]);
    buttons->set_buttonstate3(states[2]);
    std::copy_n(states, 3, pc.buttonstates.m_pButtonStates);
    if ((suppressed & (1ULL << 0)) != 0) pc.set_attack1_start_history_index(-1);
    if ((suppressed & (1ULL << 11)) != 0) pc.set_attack2_start_history_index(-1);

    if (moving)
    {
        if ((movement.forwardMove > 0.0F && (suppressed & kInForward) != 0) || (movement.forwardMove < 0.0F && (suppressed & kInBack) != 0))
            movement.forwardMove = 0.0F;
        if ((movement.leftMove > 0.0F && (suppressed & kInMoveLeft) != 0) || (movement.leftMove < 0.0F && (suppressed & kInMoveRight) != 0))
            movement.leftMove = 0.0F;
        base.set_forwardmove(movement.forwardMove);
        base.set_leftmove(movement.leftMove);
    }

    for (auto& step : *base.mutable_subtick_moves())
    {
        const uint64_t button = step.button();
        if ((button & forced.mask) != 0)
        {
            const uint64_t remaining = button & ~forced.mask;
            step.set_button(remaining);
            if (remaining == 0)
            {
                step.clear_pressed();
                step.clear_analog_forward_delta();
                step.clear_analog_left_delta();
            }
        }
        if (moving)
        {
            step.clear_analog_forward_delta();
            step.clear_analog_left_delta();
        }
    }
}

// Applies the recorded drop command.
void ApplyReplayDrop(int slot, void* services)
{
    ReplayDropEvent event{};
    if (!motion_recorder::TakeCurrentReplayDrop(slot, event)) return;
    motion_recorder::DropReplayEventWeapon(slot, services, event);
}

// Hooks commands from the live services vtable.
void EnsureVtableHooks(void* services);

// Discovers hooks and the recording's weapon services.
KHook::Return<void> HookedProcessMovement(void* services, void*) noexcept
{
    EnsureVtableHooks(services);
    if (!motion_recorder::HasAnyRecording()) return { KHook::Action::Ignore };
    int slot = pawn_binding::ServicesToSlot(services);
    if (motion_recorder::IsRecording(slot)) motion_recorder::SetLiveWs(slot, pawn_binding::ServicesToWeaponServices(slot, services));
    return { KHook::Action::Ignore };
}

// Inactive nested batches shadow outer contexts.
CommandBatch* FindCommandBatch(int slot)
{
    for (auto it = g_commandBatches.rbegin(); it != g_commandBatches.rend(); ++it)
        if (it->slot == slot) return &*it;
    return nullptr;
}

// Finds the active frame for reentrancy checks.
CommandFrame* FindCommandFrame(int slot)
{
    for (auto it = g_commandFrames.rbegin(); it != g_commandFrames.rend(); ++it)
        if (it->slot == slot) return &*it;
    return nullptr;
}

// ---- PlayerRunCommand: subtick record + re-inject ----

// Captures command input and subticks.
void CaptureUserCommand(int slot, void* services, const PlayerCommand& pc, const CBaseUserCmdPB& base)
{
    const int n = base.subtick_moves_size();
    if (n > motion_recorder::kMaxSubtickPerTick) return motion_recorder::AbortRecord(slot, "subtick limit exceeded");
    std::string history;
    int simulationTick;
    if (!pawn_binding::CommandSimulationTick(slot, services, pc, simulationTick) || !command_history::Capture(pc, simulationTick, history))
        return motion_recorder::AbortRecord(slot, "invalid command history");
    SubtickMove moves[motion_recorder::kMaxSubtickPerTick];
    for (int i = 0; i < n; ++i)
    {
        const CSubtickMoveStep& s = base.subtick_moves(i);
        moves[i].when = s.when();
        moves[i].button = s.button();
        moves[i].pressed = s.pressed() ? 1.0F : 0.0F;
        moves[i].analogForward = s.analog_forward_delta();
        moves[i].analogLeft = s.analog_left_delta();
        moves[i].pitchDelta = s.pitch_delta();
        moves[i].yawDelta = s.yaw_delta();
    }

    ReplayCommandFrameData command{};
    command.buttons = pc.buttonstates.m_pButtonStates[0];
    command.buttons1 = pc.buttonstates.m_pButtonStates[1];
    command.buttons2 = pc.buttonstates.m_pButtonStates[2];
    command.fields |= motion_recorder::kCommandFieldButtons;
    if (base.has_forwardmove())
    {
        command.forwardMove = base.forwardmove();
        command.fields |= motion_recorder::kCommandFieldForwardMove;
    }
    if (base.has_leftmove())
    {
        command.leftMove = base.leftmove();
        command.fields |= motion_recorder::kCommandFieldLeftMove;
    }
    if (base.has_upmove())
    {
        command.upMove = base.upmove();
        command.fields |= motion_recorder::kCommandFieldUpMove;
    }
    if (base.has_viewangles())
    {
        const CMsgQAngle& view = base.viewangles();
        command.pitch = view.x();
        command.yaw = view.y();
        command.roll = view.z();
        command.fields |= motion_recorder::kCommandFieldViewAngles;
    }
    if (base.has_mousedx() || base.has_mousedy())
    {
        command.mouseDx = base.mousedx();
        command.mouseDy = base.mousedy();
        command.fields |= motion_recorder::kCommandFieldMouse;
    }
    if (base.has_weaponselect())
    {
        command.weaponSelect =
            base.weaponselect() > 0
                ? weapon_locker_hooks::WeaponDefForEntityIndex(pawn_binding::ServicesToWeaponServices(slot, services), base.weaponselect())
                : 0;
        command.fields |= motion_recorder::kCommandFieldWeaponSelect;
    }
    if (pc.has_left_hand_desired())
    {
        command.leftHandDesired = pc.left_hand_desired() ? 1 : 0;
        command.fields |= motion_recorder::kCommandFieldLeftHand;
    }
    motion_recorder::OnCaptureCommand(slot, command, { moves, static_cast<size_t>(n) }, std::move(history));
}

// Applies replay input before simulation.
bool ApplyReplayUserCommand(int slot, void* services, PlayerCommand* pc, CBaseUserCmdPB* base)
{
    constexpr uint64_t kGrenadeAttackMask = (1ULL << 0) | (1ULL << 11);
    motion_recorder::ReplayCommandFrame frame{};
    if (motion_recorder::ReplayCommandFrameForSimulation(slot, services, frame))
    {
        const auto* active = FindCommandFrame(slot);
        if (!active || active->services != services || active->generation != motion_recorder::PawnGeneration(slot) ||
            !motion_recorder::IsReplaying(slot))
            return false;
        const uint64_t generation = active->generation;
        bool suppressUnsafeUtilityAttack =
            IsThrowableUtilityDef(frame.tick.weaponDefIndex) && frame.weaponSelect < 0 &&
            !motion_recorder::ReplayWeaponDefsMatch(
                weapon_locker_hooks::ActiveWeaponDef(pawn_binding::ServicesToWeaponServices(slot, services)), frame.tick.weaponDefIndex);
        if (suppressUnsafeUtilityAttack)
        {
            frame.buttons0 &= ~kGrenadeAttackMask;
            frame.buttons1 &= ~kGrenadeAttackMask;
            frame.buttons2 &= ~kGrenadeAttackMask;
        }
        if (!motion_recorder::IsReplaying(slot) || generation != motion_recorder::PawnGeneration(slot)) return false;
        if (!motion_recorder::OnReplayCommandPre(slot, services, frame.tick)) return false;

        if (frame.inputHistory.has_base())
        {
            int simulationTick;
            if (!pawn_binding::CommandSimulationTick(slot, services, *pc, simulationTick) ||
                !command_history::Apply(frame.inputHistory, *pc, simulationTick))
            {
                BC_LOG_WARN("slot %d: invalid command clock; replay stopped", slot);
                motion_recorder::StopReplay(slot);
                return false;
            }
        }
        else
            command_history::Clear(*pc);
        if (suppressUnsafeUtilityAttack)
        {
            pc->set_attack1_start_history_index(-1);
            pc->set_attack2_start_history_index(-1);
        }

        CInButtonStatePB* bp = base->mutable_buttons_pb();
        bp->set_buttonstate1(frame.buttons0);
        bp->set_buttonstate2(frame.buttons1);
        bp->set_buttonstate3(frame.buttons2);
        pc->buttonstates.m_pButtonStates[0] = frame.buttons0;
        pc->buttonstates.m_pButtonStates[1] = frame.buttons1;
        pc->buttonstates.m_pButtonStates[2] = frame.buttons2;

        CMsgQAngle* view = base->mutable_viewangles();
        view->set_x(frame.commandView.pitch);
        view->set_y(view_control::NormalizeYaw(frame.commandView.yaw));
        view->set_z((frame.commandFields & motion_recorder::kCommandFieldViewAngles) != 0 ? frame.commandView.roll : 0.0F);

        if ((frame.commandFields & motion_recorder::kCommandFieldForwardMove) != 0) base->set_forwardmove(frame.forwardMove);
        if ((frame.commandFields & motion_recorder::kCommandFieldLeftMove) != 0) base->set_leftmove(frame.leftMove);
        if ((frame.commandFields & motion_recorder::kCommandFieldUpMove) != 0) base->set_upmove(frame.upMove);
        if ((frame.commandFields & motion_recorder::kCommandFieldMouse) != 0)
        {
            base->set_mousedx(frame.mouseDx);
            base->set_mousedy(frame.mouseDy);
        }
        if ((frame.commandFields & motion_recorder::kCommandFieldLeftHand) != 0) pc->set_left_hand_desired(frame.leftHandDesired != 0);
        if ((frame.commandFields & motion_recorder::kCommandFieldForwardMove) == 0) base->clear_forwardmove();
        if ((frame.commandFields & motion_recorder::kCommandFieldLeftMove) == 0) base->clear_leftmove();
        if ((frame.commandFields & motion_recorder::kCommandFieldUpMove) == 0) base->clear_upmove();
        if ((frame.commandFields & motion_recorder::kCommandFieldMouse) == 0)
        {
            base->clear_mousedx();
            base->clear_mousedy();
        }
        if ((frame.commandFields & motion_recorder::kCommandFieldLeftHand) == 0) pc->clear_left_hand_desired();
        if (frame.weaponSelect >= 0) base->set_weaponselect(frame.weaponSelect);
        else
            base->clear_weaponselect();

        // Restore recorded subtick moves.
        base->clear_subtick_moves();
        for (int i = 0; i < frame.subtickCount; ++i)
        {
            uint64_t button = frame.subticks[i].button;
            float pressed = frame.subticks[i].pressed;
            if (suppressUnsafeUtilityAttack && (button & kGrenadeAttackMask) != 0)
            {
                button &= ~kGrenadeAttackMask;
                if (button == 0) pressed = 0.0F;
            }

            CSubtickMoveStep* m = base->add_subtick_moves();
            m->set_when(frame.subticks[i].when);
            m->set_button(button);
            if (button != 0) // digital press/release
                m->set_pressed(pressed != 0.0F);
            if (frame.subticks[i].pitchDelta != 0.0F) m->set_pitch_delta(frame.subticks[i].pitchDelta);
            if (frame.subticks[i].yawDelta != 0.0F) m->set_yaw_delta(frame.subticks[i].yawDelta);
            if (frame.subticks[i].analogForward != 0.0F) m->set_analog_forward_delta(frame.subticks[i].analogForward);
            if (frame.subticks[i].analogLeft != 0.0F) m->set_analog_left_delta(frame.subticks[i].analogLeft);
        }

        return motion_recorder::IsReplaying(slot) && generation == motion_recorder::PawnGeneration(slot);
    }
    return false;
}

// Records or injects the user command before native simulation.
KHook::Return<void> PlayerRunCommandPre(void* services, void* cmd) noexcept
{
    const size_t index = g_commandFrames.size();
    g_commandFrames.push_back({});
    const auto views = bot_controller_state::ViewSlots();
    const auto inputs = g_usercmdWorkSlots.load(std::memory_order_acquire);
    const auto work = motion_recorder::ActiveSessionSlots() | inputs | views;
    if (!work || !cmd) return { KHook::Action::Ignore };
    const int slot = pawn_binding::ServicesToSlot(services);
    if (!ValidSlotIndex(slot) || !(work & (uint64_t{ 1 } << slot)) || FindCommandFrame(slot)) return { KHook::Action::Ignore };
    void* pawn = ResolveReplayPawn(slot, services);
    if (!pawn) return { KHook::Action::Ignore };
    const uint64_t generation = motion_recorder::PawnGeneration(slot);
    auto* batch = FindCommandBatch(slot);
    if (batch && (batch->services != services || batch->generation != generation || batch->preparing)) return { KHook::Action::Ignore };
    const uint64_t prepared = batch ? std::exchange(batch->preparedGeneration, 0) : 0;
    const bool recording = batch && (!prepared || prepared == generation) && motion_recorder::IsRecording(slot);
    const bool replaying = batch && motion_recorder::IsReplaying(slot);
    const bool controls = (inputs & (uint64_t{ 1 } << slot)) != 0;
    const bool viewing = (views & (uint64_t{ 1 } << slot)) != 0;

    if (recording || replaying || controls || viewing)
    {
        g_commandFrames[index] = { slot, services, generation, recording, false };
        // Compiler computes the multiple-inheritance adjust here.
        auto* pc = reinterpret_cast<PlayerCommand*>(cmd);
        CBaseUserCmdPB* base = pc->mutable_base();

        if (recording && !prepared && !motion_recorder::OnRecordCommandPre(slot, services))
        {
            if (generation != motion_recorder::PawnGeneration(slot)) return { KHook::Action::Ignore };
            motion_recorder::AbortRecord(slot, "pre-command snapshot unavailable");
            g_commandFrames[index].recording = false;
        }

        if (replaying)
        {
            const bool applied = ApplyReplayUserCommand(slot, services, pc, base);
            g_commandFrames[index].replayApplied = applied;
        }
        else
        {
            if (viewing)
            {
                ApplyViewControl(slot, pawn, *pc, *base);
                if (generation != motion_recorder::PawnGeneration(slot)) return { KHook::Action::Ignore };
            }
            if (controls)
            {
                uint64_t previousHeld = 0;
                if (!SafeRead(services, tg::g_servicesButtons, previousHeld))
                {
                    BC_LOG_WARN("slot %d: button state unavailable; session stopped", slot);
                    motion_recorder::InvalidateSlot(slot);
                    return { KHook::Action::Ignore };
                }
                ApplyUsercmdControls(slot, *pc, *base, previousHeld);
            }
            if (g_commandFrames[index].recording) CaptureUserCommand(slot, services, *pc, *base);
        }
    }

    return { KHook::Action::Ignore };
}

// Commits one command under the reentrancy guard.
KHook::Return<void> PlayerRunCommandPost(void*, void*) noexcept
{
    const CommandFrame frame = g_commandFrames.back();
    if ((frame.recording || frame.replayApplied) && ResolveReplayPawn(frame.slot, frame.services) &&
        frame.generation == motion_recorder::PawnGeneration(frame.slot))
    {
        if (frame.recording) motion_recorder::OnRecordCommandPost(frame.slot, frame.services);
        if (frame.replayApplied) motion_recorder::OnReplayCommandPost(frame.slot, frame.services);
    }
    g_commandFrames.pop_back();
    return { KHook::Action::Ignore };
}

// ---- OnSimulateUserCommands: per-controller batch context ----

// Applies queued drops after native command setup.
KHook::Return<void> ControllerCommandSetupPost(void* controller) noexcept
{
    if (g_commandBatches.empty()) return { KHook::Action::Ignore };
    const size_t index = g_commandBatches.size() - 1;
    const CommandBatch batch = g_commandBatches[index];
    if (!batch.services || batch.preparing || FindCommandFrame(batch.slot) || ControllerToSlot(controller) != batch.slot ||
        !ResolveReplayPawn(batch.slot, batch.services) || batch.generation != motion_recorder::PawnGeneration(batch.slot))
        return { KHook::Action::Ignore };
    g_commandBatches[index].preparing = true;
    const bool prepared = motion_recorder::IsRecording(batch.slot) && motion_recorder::OnRecordCommandPre(batch.slot, batch.services);
    if (motion_recorder::IsReplaying(batch.slot)) ApplyReplayDrop(batch.slot, batch.services);
    auto& current = g_commandBatches[index];
    current.preparedGeneration = (prepared || current.generation != batch.generation) ? batch.generation : 0;
    current.preparing = false;
    return { KHook::Action::Ignore };
}

void* VirtualTarget(void* object, int index)
{
    void** vtable = nullptr;
    void* target = nullptr;
    if (!GuardedRead(object, 0, vtable) || !vtable || !GuardedRead(vtable, index * static_cast<int>(sizeof(void*)), target)) return nullptr;
    return target;
}

void EnsureControllerCommandHook(void* controller)
{
    if (!controller || g_controllerHookTried.load(std::memory_order_acquire)) return;
    if (g_controllerHookTried.exchange(true, std::memory_order_acq_rel)) return;
    void* target = VirtualTarget(controller, tg::g_vtIdxControllerCommandSetup);
    if (!g_hookControllerCommandSetup.Install(target, nullptr, &ControllerCommandSetupPost))
        BC_LOG_WARN("record/replay: command setup unavailable");
}

// Tracks batch ownership; frames advance per command.
KHook::Return<void> SimulateUserCommandsPre(void* controller) noexcept
{
    EnsureControllerCommandHook(controller);
    const auto sessions = motion_recorder::ActiveSessionSlots();
    if (!sessions)
    {
        // Pair the post callback with an inactive batch.
        g_commandBatches.push_back({ -1, nullptr });
        return { KHook::Action::Ignore };
    }
    int slot = ControllerToSlot(controller);
    if (!ValidSlotIndex(slot))
    {
        g_commandBatches.push_back({ -1, nullptr });
        return { KHook::Action::Ignore };
    }

    // Inactive and nested batches still shadow any outer batch for this slot.
    const auto work = sessions | g_usercmdWorkSlots.load(std::memory_order_acquire) | bot_controller_state::ViewSlots();
    if (!(work & (uint64_t{ 1 } << slot)) || FindCommandBatch(slot))
    {
        g_commandBatches.push_back({ slot, nullptr });
        return { KHook::Action::Ignore };
    }
    // Publish ownership before native callbacks.
    void* services = pawn_binding::ServicesForSlot(slot);
    g_commandBatches.push_back({ slot, services, motion_recorder::PawnGeneration(slot) });

    return { KHook::Action::Ignore };
}

// Empty batches do not advance frames.
KHook::Return<void> SimulateUserCommandsPost(void*) noexcept
{
    g_commandBatches.pop_back();
    return { KHook::Action::Ignore };
}

std::atomic<bool> g_vtHooksTried{ false };

void EnsureVtableHooks(void* services)
{
    if (g_vtHooksTried.load(std::memory_order_acquire)) return;
    if (g_vtHooksTried.exchange(true, std::memory_order_acq_rel)) return;
    if (!services) return;
    void* target = VirtualTarget(services, tg::g_vtIdxPlayerRunCommand);
    if (!g_hookPlayerRunCommand.Install(target, &PlayerRunCommandPre, &PlayerRunCommandPost))
        BC_LOG_WARN("input: PlayerRunCommand unavailable");
}

} // namespace

void AdvanceRecordingBatch(int slot, uint64_t previousGeneration)
{
    // In-flight frames keep their original generation.
    for (auto& batch : g_commandBatches)
        if (batch.slot == slot && batch.services && batch.generation == previousGeneration) ++batch.generation;
}

bool Install( // NOLINT(misc-use-internal-linkage)
    const nlohmann::json& gd,
    const cs2_sdk::modules::ModuleInfo& serverModule,
    char* errorOut,
    size_t errorOutLen) // NOLINT(misc-use-internal-linkage)
{
    void* movement =
        cs2_sdk::gameconfig::ResolveSig(gd, serverModule, "CCSPlayer_MovementServices::ProcessMovement", errorOut, errorOutLen);
    if (!movement)
    {
        g_installError = "failed: ProcessMovement sig";
        return false;
    }
    if (!g_hookProcessMovement.Install(movement, &HookedProcessMovement))
    {
        std::snprintf(errorOut, errorOutLen, "hook ProcessMovement failed");
        g_installError = "failed: hook ProcessMovement";
        return false;
    }

    // A batch may contain multiple commands.
    char batchError[256] = { 0 };
    void* batch =
        cs2_sdk::gameconfig::ResolveSig(gd, serverModule, "CBasePlayerController::OnSimulateUserCommands", batchError, sizeof(batchError));
    if (!g_hookSimulateUserCommands.Install(batch, &SimulateUserCommandsPre, &SimulateUserCommandsPost))
        BC_LOG_WARN("record/replay: batch hook failed (%s)", batchError[0] ? batchError : "KHook");

    char dropReleaseError[256]{};
    void* outerDrop =
        cs2_sdk::gameconfig::ResolveSig(gd, serverModule, "DropReleasePose::OuterDrop", dropReleaseError, sizeof(dropReleaseError));
    void* buildTransform = outerDrop ? cs2_sdk::gameconfig::ResolveSig(gd, serverModule, "DropReleasePose::BuildTransform",
                                                                       dropReleaseError, sizeof(dropReleaseError))
                                     : nullptr;
    if (!motion_recorder::InstallDropReleasePose(outerDrop, buildTransform))
        BC_LOG_WARN("drop replay unavailable (%s)", dropReleaseError[0] ? dropReleaseError : "hook failed");
    g_installError = nullptr;
    return true;
}

void Remove()
{
    if (!g_hookProcessMovement.Active()) return;
    g_hookProcessMovement.Remove();
    g_hookPlayerRunCommand.Remove();
    g_hookControllerCommandSetup.Remove();
    g_hookSimulateUserCommands.Remove();
    g_vtHooksTried.store(false, std::memory_order_release);
    g_controllerHookTried.store(false, std::memory_order_release);
    for (int slot = 0; slot < kMaxSlots; ++slot)
        ClearUsercmdInjections(slot);
    g_installError = "not_attempted";
}

HookIssues GetHookIssues()
{
    if (g_installError) return { g_installError, g_installError, g_installError };
    const char* input = nullptr;
    if (!g_hookPlayerRunCommand.Active()) input = g_vtHooksTried.load() ? "failed: command" : "pending: command";
    const char* recording = input;
    if (!g_hookSimulateUserCommands.Active()) recording = "failed: batch";
    else if (!input && !g_hookControllerCommandSetup.Active())
        recording = g_controllerHookTried.load() ? "failed: setup" : "pending: setup";
    const char* replay = recording;
    if (!recording && !bot_controller_hooks::ViewReady()) replay = "failed: view";
    return { input, recording, replay };
}

} // namespace input_injector
} // namespace cs2bc
