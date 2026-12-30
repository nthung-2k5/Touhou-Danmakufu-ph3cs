using Microsoft.CodeAnalysis;

namespace Danmakufu.Analyzers.Tests;

public class TaskAnalyzerTests
{
    // A boss step's body, so the snippets read like scripts
    private static string Script(string members) => $$"""
        namespace TestScript;

        public sealed class Step : DanmakufuScript
        {
            private bool _done;

            public override async DanmakuTask MainLoop()
            {
                while (true) await Wait.Frame;
            }

            private static async DanmakuTask Volley() => await Wait.Frames(2);

            private static async DanmakuTask<int> Count() { await Wait.Frame; return 3; }

            private static IEnumerable<Yield> Orbit() { yield return Wait.Frame; }

            private static Yield Move() => Wait.Frames(10);

        {{members}}
        }
        """;

    // ---- DMK2001

    [Fact]
    public void ALoopThatNeverWaitsFreezes()
    {
        Assert.Equal(["DMK2001"], Harness.Ids(Script("async DanmakuTask A() { while (true) { _done = !_done; } }")));
        Assert.Equal(["DMK2001"], Harness.Ids(Script("async DanmakuTask A() { for (;;) { } }")));
        Assert.Equal(["DMK2001"], Harness.Ids(Script("async DanmakuTask A() { do { _done = true; } while (true); }")));
        Assert.Equal(["DMK2001"], Harness.Ids(Script("IEnumerable<Yield> A() { while (true) { } }")));
        // anywhere: a plain method freezes the frame just the same
        Assert.Equal(["DMK2001"], Harness.Ids(Script("void A() { while (true) { } }")));
    }

    [Fact]
    public void ALoopThatWaitsOrEndsIsFine()
    {
        Assert.Empty(Harness.Ids(Script("async DanmakuTask A() { while (true) { await Wait.Frame; } }")));
        Assert.Empty(Harness.Ids(Script("IEnumerable<Yield> A() { while (true) yield return Wait.Frame; }")));
        Assert.Empty(Harness.Ids(Script("IEnumerable<Yield> A() { while (true) { if (_done) yield break; } }")));
        Assert.Empty(Harness.Ids(Script("async DanmakuTask A() { while (true) { if (_done) break; } }")));
        Assert.Empty(Harness.Ids(Script("async DanmakuTask A() { while (true) { if (_done) return; } }")));
        Assert.Empty(Harness.Ids(Script("void A() { while (true) { if (_done) throw new InvalidOperationException(); } }")));
        Assert.Empty(Harness.Ids(Script("async DanmakuTask A() { for (;; await Wait.Frame) { } }")));
        // a condition that is not always true is the loop's own business
        Assert.Empty(Harness.Ids(Script("void A() { while (!_done) { _done = true; } }")));
    }

    [Fact]
    public void WhatLeavesSomethingElseDoesNotCount()
    {
        // the break leaves the switch, not the loop
        Assert.Equal(["DMK2001"], Harness.Ids(Script("void A(int i) { while (true) { switch (i) { case 0: break; } } }")));
        // the break leaves the inner loop
        Assert.Equal(["DMK2001"], Harness.Ids(Script("void A() { while (true) { foreach (int i in new[] { 1 }) break; } }")));
        // a lambda's await and return are its own
        Assert.Equal(["DMK2001"], Harness.Ids(Script("void A() { while (true) { Func<DanmakuTask> f = async () => { await Wait.Frame; return; }; } }")));
    }

    // ---- DMK2002

    [Fact]
    public void ANetTaskInsideADanmakuTaskThrows()
    {
        Assert.Equal(["DMK2002"], Harness.Ids(Script("async DanmakuTask A() { await Task.Delay(100); }")));
        Assert.Equal(["DMK2002"], Harness.Ids(Script("async DanmakuTask<int> A() => await Task.FromResult(1);")));
        Assert.Equal(["DMK2002"], Harness.Ids(Script("void A() { Func<DanmakuTask> f = async () => await Task.Yield(); }")));
    }

    [Fact]
    public void EveryDanmakufuWaitIsFineInADanmakuTask()
    {
        Assert.Empty(Harness.Ids(Script("""
            async DanmakuTask A(Signal<int> hit)
            {
                await Wait.Frame;
                await Wait.Frames(3);
                await Wait.Until(() => _done);
                await Move();
                await Orbit();
                await Volley();
                int n = await Count();
                int v = await hit;
                await hit.Next();
            }
            """)));
    }

    // ---- DMK2003

