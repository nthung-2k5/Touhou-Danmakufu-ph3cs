using Danmakufu.Host;

namespace ExRumia;

/// <summary>ExRumia_Plural: the normal attack and the spell card played one after the other in a single boss scene.</summary>
[Script(
    ScriptType.Plural,
    Title = "Exルーミアスクリプト連続再生",
    Text = "Exルーミアスペルカード",
    Image = "./ExRumia(星符「ミッドナイトレヴァリエ」).jpg",
    Background = "script/default_system/Default_Background_IceMountain.txt")]
public sealed class ExRumiaPlural : DanmakufuScript
{
    private BossScene _scene = null!;

    public override void Initialize()
    {
        // Usually one boss scene is enough; its steps play in order
        _scene = new BossScene();
        _scene.Add(0, new ExRumia01());
        _scene.Add(0, new ExRumiaSpell01());
        AddTask(_scene.Run());
    }

    public override IEnumerable<Yield> MainLoop()
    {
        // The script ends by itself once the scene (and its last step's tasks) is done
        while (!_scene.IsDeleted) yield return Wait.Frame;
    }
}

/// <summary>ExRumia_Stage: plays the Plural script as a stage and ends it a few seconds after the boss is gone.</summary>
[Script(
    ScriptType.Stage,
    Title = "EXルーミアテストステージ",
    Text = "EXルーミアテストステージ",
    Image = "./ExRumia(星符「ミッドナイトレヴァリエ」).jpg",
    Background = "script/default_system/Default_Background_IceMountain.txt")]
public sealed class ExRumiaStage : DanmakufuScript
{
    public override IEnumerable<Yield> MainLoop()
    {
        // The boss
        yield return Frames(60); // (the original waited a second for the script to compile)
        ChildScript plural = StartScript(new ExRumiaPlural());

        // Wait for the boss scene to end (or for the player to run out of lives)
        while (!plural.IsClosed && Player.Current!.State != PlayerState.End) yield return Wait.Frame;

        // ... a real stage would go on with more enemies and bosses here ...
        yield return Frames(240);

        CloseStage();
    }
}
