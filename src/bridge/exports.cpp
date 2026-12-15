// C ABI for managed providers.

#include "dispatch.h"
#include "MotionRecorder.h"
#include "InputInjector.h"
#include "PawnBinding.h"
#include "BuyControllerState.h"
#include "BuyController.h"
#include "BotProfile.h"
#include "VoiceSender.h"
#include "plugin.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#define BC_EXPORT __declspec(dllexport)
#else
#define BC_EXPORT __attribute__((visibility("default")))
#endif

extern "C" BC_EXPORT int BotController_IsLoaded() { return cs2bc::g_plugin.IsLoaded() ? 1 : 0; }

extern "C" BC_EXPORT int64_t BotController_AcquireLock(int slot, int kind, int arg)
{
    const auto token = cs2bc::dispatch::NextControlToken();
    return cs2bc::dispatch::Lock(slot, static_cast<cs2bc::LockKind>(kind), arg, token) == 0 ? token : -1;
}

extern "C" BC_EXPORT int BotController_ReleaseLock(int slot, int64_t token) { return cs2bc::dispatch::ReleaseLock(slot, token) ? 0 : -1; }

extern "C" BC_EXPORT int BotController_Lock(int slot, int kind, int arg)
{
    return cs2bc::dispatch::Lock(slot, static_cast<cs2bc::LockKind>(kind), arg);
}

extern "C" BC_EXPORT int BotController_Unlock(int slot, int kind)
{
    return cs2bc::dispatch::Unlock(slot, static_cast<cs2bc::LockKind>(kind));
}

extern "C" BC_EXPORT int BotController_UnlockAll(int kind) { return cs2bc::dispatch::UnlockAll(static_cast<cs2bc::LockKind>(kind)); }

extern "C" BC_EXPORT int BotController_IsLocked(int slot, int kind)
{
    return cs2bc::dispatch::IsLocked(slot, static_cast<cs2bc::LockKind>(kind));
}

// Starts button injection; returns a token.
extern "C" BC_EXPORT int64_t BotController_InjectUsercmd(int slot, uint64_t buttonMask, int durationMs)
{
    return cs2bc::input_injector::InjectUsercmd(slot, buttonMask, durationMs);
}

// Starts persistent movement; returns a token.
extern "C" BC_EXPORT int64_t BotController_StartUsercmdMovement(int slot, float forwardMove, float leftMove)
{
    return cs2bc::input_injector::StartUsercmdMovement(slot, forwardMove, leftMove);
}

// Updates a movement token.
extern "C" BC_EXPORT int BotController_UpdateUsercmdMovement(int slot, int64_t movementId, float forwardMove, float leftMove)
{
    return cs2bc::input_injector::UpdateUsercmdMovement(slot, movementId, forwardMove, leftMove) ? 0 : -1;
}

// Cancels a movement token.
extern "C" BC_EXPORT int BotController_CancelUsercmdMovement(int slot, int64_t movementId)
{
    return cs2bc::input_injector::CancelUsercmdMovement(slot, movementId) ? 0 : -1;
}

extern "C" BC_EXPORT int64_t BotController_StartViewControl(int slot, int world, float x, float y, float z)
{
    return cs2bc::input_injector::StartViewControl(slot, { world != 0, x, y, z });
}

extern "C" BC_EXPORT int BotController_UpdateViewControl(int slot, int64_t token, int world, float x, float y, float z)
{
    return cs2bc::input_injector::UpdateViewControl(slot, token, { world != 0, x, y, z }) ? 0 : -1;
}

extern "C" BC_EXPORT int BotController_StopViewControl(int slot, int64_t token)
{
    return cs2bc::input_injector::StopViewControl(slot, token) ? 0 : -1;
}

// Cancels a button-injection token.
extern "C" BC_EXPORT int BotController_CancelUsercmdInjection(int slot, int64_t injectionId)
{
    return cs2bc::input_injector::CancelUsercmdInjection(slot, injectionId) ? 0 : -1;
}

// Suppresses buttons for a fixed duration.
extern "C" BC_EXPORT int BotController_SuppressUsercmd(int slot, uint64_t buttonMask, int durationMs)
{
    return cs2bc::input_injector::SuppressUsercmd(slot, buttonMask, durationMs) ? 0 : -1;
}

