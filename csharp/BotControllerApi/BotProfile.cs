using System.Runtime.InteropServices;

namespace BotControllerApi
{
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
