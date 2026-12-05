// Shared data types for the BotController API.

using System.Runtime.InteropServices;

namespace BotControllerApi
{
    [StructLayout(LayoutKind.Sequential)]
    public readonly struct RecordStart
    {
        private readonly int _mode;
        private readonly int _frames;

        private RecordStart(int mode, int frames)
        {
            ArgumentOutOfRangeException.ThrowIfNegativeOrZero(frames);
            _mode = mode;
            _frames = frames;
        }

        public static RecordStart KeepLast(int frames) => new(1, frames);
        public static RecordStart StopAfter(int frames) => new(2, frames);
        public static RecordStart FromBuffer(int frames) => new(3, frames);
    }

    public sealed record RecordingClip(ReplayTick[] Ticks, SubtickMove[] Subticks, ReplayCommandFrame[] Commands, byte[] InputHistory);

    // All: Update + Upkeep. Aim: Upkeep. Weapon: engine weapon slot.
    public enum LockKind
    {
        All = 0,
        Aim = 1,
        Weapon = 2,
    }

    // Engine weapon slots.
    public enum LockTarget
    {
        None = 0,
        Slot1 = 1,
        Slot2 = 2,
        Slot3 = 3,
        Slot4 = 4,
        Slot5 = 5,
    }

    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct MovementSnapshot
    {
        public float OriginX, OriginY, OriginZ;
        public float VelX, VelY, VelZ;
        public float Pitch, Yaw, Roll;
        public uint EntityFlags;
        public byte MoveType;
        public byte Pad0, Pad1, Pad2;
        public ulong Buttons;        // Final held state.
        public ulong Buttons1;       // Transition count bit 0.
        public ulong Buttons2;       // Transition count bit 1.
        public float DuckAmount;     // m_flDuckAmount (0=stand, 1=full crouch)
        public float DuckSpeed;      // m_flDuckSpeed
        public float LadderNormalX;  // m_vecLadderNormal
        public float LadderNormalY;
        public float LadderNormalZ;
        public byte Ducked;         // m_bDucked
        public byte Ducking;        // m_bDucking
        public byte DesiresDuck;    // m_bDesiresDuck
        public byte ActualMoveType; // m_nActualMoveType
    }

    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct ReplayTick
    {
        public MovementSnapshot Pre;
        public MovementSnapshot Post;
        public int WeaponDefIndex;
        public uint NumSubtick;
        public uint EventFlags;
        public int EventWeaponDefIndex;
        public uint EventDropVectorFlags;
        public float EventDropTargetX;
        public float EventDropTargetY;
        public float EventDropTargetZ;
        public float EventDropVelocityX;
        public float EventDropVelocityY;
        public float EventDropVelocityZ;
        public float EventDropReleaseX;
        public float EventDropReleaseY;
        public float EventDropReleaseZ;
        public float EventDropReleaseQuatX;
        public float EventDropReleaseQuatY;
        public float EventDropReleaseQuatZ;
        public float EventDropReleaseQuatW;
    }

    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct SubtickMove
    {
        public float When;
        public ulong Button;
        public float Pressed;
        public float AnalogForward;
        public float AnalogLeft;
        public float PitchDelta;
        public float YawDelta;
    }

    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct ReplayCommandFrame
    {
        public float ForwardMove;
        public float LeftMove;
        public float UpMove;
        public float Pitch;
        public float Yaw;
        public float Roll;
        public ulong Buttons;
        public ulong Buttons1;
        public ulong Buttons2;
        public int MouseDx;
        public int MouseDy;
        public int WeaponSelect;
        public uint Fields;
        public byte LeftHandDesired;
        public byte Pad0;
        public byte Pad1;
        public byte Pad2;
    }

    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct BotProfileData
    {
        public float Aggression;    // 0..1
        public float Skill;         // 0..1
        public float Teamwork;      // 0..1
        public float ReactionTime;  // seconds
        public float AttackDelay;   // seconds
        public float LookAccelAtk;  // m_lookAngleMaxAccelAttacking
        public float LookStiffAtk;  // m_lookAngleStiffnessAttacking
        public float LookDampAtk;   // m_lookAngleDampingAttacking
        public int Cost;
        public int Difficulty;      // bitmask EASY/NORMAL/HARD/EXPERT
        public int WeaponPrefCount;
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
        public ushort[] WeaponPref; // item def index, [0..WeaponPrefCount)
    }

    [Flags]
    public enum BotProfileFields : uint
    {
        None = 0,
        Skill = 1U << 0,
        ReactionTime = 1U << 1,
        AttackDelay = 1U << 2,
        LookAccelNormal = 1U << 3,
        LookStiffNormal = 1U << 4,
        LookDampNormal = 1U << 5,
        LookAccelAtk = 1U << 6,
        LookStiffAtk = 1U << 7,
        LookDampAtk = 1U << 8,
        Aggression = 1U << 9,
        Teamwork = 1U << 10,
        AimFocusInitial = 1U << 11,
        AimFocusDecay = 1U << 12,
        AimFocusOffsetScale = 1U << 13,
        AimFocusInterval = 1U << 14,
        VoicePitch = 1U << 15,
    }

    // Positive infinity is a valid acceleration cap.
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct BotProfilePatch
    {
        public BotProfileFields Fields;
        public float Skill;         // 0..1
        public float ReactionTime;  // seconds
        public float AttackDelay;   // seconds
        public float LookAccelNormal;
        public float LookStiffNormal;
        public float LookDampNormal;
        public float LookAccelAtk;
        public float LookStiffAtk;
        public float LookDampAtk;
        public float Aggression;          // 0..1
        public float Teamwork;            // 0..1
        public float AimFocusInitial;     // degrees
        public float AimFocusDecay;       // 0..1
        public float AimFocusOffsetScale; // [0, 1)
        public float AimFocusInterval;    // seconds
        public int VoicePitch;            // 0..255, normal = 100
    }
}
