// Shared recording model and Brotli-compressed JSON storage.

using System.IO.Compression;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Text.Json.Serialization.Metadata;

using BotControllerApi;

#if BOT_CONTROLLER_SW2
namespace BotControllerImplSW2;
#else
namespace BotControllerImpl;
#endif

// Recorded motion and capture tickrate.
public sealed class MotionRecording
{
    public int FormatVersion { get; set; }
    public required int Tickrate { get; set; }
    public required ReplayTick[] Ticks { get; set; }
    public required SubtickMove[] Subticks { get; set; }
    public required ReplayCommandFrame[] Commands { get; set; }
    public byte[] InputHistory { get; set; } = Array.Empty<byte>();
}

// Recording file storage.
public static class MotionStore
{
    private const int CurrentFormatVersion = 1;

    private static readonly JsonSerializerOptions JsonOpts = new()
    {
        WriteIndented = false,
        IncludeFields = true,
        UnmappedMemberHandling = JsonUnmappedMemberHandling.Disallow,
        TypeInfoResolver = new DefaultJsonTypeInfoResolver
        {
            Modifiers = { RequireRecordingFields },
        },
    };

    // Requires complete frame payloads at the file boundary.
    private static void RequireRecordingFields(JsonTypeInfo typeInfo)
    {
        if (typeInfo.Type != typeof(ReplayTick) && typeInfo.Type != typeof(MovementSnapshot) &&
            typeInfo.Type != typeof(SubtickMove) && typeInfo.Type != typeof(ReplayCommandFrame)) return;

        foreach (JsonPropertyInfo property in typeInfo.Properties)
            property.IsRequired = !property.Name.StartsWith("Pad", StringComparison.Ordinal);
    }

    internal static int SaveToFile(BotController.NativeClip clip, string path, int tickrate)
    {
        string temporaryPath = path + "." + Path.GetRandomFileName() + ".tmp";
        try
        {
            using (var file = File.Create(temporaryPath))
            using (var brotli = new BrotliStream(file, CompressionLevel.Optimal))
            using (var writer = new Utf8JsonWriter(brotli))
            {
                writer.WriteStartObject();
                writer.WriteNumber(nameof(MotionRecording.FormatVersion), CurrentFormatVersion);
                writer.WriteNumber(nameof(MotionRecording.Tickrate), tickrate);
                WriteFrames(writer, nameof(MotionRecording.Ticks), clip.Ticks);
                WriteFrames(writer, nameof(MotionRecording.Subticks), clip.Subticks);
                WriteFrames(writer, nameof(MotionRecording.Commands), clip.Commands);
                writer.WriteBase64String(nameof(MotionRecording.InputHistory), clip.History);
                writer.WriteEndObject();
            }
            File.Move(temporaryPath, path, true);
            return clip.Ticks.Length;
        }
        finally
        {
            if (File.Exists(temporaryPath)) File.Delete(temporaryPath);
        }
    }

    private static void WriteFrames<T>(Utf8JsonWriter writer, string name, ReadOnlySpan<T> frames)
    {
        writer.WritePropertyName(name);
        writer.WriteStartArray();
        for (int i = 0; i < frames.Length; ++i)
        {
            JsonSerializer.Serialize(writer, frames[i], JsonOpts);
            if ((i + 1) % 512 == 0) writer.Flush();
        }
        writer.WriteEndArray();
    }

    // Loads Brotli-compressed JSON.
    public static MotionRecording LoadFromFile(string path)
    {
        using var file = File.OpenRead(path);
        using var brotli = new BrotliStream(file, CompressionMode.Decompress);
        MotionRecording recording = JsonSerializer.Deserialize<MotionRecording>(
            brotli, JsonOpts)
            ?? throw new InvalidDataException("Recording is empty.");
        if (recording.Ticks is null || recording.Subticks is null || recording.Commands is null)
            throw new InvalidDataException("Recording JSON is missing required data.");
        recording.InputHistory ??= Array.Empty<byte>();
        if (recording.Commands.Length != recording.Ticks.Length)
            throw new InvalidDataException("Recording commands must match the tick count.");

        return recording;
    }
}
