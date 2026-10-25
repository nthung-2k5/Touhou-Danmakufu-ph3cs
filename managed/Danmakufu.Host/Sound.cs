using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>Mirrors danmakufu::AudioDivision (Audio/AudioPlayer.hpp). Each division has its own master volume.</summary>
public enum SoundDivision
{
    Bgm = 0,
    Se = 1,
    Voice = 2,
}

/// <summary>Mirrors danmakufu::AudioFileFormat (Audio/AudioSource.hpp).</summary>
public enum SoundFormat
{
    Unknown = 0,
    Wave = 1,
    Ogg = 2,
    Mp3 = 3,
    Flac = 4,
    Opus = 5,
}

/// <summary>
/// A script-controlled sound (one native <c>AudioPlayer</c>, backed by SDL3_mixer). Several
/// <see cref="Sound"/>s may play the same file at once - the decoded data is shared and cached natively.
/// For one-shot background music / sound effects use the static <see cref="PlayBgm"/>/<see cref="PlaySe"/>.
/// </summary>
public sealed partial class Sound : IDisposable
{
    private int _handle;

    private Sound(int handle, SoundDivision division)
    {
        _handle = handle;
        Division = division;
    }

    /// <summary>Loads <paramref name="path"/> and creates a player for it; null if the file is missing or can't be decoded.</summary>
    public static Sound? Create(string path, SoundDivision division = SoundDivision.Se)
    {
        int handle = Dnh_Sound_Create(path, (int)division);
        return handle < 0 ? null : new Sound(handle, division);
    }

    /// <summary>Preloads a file so later <see cref="Create"/>/<see cref="PlaySe"/> calls don't hit the disk.</summary>
    public static bool Preload(string path) => Dnh_Sound_Preload(path) != 0;

    /// <summary>Releases a file loaded with <see cref="Preload"/>.</summary>
    public static void Unload(string path) => Dnh_Sound_Unload(path);

    /// <summary>Plays a file once, looping in the BGM division from <paramref name="loopStart"/> to <paramref name="loopEnd"/> seconds (0 = end of file). Fire-and-forget.</summary>
    public static bool PlayBgm(string path, float loopStart = 0f, float loopEnd = 0f) => Dnh_Sound_PlayBGM(path, loopStart, loopEnd) != 0;

    /// <summary>Plays a sound effect once, in the SE division. Fire-and-forget.</summary>
    public static bool PlaySe(string path) => Dnh_Sound_PlaySE(path) != 0;

    /// <summary>Stops every sound currently playing <paramref name="path"/>, optionally fading out.</summary>
    public static void Stop(string path, int fadeMs = 0) => Dnh_Sound_StopPath(path, fadeMs);

    /// <summary>Stops every sound.</summary>
    public static void StopAll(int fadeMs = 0) => Dnh_Sound_StopAll(fadeMs);

    /// <summary>Master volume (0..1) of a division, applied to every sound in it.</summary>
    public static float GetDivisionVolume(SoundDivision division) => Dnh_Sound_GetDivisionVolume((int)division);

    public static void SetDivisionVolume(SoundDivision division, float volume) => Dnh_Sound_SetDivisionVolume((int)division, volume);

    public void Play() => Dnh_Sound_Play(_handle);

    public void Pause() => Dnh_Sound_Pause(_handle);

    /// <summary>Stops and rewinds, optionally fading out over <paramref name="fadeMs"/>.</summary>
    public void Stop(int fadeMs = 0) => Dnh_Sound_Stop(_handle, fadeMs);

    public bool IsPlaying => Dnh_Sound_IsPlaying(_handle) != 0;

    public bool IsPaused => Dnh_Sound_IsPaused(_handle) != 0;

    public float Volume
    {
        get => Dnh_Sound_GetVolume(_handle);
        set => Dnh_Sound_SetVolume(_handle, value);
    }

    /// <summary>-1 (left) .. 1 (right).</summary>
    public float Pan
    {
        get => Dnh_Sound_GetPan(_handle);
        set => Dnh_Sound_SetPan(_handle, value);
    }

