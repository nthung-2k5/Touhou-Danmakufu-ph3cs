using Microsoft.CodeAnalysis;

namespace Danmakufu.Analyzers;

/// <summary>
/// Every diagnostic of the plug-in. DMK0xxx are the SDK's own MSBuild messages (Sdk.targets), DMK10xx come from the assets
/// generator, DMK11xx from the common data generator, DMK2xxx from the analyzers. docs/scripting/csharp/build-checks.md describes each one.
/// </summary>
internal static class Diagnostics
{
    private const string Assets = "Danmakufu.Assets";
    private const string Data = "Danmakufu.CommonData";
    private const string Tasks = "Danmakufu.Tasks";
    private const string Replays = "Danmakufu.Replays";

    // ---- The assets generator

    public static readonly DiagnosticDescriptor AnimationInvalid = new(
        "DMK1001", "Sprite animation file the engine refuses",
        "{0}: {1}",
        Assets, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "The engine refuses this .anim file when a script attaches it (the Animate call returns false), so its class has no clips or values.");

    public static readonly DiagnosticDescriptor AnimationTextureMissing = new(
        "DMK1002", "Sprite animation texture is not an asset",
        "{0}: its texture {1} is not among the script's assets",
        Assets, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "The texture of an .anim file is relative to the file; this one is in the assets' folder tree but no asset has that path.");

    // (DMK1003 was a name given to two graphics of a sheet: TOML itself refuses that, DMK1011)

    public static readonly DiagnosticDescriptor NameRenamed = new(
        "DMK1004", "Generated name changed to keep it unique",
        "{0} would also be called {1} in {2}: it is called {3} instead",
        Assets, DiagnosticSeverity.Info, isEnabledByDefault: true,
        description: "Two names that differ only in characters an identifier cannot hold end up with the same identifier.");

    public static readonly DiagnosticDescriptor AssetUnreadable = new(
        "DMK1005", "Asset file could not be read",
        "{0} could not be read, so {1} has nothing from its contents",
        Assets, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "Sprite animations and sheets are read when the script is built: the file is declared as an asset but missing or unreadable.");

    public static readonly DiagnosticDescriptor SheetUnknownKey = new(
        "DMK1006", "Unknown key in a sheet",
        "{0}: {1} is not a key of {2}, so the engine refuses the sheet{3}",
        Assets, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "A sheet with a key the engine does not know is not loaded (the Load call returns false).");

    public static readonly DiagnosticDescriptor SheetRepeatedId = new(
        "DMK1007", "Two graphics of a sheet have the same id",
        "{0}: the id {1} is already that of the graphic at line {2}, so the engine refuses the sheet",
        Assets, DiagnosticSeverity.Warning, isEnabledByDefault: true);

    public static readonly DiagnosticDescriptor SheetMissingId = new(
        "DMK1008", "A graphic of a sheet has no id",
        "{0}: {1} has no id the engine takes (a whole number, 0 or more), so it refuses the sheet",
        Assets, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "An item sheet may also use the negative ids of the built-in items.");

    public static readonly DiagnosticDescriptor SheetRectOutside = new(
        "DMK1009", "A graphic of a sheet goes outside its picture",
        "{0}: {1} of id {2} goes outside {3}, which is {4}",
        Assets, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "Checked for a .png or .bmp picture among the script's assets, given relative to the sheet (./ or ../).");

    public static readonly DiagnosticDescriptor SheetOld = new(
        "DMK1010", "Sheet in the old format",
        "{0} is a sheet in the format of ph3, which the engine does not read: convert it with tools/convert_sheet.py",
        Assets, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "Shot and item sheets are TOML files. The converter is in the engine's repository and writes a .toml beside the .txt.");

    public static readonly DiagnosticDescriptor SheetInvalid = new(
        "DMK1011", "Sheet the engine refuses",
        "{0}: {1}",
        Assets, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "The engine does not load this sheet (the Load call returns false): it is not valid TOML, or a value is not what its key takes.");

    // ---- The common data generator

    public static readonly DiagnosticDescriptor CommonDataClassNotPartial = new(
        "DMK1101", "A common data area class must be partial",
        "{0} has [CommonDataArea], so {1} must be a partial, non-generic class (and so must every class it is in)",
        Data, DiagnosticSeverity.Error, isEnabledByDefault: true);

    public static readonly DiagnosticDescriptor CommonDataPropertyNotStatic = new(
        "DMK1102", "A common data property must be static",
        "{0} is a key of a common data area: make it static (common data belongs to the whole run, not to an object)",
        Data, DiagnosticSeverity.Error, isEnabledByDefault: true);

