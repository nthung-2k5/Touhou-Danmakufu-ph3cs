using System.Numerics;
using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>Mirrors danmakufu::BlendMode (Core/Types.hpp) exactly - passed as a raw int across the interop boundary.</summary>
public enum BlendMode
{
    None = 0,
    Alpha = 1,
    AddRgb = 2,
    AddArgb = 3,
    Multiply = 4,
    Subtract = 5,
    Shadow = 6,
    InvDestRgb = 7,
    AlphaInv = 8,
}

/// <summary>Mirrors danmakufu::RenderLayer (Graphics/RenderLayer.hpp).</summary>
public enum RenderLayer
{
    Background = 0,
    World = 1,
    Stage = 2,
}

/// <summary>Mirrors danmakufu::CullMode (Graphics/RenderState.hpp) - not a D3D9 enum, despite the native setter taking a D3DCULL internally.</summary>
public enum CullMode
{
    None = 0,
    Clockwise = 1,
    CounterClockwise = 2,
}

/// <summary>
/// Base class for every wrapper over a GcLib/DxScriptInterop.hpp handle - holds the handle and
/// the "Tier 1" (any object) / "Tier 2" (DxScriptPrimitiveObject-backed types only, silently a
/// no-op otherwise - see the native header) properties/methods shared by every concrete object
/// type, mirroring the DxScriptRenderObject/DxScriptPrimitiveObject split in GcLib/DxObject.hpp.
/// Subclasses provide their own <c>Create()</c> (each maps to a different native factory
/// function) and family-specific members.
///
/// Property setters use C# 14's <c>field</c> keyword to cache the value locally (no separately
/// declared backing fields) and push it to the native side; getters read the cache back rather
/// than round-tripping through native - there is no native-side getter for any of these (the old
/// D3D9 script API didn't expose one either for most of them). This is safe as long as nothing
/// on the native side silently clamps/transforms what was set - if that ever stops holding for a
/// given property, its cache would need replacing with a real native getter.
/// </summary>
public abstract partial class DanmakufuObject
{
    protected internal readonly int Handle;

    protected DanmakufuObject(int handle) => Handle = handle;

    public Vector3 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, value.Z);
        }
    }

    /// <summary>All three axes at once, in degrees - a computed property chaining through AngleX/Y/Z, which each keep their own single-axis native call so setting one never disturbs the other two.</summary>
    public Vector3 Angle
    {
        get => new(AngleX, AngleY, AngleZ);
        set => (AngleX, AngleY, AngleZ) = (value.X, value.Y, value.Z);
    }

    public float AngleX
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetAngleX(Handle, value);
        }
    }

    public float AngleY
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetAngleY(Handle, value);
        }
    }

    public float AngleZ
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetAngleZ(Handle, value);
        }
    }

    public Vector3 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, value.Z);
        }
    } = Vector3.One;

    public Rgb Color
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetColor(Handle, value.R, value.G, value.B);
        }
    } = new(255, 255, 255);

    public int Alpha
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetAlpha(Handle, value);
        }
    } = 255;

    public BlendMode BlendMode
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetBlendMode(Handle, (int)value);
        }
    } = BlendMode.Alpha;

    /// <summary>Whether this object writes to the depth buffer (3D scenes only - see the native GetCurrentTransformMatrix/depth pipeline, Graphics/RenderObject.hpp). Defaults false, matching DxScriptRenderObject's own ctor default.</summary>
    public bool ZWrite
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetZWrite(Handle, value ? 1 : 0);
        }
    }

    /// <summary>Whether this object is depth-tested against the depth buffer. Defaults false, matching DxScriptRenderObject's own ctor default.</summary>
    public bool ZTest
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetZTest(Handle, value ? 1 : 0);
        }
    }

    public CullMode CullingMode
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetCullingMode(Handle, (int)value);
        }
    } = CullMode.None;

    public RenderLayer Layer
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetRenderLayer(Handle, (int)value, SubLayer);
        }
    } = RenderLayer.World;

    public int SubLayer
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetRenderLayer(Handle, (int)Layer, value);
        }
    }

    public bool Visible
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetVisible(Handle, value ? 1 : 0);
        }
    } = true;

    /// <summary>
    /// Composes this object's Position/Angle/Scale under another object's current world
    /// transform each frame (native: DxScriptRenderObject::SetRenderState(), GcLib/DxObject.cpp) -
    /// e.g. a Trajectory3D trailing a moving sprite. The native side holds only a weak reference,
    /// so setting this then letting the target get deleted just stops the composition (falls back
    /// to identity) rather than keeping it alive or throwing. Set to null to detach.
    /// </summary>
    public DanmakufuObject? RelativeObject
    {
        get;
        set
        {
            field = value;
            if (value is null) Dnh_Object_ResetRelativeObject(Handle);
            else Dnh_Object_SetRelativeObject(Handle, value.Handle);
        }
    }

    /// <summary>Loads and assigns a custom Program (Graphics/shaders/*.hlsl-contract HLSL source) by file path - an action (triggers a load), not a property.</summary>
    public void SetShader(string path) => Dnh_Object_SetShader(Handle, path);

    public void ResetShader() => Dnh_Object_ResetShader(Handle);

    /// <summary>
    /// DxScriptPrimitiveObject-only (Sprite2D/3D, Primitive2D/3D, SpriteList2D, ParticleList2D/3D,
    /// Trajectory3D) - a documented no-op on Mesh/Text handles (see the native header). An action
    /// (triggers a texture load), not a property.
    /// </summary>
    public void SetTexture(string path) => Dnh_Object_SetTexture(Handle, path);

    public void Delete() => Dnh_Object_Delete(Handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_Delete(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetPosition(int handle, float x, float y, float z);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetAngleX(int handle, float x);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetAngleY(int handle, float y);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetAngleZ(int handle, float z);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetScale(int handle, float x, float y, float z);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetColor(int handle, int r, int g, int b);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetAlpha(int handle, int alpha);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetBlendMode(int handle, int mode);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetZWrite(int handle, int enable);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetZTest(int handle, int enable);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetCullingMode(int handle, int cullMode);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetRenderLayer(int handle, int layer, int subLayer);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetVisible(int handle, int visible);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_SetRelativeObject(int handle, int relativeHandle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_ResetRelativeObject(int handle);

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial void Dnh_Object_SetShader(int handle, string path);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Object_ResetShader(int handle);

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial void Dnh_Object_SetTexture(int handle, string path);
}
