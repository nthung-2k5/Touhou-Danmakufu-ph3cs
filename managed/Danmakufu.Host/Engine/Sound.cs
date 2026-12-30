using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>A group of sounds with a master volume of its own (the old <c>SOUND_BGM</c>, <c>SOUND_SE</c>, <c>SOUND_VOICE</c>).</summary>
public enum SoundDivision
{
    /// <summary>Music.</summary>
    Bgm = 0,
    /// <summary>Sound effects.</summary>
    Se = 1,
    /// <summary>Voices.</summary>
    Voice = 2,
}

/// <summary>The file format of a loaded <see cref="Sound"/>.</summary>
public enum SoundFormat
{
    /// <summary>Not known.</summary>
    Unknown = 0,
    /// <summary>WAVE (.wav).</summary>
    Wave = 1,
    /// <summary>Ogg Vorbis (.ogg).</summary>
    Ogg = 2,
    /// <summary>MP3.</summary>
    Mp3 = 3,
    /// <summary>FLAC.</summary>
    Flac = 4,
    /// <summary>Opus.</summary>
    Opus = 5,
}

/// <summary>
/// A sound the script controls (the old <c>ObjSound_*</c> functions): play, pause, loop, seek and fade one file. Several
/// <see cref="Sound"/>s may play the same file at once; the file is loaded once. For music or an effect that only has to start, use
/// the static <see cref="PlayBgm"/> and <see cref="PlaySe"/>. <see cref="Dispose"/> stops and frees it.
/// </summary>
/// <example>
/// <code>
/// Sound.PlaySe(ScriptDirectory + "shot.wav");                       // once, nothing to keep
/// Sound? bgm = Sound.Create(ScriptDirectory + "stage.ogg", SoundDivision.Bgm);
/// if (bgm != null)
/// {
///     bgm.Loop = true;
///     bgm.SetLoopTime(12.5f, 97);
///     bgm.Play();
///     yield return Boss.Deleted;
///     bgm.Stop(fadeMs: 2000);
/// }
/// </code>
/// </example>
/// <remarks>Only usable on the engine's thread. A player belongs to the scope it was made in (the stage, the package or its HUD) and goes with it; a preloaded file stays until <see cref="Unload"/>, or until the package closes.</remarks>
public sealed partial class Sound : IDisposable
{
    private int _handle;

    private Sound(int handle, SoundDivision division)
    {
        _handle = handle;
        Division = division;
    }

    /// <summary>ObjSound_Create + ObjSound_Load: loads <paramref name="path"/> into a new sound of <paramref name="division"/>; null if the file is missing or cannot be decoded.</summary>
    public static Sound? Create(string path, SoundDivision division = SoundDivision.Se)
    {
        int handle = Dnh_Sound_Create(path, (int)division);
        return handle < 0 ? null : new Sound(handle, division);
    }

    /// <summary>LoadSound: loads a file now, so that a later <see cref="Create"/> or <see cref="PlaySe"/> does not read the disk. It stays loaded until <see cref="Unload"/> or until the script closes; a stage that a package started may end meanwhile. False if it could not be loaded.</summary>
    public static bool Preload(string path) => Dnh_Sound_Preload(path) != 0;

    /// <summary>
    /// Starts loading <paramref name="path"/> on a worker thread, so the game keeps running. Wait for the load that is returned before
    /// relying on it (playing the file earlier still works, but that frame waits for it); it also says whether the file could be loaded.
    /// Asking for a file that is already loaded or on its way is harmless.
    /// </summary>
    public static AssetLoad PreloadAsync(string path)
    {
        Dnh_Sound_PreloadAsync(path);
        return new AssetLoad(path, Dnh_Sound_PreloadState);
    }

    /// <summary>RemoveSound: lets go of a file loaded with <see cref="Preload"/> or <see cref="PreloadAsync"/>.</summary>
    public static void Unload(string path) => Dnh_Sound_Unload(path);

    /// <summary>PlayBGM: plays a file as music, looping from <paramref name="loopStart"/> to <paramref name="loopEnd"/> seconds (end 0: the end of the file). Nothing to keep; <see cref="Stop(string, int)"/> stops it. False if it could not be played.</summary>
    public static bool PlayBgm(string path, float loopStart = 0f, float loopEnd = 0f) => Dnh_Sound_PlayBGM(path, loopStart, loopEnd) != 0;

    /// <summary>PlaySE: plays a file once as a sound effect. False if it could not be played.</summary>
    public static bool PlaySe(string path) => Dnh_Sound_PlaySE(path) != 0;

    /// <summary>StopSound: stops every sound playing <paramref name="path"/>, fading out over <paramref name="fadeMs"/> milliseconds (0: at once).</summary>
    public static void Stop(string path, int fadeMs = 0) => Dnh_Sound_StopPath(path, fadeMs);

    /// <summary>Stops every sound, fading out over <paramref name="fadeMs"/> milliseconds (0: at once).</summary>
    public static void StopAll(int fadeMs = 0) => Dnh_Sound_StopAll(fadeMs);

    /// <summary>The master volume of a division, 0 to 1, applied to every sound in it.</summary>
    public static float GetDivisionVolume(SoundDivision division) => Dnh_Sound_GetDivisionVolume((int)division);

    /// <summary>SetSoundDivisionVolumeRate: sets the master volume of a division, 0 to 1 (the old function took 0 to 100).</summary>
    public static void SetDivisionVolume(SoundDivision division, float volume) => Dnh_Sound_SetDivisionVolume((int)division, volume);

