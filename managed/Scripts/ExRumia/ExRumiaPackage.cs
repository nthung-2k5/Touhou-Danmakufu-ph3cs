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
    private readonly List<StageReplay> _recorded = [];

    private TitleChoice _title;
    private EndChoice _end;
    private ReplayFile? _selected;
    private bool _cleared;

    public override IEnumerable<Yield> MainLoop()
    {
        while (true)
        {
            yield return TitleScene();
            if (_title == TitleChoice.Quit)
            {
                CloseScript(); // ClosePackage()
                yield break;
            }

            if (_title == TitleChoice.Replay)
            {
                _selected = null;
                yield return ReplayScenes.Select(_store, ScriptDirectory + "Title.png", file => _selected = file);
                if (_selected is null) continue; // back to the title

                yield return PlayStages(_selected);
                continue;
            }

            do
            {
                yield return PlayStages(null);
                yield return EndScene();

                if (_end == EndChoice.SaveReplay) yield return ReplayScenes.Save(_store, ScriptDirectory + "Title.png", MakeReplay());
            } while (_end == EndChoice.Retry);
        }
    }

    // TTitleScene
    private IEnumerable<Yield> TitleScene()
    {
        var image = Background();
        Text title = TextMenu.MakeText("パッケージサンプル", 48, 48, 40);

        var menu = new TextMenu(["Start", "Replay", "Quit"], 48, 360);
        int choice;
        while ((choice = menu.Update()) < 0) yield return Wait.Frame;

        _title = (TitleChoice)choice;
        menu.Delete();
        title.Delete();
        image.Delete();
    }

    // TStageScene: the stages one after the other; any failure ends the run. With a replay they are played back from it.
    private IEnumerable<Yield> PlayStages(ReplayFile? playback)
    {
        _cleared = false;
        _recorded.Clear();

        Text? marker = playback is null ? null : TextMenu.MakeText("REPLAY", 432, 14, 16);

        for (int stage = 1; stage <= StageCount; stage++)
        {
            // (the original used the same stage script for both - "for the time being")
            StageReplay? replay = playback is null ? new StageReplay() : playback.Stages.ElementAtOrDefault(stage - 1);
            if (replay is null) break; // the replayed run ended before this stage

            StageRun run = StartStage(new ExRumiaStage(), replay);
            while (!run.IsFinished)
            {
                // Cancel stops a replay
                if (playback is not null && Player.GetKeyState(VirtualKey.Cancel) == KeyState.Push) run.Terminate();
                yield return Wait.Frame;
            }

            if (playback is null) _recorded.Add(replay);
            if (run.Result != StageResult.Cleared) break;

            _cleared = stage == StageCount;
            yield return Frames(30);
        }

        marker?.Delete();
    }

    // TEndScene: the verdict and what to do next
    private IEnumerable<Yield> EndScene()
    {
        var image = Background();
        Text verdict = TextMenu.MakeText(_cleared ? "Stage Clear!" : "Game Over", 48, 120, 40);

        var menu = new TextMenu(["リプレイを保存", "タイトルへ", "最初からやり直す"], 48, 320);
        int choice;
        while ((choice = menu.Update()) < 0) yield return Wait.Frame;

        _end = (EndChoice)choice;
        menu.Delete();
        verdict.Delete();
        image.Delete();
    }

    private Sprite2D Background()
    {
        var image = new Sprite2D { Layer = RenderLayer.Background, RenderPriority = 1 };
        image.SetTexture(ScriptDirectory + "Title.png");
        image.SourceRect = new RectF(0, 0, 640, 480);
        image.DestRect = new RectF(0, 0, 640, 480);
        return image;
    }

    // What the run just played, ready to be saved
    private ReplayFile MakeReplay()
    {
        var file = new ReplayFile { PlayerName = PlayerName, Date = DateTime.Now };
        foreach (StageReplay stage in _recorded)
        {
            file.Stages.Add(stage);
            file.TotalScore += stage.Score;
        }
        return file;
    }
}
