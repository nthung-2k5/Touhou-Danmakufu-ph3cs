using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Managed wrapper over <c>ObjSprite2D</c> (a 4-vertex textured quad) - see
/// <c>GcLib/DxScriptInterop.hpp</c>'s Sprite2D section. Generic position/color/texture/shader
/// properties are inherited from <see cref="DanmakufuObject"/>.
/// </summary>
public sealed partial class Sprite2D : DanmakufuObject
{
    public Sprite2D() : base(Dnh_Sprite2D_Create()) { }

    public RectF SourceRect
    {
        get;
        set
        {
            field = value;
            Dnh_Sprite2D_SetSourceRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    public RectF DestRect
    {
        get;
        set
        {
            field = value;
            Dnh_Sprite2D_SetDestRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>Centers the destination rect on the object's own position, sized to <see cref="SourceRect"/> - an action, not a settable value, since it's derived from other state.</summary>
    public void SetDestCenter() => Dnh_Sprite2D_SetDestCenter(Handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_Sprite2D_Create();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sprite2D_SetSourceRect(int handle, float x, float y, float w, float h);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sprite2D_SetDestRect(int handle, float x, float y, float w, float h);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sprite2D_SetDestCenter(int handle);
}