// Starts persistent suppression; returns a token.
extern "C" BC_EXPORT int64_t BotController_StartUsercmdSuppression(int slot, uint64_t buttonMask)
{
    return cs2bc::input_injector::StartUsercmdSuppression(slot, buttonMask);
}

// Cancels a suppression token.
extern "C" BC_EXPORT int BotController_CancelUsercmdSuppression(int slot, int64_t suppressionId)
{
    return cs2bc::input_injector::CancelUsercmdSuppression(slot, suppressionId) ? 0 : -1;
}

// Returns 1 when voice sending is available.
extern "C" BC_EXPORT int BotController_CanSendVoice() { return cs2bc::voice_sender::IsAvailable() ? 1 : 0; }

// Returns 0 when ready; negative values report setup errors.
extern "C" BC_EXPORT int BotController_GetVoiceStatus() { return cs2bc::voice_sender::GetStatus(); }

// Sends an Opus frame to the recipient slot.
extern "C" BC_EXPORT int BotController_SendVoiceFrame(int recipientSlot,
                                                      int senderClient,
                                                      uint64_t senderXuid,
                                                      const uint8_t* audio,
                                                      int audioBytes,
                                                      int sampleRate,
                                                      float voiceLevel,
                                                      int sequenceBytes,
                                                      int sectionNumber,
                                                      int uncompressedSampleOffset,
                                                      uint32_t numPackets,
                                                      const uint32_t* packetOffsets,
                                                      int packetOffsetCount,
                                                      int tick,
                                                      int audibleMask)
{
    return cs2bc::voice_sender::SendVoiceFrame(recipientSlot, senderClient, senderXuid, audio, audioBytes, sampleRate, voiceLevel,
                                               sequenceBytes, sectionNumber, uncompressedSampleOffset, numPackets, packetOffsets,
                                               packetOffsetCount, tick, audibleMask);
}

// Reads a Bot profile: 0 success, -1 unavailable.
extern "C" BC_EXPORT int BotController_GetProfile(int slot, cs2bc::BotProfileData* out)
{
    if (!out) return -1;
    return cs2bc::bot_profile::ReadProfile(slot, *out) ? 0 : -1;
}

extern "C" BC_EXPORT int BotController_GetProfileName(int slot, char* buffer, int capacity)
{
    return cs2bc::bot_profile::ReadProfileName(slot, buffer, capacity);
}

extern "C" BC_EXPORT int BotController_SetBotProfileSized(int slot, const cs2bc::BotProfilePatch* patch, int size)
{
    return patch && size == static_cast<int>(sizeof(*patch)) && cs2bc::bot_profile::SetProfile(slot, *patch) ? 0 : -1;
}

// ---- Bot buy plans ----

