using System.IO.Compression;
using System.Runtime.InteropServices;

namespace Danmakufu;

/// <summary>
/// What it takes to replay one stage: the random seed it started with and the keys (arrows, shot, bomb, slow move, user
/// 1/2) held on every one of its frames. A stage is deterministic given those two, so playing them back reproduces the
/// stage exactly. Pass an empty one to <see cref="DanmakufuScript.StartStage"/> to record, or a loaded one to play it back.
/// </summary>
/// <example>
/// <code>
/// var recording = new StageReplay();
/// StageRun run = StartStage(new StageOne(), recording);
/// await run;
/// StageRun again = StartStage(new StageOne(), recording);   // it has been recorded, so this plays it back
/// </code>
/// </example>
public sealed class StageReplay
{
    /// <summary>The seed of the stage's random generator at the start.</summary>
    public uint Seed { get; internal set; }

    /// <summary>One packed word per frame (2 bits of key state per replay key).</summary>
    public uint[] Keys { get; internal set; } = [];

    /// <summary>The score at the end of the stage.</summary>
    public long Score { get; internal set; }

    /// <summary>How many frames were recorded.</summary>
    public int Frames => Keys.Length;

    /// <summary>True once it holds a recording (it can be played back).</summary>
    public bool IsRecorded => Keys.Length > 0;

    /// <summary>Set by the stage when it plays this back.</summary>
    internal bool Playing { get; set; }

    /// <summary>
    /// True once the stage was continued after the player went out (<see cref="StageRun.Continue"/>): what happened after that is not
    /// in <see cref="Keys"/>, so a <see cref="ReplayFile"/> holding it cannot be saved. Not part of the file.
    /// </summary>
    public bool IsContinued { get; internal set; }

    /// <summary>
    /// The bullet programs the stage ran, as the engine records them (opaque here): checked before the stage plays back, since a
    /// changed program would make it drift. Null for a replay older than programs.
    /// </summary>
    internal byte[]? Programs { get; set; }

    /// <summary>
    /// What the stage started with, when it was carried over from another stage (<see cref="DanmakufuScript.StartStage"/>): it plays
    /// back with the same. Null for a stage that started afresh, and for a replay older than this.
    /// </summary>
    public StageState? Start { get; internal set; }

    /// <summary>The common data areas named for the stage (<c>carryAreas</c>), by name, as they were when it started: put back before it
    /// plays back. Apart from <see cref="CommonData"/>, which the stage's own scripts fill and read.</summary>
    internal Dictionary<string, byte[]> StartAreas { get; } = new(StringComparer.Ordinal);

    /// <summary>The score made in this stage alone: <see cref="Score"/> goes on from the score carried in. The total score of a run is
    /// the sum of these.</summary>
    public long EarnedScore => Score - (Start?.Score ?? 0);

    /// <summary>The common data areas the stage kept (<see cref="CommonDataArea.SaveToReplay"/>), by name, as bytes.</summary>
    internal Dictionary<string, byte[]> CommonData { get; } = new(StringComparer.Ordinal);
}

/// <summary>One saved replay: who played, what the result was, and the recording of each stage played.</summary>
/// <example>
/// <code>
/// var recording = new StageReplay();
/// await StartStage(new StageOne(), recording);
/// var file = new ReplayFile { UserName = "ANON", PlayerName = "Me", TotalScore = recording.Score };
/// file.Stages.Add(recording);
/// if (file.CanSave) new ReplayStore("MyGame").Save(file, index: 1);
/// </code>
/// </example>
public sealed class ReplayFile
{
    private const string Magic = "DNHR";
    private const byte Version = 3; // 1 had no common data and no user data, 2 no starting states

    // What a stage may keep of common data, and how big one area or the user data may be
    internal const int MaxAreasPerStage = 256;
    internal const int MaxBlobBytes = 1 << 24;

    // Sanity limits for what a file may claim (a package has a handful of stages; 2^24 frames is 77 hours at 60 fps).
    private const int MaxStages = 256;
    private const int MaxFramesPerStage = 1 << 24;

