using System.Text;

namespace Danmakufu.Host;

internal static unsafe partial class Native
{
    /// <summary>The string as NUL-terminated UTF-8, for a <c>const char *</c> parameter. Null stays null.</summary>
    private static byte[]? Utf8Z(string? text)
    {
        if (text is null) return null;
        byte[] bytes = new byte[Encoding.UTF8.GetByteCount(text) + 1];
        Encoding.UTF8.GetBytes(text, bytes);
        return bytes;
    }

    /// <summary>Sets the active resource scope (0 = Package, 1 = Stage, 2 = Hud) when native interop is bound; no-op in pure unit tests.</summary>
    internal static int TrySetWorldScope(int scope) => Fn_Dnh_World_SetScope != null ? Fn_Dnh_World_SetScope(scope) : 0;
}
