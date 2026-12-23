using Danmakufu.Host;

namespace MyScript;

/// <summary>
/// A package: a whole game made of screens. A package is not a stage itself - it starts one with <see cref="DanmakufuScript.StartStage"/>
/// whenever it needs one, and draws everything else (title, end screen) with the render objects. This one has a title (Start / Quit),
/// plays one stage, then shows the verdict with Retry / Title / Quit. Pick it in the script select screen (`dotnet run`), or copy it
/// into the engine (`dotnet build -t:DanmakufuDeploy`) and name it in a game folder's th_dnh.def ([package] scriptPath, typeName).
///
/// Left out to stay short: saving and playing back replays (see ExRumia's package: <c>ReplayStore</c>, <c>ReplayScenes</c>, and the
/// <c>StageReplay</c> that <c>StartStage</c> takes) and a pause menu (a package handles the pause key itself).
/// </summary>
[Script(ScriptType.Package, Title = "MyScript", Text = "A title, one stage, an end screen", Stage = false)]
public sealed class MyPackage : DanmakufuScript
{
    private enum TitleChoice { Start, Quit }

    private enum EndChoice { Retry, Title, Quit }

    private TitleChoice _title;
    private EndChoice _end;
    private bool _cleared;

    public override IEnumerable<Yield> MainLoop()
    {
        while (true)
        {
            yield return TitleScene();
            if (_title == TitleChoice.Quit) break;

            do
            {
                yield return PlayStage();
                yield return EndScene();
            } while (_end == EndChoice.Retry);

            if (_end == EndChoice.Quit) break;
        }

        CloseScript(); // the package is over: the engine leaves
    }

    private IEnumerable<Yield> TitleScene()
    {
        Text title = TextMenu.MakeText("MyScript", 48, 48, 40);
        var menu = new TextMenu(["Start", "Quit"], 48, 360);

        int choice;
        while ((choice = menu.Update()) < 0) yield return Wait.Frame;

        _title = (TitleChoice)choice;
        menu.Delete();
        title.Delete();
    }

    // Plays the stage with the default player. StartStage(stage, replay, player) takes the keys recording and the player to use too.
    private IEnumerable<Yield> PlayStage()
    {
        StageRun run = StartStage(new MyPackageStage());
        while (!run.IsFinished) yield return Wait.Frame;

        _cleared = run.Result == StageResult.Cleared;
        yield return Wait.Frames(30);
    }

    private IEnumerable<Yield> EndScene()
    {
        Text verdict = TextMenu.MakeText(_cleared ? "Stage Clear!" : "Game Over", 48, 120, 40);
        var menu = new TextMenu(["Retry", "Title", "Quit"], 48, 320);

        int choice;
        while ((choice = menu.Update()) < 0) yield return Wait.Frame;

        _end = (EndChoice)choice;
        menu.Delete();
        verdict.Delete();
    }
}

/// <summary>The stage of the package: a falling line of shots every half second, then the stage is over.</summary>
// No [Script] here, so the script-select screen does not list it: only the package plays it. If it needs the attribute (for Background,
// System or CustomHud), add Hidden = true to keep it off the list.
public sealed class MyPackageStage : DanmakufuScript
{
    public override IEnumerable<Yield> MainLoop()
    {
        yield return Wait.Frames(60);

        for (int i = 0; i < 20; i++)
        {
            for (int x = 40; x < Stage.FrameWidth; x += 60)
                Shot.Fire(x, 0, new BulletStyle(DS.RICE_S_BLUE, Delay: 10), Motion.Linear(speed: 2, angle: 90));

            yield return Wait.Frames(30);
        }

        yield return Wait.Frames(120);
        CloseStage();
    }
}
