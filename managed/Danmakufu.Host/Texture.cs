namespace Danmakufu.Host;

/// <summary>
/// Loading picture files ahead of use (the old <c>LoadTexture</c> / <c>LoadTextureInLoadThread</c>), so that a sprite that asks for
/// the file later finds it ready instead of stalling the frame it is made in. A kept picture stays in memory until
/// <see cref="Unload"/>: it is not released when the script ends (every picture a sprite has asked for stays too).
/// <code>
/// Texture.PreloadAsync(ScriptDirectory + "boss.png");
/// Texture.PreloadAsync(ScriptDirectory + "bullets.png");
/// yield return Wait.Until(() => Texture.Pending == 0);   // the game keeps drawing while they load
/// </code>
/// </summary>
public static class Texture
{
    /// <summary>
    /// Loads <paramref name="path"/> now, on the calling thread (the frame takes as long as the file does to decode), and keeps it.
    /// False if the file is missing or can't be decoded.
    /// </summary>
    public static bool Preload(string path) => Dnh_Texture_Preload(path) != 0;

    /// <summary>
    /// Starts loading <paramref name="path"/> in the background: it is decoded on a worker thread and uploaded to the graphics card a
    /// little each frame, so the game keeps running. Wait for <see cref="Pending"/> to reach 0 before relying on it (a sprite made
    /// earlier still works, it just loads the file itself). False if the file does not exist; true also when it is already loaded
    /// or on its way, so listing a file twice is harmless.
    /// </summary>
    public static bool PreloadAsync(string path) => Dnh_Texture_PreloadAsync(path) != 0;

    /// <summary>How many files started by <see cref="PreloadAsync"/> are not ready yet. A file that failed to load counts as done.</summary>
    public static int Pending => Dnh_Texture_PreloadPending();

    /// <summary>Lets go of a file kept by <see cref="Preload"/> or <see cref="PreloadAsync"/>; it is freed once no sprite uses it.</summary>
    public static void Unload(string path) => Dnh_Texture_Unload(path);

    /// <summary>
    /// GetTextureWidth / GetTextureHeight: the size of a picture in pixels, or null if it cannot be loaded (or is still on its way from
    /// <see cref="PreloadAsync"/>). A picture not loaded yet is loaded now.
    /// </summary>
    public static unsafe (int Width, int Height)? Size(string path)
    {
        int* v = stackalloc int[2];
        return Dnh_Texture_GetSize(path, v) != 0 ? (v[0], v[1]) : null;
    }
}