    [Fact]
    public void AFrameWaitOutsideADanmakuTaskThrows()
    {
        Assert.Equal(["DMK2003"], Harness.Ids(Script("async Task A() { await Wait.Frame; }")));
        Assert.Equal(["DMK2003"], Harness.Ids(Script("async void A() { await Volley(); }")));
        Assert.Equal(["DMK2003"], Harness.Ids(Script("void A(Signal hit) { hit.Connect(async () => await Wait.Frames(30)); }")));
        Diagnostic d = Harness.Analyze(Script("async Task<int> A() { await Wait.Frame; return 1; }")).Single();
        Assert.Equal("Yield can only be awaited inside an async DanmakuTask method, and this one returns Task<int>: it throws here at run time", d.GetMessage());
    }

    // ---- DMK2004

    [Fact]
    public void AnAsyncMethodThatIsNotADanmakuTaskIsReported()
    {
        Assert.Equal(["DMK2004"], Harness.Ids(Script("async Task A() { await Task.Delay(1); }")));
        Assert.Equal(["DMK2004"], Harness.Ids(Script("void A() { Func<Task> f = async () => await Task.Delay(1); }")));
        Assert.Equal(["DMK2004"], Harness.Ids(Script("void A() { async ValueTask B() => await Task.Delay(1); }")));
        Diagnostic d = Harness.Analyze(Script("async void A() { await Task.Delay(1); }")).Single();
        Assert.Equal("This async method returns void: after its first await it carries on outside the frame, on another thread, where the script API must not be used", d.GetMessage());
    }

    // ---- DMK2005

    [Fact]
    public void ARoutineThatIsThrownAwayDoesNothing()
    {
        Assert.Equal(["DMK2005"], Harness.Ids(Script("async DanmakuTask A() { Volley(); await Wait.Frame; }")));
        Assert.Equal(["DMK2005"], Harness.Ids(Script("void A() { _ = Volley(); }")));
        Assert.Equal(["DMK2005"], Harness.Ids(Script("void A() { Count(); }")));
        Assert.Equal(["DMK2005"], Harness.Ids(Script("void A() { Orbit(); }")));
        Diagnostic d = Harness.Analyze(Script("void A() { Orbit(); }")).Single();
        Assert.Equal("Orbit returns a routine (IEnumerable<Yield>), which does nothing until it is run: pass it to AddTask, await it or yield return it", d.GetMessage());
    }

    [Fact]
    public void AnAsyncLambdaGivenToAddTaskIsADanmakuTask()
    {
        Assert.Empty(Harness.Ids(Script("""
            void A(Signal hit)
            {
                AddTask(async () => { await Wait.Frames(10); });
                hit.Connect(() => AddTask(async () => await Wait.Frame));
            }
            """)));
        // given to a plain Action it is async void: still reported
        Assert.Contains("DMK2003", Harness.Ids(Script("void A(Signal hit) { hit.Connect(async () => await Wait.Frame); }")));
    }

    [Fact]
    public void ATweenThatIsThrownAwayDoesNothing()
    {
        // a Tween<T> is a routine too, and its options give a new tween: a statement of one changes nothing
        Assert.Equal(["DMK2005"], Harness.Ids(Script("void A() { Tween.Value(0f, 1f, 30, v => { }); }")));
        Assert.Equal(["DMK2005"], Harness.Ids(Script("void A(Tween<float> fade) { fade.Delay(10); }")));
        Assert.Empty(Harness.Ids(Script("""
            async DanmakuTask A()
            {
                await Tween.Value(0f, 1f, 30, v => { });
                AddTask(Tween.Value(0f, 1f, 30, v => { }).Delay(5));
                TaskHandle h = Tween.Value(0f, 1f, 30, v => { }).Start();
                Tween.Value(0f, 1f, 30, v => { }).Start(); // Start runs it: the handle may be ignored
            }
            """)));
    }

    [Fact]
    public void TheCompilersNotAwaitedWarningGivesWayToIt()
    {
        // CS4014 would say the task carries on without being waited for; it does not run at all, which DMK2005 says
        string[] visible = [.. Harness.AllVisible(Script("async DanmakuTask A() { Volley(); await Wait.Frame; }")).Select(d => d.Id).Where(id => id is "CS4014" or "DMK2005")];
        Assert.Equal(["DMK2005"], visible);

        // ... and only for a DanmakuTask: a Task's CS4014 stays
        string[] task = [.. Harness.AllVisible(Script("static Task T() => Task.CompletedTask; async DanmakuTask A() { T(); await Wait.Frame; }")).Select(d => d.Id)];
        Assert.Contains("CS4014", task);
    }

    [Fact]
    public void ARoutineThatRunsIsFine()
    {
        Assert.Empty(Harness.Ids(Script("""
            async DanmakuTask A()
            {
                AddTask(Volley());
                AddTask(Orbit());
                await Volley();
                var later = Count();
                await later;
                _ = Move(); // a Yield starts its move when it is made: nothing is thrown away
            }
            """)));
    }
}