    /// <summary>The name the player saved it under.</summary>
    public string UserName { get; set; } = "";
    /// <summary>The player character's name.</summary>
    public string PlayerName { get; set; } = "";
    /// <summary>A comment of the game's choosing (difficulty, for example).</summary>
    public string Comment { get; set; } = "";
    /// <summary>When it was played (now, for a new file).</summary>
    public DateTime Date { get; set; } = DateTime.Now;
    /// <summary>The final score of the run.</summary>
    public long TotalScore { get; set; }

    /// <summary>The recorded stages, in the order they were played.</summary>
    public List<StageReplay> Stages { get; } = [];

    /// <summary>The slot (1-99) this was loaded from, 0 when it has not been saved.</summary>
    public int Index { get; internal set; }

    /// <summary>The file it was loaded from or saved to; empty before.</summary>
    public string Path { get; internal set; } = "";

    // The user data as the file holds it (an encoded area), and its values once read
    internal byte[] UserData { get; set; } = [];
    private Dictionary<string, object>? _userValues;

    private Dictionary<string, object> UserValues =>
        _userValues ??= Danmakufu.CommonData.Decode(UserData) ?? new Dictionary<string, object>(StringComparer.Ordinal);

    /// <summary>SetReplayUserData: keeps a number, bool, string or an array of those with the replay (saved with it).</summary>
    public void SetUserData(string key, object value)
    {
        Danmakufu.CommonData.Validate(value);
        UserValues[key] = Danmakufu.CommonData.Normalize(value);
        UserData = Danmakufu.CommonData.Encode(UserValues);
    }

    /// <summary>GetReplayUserData: the value kept under <paramref name="key"/> as a <typeparamref name="T"/>, or <paramref name="fallback"/>.</summary>
    public T GetUserData<T>(string key, T fallback) => Danmakufu.CommonData.Get(UserValues, key, fallback);

    /// <summary>IsReplayUserDataExists.</summary>
    public bool HasUserData(string key) => UserValues.ContainsKey(key);

    /// <summary>False when a stage of it was continued (<see cref="StageReplay.IsContinued"/>): its keys stop at the game over, so it
    /// would not play back, and <see cref="Save"/> refuses it.</summary>
    public bool CanSave => !Stages.Any(stage => stage.IsContinued);

    /// <summary>Writes the replay to <paramref name="path"/> in this engine's replay format, making the folder if needed. Throws an
    /// <see cref="IOException"/> if it cannot write, and an <see cref="InvalidOperationException"/> if it cannot be saved
    /// (<see cref="CanSave"/>).</summary>
    /// <exception cref="InvalidOperationException">A stage of the replay was continued (<see cref="CanSave"/> is false).</exception>
    public void Save(string path)
    {
        if (!CanSave) throw new InvalidOperationException("A stage of the replay was continued: it cannot be played back, so it is not saved.");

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

            WriteAreas(writer, stage.CommonData);
        }
        writer.Write(UserData.Length);
        writer.Write(UserData);

        // The bullet program records, one a stage, after everything else: a file written before them simply ends here.
        foreach (StageReplay stage in Stages)
        {
            writer.Write(stage.Programs?.Length ?? -1); // -1: none (recorded without programs)
            if (stage.Programs is not null) writer.Write(stage.Programs);
        }