    /// <summary>ObjSound_Play: starts playing, or carries on after <see cref="Pause"/>.</summary>
    public void Play() => Dnh_Sound_Play(_handle);

    /// <summary>Pauses, keeping the position; <see cref="Play"/> carries on.</summary>
    public void Pause() => Dnh_Sound_Pause(_handle);

    /// <summary>ObjSound_Stop: stops and goes back to the start, fading out over <paramref name="fadeMs"/> milliseconds (0: at once).</summary>
    public void Stop(int fadeMs = 0) => Dnh_Sound_Stop(_handle, fadeMs);

    /// <summary>ObjSound_IsPlaying: whether it is playing (not paused or stopped).</summary>
    public bool IsPlaying => Dnh_Sound_IsPlaying(_handle) != 0;

    /// <summary>Whether it is paused.</summary>
    public bool IsPaused => Dnh_Sound_IsPaused(_handle) != 0;

    /// <summary>ObjSound_SetVolumeRate: the volume, 0 to 1 (the old function took 0 to 100), under the division's.</summary>
    public float Volume
    {
        get => Dnh_Sound_GetVolume(_handle);
        set => Dnh_Sound_SetVolume(_handle, value);
    }

    /// <summary>ObjSound_SetPanRate: where it is heard, -1 (left) to 1 (right); 0 is the middle.</summary>
    public float Pan
    {
        get => Dnh_Sound_GetPan(_handle);
        set => Dnh_Sound_SetPan(_handle, value);
    }

    /// <summary>The playback speed, which changes the pitch with it: 1 is normal.</summary>
    public float Pitch
    {
        get => Dnh_Sound_GetPitch(_handle);
        set => Dnh_Sound_SetPitch(_handle, value);
    }

    /// <summary>ObjSound_SetLoopEnable: whether it starts again at the end (or at the loop region, <see cref="SetLoopTime"/>).</summary>
    public bool Loop
    {
        get => Dnh_Sound_GetLoop(_handle) != 0;
        set => Dnh_Sound_SetLoop(_handle, value ? 1 : 0);
    }

    /// <summary>ObjSound_SetSoundDivision: the division whose master volume it plays under.</summary>
    public SoundDivision Division
    {
        get => (SoundDivision)Dnh_Sound_GetDivision(_handle);
        set => Dnh_Sound_SetDivision(_handle, (int)value);
    }

    /// <summary>ObjSound_SetLoopTime: the loop region, in seconds (end 0: the end of the file). Takes effect at the next <see cref="Play"/>.</summary>
    public void SetLoopTime(float start, float end) => Dnh_Sound_SetLoopTimeSeconds(_handle, start, end);

    /// <summary>ObjSound_SetLoopSampleCount: the loop region, in samples (end 0: the end of the file). Takes effect at the next <see cref="Play"/>.</summary>
    public void SetLoopSamples(long start, long end) => Dnh_Sound_SetLoopTimeSamples(_handle, start, end);

    /// <summary>ObjSound_Seek: jumps to <paramref name="seconds"/> from the start.</summary>
    public void Seek(float seconds) => Dnh_Sound_SeekSeconds(_handle, seconds);

    /// <summary>ObjSound_SeekSampleCount: jumps to <paramref name="samples"/> from the start.</summary>
    public void SeekSamples(long samples) => Dnh_Sound_SeekSamples(_handle, samples);

    /// <summary>ObjSound_SetFade: moves the volume towards 1 (a positive rate) or 0 (a negative one) by that much a second; 0 stops the fade.</summary>
    public void Fade(float ratePerSecond) => Dnh_Sound_Fade(_handle, ratePerSecond);

    /// <summary>ObjSound_GetInfo(INFO_POSITION): where it is, in seconds from the start.</summary>
    public float PositionSeconds => Dnh_Sound_GetPositionSeconds(_handle);

    /// <summary>ObjSound_GetInfo(INFO_POSITION_SAMPLE): where it is, in samples from the start.</summary>
    public long PositionSamples => Dnh_Sound_GetPositionSamples(_handle);

    /// <summary>ObjSound_GetInfo(INFO_LENGTH): how long the file is, in seconds.</summary>
    public float LengthSeconds => Dnh_Sound_GetLengthSeconds(_handle);

    /// <summary>ObjSound_GetInfo(INFO_LENGTH_SAMPLE): how long the file is, in samples.</summary>
    public long LengthSamples => Dnh_Sound_GetLengthSamples(_handle);

    /// <summary>The file's format.</summary>
    public SoundFormat Format => (SoundFormat)Dnh_Sound_GetInfo(_handle, 0);

    /// <summary>The number of channels (1 mono, 2 stereo).</summary>
    public int Channels => Dnh_Sound_GetInfo(_handle, 1);

    /// <summary>Samples per second.</summary>
    public int SampleRate => Dnh_Sound_GetInfo(_handle, 2);

    /// <summary>Bytes per sample, as the file stores them.</summary>
    public int BytesPerSample => Dnh_Sound_GetInfo(_handle, 3);

    /// <summary>Obj_Delete: stops the sound and frees it. Calling it again does nothing.</summary>
    public void Dispose()
    {
        if (_handle < 0) return;
        Dnh_Sound_Delete(_handle);
        _handle = -1;
    }
}
