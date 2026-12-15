// Native bridge for managed providers.
// Engine calls run on the game thread.
// Workers may load clips and copy stopped recordings.

using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

namespace BotControllerApi
{
    // Native export bindings.
    public static class BotController
    {
        static BotController() => NativeLibrary.SetDllImportResolver(typeof(BotController).Assembly,
            (name, _, _) => name == "BotController"
                ? NativeBridge.Handle ?? throw new DllNotFoundException("BotController not bound.")
                : 0);

        // KnifeDef matches any knife.
        public const int KnifeDef = 9001;

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern long BotController_AcquireLock(int slot, int kind, int arg);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_ReleaseLock(int slot, long token);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_Lock(int slot, int kind, int arg);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_Unlock(int slot, int kind);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_UnlockAll(int kind);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_IsLocked(int slot, int kind);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern long BotController_InjectUsercmd(
            int slot, ulong buttonMask, int durationMs);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern long BotController_StartUsercmdMovement(
            int slot, float forwardMove, float leftMove);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_UpdateUsercmdMovement(
            int slot, long movementId, float forwardMove, float leftMove);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_CancelUsercmdMovement(
            int slot, long movementId);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern long BotController_StartViewControl(int slot, int world, float x, float y, float z);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_UpdateViewControl(int slot, long token, int world, float x, float y, float z);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_StopViewControl(int slot, long token);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_CancelUsercmdInjection(
            int slot, long injectionId);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_SuppressUsercmd(
            int slot, ulong buttonMask, int durationMs);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern long BotController_StartUsercmdSuppression(
            int slot, ulong buttonMask);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_CancelUsercmdSuppression(
            int slot, long suppressionId);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_StartRecord(int slot, in RecordStart start);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_IsRecording(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_StopRecord(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_GetRecordedTickCount(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern nint BotController_AcquireClip(int slot, int frames, out ClipView view);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern nint BotController_ToBuffer(int slot, int frames, out ClipView view);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern nint BotController_GetClipMetadata(nint owner, out ulong sessionId, out ulong firstFrameIndex);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern void BotController_ReleaseClip(nint owner);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_LoadReplayWithInputHistory(
            int slot, [In] ReplayTick[] ticks, int tickCount,
            [In] SubtickMove[] subs, int subCount,
            [In] ReplayCommandFrame[] commands, int commandCount,
            [In] byte[] inputHistory, int inputHistorySize, ulong pawnGeneration);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_TransferRecordingToReplay(int srcSlot, int dstSlot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_StartReplay(int slot, int loop);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_SetReplayPawn(int slot, ulong pawnPtr);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern ulong BotController_GetPawnGeneration(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern void BotController_RefreshPawns();

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern void BotController_ResetPawns();

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern void BotController_ResetPawn(int slot);

        [DllImport("BotController", EntryPoint = "BotController_CancelReplayLoad", CallingConvention = CallingConvention.Cdecl)]
        internal static extern void CancelReplayLoad(int slot, ulong generation);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_StopReplay(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_GetReplayCursor(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_GetReplayTotal(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_GetReplayTick(int slot, out ReplayTick tick);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_SwitchBotWeapon(int slot, int defIndex);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_GetBotActiveWeaponDef(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_GetProfile(int slot, out BotProfileData profile);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_GetProfileName(int slot, [Out] byte[] buffer, int capacity);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_SetBotProfileSized(int slot, in BotProfilePatch patch, int patchSize);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern long BotController_AcquireBuyPlan(int slot,
            [MarshalAs(UnmanagedType.LPStr)] string aliases, uint pawnHandle);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_ReleaseBuyPlan(int slot, long token);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_SetBuyPlan(int slot,
            [MarshalAs(UnmanagedType.LPStr)] string aliases);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_SetRoundBuyPlan(int slot, uint pawnHandle,
            [MarshalAs(UnmanagedType.LPStr)] string aliases);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_SetBuySkip(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_ClearBuyPlan(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_ClearAllBuyPlans();

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_GetBuyPlanItemCount(int slot);

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_GetVoiceStatus();

        [DllImport("BotController", CallingConvention = CallingConvention.Cdecl)]
        private static extern int BotController_SendVoiceFrame(
            int recipientSlot,
            int senderClient,
            ulong senderXuid,
            [In, MarshalAs(UnmanagedType.LPArray, SizeParamIndex = 4)] byte[] audio,
            int audioBytes,
            int sampleRate,
            float voiceLevel,
            int sequenceBytes,
            int sectionNumber,
            int uncompressedSampleOffset,
            uint numPackets,
            [In, MarshalAs(UnmanagedType.LPArray, SizeParamIndex = 12)] uint[] packetOffsets,
            int packetOffsetCount,
            int tick,
            int audibleMask);

        public static long InjectUsercmd(int slot, ulong buttonMask, int durationMs = 0)
            => BotController_InjectUsercmd(slot, buttonMask, durationMs);

        public static bool CancelUsercmdInjection(int slot, long injectionId)
            => BotController_CancelUsercmdInjection(slot, injectionId) == 0;

        public static long StartUsercmdMovement(
            int slot,
            float forwardMove,
            float leftMove)
            => BotController_StartUsercmdMovement(slot, forwardMove, leftMove);

        public static bool UpdateUsercmdMovement(
            int slot,
            long movementId,
            float forwardMove,
            float leftMove)
            => BotController_UpdateUsercmdMovement(
                slot, movementId, forwardMove, leftMove) == 0;

        public static bool CancelUsercmdMovement(int slot, long movementId)
            => BotController_CancelUsercmdMovement(slot, movementId) == 0;

        public static long StartLookAt(int slot, float x, float y, float z)
            => BotController_StartViewControl(slot, 1, x, y, z);

        public static bool UpdateLookAt(int slot, long token, float x, float y, float z)
            => BotController_UpdateViewControl(slot, token, 1, x, y, z) == 0;

        public static long StartViewControl(int slot, float pitch, float yaw)
            => BotController_StartViewControl(slot, 0, pitch, yaw, 0);

        public static bool UpdateViewControl(int slot, long token, float pitch, float yaw)
            => BotController_UpdateViewControl(slot, token, 0, pitch, yaw, 0) == 0;

        public static bool StopViewControl(int slot, long token)
            => BotController_StopViewControl(slot, token) == 0;

        public static bool SuppressUsercmd(int slot, ulong buttonMask, int durationMs)
            => BotController_SuppressUsercmd(slot, buttonMask, durationMs) == 0;

        public static long StartUsercmdSuppression(int slot, ulong buttonMask)
            => BotController_StartUsercmdSuppression(slot, buttonMask);

        public static bool CancelUsercmdSuppression(int slot, long suppressionId)
            => BotController_CancelUsercmdSuppression(slot, suppressionId) == 0;

        // ---- locks ----

        public static long AcquireLock(int slot, LockKind kind)
            => BotController_AcquireLock(slot, (int)kind, 0);

        public static long AcquireLock(int slot, LockTarget target)
            => BotController_AcquireLock(slot, (int)LockKind.Weapon, (int)target);

        public static bool ReleaseLock(int slot, long token)
            => BotController_ReleaseLock(slot, token) == 0;

        public static bool Lock(int slot, LockKind kind)
            => BotController_Lock(slot, (int)kind, 0) == 0;

        public static bool Lock(int slot, LockTarget target)
            => BotController_Lock(slot, (int)LockKind.Weapon, (int)target) == 0;

        public static bool Unlock(int slot, LockKind kind)
            => BotController_Unlock(slot, (int)kind) == 0;

        public static bool UnlockAll(LockKind kind)
            => BotController_UnlockAll((int)kind) == 0;

        public static bool IsLocked(int slot, LockKind kind)
            => BotController_IsLocked(slot, (int)kind) != 0;

        public static LockTarget GetWeaponLock(int slot)
            => (LockTarget)BotController_IsLocked(slot, (int)LockKind.Weapon);

        // ---- recording ----

        public static bool StartRecord(int slot, RecordStart start = default) => BotController_StartRecord(slot, in start) == 0;
        public static bool StopRecord(int slot) => BotController_StopRecord(slot) == 0;
        public static bool IsRecording(int slot) => BotController_IsRecording(slot) != 0;
        public static int RecordedTickCount(int slot) => BotController_GetRecordedTickCount(slot);

        [StructLayout(LayoutKind.Sequential)]
        private struct ClipView
        {
            public nint Ticks, Subticks, Commands, History;
            public int TickCount, SubCount, HistorySize;
        }

        // Spans expire on disposal.
        internal sealed unsafe class NativeClip : IDisposable
        {
            private nint _owner;
            private ClipView _view;
            private NativeClip() { }

            internal static NativeClip? Snapshot(int slot, int frames)
            {
                var clip = new NativeClip();
                return clip.Attach(BotController_AcquireClip(slot, frames, out clip._view));
            }

            internal static NativeClip? ToBuffer(int slot, int frames)
            {
                var clip = new NativeClip();
                return clip.Attach(BotController_ToBuffer(slot, frames, out clip._view));
            }

            private NativeClip? Attach(nint owner)
            {
                _owner = owner;
                return owner == 0 ? null : this;
            }

            internal ReadOnlySpan<ReplayTick> Ticks => new((void*)_view.Ticks, _view.TickCount);
            internal ReadOnlySpan<SubtickMove> Subticks => new((void*)_view.Subticks, _view.SubCount);
            internal ReadOnlySpan<ReplayCommandFrame> Commands => new((void*)_view.Commands, _view.TickCount);
            internal ReadOnlySpan<byte> History => new((void*)_view.History, _view.HistorySize);
            internal RecordingClip Copy()
            {
                var ticks = BotController_GetClipMetadata(_owner, out var session, out var first);
                return new(Ticks.ToArray(), Subticks.ToArray(), Commands.ToArray(), History.ToArray())
                {
                    Metadata = new(session, first, new ReadOnlySpan<int>((void*)ticks, _view.TickCount).ToArray())
                };
            }

            public void Dispose()
            {
                if (_owner != 0) BotController_ReleaseClip(_owner);
                _owner = 0;
                _view = default;
            }
        }

        public static RecordingClip? GetClip(int slot, int? frames = null)
        {
            if (frames is <= 0) throw new ArgumentOutOfRangeException(nameof(frames));
            using var clip = NativeClip.Snapshot(slot, frames ?? 0);
            return clip?.Copy();
        }

        public static RecordingClip? ToBuffer(int slot, int frames)
        {
            using var clip = NativeClip.ToBuffer(slot, frames);
            return clip?.Copy();
        }

        // ---- replay ----

        internal static bool LoadReplay(int slot, RecordingClip clip, ulong pawnGeneration = 0)
        {
            if (clip is not { Ticks.Length: > 0, Subticks: not null, Commands: not null, InputHistory: not null }) return false;
            return BotController_LoadReplayWithInputHistory(slot, clip.Ticks, clip.Ticks.Length, clip.Subticks, clip.Subticks.Length,
                clip.Commands, clip.Commands.Length, clip.InputHistory, clip.InputHistory.Length, pawnGeneration) == 0;
        }

        // Transfers recorded buffers directly between native slots.
        public static bool TransferRecordingToReplay(int srcSlot, int dstSlot)
            => BotController_TransferRecordingToReplay(srcSlot, dstSlot) == 0;

        public static bool StartReplay(int slot, bool loop = false)
            => BotController_StartReplay(slot, loop ? 1 : 0) == 0;

        public static bool SetReplayPawn(int slot, nint pawn)
            => pawn != 0 &&
               BotController_SetReplayPawn(slot, unchecked((ulong)pawn)) == 0;

        internal static ulong PawnGeneration(int slot) => BotController_GetPawnGeneration(slot);

        // Invalidates changed and disconnected pawns.
        internal static void RefreshPawns() => BotController_RefreshPawns();

        // Ends pawn sessions on map changes or provider unload.
        internal static void ResetPawns() => BotController_ResetPawns();

        // Ends a disconnected player's session.
        internal static void ResetPawn(int slot) => BotController_ResetPawn(slot);

        public static bool StopReplay(int slot) => BotController_StopReplay(slot) == 0;

        public static int ReplayCursor(int slot) => BotController_GetReplayCursor(slot);

        public static int ReplayTotal(int slot) => BotController_GetReplayTotal(slot);

        public static bool IsReplaying(int slot) => BotController_GetReplayCursor(slot) >= 0;

        public static bool TryGetReplayTick(int slot, out ReplayTick tick)
            => BotController_GetReplayTick(slot, out tick) == 0;

        public static bool SwitchBotWeapon(int slot, int defIndex)
            => BotController_SwitchBotWeapon(slot, defIndex) == 0;

        public static int BotActiveWeaponDef(int slot)
            => BotController_GetBotActiveWeaponDef(slot);

        // ---- profile ----

        public static bool GetBotProfile(int slot, out BotProfileData profile)
            => BotController_GetProfile(slot, out profile) == 0;

        public static bool GetBotProfileName(int slot, out string name)
        {
            name = string.Empty;
            try
            {
                byte[] buffer = new byte[256];
                int length = BotController_GetProfileName(slot, buffer, buffer.Length);
                if (length <= 0) return false;
                name = Encoding.UTF8.GetString(buffer, 0, length);
                return true;
            }
            catch (EntryPointNotFoundException)
            {
                return false;
            }
        }

        public static bool SetBotProfile(int slot, in BotProfilePatch patch)
        {
            try
            {
                return BotController_SetBotProfileSized(slot, in patch, Unsafe.SizeOf<BotProfilePatch>()) == 0;
            }
            catch (EntryPointNotFoundException)
            {
                return false;
            }
        }

        // ---- buy plans ----

        public static long AcquireBuyPlan(int slot, string aliases)
            => string.IsNullOrEmpty(aliases) ? -1 : BotController_AcquireBuyPlan(slot, aliases, 0);

        public static long AcquireBuySkip(int slot) => BotController_AcquireBuyPlan(slot, "", 0);

        public static long AcquireRoundBuyPlan(int slot, uint pawnHandle, string aliases)
            => pawnHandle == 0 ? -1 : BotController_AcquireBuyPlan(slot, aliases, pawnHandle);

        public static bool ReleaseBuyPlan(int slot, long token)
            => BotController_ReleaseBuyPlan(slot, token) == 0;

        public static bool SetBuyPlan(int slot, string aliases)
            => BotController_SetBuyPlan(slot, aliases ?? "") == 0;

        public static bool SetRoundBuyPlan(int slot, uint pawnHandle, string aliases)
            => BotController_SetRoundBuyPlan(slot, pawnHandle, aliases) == 0;

        public static bool SetBuySkip(int slot)
            => BotController_SetBuySkip(slot) == 0;

        public static bool ClearBuyPlan(int slot)
            => BotController_ClearBuyPlan(slot) == 0;

        public static bool ClearAllBuyPlans()
            => BotController_ClearAllBuyPlans() == 0;

        public static int BuyPlanItemCount(int slot)
            => BotController_GetBuyPlanItemCount(slot);

        // ---- voice ----

        public static int GetVoiceStatus() => BotController_GetVoiceStatus();

        public static int SendVoiceFrame(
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
        {
            audio ??= Array.Empty<byte>();
            packetOffsets ??= Array.Empty<uint>();
            if (audioBytes < 0 || audioBytes > audio.Length ||
                packetOffsetCount < 0 || packetOffsetCount > packetOffsets.Length)
                return -2;

            return BotController_SendVoiceFrame(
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
                audibleMask);
        }
    }
}
