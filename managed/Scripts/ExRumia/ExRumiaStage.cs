using Danmakufu.Host;

namespace ExRumia;

/// <summary>
/// ExRumia_Plural: the normal attack and the spell card played one after the other in a single boss fight, as a scene that returns how
/// each step ended. The stage plays it as a scene of its own; it can also be played on its own, as a plural script.
/// </summary>
[Script(
    ScriptType.Plural,
    Title = "Exルーミアスクリプト連続再生",
    Text = "Exルーミアスペルカード",
    Image = "./ExRumia(星符「ミッドナイトレヴァリエ」).jpg",
    Background = "script/default_system/Default_Background_IceMountain.txt")]
public sealed class ExRumiaPlural : Scene<IReadOnlyList<StepResult>>
{
    protected override DanmakuTask<IReadOnlyList<StepResult>> Play() => BossScene.Fight(new ExRumia01(), new ExRumiaSpell01());
}

/// <summary>ExRumia_Stage: plays the boss fight as a scene of the stage and ends the stage a few seconds after it is over.</summary>
[Script(
    ScriptType.Stage,
    Title = "EXルーミアテストステージ",
    Text = "EXルーミアテストステージ",
    Hidden = true, // the package plays it
    Image = "./ExRumia(星符「ミッドナイトレヴァリエ」).jpg",
    Background = "script/default_system/Default_Background_IceMountain.txt")]
public sealed class ExRumiaStage : DanmakufuScript
{
    public override async DanmakuTask MainLoop()
    {
        // The boss
        await Wait.Frames(60); // (the original waited a second for the script to compile)
        SceneRun<IReadOnlyList<StepResult>> fight = StartScene(new ExRumiaPlural());

        // Wait for the fight to end (or for the player to run out of lives: the boss then carries on until the stage closes)
        await Wait.Until(() => fight.IsDone || Player.Current!.State == PlayerState.End);

        // ... a real stage would go on with more enemies and bosses here ...
        await Wait.Frames(240);

        CloseStage();
    }
}
