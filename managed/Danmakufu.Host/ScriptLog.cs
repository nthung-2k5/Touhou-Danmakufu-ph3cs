using System.Diagnostics;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;

namespace Danmakufu.Host;

/// <summary>
/// Where the host's messages go. With the engine around (<see cref="ConnectToEngine"/>) everything reaches the engine log and a
/// script error is also shown on screen; without it (unit tests, tools) there is only stderr, which gets everything either way.
/// </summary>
internal static partial class ScriptLog
{
    public enum Level
    {
        Info = 0,
        Warning = 1,
        Error = 2,
    }

    /// <summary>The engine's log, and its error panel; null without an engine.</summary>
    internal static Action<Level, string>? EngineLog { get; set; }

    internal static Action<string>? EngineShow { get; set; }

    // The process's own stderr once Console.Error leads to the engine log (writing to Console.Error would then log twice)
    private static TextWriter? _stderr;

    private const int MessageLimit = 200;
    private const int RememberedErrors = 256;

    private static readonly Lock Gate = new();
    private static readonly Dictionary<string, int> Seen = new(StringComparer.Ordinal); // text only: pins no script type

    public static void Info(string message) => Write(Level.Info, message);

    public static void Warning(string message) => Write(Level.Warning, message);

    /// <summary>
    /// Reports an exception out of a script. <paramref name="what"/> says what was running ("Task", "OnGraze handler of Boss").
    /// An error that repeats, as one thrown every frame does, is written in full the first time and then only as it reaches
    /// 10, 100, 1000 ... times; the panel on screen counts every one. Never throws.
    /// </summary>
    public static void Error(string what, Exception exception)
    {
        try
        {
            while (exception is TargetInvocationException { InnerException: { } inner }) exception = inner;

            string summary = Summarize(what, exception);
            int times;
            lock (Gate)
            {
                if (Seen.Count >= RememberedErrors && !Seen.ContainsKey(summary)) Seen.Clear();
                Seen[summary] = times = Seen.GetValueOrDefault(summary) + 1;
            }

            if (times == 1) Write(Level.Error, $"{what} threw: {exception}");
            else if (IsPowerOfTen(times)) Write(Level.Error, $"{what} has now thrown {times} times: {FirstLine(exception.Message)}");

            EngineShow?.Invoke(summary);
        }
        catch (Exception failure)
        {
            // (an exception whose own Message or ToString throws, for one)
            (_stderr ?? Console.Error).WriteLine($"{what} threw, and the report of it failed: {failure.GetType().Name}");
        }
    }

    /// <summary>A new script is starting: its errors are news again, even ones seen before.</summary>
    public static void ForgetRepeats()
    {
        lock (Gate) Seen.Clear();
    }

    /// <summary>
    /// What the panel on screen shows: what was running, the exception, and the line of script code it came from, if the DLL's
    /// .pdb is there to say.
    /// </summary>
    internal static string Summarize(string what, Exception exception)
    {
        var text = new StringBuilder($"{what}: {exception.GetType().Name}: {FirstLine(exception.Message)}");
        if (Where(exception) is { } where) text.Append('\n').Append("    at ").Append(where);
        return text.ToString();
    }

    // The innermost frame that is script code; failing that (the host itself threw) the innermost with a line number
    private static string? Where(Exception exception)
    {
        StackFrame[] frames = new StackTrace(exception, fNeedFileInfo: true).GetFrames();
        StackFrame? frame =
            frames.FirstOrDefault(f => f.GetMethod()?.DeclaringType?.Assembly is { } assembly && IsScript(assembly))
            ?? frames.FirstOrDefault(f => f.GetFileName() is not null);
        if (frame?.GetMethod() is not { } method) return null;

        string where = Name(method);
        if (frame.GetFileName() is { } file) where += $" ({Path.GetFileName(file)}:{frame.GetFileLineNumber()})";
        return where;
    }

    private static bool IsScript(Assembly assembly) =>
        assembly != typeof(ScriptLog).Assembly && assembly.GetName().Name is { } name && !name.StartsWith("System", StringComparison.Ordinal);

    // "Boss.Attack", also for what the compiler made of an iterator (Boss+<Attack>d__3.MoveNext) or a lambda (<Attack>b__0)
    private static string Name(MethodBase method)
    {
        Type? type = method.DeclaringType;
        string name = method.Name;

        if (type is not null && IteratorType().Match(type.Name) is { Success: true } iterator)
        {
            name = iterator.Groups[1].Value;
            type = type.DeclaringType;
        }
        else if (CompilerMethod().Match(name) is { Success: true } made)
        {
            name = made.Groups[1].Value;
        }

        while (type is not null && type.Name.StartsWith('<')) type = type.DeclaringType; // the class holding the lambdas
        return type is null ? name : $"{type.Name}.{name}";
    }

    [GeneratedRegex("^<(\\w+)>d(__\\d+)?")]
    private static partial Regex IteratorType();

    [GeneratedRegex("^<(\\w+)>")]
    private static partial Regex CompilerMethod();

    private static string FirstLine(string message)
    {
        int end = message.AsSpan().IndexOfAny('\r', '\n');
        string line = end < 0 ? message : message[..end];
        return line.Length <= MessageLimit ? line : line[..MessageLimit] + "...";
    }

    private static bool IsPowerOfTen(int value)
    {
        while (value >= 10 && value % 10 == 0) value /= 10;
        return value == 1;
    }

    private static void Write(Level level, string message)
    {
        (_stderr ?? Console.Error).WriteLine(message);
        EngineLog?.Invoke(level, message);
    }

    /// <summary>
    /// The engine is there (its functions are bound): send everything to its log. What scripts print with <c>Console</c> goes
    /// into the log too, but never onto the screen.
    /// </summary>
    internal static void ConnectToEngine()
    {
        if (EngineLog is not null) return;

        EngineLog = static (level, message) => Native.Dnh_Script_Log((int)level, message);
        EngineShow = static text => Native.Dnh_Script_ShowError(text);

        _stderr = Console.Error;
        Console.SetError(new LineWriter(_stderr, line => EngineLog(Level.Warning, line)));
        Console.SetOut(new LineWriter(Console.Out, line => EngineLog(Level.Info, line)));
    }

    /// <summary>Passes everything on to <paramref name="original"/> and, a whole line at a time, to <paramref name="log"/>.</summary>
    internal sealed class LineWriter(TextWriter original, Action<string> log) : TextWriter
    {
        private const int LineLimit = 4000; // a writer that never ends its line must not grow without bound

        private readonly StringBuilder _line = new();

        public override Encoding Encoding => original.Encoding;

        // (Console wraps the writer it is given in a synchronized one, so these need no lock of their own)
        public override void Write(char value)
        {
            original.Write(value);
            Add(value);
        }

        public override void Write(string? value)
        {
            if (value is null) return;
            original.Write(value);
            foreach (char c in value) Add(c);
        }

        public override void Flush() => original.Flush();

        private void Add(char c)
        {
            if (c == '\r') return;
            if (c != '\n') _line.Append(c);
            if (c != '\n' && _line.Length < LineLimit) return;

            log(_line.ToString());
            _line.Clear();
        }
    }
}
