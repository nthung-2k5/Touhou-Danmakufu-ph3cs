using System.Text;

namespace Danmakufu.Host;

// Static entry points the executor calls through Coral (see scripting/dotnet/DotNetBackend.cpp).
/// <summary>The engine's way into the C# host. Not for scripts.</summary>
/// <remarks>
/// Called through Coral by the engine, on the engine's thread except where a method says otherwise. No exception crosses back into the
/// engine: a method that can fail logs why and returns its empty value (an empty string, 0).
/// </remarks>
public static class HostEntry
{
    /// <summary>
    /// Called once the engine's functions are bound: from then on the host's messages and what scripts print go to the engine log,
    /// script errors show on screen (see <see cref="ScriptLog"/>), and common data is saved under the game's name. Always returns 1 (Coral wants a result to marshal).
    /// </summary>
    public static int ConnectLog()
    {
        ScriptLog.ConnectToEngine();
        CommonData.GameName = CommonData.EngineGameName;
        return 1;
    }

    /// <summary>
    /// Asks the listeners of <see cref="Events.PlayerHitting"/> (<paramref name="kind"/> 0), <see cref="Events.PlayerMissing"/> (1) or
    /// <see cref="Events.PlayerBombing"/> (2) about what is about to happen: what it costs, or -1 if one cancelled it. Called in the middle
    /// of the stage's frame, or inside a script's own call into the engine.
    /// </summary>
    public static double DecidePlayer(int kind, int hitObject, int hitType, double cost)
    {
        try
        {
            return Events.Decide(kind, hitObject, hitType, cost);
        }
        catch (Exception ex)
        {
            ScriptLog.Error("Asking the player's listeners", ex);
            return cost;
        }
    }

    /// <summary>
    /// The scripts under <paramref name="directory"/>, as the flat table the script catalog parses (see
    /// <see cref="ScriptCatalog.Serialize"/>). Reads PE metadata only: nothing is loaded or run. Called from a worker thread.
    /// </summary>
    public static string EnumerateScripts(string directory, int recursive)
    {
        try
        {
            return Encoding.UTF8.GetString(ScriptCatalog.Serialize(ScriptCatalog.Enumerate(directory, recursive != 0)));
        }
        catch (Exception ex)
        {
            ScriptLog.Error($"Listing the scripts of '{directory}'", ex);
            return "";
        }
    }

    /// <summary>
    /// Why the script DLL at <paramref name="path"/> cannot run on this engine (it was built against an API this engine does not
    /// have), or empty if it can. Reads metadata only; called before the DLL is loaded.
    /// </summary>
    public static string CheckApiVersion(string path) => ApiVersion.Check(path);

    /// <summary>
    /// Tells the host the folder of the script DLL about to be loaded into the context called <paramref name="contextName"/>, before
    /// any of its code runs (see <see cref="Scheduler.DirectoryOf"/>), and drops the common data of another game. Always returns 1 (Coral wants a result to marshal).
    /// </summary>
    public static int RememberContext(string contextName, string directory)
    {
        Scheduler.RememberContext(contextName, directory);
        CommonData.EnterGame();
        return 1;
    }

    /// <summary>
    /// The last script was unloaded (or the only one failed to load): drops what scripts left in the host itself, which is never
    /// unloaded, so that the next run starts clean.
    /// </summary>
    internal static void ForgetScripts()
    {
        Layers.ForgetScriptLayers();
        CommonData.ForgetSaveName();
        Scheduler.ForgetContexts();
    }

    /// <summary>
    /// The replay regression test: opens the trace report and queues the first stage of <paramref name="replayPath"/>, which the
    /// next stage script to start plays back. 1 on success, 0 if the replay is not usable.
    /// </summary>
    public static int PrepareReplayTest(string replayPath, string reportPath, int maxFrames)
    {
        try
        {
            if (ReplayFile.Load(replayPath) is not { Stages.Count: > 0 } file)
            {
                Console.Error.WriteLine($"PrepareReplayTest: '{replayPath}' is not a usable replay");
                return 0;
            }

            StageTrace.Begin(reportPath, maxFrames);
            Scheduler.PendingReplay = file.Stages[0];
            return 1;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"PrepareReplayTest failed: {ex}");
            return 0;
        }
    }

    /// <summary>The replay test's script did not start: closes the report so the run still ends with one.</summary>
    public static void AbortReplayTest()
    {
        Scheduler.PendingReplay = null;
        StageTrace.Active?.Complete(StageResult.BrokenOff);
    }
}
