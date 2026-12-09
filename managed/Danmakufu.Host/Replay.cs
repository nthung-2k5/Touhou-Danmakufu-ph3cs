using System.IO.Compression;
using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// What it takes to replay one stage: the random seed it started with and the keys (arrows, shot, bomb, slow move, user
/// 1/2) held on every one of its frames. A stage is deterministic given those two, so playing them back reproduces the
/// stage exactly. Pass an empty one to <see cref="DanmakufuScript.StartStage"/> to record, or a loaded one to play it back.
/// </summary>
public sealed class StageReplay
{
    public uint Seed { get; internal set; }

    /// <summary>One packed word per frame (2 bits of key state per replay key).</summary>
    public uint[] Keys { get; internal set; } = [];

    /// <summary>The score at the end of the stage.</summary>
    public long Score { get; internal set; }

    public int Frames => Keys.Length;

    /// <summary>True once it holds a recording (it can be played back).</summary>
    public bool IsRecorded => Keys.Length > 0;

    /// <summary>Set by the stage when it plays this back.</summary>
    internal bool Playing { get; set; }

    /// <summary>
    /// The bullet programs the stage ran, as the engine records them (opaque here): checked before the stage plays back, since a
    /// changed program would make it drift. Null for a replay older than programs.
    /// </summary>
    internal byte[]? Programs { get; set; }
}

/// <summary>One saved replay: who played, what the result was, and the recording of each stage played.</summary>
public sealed class ReplayFile
{
    private const string Magic = "DNHR";
    private const byte Version = 3; // 1 had no common data and no user data, 2 no bullet program record

    // What a file may hold of the engine's own replays (common data areas and user data: kept by the Luau side, skipped here)
    private const int MaxAreasPerStage = 256;
    private const int MaxBlobBytes = 1 << 24;

    // Sanity limits for what a file may claim (a package has a handful of stages; 2^24 frames is 77 hours at 60 fps).
    private const int MaxStages = 256;
    private const int MaxFramesPerStage = 1 << 24;

    public string UserName { get; set; } = "";
    public string PlayerName { get; set; } = "";
    public string Comment { get; set; } = "";
    public DateTime Date { get; set; } = DateTime.Now;
    public long TotalScore { get; set; }

    /// <summary>The recorded stages, in the order they were played.</summary>
    public List<StageReplay> Stages { get; } = [];

    /// <summary>The slot (1-99) this was loaded from, 0 when it has not been saved.</summary>
    public int Index { get; internal set; }

    public string Path { get; internal set; } = "";

    public void Save(string path)
    {
        Directory.CreateDirectory(System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(path))!);

        using var writer = new BinaryWriter(File.Create(path));
        writer.Write(Magic.ToCharArray());
        writer.Write(Version);
        writer.Write(UserName);
        writer.Write(PlayerName);
        writer.Write(Comment);
        writer.Write(Date.Ticks);
        writer.Write(TotalScore);

