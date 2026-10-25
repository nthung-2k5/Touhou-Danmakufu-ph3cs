using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// What comes up when a script run from the script list is over (the original's Default_EndScene.txt): the last picture of the
/// stage (the engine keeps it as the background layer's backdrop) dimmed behind three choices - save a replay, stop, or play it again. The engine starts it (Title is empty, so the script
/// list does not show it) and reads its decision through <c>Dnh_SetSceneResult</c>: 1 = leave, 2 = play again.
/// </summary>
[Script(ScriptType.Single, Stage = false)]
public sealed partial class EndScene : DanmakufuScript
{
    private enum Choice { SaveReplay, End, Retry }

    public override IEnumerable<object?> MainLoop()
    {
        Dnh_SetSceneResult(0);

        // The stage area dims down while the rest of the picture stays as it was
        var playfield = new Sprite2D
        {
            Layer = RenderLayer.Stage,
            SubLayer = 2,
            BlendMode = BlendMode.Alpha,
            Color = new Rgb(0, 0, 0),
        };
        playfield.DestRect = Stage.Frame; // (no picture: a plain black quad)

        var menu = new TextMenu(["リプレイを保存", "再生終了", "最初からやり直す"], 48, 32);
        int frames = 0;

        while (true)
        {
            playfield.Alpha = Math.Min(frames * 255 / 60, 150);
            frames++;

            int choice = menu.Update();
            if (choice < 0)
            {
                yield return null;
                continue;
            }

            if ((Choice)choice == Choice.SaveReplay && Scheduler.Instance.LastRun is { } run)
            {
                menu.Delete();
                yield return ReplayScenes.Save(new ReplayStore(run.ScriptName), "", MakeReplay(run));
                Dnh_SetSceneResult(1);
            }
            else
            {
                Dnh_SetSceneResult((Choice)choice == Choice.Retry ? 2 : 1);
            }

            CloseScript();
            yield break;
        }
    }

    private static ReplayFile MakeReplay(Scheduler.LastRunInfo run)
    {
        var file = new ReplayFile { PlayerName = run.Run.PlayerReplayName, Date = DateTime.Now, TotalScore = run.Replay.Score };
        file.Stages.Add(run.Replay);
        return file;
    }

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_SetSceneResult(int result);
}
