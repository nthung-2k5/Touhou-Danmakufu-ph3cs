using System.Reflection;
using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// The four entry points <c>Scripting/DotNetHost.cpp</c> resolves via
/// <c>hostfxr_get_runtime_delegate(hdt_load_assembly_and_get_function_pointer)</c> - see that
/// file's header comment for the full native hosting sequence. Every method here crosses the
/// native/managed boundary, so every method must catch and report its own exceptions: an
/// unhandled exception escaping an <see cref="UnmanagedCallersOnlyAttribute"/> method aborts the
/// process instead of unwinding normally.
/// </summary>
public static class HostBridge
{
    /// <summary>
    /// The library name every P/Invoke declaration in this assembly (and in script assemblies
    /// loaded through <see cref="ScriptLoadContext"/>) uses to call back into the engine - see
    /// <see cref="Sprite2D"/>. There is no "DnhExecutor.Native" shared library; this name is
    /// purely a P/Invoke key, resolved below to the currently running host executable itself,
    /// which exports the engine-API shim directly (GcLib/DxScriptInterop.hpp).
    /// </summary>
    public const string NativeLibraryName = "DnhExecutor.Native";

    [UnmanagedCallersOnly]
    public static int Initialize()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(Assembly.GetExecutingAssembly(), ResolveNativeLibrary);
            return 0;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"HostBridge.Initialize failed: {ex}");
            return 1;
        }
    }

    // The officially documented pattern for a native host that wants managed code to call back
    // into it: NativeLibrary.GetMainProgramHandle() returns a handle to the running process's
    // own executable, usable with ordinary P/Invoke exports from it - works the same way on
    // every platform hostfxr supports, unlike hardcoding "DnhExecutor.exe" (Windows-only) or
    // "libDnhExecutor.so" (implies a shared library, which this isn't).
    private static IntPtr ResolveNativeLibrary(string libraryName, Assembly assembly, DllImportSearchPath? searchPath)
        => libraryName == NativeLibraryName ? NativeLibrary.GetMainProgramHandle() : IntPtr.Zero;

    /// <summary>Loads the script class typeNameUtf8 (null/empty = the first DanmakufuScript subclass) from the assembly.</summary>
    [UnmanagedCallersOnly]
    public static unsafe int LoadScript(byte* assemblyPathUtf8, byte* typeNameUtf8, byte* playerAssemblyUtf8, byte* playerTypeUtf8)
    {
        try
        {
            string? path = Marshal.PtrToStringUTF8((IntPtr)assemblyPathUtf8);
            if (string.IsNullOrEmpty(path)) return 0;
            string? typeName = typeNameUtf8 == null ? null : Marshal.PtrToStringUTF8((IntPtr)typeNameUtf8);
            string? playerPath = playerAssemblyUtf8 == null ? null : Marshal.PtrToStringUTF8((IntPtr)playerAssemblyUtf8);
            string? playerType = playerTypeUtf8 == null ? null : Marshal.PtrToStringUTF8((IntPtr)playerTypeUtf8);
            PlayerChoice? player = string.IsNullOrEmpty(playerPath) || string.IsNullOrEmpty(playerType)
                ? null
                : new PlayerChoice(playerPath, playerType);
            return Scheduler.Instance.LoadScript(path, string.IsNullOrEmpty(typeName) ? null : typeName, player);
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"HostBridge.LoadScript failed: {ex}");
            return 0;
        }
    }

    /// <summary>
    /// The replay regression test's entry: plays the first stage of the replay file back against the script and writes a
    /// <see cref="StageTrace"/> report when it ends (or after maxFrames, when above 0). Returns the script handle, 0 on failure.
    /// </summary>
    [UnmanagedCallersOnly]
    public static unsafe int LoadReplayTest(byte* assemblyPathUtf8, byte* typeNameUtf8, byte* replayPathUtf8, byte* reportPathUtf8, int maxFrames)
    {
        try
        {
            string? path = Marshal.PtrToStringUTF8((IntPtr)assemblyPathUtf8);
            string? replayPath = Marshal.PtrToStringUTF8((IntPtr)replayPathUtf8);
            string? reportPath = Marshal.PtrToStringUTF8((IntPtr)reportPathUtf8);
            if (string.IsNullOrEmpty(path) || string.IsNullOrEmpty(replayPath) || string.IsNullOrEmpty(reportPath)) return 0;
            string? typeName = typeNameUtf8 == null ? null : Marshal.PtrToStringUTF8((IntPtr)typeNameUtf8);

            if (ReplayFile.Load(replayPath) is not { Stages.Count: > 0 } file)
            {
                Console.Error.WriteLine($"HostBridge.LoadReplayTest: '{replayPath}' is not a usable replay");
                return 0;
            }

            StageTrace.Begin(reportPath, maxFrames);
            int handle = Scheduler.Instance.LoadScript(path, string.IsNullOrEmpty(typeName) ? null : typeName, null, file.Stages[0]);
            if (handle == 0) StageTrace.Active?.Complete(StageResult.BrokenOff);
            return handle;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"HostBridge.LoadReplayTest failed: {ex}");
            return 0;
        }
    }

    /// <summary>1 while the script is loaded and still has running tasks, 0 once it finished or was unloaded.</summary>
    [UnmanagedCallersOnly]
    public static int IsScriptRunning(int handle)
    {
        try
        {
            return Scheduler.Instance.IsRunning(handle) ? 1 : 0;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"HostBridge.IsScriptRunning failed: {ex}");
            return 0;
        }
    }

    /// <summary>
    /// Writes the scripts under directoryUtf8 (see ScriptCatalog.Serialize) into buffer and returns the byte count
    /// needed; nothing is written when it does not fit, so call once with capacity 0 and again with a big enough
    /// buffer. Returns -1 on failure.
    /// </summary>
    [UnmanagedCallersOnly]
    public static unsafe int EnumerateScripts(byte* directoryUtf8, int recursive, byte* buffer, int capacity)
    {
        try
        {
            string? dir = Marshal.PtrToStringUTF8((IntPtr)directoryUtf8);
            if (string.IsNullOrEmpty(dir)) return -1;

            byte[] data = ScriptCatalog.Serialize(ScriptCatalog.Enumerate(dir, recursive != 0));
            if (data.Length <= capacity && buffer != null) Marshal.Copy(data, 0, (IntPtr)buffer, data.Length);
            return data.Length;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"HostBridge.EnumerateScripts failed: {ex}");
            return -1;
        }
    }

    [UnmanagedCallersOnly]
    public static void UnloadScript(int handle)
    {
        try
        {
            Scheduler.Instance.UnloadScript(handle);
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"HostBridge.UnloadScript failed: {ex}");
        }
    }

    [UnmanagedCallersOnly]
    public static void Tick()
    {
        try
        {
            Scheduler.Instance.Tick();
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"HostBridge.Tick failed: {ex}");
        }
    }
}
