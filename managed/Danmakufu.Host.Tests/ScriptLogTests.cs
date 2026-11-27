using System.Reflection;
using System.Text.RegularExpressions;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

/// <summary>
/// The sinks are process-wide and other tests report errors too, so these run on their own and only look at messages carrying
/// their own marker.
/// </summary>
[CollectionDefinition("ScriptLog", DisableParallelization = true)]
[Collection("ScriptLog")]
public class ScriptLogTests : IDisposable
{
    private const string Marker = "[scriptlog-test]";

    private readonly List<(ScriptLog.Level Level, string Message)> _logged = [];
    private readonly List<string> _shown = [];
    private readonly TextWriter _stderr = Console.Error;

    public ScriptLogTests()
    {
        ScriptLog.ForgetRepeats();
        ScriptLog.EngineLog = (level, message) => { if (message.Contains(Marker)) _logged.Add((level, message)); };
        ScriptLog.EngineShow = text => { if (text.Contains(Marker)) _shown.Add(text); };
        Console.SetError(TextWriter.Null);
    }

    public void Dispose()
    {
        ScriptLog.EngineLog = null;
        ScriptLog.EngineShow = null;
        Console.SetError(_stderr);
    }

    private static IEnumerable<Yield> ThrowingTask()
    {
        yield return Wait.Frame;
        throw new InvalidOperationException($"{Marker} boom");
    }

    private static Exception Caught(Action action)
    {
        try
        {
            action();
        }
        catch (Exception ex)
        {
            return ex;
        }
        throw new InvalidOperationException("nothing was thrown");
    }

    private static void Throw(string message) => throw new ArgumentException(message);

    [Fact]
    public void A_task_error_is_logged_in_full_and_shown_with_the_script_line_it_came_from()
    {
        var tasks = new TaskManager();
        tasks.Add(ThrowingTask());
        tasks.Tick();
        tasks.Tick();

        var (level, message) = Assert.Single(_logged);
        Assert.Equal(ScriptLog.Level.Error, level);
        Assert.StartsWith($"Task threw: System.InvalidOperationException: {Marker} boom", message);
        Assert.Contains("ThrowingTask", message); // the stack trace

        // the iterator is named as the method that was written, not as the compiler's class
        string shown = Assert.Single(_shown);
        Assert.Matches(
            $@"^Task: InvalidOperationException: {Regex.Escape(Marker)} boom\n    at ScriptLogTests\.ThrowingTask \(ScriptLogTests\.cs:\d+\)$",
            shown);
    }

    [Fact]
    public void A_lambda_is_named_after_the_method_it_is_in()
    {
        string summary = ScriptLog.Summarize("x", Caught(() => throw new InvalidOperationException("in a lambda")));
        Assert.Contains("at ScriptLogTests.A_lambda_is_named_after_the_method_it_is_in (ScriptLogTests.cs:", summary);
    }

    private sealed class Handler : StageEventHandler
    {
        public override void OnPlayerShootdown() => Throw($"{Marker} in a handler");
    }

    [Fact]
    public void A_handler_error_says_which_handler_of_which_class()
    {
        new Handler().Dispatch(new StgEvent { Kind = StageEventKind.PlayerShootdown });

        Assert.StartsWith($"PlayerShootdown handler of Handler: ArgumentException: {Marker} in a handler\n    at ", Assert.Single(_shown));
    }

    [Fact]
    public void An_error_that_keeps_coming_is_logged_at_1_10_100_and_shown_every_time()
    {
        Exception error = Caught(() => Throw($"{Marker} every frame"));
        for (int i = 0; i < 250; i++) ScriptLog.Error("Task", error);

        Assert.Equal(250, _shown.Count);
        Assert.Single(_shown.Distinct()); // one text, so the panel counts it up in one line
        Assert.Equal(3, _logged.Count);
        Assert.Contains("System.ArgumentException", _logged[0].Message);
        Assert.Equal($"Task has now thrown 10 times: {Marker} every frame", _logged[1].Message);
        Assert.Equal($"Task has now thrown 100 times: {Marker} every frame", _logged[2].Message);

        ScriptLog.ForgetRepeats(); // the next script's errors are news again
        ScriptLog.Error("Task", error);
        Assert.StartsWith("Task threw: ", _logged[3].Message);
    }

    [Fact]
    public void The_summary_keeps_to_the_first_line_of_a_message_and_cuts_a_very_long_one()
    {
        string two = ScriptLog.Summarize("x", new InvalidOperationException("first\r\nsecond"));
        Assert.Equal("x: InvalidOperationException: first", two); // never thrown: there is no place to name

        string endless = ScriptLog.Summarize("x", new InvalidOperationException(new string('a', 5000)));
        Assert.True(endless.Length < 260, $"{endless.Length}");
        Assert.EndsWith("...", endless);
    }

    [Fact]
    public void An_exception_wrapped_by_reflection_is_reported_as_itself()
    {
        ScriptLog.Error("Starting a script", new TargetInvocationException(new InvalidDataException($"{Marker} the real one")));

        Assert.StartsWith($"Starting a script: InvalidDataException: {Marker} the real one", Assert.Single(_shown));
    }

    private sealed class Unprintable : Exception
    {
        public override string Message => throw new InvalidOperationException("even the message fails");
    }

    [Fact]
    public void Reporting_never_throws()
    {
        ScriptLog.Error("Task", new Unprintable()); // returning is the test
    }

    [Fact]
    public void Console_output_reaches_the_log_a_line_at_a_time_and_still_goes_where_it_went()
    {
        var original = new StringWriter { NewLine = "\r\n" };
        var lines = new List<string>();
        var writer = new ScriptLog.LineWriter(original, lines.Add) { NewLine = "\r\n" };

        writer.Write("half");
        Assert.Empty(lines);
        writer.WriteLine(" and half");
        writer.Write('x');
        writer.WriteLine(42);
        writer.Write("a\nb\n");
        writer.WriteLine();

        Assert.Equal(["half and half", "x42", "a", "b", ""], lines);
        Assert.Equal("half and half\r\nx42\r\na\nb\n\r\n", original.ToString());

        writer.Write(new string('z', 9000)); // a line that never ends is passed on in pieces
        Assert.Equal(2, lines.Count(line => line.Length == 4000));
    }
}
