// Shared provider-side implementation of IBotControllerApi.

namespace BotControllerApi
{
    public sealed class BotControllerApiImpl : IBotControllerApi, IDisposable
    {
        private volatile bool _active = true;

        public int ApiVersion => 3;

        public void Dispose() => _active = false;

        // ---- locks ----
        public long AcquireLock(int slot, LockKind kind) => _active ? BotController.AcquireLock(slot, kind) : -1;
        public long AcquireLock(int slot, LockTarget target) => _active ? BotController.AcquireLock(slot, target) : -1;
        public bool ReleaseLock(int slot, long token) => _active && BotController.ReleaseLock(slot, token);

        public bool Lock(int slot, LockKind kind) => _active && BotController.Lock(slot, kind);
        public bool Lock(int slot, LockTarget target) => _active && BotController.Lock(slot, target);
        public bool Unlock(int slot, LockKind kind) => _active && BotController.Unlock(slot, kind);
        public bool UnlockAll(LockKind kind) => _active && BotController.UnlockAll(kind);
        public bool IsLocked(int slot, LockKind kind) => _active && BotController.IsLocked(slot, kind);
        public LockTarget GetWeaponLock(int slot) => _active ? BotController.GetWeaponLock(slot) : LockTarget.None;

        // ---- recording ----
        public bool StartRecord(int slot, RecordStart start = default) => _active && BotController.StartRecord(slot, start);
        public bool IsRecording(int slot) => _active && BotController.IsRecording(slot);
        public bool StopRecord(int slot) => _active && BotController.StopRecord(slot);
        public int RecordedTickCount(int slot) => _active ? BotController.RecordedTickCount(slot) : 0;
        public RecordingClip? GetClip(int slot, int? frames = null) => _active ? BotController.GetClip(slot, frames) : null;
        public RecordingClip? ToBuffer(int slot, int frames) => _active ? BotController.ToBuffer(slot, frames) : null;

        // ---- replay ----
        public bool LoadReplay(int slot, RecordingClip clip) => _active && BotController.LoadReplay(slot, clip);
        public bool TransferRecordingToReplay(int srcSlot, int dstSlot)
            => _active && BotController.TransferRecordingToReplay(srcSlot, dstSlot);
        public bool SetReplayPawn(int slot, nint pawn) => _active && BotController.SetReplayPawn(slot, pawn);
        public bool StartReplay(int slot, bool loop = false) => _active && BotController.StartReplay(slot, loop);
        public bool StopReplay(int slot) => _active && BotController.StopReplay(slot);
        public int ReplayCursor(int slot) => _active ? BotController.ReplayCursor(slot) : -1;
        public int ReplayTotal(int slot) => _active ? BotController.ReplayTotal(slot) : 0;
        public bool IsReplaying(int slot) => _active && BotController.IsReplaying(slot);
        public bool TryGetReplayTick(int slot, out ReplayTick tick)
        {
            tick = default;
            return _active && BotController.TryGetReplayTick(slot, out tick);
        }

        // ---- weapons ----
        public bool SwitchBotWeapon(int slot, int defIndex)
            => _active && BotController.SwitchBotWeapon(slot, defIndex);
        public int BotActiveWeaponDef(int slot) => _active ? BotController.BotActiveWeaponDef(slot) : -1;
        public long InjectUsercmd(int slot, ulong buttonMask, int durationMs = 0)
            => _active ? BotController.InjectUsercmd(slot, buttonMask, durationMs) : -1;
        public bool CancelUsercmdInjection(int slot, long injectionId)
            => _active && BotController.CancelUsercmdInjection(slot, injectionId);
        public long StartUsercmdMovement(int slot, float forwardMove, float leftMove)
            => _active ? BotController.StartUsercmdMovement(slot, forwardMove, leftMove) : -1;
        public bool UpdateUsercmdMovement(
            int slot,
            long movementId,
            float forwardMove,
            float leftMove)
            => _active && BotController.UpdateUsercmdMovement(
                slot, movementId, forwardMove, leftMove);
        public bool CancelUsercmdMovement(int slot, long movementId)
            => _active && BotController.CancelUsercmdMovement(slot, movementId);