        // What each stage started with: the state carried over, if any, and the common data areas
        foreach (StageReplay stage in Stages)
        {
            writer.Write(stage.Start is not null);
            if (stage.Start is { } start)
            {
                writer.Write(start.Score);
                writer.Write(start.Graze);
                writer.Write(start.Point);
                writer.Write(start.Life);
                writer.Write(start.Spell);
                writer.Write(start.Power);
                writer.Write(start.DeathbombFrames);
                WriteOptional(writer, start.X);
                WriteOptional(writer, start.Y);
            }
            WriteAreas(writer, stage.StartAreas);
        }
    }

    private static void WriteAreas(BinaryWriter writer, Dictionary<string, byte[]> areas)
    {
        writer.Write(areas.Count);
        foreach (var (name, bytes) in areas.OrderBy(pair => pair.Key, StringComparer.Ordinal))
        {
            writer.Write(name);
            writer.Write(bytes.Length);
            writer.Write(bytes);
        }
    }

    private static void ReadAreas(BinaryReader reader, Dictionary<string, byte[]> areas)
    {
        int count = reader.ReadInt32();
        if (count is < 0 or > MaxAreasPerStage) throw new InvalidDataException();
        for (int i = 0; i < count; i++)
        {
            string name = reader.ReadString();
            areas[name] = ReadBlob(reader, MaxBlobBytes) ?? throw new InvalidDataException();
        }
    }

    private static void WriteOptional(BinaryWriter writer, float? value)
    {
        writer.Write(value.HasValue);
        if (value is { } number) writer.Write((double)number);
    }

    private static float? ReadOptional(BinaryReader reader) => reader.ReadBoolean() ? (float)reader.ReadDouble() : null;

    // An i32 length and that many bytes; null if the length cannot be true
    private static byte[]? ReadBlob(BinaryReader reader, int max)
    {
        int length = reader.ReadInt32();
        long remaining = reader.BaseStream.Length - reader.BaseStream.Position;
        if (length < 0 || length > max || length > remaining) return null;
        return reader.ReadBytes(length);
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
                if (version >= 2) ReadAreas(reader, stage.CommonData);
                file.Stages.Add(stage);
            }

            if (version >= 2)
            {
                file.UserData = ReadBlob(reader, MaxBlobBytes) ?? throw new InvalidDataException();

                // Bullet program records, when the file has them (it was written since they exist; from version 3 on it always has)
                if (version >= 3 || reader.BaseStream.Position < reader.BaseStream.Length)
                {
                    foreach (StageReplay stage in file.Stages)
                    {
                        int length = reader.ReadInt32();
                        long remaining = reader.BaseStream.Length - reader.BaseStream.Position;
                        if (length < -1 || length > MaxBlobBytes || length > remaining) return null;
                        if (length >= 0) stage.Programs = reader.ReadBytes(length);
                    }
                }
            }

            if (version >= 3)
            {
                foreach (StageReplay stage in file.Stages)
                {
                    if (reader.ReadBoolean())
                    {
                        stage.Start = new StageState // (read in this order)
                        {
                            Score = reader.ReadInt64(),
                            Graze = reader.ReadInt64(),
                            Point = reader.ReadInt64(),
                            Life = reader.ReadDouble(),
                            Spell = reader.ReadDouble(),
                            Power = reader.ReadDouble(),
                            DeathbombFrames = reader.ReadInt32(),
                            X = ReadOptional(reader),
                            Y = ReadOptional(reader),
                        };
                    }
                    ReadAreas(reader, stage.StartAreas);
                }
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
/// <param name="name">The script's name, which the files are named after.</param>
/// <example>
/// <code>
/// var store = new ReplayStore("MyGame");
/// foreach (ReplayFile saved in store.LoadAll()) Console.WriteLine($"{saved.Index}: {saved.UserName} {saved.TotalScore}");
/// ReplayFile? first = store.Load(ReplayStore.FirstIndex);   // null: there is none, or it cannot be read
/// </code>
/// </example>
public sealed class ReplayStore(string name)
{
    /// <summary>The first slot number.</summary>
    public const int FirstIndex = 1;
    /// <summary>The last slot number.</summary>
    public const int LastIndex = 99;

    /// <summary>The folder the slots are in, relative to the executable.</summary>
    public const string Directory = "replay/";

    /// <summary>The file of slot <paramref name="index"/>.</summary>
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

    /// <summary>Saves <paramref name="file"/> in slot <paramref name="index"/>, replacing what was there.</summary>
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
