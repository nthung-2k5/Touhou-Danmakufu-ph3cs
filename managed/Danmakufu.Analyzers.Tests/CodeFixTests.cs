using Danmakufu.Analyzers.CodeFixes;
using static Danmakufu.Analyzers.Tests.Harness;

namespace Danmakufu.Analyzers.Tests;

public class CodeFixTests
{
    private static string Script(string members) => $$"""
        namespace TestScript;

        public sealed class Step : DanmakufuScript
        {
            public override async DanmakuTask MainLoop() { while (true) await Wait.Frame; }

            private static async DanmakuTask Volley() => await Wait.Frames(2);

            private static IEnumerable<Yield> Orbit() { yield return Wait.Frame; }

        {{members}}
        }
        """;

    [Theory]
    [InlineData("    async Task A() { await Wait.Frame; }", "    async DanmakuTask A() { await Wait.Frame; }")]
    [InlineData("    async void A() { await Wait.Frame; }", "    async DanmakuTask A() { await Wait.Frame; }")]
    [InlineData("    async Task<int> A() { await Wait.Frame; return 1; }", "    async DanmakuTask<int> A() { await Wait.Frame; return 1; }")]
    [InlineData("    async System.Threading.Tasks.ValueTask<int> A() { await Wait.Frame; return 1; }", "    async DanmakuTask<int> A() { await Wait.Frame; return 1; }")]
    public async Task AFrameWaitMakesTheMethodADanmakuTask(string before, string after)
    {
        string fixedText = await ApplyFixAsync(Script(before), "DMK2003", new MakeDanmakuTaskFix());
        Assert.Equal(Lf(Script(after)), Lf(fixedText));
    }

    [Fact]
    public async Task AnAsyncMethodBecomesADanmakuTask()
    {
        string fixedText = await ApplyFixAsync(Script("    void A() { async Task B() => await Task.Delay(1); }"), "DMK2004", new MakeDanmakuTaskFix());
        Assert.Equal(Lf(Script("    void A() { async DanmakuTask B() => await Task.Delay(1); }")), Lf(fixedText));
    }

    [Fact]
    public async Task ALambdaGetsNoFix()
    {
        string[] titles = await FixTitlesAsync(Script("    void A() { Func<Task> f = async () => await Wait.Frame; }"), "DMK2003", new MakeDanmakuTaskFix());
        Assert.Empty(titles);
    }

    [Theory]
    [InlineData(1000, 60, "Wait 60 frames (1000 ms at 60 frames a second)")]
    [InlineData(500, 30, "Wait 30 frames (500 ms at 60 frames a second)")]
    [InlineData(1, 1, "Wait 1 frame (1 ms at 60 frames a second)")]
    public async Task TaskDelayBecomesWaitFrames(int milliseconds, int frames, string title)
    {
        string source = Script($"    async DanmakuTask A() {{ await Task.Delay({milliseconds}); }}");
        Assert.Equal([title], await FixTitlesAsync(source, "DMK2002", new WaitFramesFix()));
        string fixedText = await ApplyFixAsync(source, "DMK2002", new WaitFramesFix());
        Assert.Equal(Lf(Script($"    async DanmakuTask A() {{ await Wait.Frames({frames}); }}")), Lf(fixedText));
    }

    [Fact]
    public async Task OnlyAConstantDelayIsConverted()
    {
        Assert.Empty(await FixTitlesAsync(Script("    async DanmakuTask A(int ms) { await Task.Delay(ms); }"), "DMK2002", new WaitFramesFix()));
    }

    [Fact]
    public async Task AThrownAwayRoutineIsRun()
    {
        string source = Script("""
                async DanmakuTask A()
                {
                    Volley();
                    await Wait.Frame;
                }
            """);
        Assert.Equal(["Run it as a task of its own (AddTask)", "Await it (part of this task)"],
            await FixTitlesAsync(source, "DMK2005", new RunRoutineFix()));

        Assert.Contains("        AddTask(Volley());\n", Lf(await ApplyFixAsync(source, "DMK2005", new RunRoutineFix(), "Run it as a task of its own (AddTask)")));
        Assert.Contains("        await Volley();\n", Lf(await ApplyFixAsync(source, "DMK2005", new RunRoutineFix(), "Await it (part of this task)")));
    }

    [Fact]
    public async Task InAnIteratorItIsYielded()
    {
        string source = Script("""
                IEnumerable<Yield> A()
                {
                    _ = Orbit();
                    yield return Wait.Frame;
                }
            """);
        Assert.Equal(["Run it as a task of its own (AddTask)", "Yield it (part of this routine)"],
            await FixTitlesAsync(source, "DMK2005", new RunRoutineFix()));
        Assert.Contains("        yield return Orbit();\n", Lf(await ApplyFixAsync(source, "DMK2005", new RunRoutineFix(), "Yield it (part of this routine)")));
    }

    [Fact]
    public async Task OutsideAScriptThereIsNoAddTask()
    {
        const string source = """
            namespace TestScript;
            static class Helpers
            {
                static async DanmakuTask Volley() => await Wait.Frame;
                static void A() { Volley(); }
            }
            """;
        Assert.Empty(await FixTitlesAsync(source, "DMK2005", new RunRoutineFix()));
    }
}