    /// <summary>Playback-speed / pitch ratio (1 = normal).</summary>
    public float Pitch
    {
        get => Dnh_Sound_GetPitch(_handle);
        set => Dnh_Sound_SetPitch(_handle, value);
    }

    public bool Loop
    {
        get => Dnh_Sound_GetLoop(_handle) != 0;
        set => Dnh_Sound_SetLoop(_handle, value ? 1 : 0);
    }

    public SoundDivision Division
    {
        get => (SoundDivision)Dnh_Sound_GetDivision(_handle);
        set => Dnh_Sound_SetDivision(_handle, (int)value);
    }

    /// <summary>Loop region in seconds (end 0 = end of file). Takes effect on the next <see cref="Play"/>.</summary>
    public void SetLoopTime(float start, float end) => Dnh_Sound_SetLoopTimeSeconds(_handle, start, end);

    /// <summary>Loop region in sample frames (end 0 = end of file). Takes effect on the next <see cref="Play"/>.</summary>
    public void SetLoopSamples(long start, long end) => Dnh_Sound_SetLoopTimeSamples(_handle, start, end);

    public void Seek(float seconds) => Dnh_Sound_SeekSeconds(_handle, seconds);

    public void SeekSamples(long samples) => Dnh_Sound_SeekSamples(_handle, samples);

    /// <summary>Ramps the volume towards 1 (positive rate) or 0 (negative) by |rate| per second; 0 cancels.</summary>
    public void Fade(float ratePerSecond) => Dnh_Sound_Fade(_handle, ratePerSecond);

    public float PositionSeconds => Dnh_Sound_GetPositionSeconds(_handle);

    public long PositionSamples => Dnh_Sound_GetPositionSamples(_handle);

    public float LengthSeconds => Dnh_Sound_GetLengthSeconds(_handle);

    public long LengthSamples => Dnh_Sound_GetLengthSamples(_handle);

    public SoundFormat Format => (SoundFormat)Dnh_Sound_GetInfo(_handle, 0);

    public int Channels => Dnh_Sound_GetInfo(_handle, 1);

    public int SampleRate => Dnh_Sound_GetInfo(_handle, 2);

    public int BytesPerSample => Dnh_Sound_GetInfo(_handle, 3);

    public void Dispose()
    {
        if (_handle < 0) return;
        Dnh_Sound_Delete(_handle);
        _handle = -1;
    }

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial int Dnh_Sound_Preload(string path);

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial void Dnh_Sound_Unload(string path);

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial int Dnh_Sound_Create(string path, int division);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_Delete(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_Play(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_Pause(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_Stop(int handle, int fadeMs);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_Sound_IsPlaying(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_Sound_IsPaused(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_SetVolume(int handle, float volume);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial float Dnh_Sound_GetVolume(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_SetPan(int handle, float pan);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial float Dnh_Sound_GetPan(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_SetPitch(int handle, float pitch);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial float Dnh_Sound_GetPitch(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_SetLoop(int handle, int enable);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_Sound_GetLoop(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_SetLoopTimeSeconds(int handle, float start, float end);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_SetLoopTimeSamples(int handle, long start, long end);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_SeekSeconds(int handle, float seconds);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_SeekSamples(int handle, long samples);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_SetDivision(int handle, int division);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_Sound_GetDivision(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_Fade(int handle, float ratePerSecond);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial float Dnh_Sound_GetPositionSeconds(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial long Dnh_Sound_GetPositionSamples(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_Sound_GetInfo(int handle, int what);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial long Dnh_Sound_GetLengthSamples(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial float Dnh_Sound_GetLengthSeconds(int handle);

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial int Dnh_Sound_PlayBGM(string path, float loopStart, float loopEnd);

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial int Dnh_Sound_PlaySE(string path);

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial void Dnh_Sound_StopPath(string path, int fadeMs);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_StopAll(int fadeMs);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sound_SetDivisionVolume(int division, float volume);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial float Dnh_Sound_GetDivisionVolume(int division);
}
