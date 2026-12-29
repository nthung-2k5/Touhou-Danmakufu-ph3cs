using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

/// <summary>A HUD's own life: when its methods are called, its tasks, who may have one. What it draws needs the engine.</summary>
public class HudTests
{
    private sealed class Logging : Hud
    {
        public readonly List<string> Log = [];

        protected override void Create() => Log.Add("create");
        protected override void OnStageStarted() => Log.Add("stage");
        protected override void Update(HudState state) => Log.Add($"update {state.Score}");

        public TaskHandle Start(IEnumerable<Yield> routine) => AddTask(routine);
    }

    private static readonly object Stage1 = new(), Stage2 = new();

    private static void Tick(Hud hud, long score, object stage) => hud.Tick(new HudState { Score = score }, stage, Hud.HudScope);

    [Fact]
    public void It_is_made_once_and_told_of_every_stage()
    {
        var hud = new Logging();
        Tick(hud, 1, Stage1);
        Tick(hud, 2, Stage1);
        Tick(hud, 3, Stage2);
        Assert.Equal(["create", "stage", "update 1", "update 2", "stage", "update 3"], hud.Log);
    }

    [Fact]
    public void Its_tasks_go_on_from_stage_to_stage_until_it_is_stopped()
    {
        var hud = new Logging();
        Tick(hud, 0, Stage1);
        int frames = 0;
        IEnumerable<Yield> Count()
        {
            while (true)
            {
                frames++;
                yield return Wait.Frame;
            }
        }
        TaskHandle task = hud.Start(Count());
        Tick(hud, 0, Stage1);
        Tick(hud, 0, Stage2);
        Assert.Equal(2, frames);

        hud.Stop();
        Assert.True(task.IsDone);
        hud.Log.Clear();
        Tick(hud, 7, Stage2);
        Assert.Equal(["create", "stage", "update 7"], hud.Log); // it starts anew
    }

    [Fact]
    public void It_adds_no_task_before_it_runs() =>
        Assert.Throws<InvalidOperationException>(() => new Logging().Start([]));

    private abstract class WithHud : DanmakufuScript
    {
        public Hud? Mine { get => Hud; set => Hud = value; }
        public override IEnumerable<Yield> MainLoop() => [];
    }

    [Script(ScriptType.Package, Stage = false)]
    private sealed class APackage : WithHud;

    [Script(ScriptType.Stage)]
    private sealed class AStage : WithHud;

    private sealed class Bare : WithHud; // (a stage, as an engine script without the attribute is)

    [Fact]
    public void Only_a_script_that_is_no_stage_has_one()
    {
        var hud = new Logging();
        Assert.Same(hud, new APackage { Mine = hud }.Mine);
        Assert.Throws<InvalidOperationException>(() => new AStage { Mine = hud });
        Assert.Throws<InvalidOperationException>(() => new Bare { Mine = hud });
        Assert.Null(new AStage { Mine = null }.Mine);
    }
}