        public long StartLookAt(int slot, float x, float y, float z)
            => _active ? BotController.StartLookAt(slot, x, y, z) : -1;

        public bool UpdateLookAt(int slot, long token, float x, float y, float z)
            => _active && BotController.UpdateLookAt(slot, token, x, y, z);

        public long StartViewControl(int slot, float pitch, float yaw)
            => _active ? BotController.StartViewControl(slot, pitch, yaw) : -1;

        public bool UpdateViewControl(int slot, long token, float pitch, float yaw)
            => _active && BotController.UpdateViewControl(slot, token, pitch, yaw);

        public bool StopViewControl(int slot, long token)
            => _active && BotController.StopViewControl(slot, token);
        public bool SuppressUsercmd(int slot, ulong buttonMask, int durationMs)
            => _active && BotController.SuppressUsercmd(slot, buttonMask, durationMs);
        public long StartUsercmdSuppression(int slot, ulong buttonMask)
            => _active ? BotController.StartUsercmdSuppression(slot, buttonMask) : -1;
        public bool CancelUsercmdSuppression(int slot, long suppressionId)
            => _active && BotController.CancelUsercmdSuppression(slot, suppressionId);

        // ---- profile ----
        public bool GetBotProfile(int slot, out BotProfileData profile)
        {
            profile = default;
            return _active && BotController.GetBotProfile(slot, out profile);
        }

        public bool GetBotProfileName(int slot, out string name)
        {
            name = string.Empty;
            return _active && BotController.GetBotProfileName(slot, out name);
        }

        public bool SetBotProfile(int slot, in BotProfilePatch patch)
            => _active && BotController.SetBotProfile(slot, in patch);

        // ---- buy plans ----
        public long AcquireBuyPlan(int slot, string aliases) => _active ? BotController.AcquireBuyPlan(slot, aliases) : -1;
        public long AcquireBuySkip(int slot) => _active ? BotController.AcquireBuySkip(slot) : -1;
        public long AcquireRoundBuyPlan(int slot, uint pawnHandle, string aliases)
            => _active ? BotController.AcquireRoundBuyPlan(slot, pawnHandle, aliases) : -1;
        public bool ReleaseBuyPlan(int slot, long token) => _active && BotController.ReleaseBuyPlan(slot, token);

        public bool SetBuyPlan(int slot, string aliases) => _active && BotController.SetBuyPlan(slot, aliases);
        public bool SetRoundBuyPlan(int slot, uint pawnHandle, string aliases)
            => _active && BotController.SetRoundBuyPlan(slot, pawnHandle, aliases);
        public bool SetBuySkip(int slot) => _active && BotController.SetBuySkip(slot);
        public bool ClearBuyPlan(int slot) => _active && BotController.ClearBuyPlan(slot);
        public bool ClearAllBuyPlans() => _active && BotController.ClearAllBuyPlans();
        public int BuyPlanItemCount(int slot) => _active ? BotController.BuyPlanItemCount(slot) : -1;

        // ---- voice ----
        public int GetVoiceStatus() => _active ? BotController.GetVoiceStatus() : -1;
        public int SendVoiceFrame(
            int recipientSlot,
            int senderClient,
            ulong senderXuid,
            byte[] audio,
            int audioBytes,
            int sampleRate,
            float voiceLevel,
            int sequenceBytes,
            int sectionNumber,
            int uncompressedSampleOffset,
            uint numPackets,
            uint[] packetOffsets,
            int packetOffsetCount,
            int tick,
            int audibleMask)
            => _active ? BotController.SendVoiceFrame(
                recipientSlot,
                senderClient,
                senderXuid,
                audio,
                audioBytes,
                sampleRate,
                voiceLevel,
                sequenceBytes,
                sectionNumber,
                uncompressedSampleOffset,
                numPackets,
                packetOffsets,
                packetOffsetCount,
                tick,
                audibleMask) : -1;
    }
}
