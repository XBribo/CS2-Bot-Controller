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

    // Session IDs are unique per native load. Unknown server ticks are -1.
    public sealed record ClipMetadata(ulong SessionId, ulong FirstFrameIndex, int[] ServerTicks);

    public sealed record RecordingClip(ReplayTick[] Ticks, SubtickMove[] Subticks, ReplayCommandFrame[] Commands, byte[] InputHistory)
    {
        public ClipMetadata? Metadata { get; init; }
    }
}
