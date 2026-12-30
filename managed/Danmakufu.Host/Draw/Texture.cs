namespace Danmakufu.Host;

/// <summary>The file formats a picture can be saved in (SaveSnapShotA3 / SaveRenderedTextureA3).</summary>
public enum ImageFormat
{
    /// <summary>PNG.</summary>
    Png = 0,
    /// <summary>BMP.</summary>
    Bmp = 1,
    /// <summary>JPEG.</summary>
    Jpg = 2,
}

/// <summary>
/// Loading picture files ahead of use (the old <c>LoadTexture</c> / <c>LoadTextureInLoadThread</c>), so that a sprite that asks for
/// the file later finds it ready instead of stalling the frame it is made in. A kept picture stays in memory until
/// <see cref="Unload"/>: it is not released when the script ends (every picture a sprite has asked for stays too).
/// <code>
/// AssetLoad boss = Texture.PreloadAsync(ScriptDirectory + "boss.png");
/// AssetLoad bullets = Texture.PreloadAsync(ScriptDirectory + "bullets.png");
/// yield return AssetLoad.All(boss, bullets);   // the game keeps drawing while they load; then boss.Succeeded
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
    /// little each frame, so the game keeps running. Wait for the load that is returned before relying on it (a sprite made earlier
    /// still works, but its frame waits for the file); it also says whether the file could be loaded. Asking for a file that is already
    /// loaded or on its way is harmless.
    /// </summary>
    public static AssetLoad PreloadAsync(string path)
    {
        Dnh_Texture_PreloadAsync(path);
        return new AssetLoad(path, Dnh_Texture_PreloadState);
    }

    /// <summary>How many files started by <see cref="PreloadAsync"/> are not ready yet. A file that failed to load counts as done.</summary>
    public static int Pending => Dnh_Texture_PreloadPending();

    /// <summary>Lets go of a file kept by <see cref="Preload"/> or <see cref="PreloadAsync"/>; it is freed once no sprite uses it.</summary>
    public static void Unload(string path) => Dnh_Texture_Unload(path);

    /// <summary>
    /// GetTextureWidth / GetTextureHeight: the size of a picture in pixels, or null if it cannot be loaded (or is still on its way from
    /// <see cref="PreloadAsync"/>). A picture not loaded yet is loaded now.
    /// </summary>
    /// <summary>
    /// A picture encoded as an image file, or null if there is no such texture. <paramref name="name"/> is a render target or a
    /// loaded picture; "" is the screen as last drawn (every pixel opaque). A render target holds what was drawn into it by the end
    /// of the last frame.
    /// </summary>
    public static unsafe byte[]? Encode(string name, (int Left, int Top, int Right, int Bottom)? rect = null, ImageFormat format = ImageFormat.Png)
    {
        var (left, top, right, bottom) = rect ?? (0, 0, 0, 0);
        int size = Dnh_Image_Encode(name, left, top, right, bottom, rect is null ? 0 : 1, (int)format);
        if (size <= 0) return null;
        var bytes = new byte[size];
        int copied;
        fixed (byte* p = bytes) copied = Dnh_Image_CopyEncoded(p, size);
        return copied == size ? bytes : bytes[..copied];
    }

    /// <summary>
    /// SaveRenderedTextureA1-A3: writes a picture (see <see cref="Encode"/>) to <paramref name="path"/>, in the format its extension
    /// names (.bmp, .jpg, else PNG) unless <paramref name="format"/> says otherwise. False if there is no such texture.
    /// </summary>
    public static bool Save(string name, string path, (int Left, int Top, int Right, int Bottom)? rect = null, ImageFormat? format = null)
    {
        var bytes = Encode(name, rect, format ?? FormatOf(path));
        if (bytes is null) return false;
        if (System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(path)) is { Length: > 0 } directory)
            System.IO.Directory.CreateDirectory(directory);
        System.IO.File.WriteAllBytes(path, bytes);
        return true;
    }

    private static ImageFormat FormatOf(string path) => System.IO.Path.GetExtension(path).ToLowerInvariant() switch
    {
        ".bmp" => ImageFormat.Bmp,
        ".jpg" or ".jpeg" => ImageFormat.Jpg,
        _ => ImageFormat.Png,
    };

    /// <summary>GetTextureWidth / GetTextureHeight: the size of a picture in pixels (loading it if needed); null if it cannot be loaded.</summary>
    public static unsafe (int Width, int Height)? Size(string path)
    {
        int* v = stackalloc int[2];
        return Dnh_Texture_GetSize(path, v) != 0 ? (v[0], v[1]) : null;
    }
}
