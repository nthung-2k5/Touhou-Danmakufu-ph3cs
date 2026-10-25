using System.Runtime.CompilerServices;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class ScriptLoadContextTests : IDisposable
{
    private readonly string _directory = Directory.CreateTempSubdirectory("dnh-alc-").FullName;

    // Any managed DLL will do as the "script": the host's own assembly is at hand
    private string CopyOfSomeAssembly()
    {
        string path = Path.Combine(_directory, "Script.dll");
        File.Copy(typeof(ScriptLoadContext).Assembly.Location, path);
        return path;
    }

    public void Dispose()
    {
        try { Directory.Delete(_directory, recursive: true); }
        catch (IOException) { /* a collectible context may still be waiting for its GC */ }
    }

    [Fact]
    public void LoadedAssemblyDoesNotLockItsFile()
    {
        string path = CopyOfSomeAssembly();
        var context = new ScriptLoadContext(path);
        context.LoadScriptAssembly(path);

        // A rebuild overwrites the DLL while the script is loaded; on Windows that fails for a file held open
        File.WriteAllBytes(path, File.ReadAllBytes(path));
        File.Delete(path);

        context.Retire();
    }

    [Fact]
    public void AssemblyRemembersWhereItCameFrom()
    {
        string path = CopyOfSomeAssembly();
        var context = new ScriptLoadContext(path);
        var assembly = context.LoadScriptAssembly(path);

        Assert.Empty(assembly.Location);
        Assert.Equal(path, ScriptLoadContext.PathOf(assembly));
        Assert.Equal(typeof(ScriptLoadContext).Assembly.Location, ScriptLoadContext.PathOf(typeof(ScriptLoadContext).Assembly));

        context.Retire();
    }

    [Fact]
    public void ScriptDirectoryOfAnUnknownAssemblyIsEmpty() => Assert.Equal("", Scheduler.ScriptDirectoryOf(""));

    [MethodImpl(MethodImplOptions.NoInlining)]
    private static WeakReference LoadAndRetire(string path)
    {
        var context = new ScriptLoadContext(path);
        context.LoadScriptAssembly(path);
        var weak = new WeakReference(context);
        context.Retire();
        return weak;
    }

    [Fact]
    public void RetiredContextIsCollected()
    {
        WeakReference weak = LoadAndRetire(CopyOfSomeAssembly());

        for (int i = 0; i < 10 && weak.IsAlive; i++)
        {
            GC.Collect();
            GC.WaitForPendingFinalizers();
        }

        Assert.False(weak.IsAlive);
    }
}