        writer.Write(Stages.Count);
        foreach (StageReplay stage in Stages)
        {
            writer.Write(stage.Seed);
            writer.Write(stage.Score);
            writer.Write(stage.Keys.Length);

            // The key words are mostly repeats: deflate them
            using var packed = new MemoryStream();
            using (var deflate = new DeflateStream(packed, CompressionLevel.Optimal, leaveOpen: true))
                deflate.Write(MemoryMarshal.AsBytes(stage.Keys.AsSpan()));
            writer.Write((int)packed.Length);
            writer.Write(packed.GetBuffer(), 0, (int)packed.Length);

            writer.Write(0); // no common data areas
            writer.Write(stage.Programs?.Length ?? -1);
            if (stage.Programs is not null) writer.Write(stage.Programs);
        }
        writer.Write(0); // no user data
    }

    /// <summary>Reads a replay, or returns null if the file is missing or not one.</summary>
    public static ReplayFile? Load(string path)
    {
        try
        {
            using var reader = new BinaryReader(File.OpenRead(path));
            if (new string(reader.ReadChars(Magic.Length)) != Magic) return null;
            byte version = reader.ReadByte();
            if (version is < 1 or > Version) return null;

            var file = new ReplayFile
            {
                UserName = reader.ReadString(),
                PlayerName = reader.ReadString(),
                Comment = reader.ReadString(),
                Date = new DateTime(reader.ReadInt64()),
                TotalScore = reader.ReadInt64(),
                Path = path,
            };

            // The counts come straight from the file: check them before they size an allocation.
            int stageCount = reader.ReadInt32();
            if (stageCount is < 0 or > MaxStages) return null;

            for (int i = 0; i < stageCount; i++)
            {
                var stage = new StageReplay { Seed = reader.ReadUInt32(), Score = reader.ReadInt64() };

                int keyCount = reader.ReadInt32();
                int packedLength = reader.ReadInt32();
                long remaining = reader.BaseStream.Length - reader.BaseStream.Position;
                if (keyCount is < 0 or > MaxFramesPerStage || packedLength < 0 || packedLength > remaining) return null;

                var keys = new uint[keyCount];
                using var packed = new MemoryStream(reader.ReadBytes(packedLength));
                using var inflate = new DeflateStream(packed, CompressionMode.Decompress);
                inflate.ReadExactly(MemoryMarshal.AsBytes(keys.AsSpan()));

                stage.Keys = keys;
                if (version >= 2)
                {
                    int areas = reader.ReadInt32();
                    if (areas is < 0 or > MaxAreasPerStage) return null;
                    for (int a = 0; a < areas; a++)
                    {
                        reader.ReadString();
                        int length = reader.ReadInt32();
                        if (length is < 0 or > MaxBlobBytes) return null;
                        reader.ReadBytes(length);
                    }
                }
                if (version >= 3)
                {
                    int length = reader.ReadInt32();
                    if (length is < -1 or > MaxBlobBytes) return null;
                    if (length >= 0) stage.Programs = reader.ReadBytes(length);
                }
                file.Stages.Add(stage);
            }
            return file;
        }
        catch (Exception ex) when (ex is IOException or EndOfStreamException or InvalidDataException or UnauthorizedAccessException)
        {
            return null;
        }
    }
}

/// <summary>
/// The replay slots of one script (a package): <c>replay/&lt;name&gt;_replay01.rpy</c> ... <c>_replay99.rpy</c> next to the
/// executable, like the original's.
/// </summary>
public sealed class ReplayStore(string name)
{
    public const int FirstIndex = 1;
    public const int LastIndex = 99;

    public const string Directory = "replay/";

    public string PathOf(int index) => $"{Directory}{name}_replay{index:00}.rpy";

    /// <summary>The replay in slot <paramref name="index"/>, or null if it is empty.</summary>
    public ReplayFile? Load(int index)
    {
        string path = PathOf(index);
        if (!File.Exists(path)) return null;

        ReplayFile? file = ReplayFile.Load(path);
        if (file is not null) file.Index = index;
        return file;
    }

    /// <summary>Every slot that holds a replay.</summary>
    public List<ReplayFile> LoadAll()
    {
        var list = new List<ReplayFile>();
        for (int i = FirstIndex; i <= LastIndex; i++)
        {
            ReplayFile? file = Load(i);
            if (file is not null) list.Add(file);
        }
        return list;
    }

    public void Save(ReplayFile file, int index)
    {
        file.Index = index;
        file.Save(PathOf(index));
    }
}

/// <summary>The native side of replays: the recording / playback of the stage's keys (see Input::replayStart).</summary>
internal static unsafe partial class ReplayInput
{
    public static void Record() => Stg_Replay_Start(1, null, 0);

    public static void Play(uint[] keys)
    {
        fixed (uint* p = keys) Stg_Replay_Start(2, p, keys.Length);
    }

    public static void Stop() => Stg_Replay_Start(0, null, 0);

    /// <summary>The bullet programs the recording ran so far, as the engine records them.</summary>
    public static byte[] RecordedPrograms()
    {
        var record = new byte[Stg_Replay_ProgramRecordLength()];
        fixed (byte* p = record) Stg_Replay_CopyProgramRecord(p, record.Length);
        return record;
    }

    /// <summary>
    /// False if the replay must not play back: a bullet program file it was recorded with has changed (logged and shown; with
    /// --replay-ignore-program-hash it may, with a warning).
    /// </summary>
    public static bool CheckPrograms(StageReplay replay, string stageName)
    {
        byte[] record = replay.Programs ?? [];
        fixed (byte* p = record) return Stg_Replay_CheckPrograms(p, record.Length, replay.Programs is null ? 0 : 1, stageName) != 0;
    }

    /// <summary>What has been recorded so far.</summary>
    public static uint[] Recorded()
    {
        var keys = new uint[Stg_Replay_GetFrameCount()];
        fixed (uint* p = keys) Stg_Replay_CopyFrames(p, keys.Length);
        return keys;
    }
}
