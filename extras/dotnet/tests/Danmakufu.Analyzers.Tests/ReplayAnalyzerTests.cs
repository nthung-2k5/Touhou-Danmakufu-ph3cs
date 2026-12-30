namespace Danmakufu.Analyzers.Tests;

public class ReplayAnalyzerTests
{
    private static string[] Ids(string body) => Harness.Ids($$"""
        using System.Diagnostics;
        using System.Threading;
        namespace TestScript;
        static class Use
        {
            static void A()
            {
                {{body}}
            }
        }
        """);

    [Theory]
    [InlineData("var r = new Random(); _ = r.Next();")]
    [InlineData("_ = new Random(42).NextDouble();")]
    [InlineData("_ = Random.Shared.Next(10);")]
    [InlineData("_ = Guid.NewGuid();")]
    [InlineData("_ = System.Security.Cryptography.RandomNumberGenerator.GetInt32(10);")]
    public void RandomNumbersOtherThanTheStagesAreReported(string body) => Assert.Equal(["DMK2006"], Ids(body));

    [Theory]
    [InlineData("_ = DateTime.Now;")]
    [InlineData("_ = DateTime.UtcNow;")]
    [InlineData("_ = DateTime.Today;")]
    [InlineData("_ = DateTimeOffset.Now;")]
    [InlineData("_ = Environment.TickCount64;")]
    [InlineData("var s = Stopwatch.StartNew();")]
    [InlineData("var s = new Stopwatch();")]
    [InlineData("_ = Stopwatch.GetTimestamp();")]
    [InlineData("_ = TimeProvider.System;")]
    public void TheClockIsReported(string body) => Assert.Equal(["DMK2007"], Ids(body));

    [Theory]
    [InlineData("_ = Task.Run(() => 1);")]
    [InlineData("_ = Task.Factory.StartNew(() => 1);")]
    [InlineData("Parallel.For(0, 10, i => { });")]
    [InlineData("ThreadPool.QueueUserWorkItem(_ => { });")]
    [InlineData("var t = new Thread(() => { });")]
    [InlineData("var t = new Timer(_ => { });")]
    public void OtherThreadsAreReported(string body) => Assert.Equal(["DMK2008"], Ids(body));

    [Fact]
    public void TheStagesOwnRandomAndTimeAreFine()
    {
        Assert.Empty(Ids("""
            Func<double> r = () => Stage.Rand(0, 1);
            Func<int> i = () => Stage.RandInt(0, 10);
            var d = new DateTime(2026, 12, 18);
            var span = TimeSpan.FromSeconds(1);
            """));
    }

    [Fact]
    public void ASuppressedOneStaysQuiet()
    {
        Assert.Empty(Ids("""
            #pragma warning disable DMK2007 // the date written into a replay file
            var date = DateTime.Now;
            #pragma warning restore DMK2007
            """));
    }
}