namespace {

// Split a space/comma separated alias string into tokens.
std::vector<std::string> SplitAliases(const char* csv)
{
    std::vector<std::string> out;
    if (!csv) return out;
    std::string cur;
    for (const char* p = csv; *p; ++p)
    {
        char c = *p;
        if (c == ' ' || c == ',' || c == '\t')
        {
            if (!cur.empty())
            {
                out.push_back(cur);
                cur.clear();
            }
        }
        else
            cur.push_back(c);
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

} // namespace

// A nonzero pawn selects a one-round plan.
extern "C" BC_EXPORT int64_t BotController_AcquireBuyPlan(int slot, const char* aliases, uint32_t pawn) noexcept
{
    if (slot < 0 || slot >= cs2bc::buy_controller_state::kMaxSlots || !aliases) return -1;
    try
    {
        const auto items = SplitAliases(aliases);
        if (*aliases && items.empty()) return -1;
        const auto token = cs2bc::dispatch::NextControlToken();
        const bool accepted = pawn ? cs2bc::buy_controller_hooks::ReserveOnce(slot, pawn, items, token)
                                   : cs2bc::buy_controller_state::Set(slot, items, items.empty(), token);
        return accepted ? token : -1;
    }
    catch (...)
    {
        return -1;
    }
}

extern "C" BC_EXPORT int BotController_ReleaseBuyPlan(int slot, int64_t token)
{
    if (slot < 0 || slot >= cs2bc::buy_controller_state::kMaxSlots || token <= 0) return -2;
    return cs2bc::buy_controller_state::Clear(slot, token) ? 0 : -1;
}

// Sets buy aliases separated by spaces or commas; 0 on success.
extern "C" BC_EXPORT int BotController_SetBuyPlan(int slot, const char* aliases)
{
    if (slot < 0 || slot >= cs2bc::buy_controller_state::kMaxSlots) return -2;
    return cs2bc::buy_controller_state::Set(slot, SplitAliases(aliases), false) ? 0 : -1;
}

extern "C" BC_EXPORT int BotController_SetRoundBuyPlan(int slot, uint32_t pawn, const char* aliases)
{
    if (slot < 0 || slot >= cs2bc::buy_controller_state::kMaxSlots) return -2;
    return cs2bc::buy_controller_hooks::ReserveOnce(slot, pawn, SplitAliases(aliases)) ? 0 : -1;
}

// Sets a skip-buy plan; 0 on success.
extern "C" BC_EXPORT int BotController_SetBuySkip(int slot)
{
    if (slot < 0 || slot >= cs2bc::buy_controller_state::kMaxSlots) return -2;
    return cs2bc::buy_controller_state::Set(slot, {}, true) ? 0 : -1;
}

extern "C" BC_EXPORT int BotController_ClearBuyPlan(int slot)
{
    if (slot < 0 || slot >= cs2bc::buy_controller_state::kMaxSlots) return -2;
    return cs2bc::buy_controller_state::Clear(slot) ? 0 : -1;
}

extern "C" BC_EXPORT int BotController_ClearAllBuyPlans()
{
    cs2bc::buy_controller_state::ClearAll();
    return 0;
}

// Buy count: -1 no plan, 0 skip/empty, >0 alias count.
extern "C" BC_EXPORT int BotController_GetBuyPlanItemCount(int slot) { return cs2bc::buy_controller_state::ItemCount(slot); }

// ---- Motion recording & replay ----

struct RecordStartArgs
{
    cs2bc::motion_recorder::RecordStart mode;
    int frames;
};

extern "C" BC_EXPORT int BotController_StartRecord(int slot, const RecordStartArgs* args) noexcept
{
    try
    {
        return args && cs2bc::motion_recorder::StartRecord(slot, args->mode, args->frames) ? 0 : -1;
    }
    catch (const std::bad_alloc&)
    {
        return -1;
    }
}

extern "C" BC_EXPORT int BotController_StopRecord(int slot) { return cs2bc::motion_recorder::StopRecord(slot) ? 0 : -1; }

extern "C" BC_EXPORT int BotController_IsRecording(int slot) { return cs2bc::motion_recorder::IsRecording(slot) ? 1 : 0; }

using ClipOwner = std::shared_ptr<const cs2bc::motion_recorder::RecordingClip>;
struct ClipView
{
    const cs2bc::ReplayTick* ticks;
    const cs2bc::SubtickMove* subs;
    const cs2bc::ReplayCommandFrameData* commands;
    const uint8_t* history;
    int tickCount, subCount, historySize;
};

static void* AcquireClip(int slot, int frames, ClipView* view, ClipOwner (*acquire)(int, int)) noexcept
{
    if (!view) return nullptr;
    try
    {
        // Handle allocation precedes the mode switch.
        auto owner = std::make_unique<ClipOwner>();
        auto& clip = *owner;
        clip = acquire(slot, frames);
        if (!clip) return nullptr;
        *view = { clip->ticks.data(),
                  clip->subs.data(),
                  clip->commands.data(),
                  clip->inputHistory.data(),
                  static_cast<int>(clip->ticks.size()),
                  static_cast<int>(clip->subs.size()),
                  static_cast<int>(clip->inputHistory.size()) };
        return owner.release();
    }
    catch (const std::exception&)
    {
        return nullptr;
    }
}

extern "C" BC_EXPORT void* BotController_AcquireClip(int slot, int frames, ClipView* view) noexcept
{
    return AcquireClip(slot, frames, view, cs2bc::motion_recorder::GetClip);
}

extern "C" BC_EXPORT void* BotController_ToBuffer(int slot, int frames, ClipView* view) noexcept
{
    return AcquireClip(slot, frames, view, cs2bc::motion_recorder::ToBuffer);
}

extern "C" BC_EXPORT const int32_t* BotController_GetClipMetadata(const void* owner, uint64_t* sessionId, uint64_t* firstFrameIndex)
{
    if (!owner || !sessionId || !firstFrameIndex) return nullptr;
    const auto& clip = **static_cast<const ClipOwner*>(owner);
    *sessionId = clip.sessionId;
    *firstFrameIndex = clip.firstFrameIndex;
    return clip.serverTicks.data();
}

extern "C" BC_EXPORT void BotController_ReleaseClip(void* owner) { delete static_cast<ClipOwner*>(owner); }

// Recorded tick/subtick counts; negative for invalid slots.
extern "C" BC_EXPORT int BotController_GetRecordedTickCount(int slot) { return cs2bc::motion_recorder::RecordedTickCount(slot); }

extern "C" BC_EXPORT int BotController_GetRecordedSubtickCount(int slot) { return cs2bc::motion_recorder::RecordedSubtickCount(slot); }

// Recorded command-frame count.
extern "C" BC_EXPORT int BotController_GetRecordedCommandCount(int slot) { return cs2bc::motion_recorder::RecordedCommandCount(slot); }

// Serialized history byte count for managed storage.
extern "C" BC_EXPORT int BotController_GetRecordedInputHistorySize(int slot)
{
    return cs2bc::motion_recorder::RecordedInputHistorySize(slot);
}

// Copies a bounded serialized history range.
extern "C" BC_EXPORT int BotController_CopyRecordedInputHistoryRange(int slot, int start, uint8_t* out, int maxBytes)
{
    return cs2bc::motion_recorder::CopyInputHistoryRange(slot, start, out, maxBytes);
}

// Copies ticks/subticks; returns the count written.
extern "C" BC_EXPORT int BotController_CopyRecordedTicks(int slot, cs2bc::ReplayTick* out, int maxTicks)
{
    return cs2bc::motion_recorder::CopyTicks(slot, out, maxTicks);
}

// Copies a bounded tick range.
extern "C" BC_EXPORT int BotController_CopyRecordedTicksRange(int slot, int start, cs2bc::ReplayTick* out, int maxTicks)
{
    return cs2bc::motion_recorder::CopyTicksRange(slot, start, out, maxTicks);
}

extern "C" BC_EXPORT int BotController_CopyRecordedSubticks(int slot, cs2bc::SubtickMove* out, int maxSubticks)
{
    return cs2bc::motion_recorder::CopySubticks(slot, out, maxSubticks);
}

// Copies a bounded subtick range.
extern "C" BC_EXPORT int BotController_CopyRecordedSubticksRange(int slot, int start, cs2bc::SubtickMove* out, int maxSubticks)
{
    return cs2bc::motion_recorder::CopySubticksRange(slot, start, out, maxSubticks);
}

// Copies recorded command frames.
extern "C" BC_EXPORT int BotController_CopyRecordedCommands(int slot, cs2bc::ReplayCommandFrameData* out, int maxCommands)
{
    return cs2bc::motion_recorder::CopyCommands(slot, out, maxCommands);
}

// Copies a bounded command range.
extern "C" BC_EXPORT int BotController_CopyRecordedCommandsRange(int slot, int start, cs2bc::ReplayCommandFrameData* out, int maxCommands)
{
    return cs2bc::motion_recorder::CopyCommandsRange(slot, start, out, maxCommands);
}

// Loads tick, subtick, and command buffers. 0 ok.
extern "C" BC_EXPORT int BotController_LoadReplay(int slot,
                                                  const cs2bc::ReplayTick* ticks,
                                                  int tickCount,
                                                  const cs2bc::SubtickMove* subs,
                                                  int subCount,
                                                  const cs2bc::ReplayCommandFrameData* commands,
                                                  int commandCount,
                                                  uint64_t pawnGeneration) noexcept
{
    return cs2bc::motion_recorder::LoadReplay(slot, ticks, tickCount, subs, subCount, commands, commandCount, nullptr, 0, pawnGeneration)
               ? 0
               : -1;
}

// Loads optional input history.
extern "C" BC_EXPORT int BotController_LoadReplayWithInputHistory(int slot,
                                                                  const cs2bc::ReplayTick* ticks,
                                                                  int tickCount,
                                                                  const cs2bc::SubtickMove* subs,
                                                                  int subCount,
                                                                  const cs2bc::ReplayCommandFrameData* commands,
                                                                  int commandCount,
                                                                  const uint8_t* inputHistory,
                                                                  int inputHistorySize,
                                                                  uint64_t pawnGeneration) noexcept
{
    return cs2bc::motion_recorder::LoadReplay(slot, ticks, tickCount, subs, subCount, commands, commandCount, inputHistory,
                                              inputHistorySize, pawnGeneration)
               ? 0
               : -1;
}

// Transfers recorded buffers to a replay slot.
extern "C" BC_EXPORT int BotController_TransferRecordingToReplay(int srcSlot, int dstSlot)
{
    ClipView view{};
    std::unique_ptr<ClipOwner> owner(static_cast<ClipOwner*>(BotController_AcquireClip(srcSlot, 0, &view)));
    return owner && cs2bc::motion_recorder::LoadReplay(dstSlot, view.ticks, view.tickCount, view.subs, view.subCount, view.commands,
                                                       view.tickCount, view.history, view.historySize)
               ? 0
               : -1;
}

extern "C" BC_EXPORT int BotController_StartReplay(int slot, int loop)
{
    return cs2bc::motion_recorder::StartReplay(slot, loop != 0) ? 0 : -1;
}

// Registers the current native Pawn.
extern "C" BC_EXPORT int BotController_SetReplayPawn(int slot, uint64_t pawnPtr)
{
    void* pawn = reinterpret_cast<void*>(static_cast<uintptr_t>(pawnPtr)); // NOLINT(performance-no-int-to-ptr)
    return cs2bc::input_injector::SetReplayPawn(slot, pawn) ? 0 : -1;
}

// Returns 0 for changed or disconnected Pawn sessions.
extern "C" BC_EXPORT uint64_t BotController_GetPawnGeneration(int slot)
{
    return cs2bc::input_injector::pawn_binding::ServicesForSlot(slot) ? cs2bc::motion_recorder::PawnGeneration(slot) : 0;
}

// Checks only registered pawn sessions.
extern "C" BC_EXPORT void BotController_RefreshPawns() { cs2bc::input_injector::pawn_binding::Refresh(); }

// Ends sessions and retains recordings.
extern "C" BC_EXPORT void BotController_ResetPawns() { cs2bc::dispatch::ResetAll(); }

// Ends a disconnected player's session.
extern "C" BC_EXPORT void BotController_ResetPawn(int slot) { cs2bc::dispatch::ResetSlot(slot); }

extern "C" BC_EXPORT void BotController_CancelReplayLoad(int slot, uint64_t generation)
{
    cs2bc::motion_recorder::CancelReplayLoad(slot, generation);
}

extern "C" BC_EXPORT int BotController_StopReplay(int slot) { return cs2bc::motion_recorder::StopReplay(slot) ? 0 : -1; }

// Replay cursor; negative when inactive.
extern "C" BC_EXPORT int BotController_GetReplayCursor(int slot) { return cs2bc::motion_recorder::ReplayCursor(slot); }

// Loaded replay tick count.
extern "C" BC_EXPORT int BotController_GetReplayTotal(int slot) { return cs2bc::motion_recorder::ReplayTotal(slot); }

// Copies the last replay result: 0 success, -1 unavailable.
extern "C" BC_EXPORT int BotController_GetReplayTick(int slot, cs2bc::ReplayTick* out)
{
    if (!out) return -1;
    return cs2bc::motion_recorder::CurrentReplayTick(slot, *out) ? 0 : -1;
}

// Switches a Bot/player weapon.
extern "C" BC_EXPORT int BotController_SwitchBotWeapon(int slot, int defIndex)
{
    return cs2bc::motion_recorder::SwitchWeaponByDef(slot, defIndex) ? 0 : -1;
}

// Queries a Bot/player weapon.
extern "C" BC_EXPORT int BotController_GetBotActiveWeaponDef(int slot) { return cs2bc::motion_recorder::ActiveWeaponDefForSlot(slot); }
