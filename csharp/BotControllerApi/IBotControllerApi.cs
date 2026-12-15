// Cross-plugin BotController API.

namespace BotControllerApi
{
    public interface IBotControllerApi
    {
        // Only breaking changes raise this version.
        int ApiVersion { get; }

        // ---- locks ----

        // Acquisition returns a positive token or -1.
        long AcquireLock(int slot, LockKind kind) => -1;
        long AcquireLock(int slot, LockTarget target) => -1;
        bool ReleaseLock(int slot, long token) => false;

        // Shared unlocks leave owned locks intact.
        bool Lock(int slot, LockKind kind);

        // Locks an engine weapon slot.
        bool Lock(int slot, LockTarget target);

        bool Unlock(int slot, LockKind kind);

        bool UnlockAll(LockKind kind);

        // Checks All and Aim locks.
        bool IsLocked(int slot, LockKind kind);

        // Returns the active weapon lock or None.
        LockTarget GetWeaponLock(int slot);

        // ---- recording ----

        bool StartRecord(int slot, RecordStart start = default);

        bool IsRecording(int slot);

        bool StopRecord(int slot);

        int RecordedTickCount(int slot);

        // Copies completed frames.
        RecordingClip? GetClip(int slot, int? frames = null);

        // Returns the clip and buffers its tail.
        RecordingClip? ToBuffer(int slot, int frames) => null;

        // ---- replay ----

        bool LoadReplay(int slot, RecordingClip clip);

        bool TransferRecordingToReplay(int srcSlot, int dstSlot);

        // Registers the current pawn.
        bool SetReplayPawn(int slot, nint pawn);

        bool StartReplay(int slot, bool loop = false);

        bool StopReplay(int slot);

        int ReplayCursor(int slot);

        int ReplayTotal(int slot);

        bool IsReplaying(int slot);

        // Returns frame zero until a frame completes.
        bool TryGetReplayTick(int slot, out ReplayTick tick);

        // ---- weapons ----

        // Switches a bot or player weapon.
        bool SwitchBotWeapon(int slot, int defIndex);

        // Unresolved weapons return a negative ID.
        int BotActiveWeaponDef(int slot);

        // Returns a button injection token.
        long InjectUsercmd(int slot, ulong buttonMask, int durationMs = 0);

        // Cancels a button-injection token.
        bool CancelUsercmdInjection(int slot, long injectionId);

        // Returns a persistent movement token.
        long StartUsercmdMovement(int slot, float forwardMove, float leftMove);

        // Updates a movement token.
        bool UpdateUsercmdMovement(
            int slot,
            long movementId,
            float forwardMove,
            float leftMove);

        // Cancels a movement token.
        bool CancelUsercmdMovement(int slot, long movementId);

        // Tracks a world point from the bot's eyes.
        long StartLookAt(int slot, float x, float y, float z) => -1;
        bool UpdateLookAt(int slot, long token, float x, float y, float z) => false;
        bool StopLookAt(int slot, long token) => StopViewControl(slot, token);

        // Holds pitch and yaw in degrees. Both modes share view tokens.
        long StartViewControl(int slot, float pitch, float yaw) => -1;
        bool UpdateViewControl(int slot, long token, float pitch, float yaw) => false;
        bool StopViewControl(int slot, long token) => false;

        // Suppresses buttons for a fixed duration.
        bool SuppressUsercmd(int slot, ulong buttonMask, int durationMs);

        // Returns a persistent suppression token.
        long StartUsercmdSuppression(int slot, ulong buttonMask);

        // Cancels a suppression token.
        bool CancelUsercmdSuppression(int slot, long suppressionId);

        // ---- profile ----

        // Reads the current bot profile.
        bool GetBotProfile(int slot, out BotProfileData profile);

        // Profile and display names may differ.
        bool GetBotProfileName(int slot, out string name);

        // Requires the game thread.
        bool SetBotProfile(int slot, in BotProfilePatch patch);

        // ---- buy plans ----

        // Owned plans are exclusive.
        long AcquireBuyPlan(int slot, string aliases) => -1;
        long AcquireBuySkip(int slot) => -1;
        long AcquireRoundBuyPlan(int slot, uint pawnHandle, string aliases) => -1;
        bool ReleaseBuyPlan(int slot, long token) => false;

        // Shared plans cannot replace or clear owned plans.
        bool SetBuyPlan(int slot, string aliases);

        // The caller clears this plan at round end.
        bool SetRoundBuyPlan(int slot, uint pawnHandle, string aliases) => false;

        // Skips buying each round.
        bool SetBuySkip(int slot);

        // Clears the shared plan.
        bool ClearBuyPlan(int slot);

        bool ClearAllBuyPlans();

        // Missing plans return -1.
        int BuyPlanItemCount(int slot);

        // ---- voice ----

        // Negative values indicate a setup error.
        int GetVoiceStatus();

        // Sends an Opus frame to the recipient slot.
        int SendVoiceFrame(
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
            int audibleMask);
    }
}
