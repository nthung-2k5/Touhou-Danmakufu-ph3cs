using System.Numerics;
using Danmakufu.Host;

namespace ExRumia;

/// <summary>
/// ExRumia_Package_Main: a title screen (Start / Replay / Quit) that plays two ExRumia stages in a row, then offers to
/// save a replay, go back to the title or try again. A package script isn't a stage itself - it starts one with
/// <see cref="DanmakufuScript.StartStage"/> whenever it needs one; the keys of each stage it plays are recorded so the
/// run can be saved, and the Replay entry plays a saved one back. Left out compared to the original: the pause scene and
/// the screen transition.
/// </summary>
[Script(
    ScriptType.Package,
    Title = "EXルーミアパッケージ",
    Text = "EXルーミアトパッケージ",
    Stage = false)]
public sealed class ExRumiaPackage : DanmakufuScript
{
    private const int StageCount = 2;
    private const string PlayerName = "Rumia";

    private enum TitleChoice { Start, Replay, Quit }

    private enum EndChoice { SaveReplay, Title, Retry }

    private readonly ReplayStore _store = new("ExRumia_Package_Main");

    // One HUD for the whole run: it stays on screen from the first stage to the second
    public ExRumiaPackage() => Hud = new DefaultHud();

    // The package is the root of one tree: each screen and each run of stages is awaited for what it ends with.
    public override async DanmakuTask MainLoop()
    {
        while (true)
        {
            TitleChoice title = await TitleScene();
            if (title == TitleChoice.Quit)
            {
                CloseScript(); // ClosePackage()
                return;
            }

            if (title == TitleChoice.Replay)
            {
                ReplayFile? selected = null;
                await ReplayScenes.Select(_store, Assets.Title_png, file => selected = file);
                if (selected is null) continue; // back to the title

                await PlayStages(selected);
                continue;
            }

            EndChoice end;
            do
            {
                (bool cleared, List<StageReplay> recorded) = await PlayStages(null);
                end = await EndScene(cleared);

                if (end == EndChoice.SaveReplay) await ReplayScenes.Save(_store, Assets.Title_png, MakeReplay(recorded));
            } while (end == EndChoice.Retry);
        }
    }

    // TTitleScene
    private async DanmakuTask<TitleChoice> TitleScene()
    {
        var image = Background();
        Text title = TextMenu.MakeText("パッケージサンプル", 48, 48, 40);

        var menu = new TextMenu(["Start", "Replay", "Quit"], 48, 360);
        int choice;
        while ((choice = menu.Update()) < 0) await Wait.Frame;

        menu.Delete();
        title.Delete();
        image.Delete();
        return (TitleChoice)choice;
    }

    // TStageScene: the stages one after the other; any failure ends the run. With a replay they are played back from it. Returns whether
    // every stage was cleared, and the replays of the stages it recorded.
    private async DanmakuTask<(bool Cleared, List<StageReplay> Recorded)> PlayStages(ReplayFile? playback)
    {
        bool cleared = false;
        var recorded = new List<StageReplay>();

        Text? marker = playback is null ? null : TextMenu.MakeText("REPLAY", 432, 14, 16);

        StageRun? lastRun = null;
        for (int stage = 1; stage <= StageCount; stage++)
        {
            // (the original used the same stage script for both - "for the time being")
            StageReplay? replay = playback is null ? new StageReplay() : playback.Stages.ElementAtOrDefault(stage - 1);
            if (replay is null) break; // the replayed run ended before this stage

            // score, lives, bombs and power go on from the stage before
            StageRun run = StartStage(new ExRumiaStage(), replay, holdWhenOver: true, transitionFade: 16, carry: lastRun?.EndState);
            lastRun = run;
            if (playback is not null) await CancelOnKey(run); // Cancel stops a replay
            StageResult result = await run;

            if (playback is null) recorded.Add(replay);
            if (result != StageResult.Cleared) break;

            cleared = stage == StageCount;
        }

        if (lastRun is { IsHeld: true })
        {
            Transition.Hold();
            lastRun.Close();
            Transition.Release(16);
        }

        marker?.Delete();
        return (cleared, recorded);
    }

    // Watches the Cancel key while the stage runs
    private static async DanmakuTask CancelOnKey(StageRun run)
    {
        while (!run.IsFinished)
        {
            if (Actions.Cancel.IsPressed) run.Terminate();
            await Wait.Frame;
        }
    }

    // TEndScene: the verdict and what to do next
    private async DanmakuTask<EndChoice> EndScene(bool cleared)
    {
        var image = Background();
        Text verdict = TextMenu.MakeText(cleared ? "Stage Clear!" : "Game Over", 48, 120, 40);

        var menu = new TextMenu(["リプレイを保存", "タイトルへ", "最初からやり直す"], 48, 320);
        int choice;
        while ((choice = menu.Update()) < 0) await Wait.Frame;

        menu.Delete();
        verdict.Delete();
        image.Delete();
        return (EndChoice)choice;
    }

    private Sprite2D Background()
    {
        var image = new Sprite2D { DrawLayer = "backdrop" };
        image.SetTexture(Assets.Title_png);
        image.SourceRect = new RectF(0, 0, 640, 480);
        image.DestRect = new RectF(0, 0, 640, 480);
        return image;
    }

    // What the run just played, ready to be saved
    private static ReplayFile MakeReplay(List<StageReplay> recorded)
    {
#pragma warning disable DMK2007 // the date shown in the replay list: it never changes what happens in a stage
        var file = new ReplayFile { PlayerName = PlayerName, Date = DateTime.Now };
#pragma warning restore DMK2007
        foreach (StageReplay stage in recorded)
        {
            file.Stages.Add(stage);
            file.TotalScore += stage.EarnedScore; // (its Score goes on from the stage before)
        }
        return file;
    }
}
