using System.Reflection;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

// [Script(CustomHud = true)] turns off the stage framework's own HUD and magic circle (StageFramework.Begin), as Luau's
// --@customHud true does. Starting a stage needs the engine, so this checks the switch Begin asks; the HUD itself was checked in the
// engine by hand.
public class CustomHudTests
{
    [Script(ScriptType.Single)]
    private sealed class Plain;

    [Script(ScriptType.Single, CustomHud = true)]
    private sealed class OwnHud;

    [Script(ScriptType.Single, CustomHud = false)]
    private sealed class SaysNo;

    private static ScriptAttribute? Info<T>() => typeof(T).GetCustomAttribute<ScriptAttribute>();

    [Fact]
    public void A_stage_gets_the_framework_HUD_unless_it_asks_for_its_own()
    {
        Assert.True(StageFramework.DrawsSystemHud(Info<Plain>()));
        Assert.True(StageFramework.DrawsSystemHud(Info<SaysNo>()));
        Assert.False(StageFramework.DrawsSystemHud(Info<OwnHud>()));
    }

    [Fact]
    public void A_script_with_no_attribute_gets_the_framework_HUD()
    {
        Assert.True(StageFramework.DrawsSystemHud(null));
    }

    [Fact]
    public void CustomHud_is_off_by_default()
    {
        Assert.False(new ScriptAttribute(ScriptType.Single).CustomHud);
    }
}