    public static readonly DiagnosticDescriptor CommonDataTypeNotStorable = new(
        "DMK1103", "Common data cannot hold this type",
        "{0} is a {1}: common data holds numbers, bools and strings, arrays and lists of those, and nullable ones",
        Data, DiagnosticSeverity.Error, isEnabledByDefault: true);

    public static readonly DiagnosticDescriptor CommonDataDuplicateKey = new(
        "DMK1104", "Two common data properties share a key",
        "{0} and {1} both read and write the key \"{2}\" of the area \"{3}\"",
        Data, DiagnosticSeverity.Warning, isEnabledByDefault: true);

    public static readonly DiagnosticDescriptor CommonDataDefaultIgnored = new(
        "DMK1105", "DefaultValue that does not fit the property",
        "The [DefaultValue] of {0} is not a constant of its type, so it is left out: the property gives 0, false, \"\" or an empty array when its key is missing",
        Data, DiagnosticSeverity.Warning, isEnabledByDefault: true);

    // ---- Frame tasks

    public static readonly DiagnosticDescriptor LoopNeverWaits = new(
        "DMK2001", "Loop never waits for a frame",
        "This loop never ends and never waits for a frame: the engine freezes once it starts",
        Tasks, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "A loop whose condition is always true, with no await, no yield return and no way out (break, return, throw), runs forever within one frame. Wait inside it: await Wait.Frame, or yield return Wait.Frame in an iterator.");

    public static readonly DiagnosticDescriptor ForeignAwaitInTask = new(
        "DMK2002", ".NET awaitable inside a DanmakuTask",
        "A DanmakuTask can only await frame waits, routines, signals and other DanmakuTasks, not {0}: it throws here at run time",
        Tasks, DiagnosticSeverity.Error, isEnabledByDefault: true,
        description: "A DanmakuTask runs on the engine's frame, on one thread; a Task would carry on on the thread pool, so awaiting one throws. Wait for frames instead (Wait.Frames) or start the work some other way.");

    public static readonly DiagnosticDescriptor FrameWaitOutsideTask = new(
        "DMK2003", "Frame wait outside a DanmakuTask",
        "{0} can only be awaited inside an async DanmakuTask method, and this one returns {1}: it throws here at run time",
        Tasks, DiagnosticSeverity.Error, isEnabledByDefault: true,
        description: "Frame waits, routines, signals and DanmakuTasks are resumed by the script's task manager, which only runs DanmakuTask methods. Make the method return DanmakuTask (or DanmakuTask<T>).");

    public static readonly DiagnosticDescriptor AsyncNotDanmakuTask = new(
        "DMK2004", "async method that is not a DanmakuTask",
        "This async {0} returns {1}: after its first await it carries on outside the frame, on another thread, where the script API must not be used",
        Tasks, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "Script code runs one frame at a time on the engine's thread. Make it return DanmakuTask (or DanmakuTask<T>) to wait for frames; suppress this where the method really is .NET work that never touches the engine.");

    public static readonly DiagnosticDescriptor RoutineDiscarded = new(
        "DMK2005", "Routine called and thrown away",
        "{0} returns a {1}, which does nothing until it is run: pass it to AddTask, await it or yield return it",
        Tasks, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "DanmakuTasks and iterator routines are cold: calling the method runs none of its code.");

    // ---- Replays

    public static readonly DiagnosticDescriptor NonReplayRandom = new(
        "DMK2006", "Random numbers that a replay does not repeat",
        "{0} gives other numbers when the run is replayed: use Stage.Rand or Stage.RandInt",
        Replays, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "A replay records the keys and the seed of the stage's random generator, nothing else. Suppress this where the numbers never change what happens in the stage.");

    public static readonly DiagnosticDescriptor WallClock = new(
        "DMK2007", "Reads the clock",
        "{0} reads the clock, which is different when the run is replayed: count frames instead",
        Replays, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "Time in a stage is frames. Suppress this where the time never changes what happens in the stage, such as the date written into a replay file.");

    public static readonly DiagnosticDescriptor OtherThread = new(
        "DMK2008", "Runs code on another thread",
        "{0} runs code on another thread: the engine and the script API work on one thread, and a replay cannot repeat what threads do",
        Replays, DiagnosticSeverity.Warning, isEnabledByDefault: true,
        description: "Suppress this for work that never touches the engine and never changes what happens in the stage.");
}
