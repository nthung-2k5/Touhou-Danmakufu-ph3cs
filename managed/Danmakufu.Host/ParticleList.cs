using System.Numerics;
using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Shared base for <see cref="ParticleList2D"/>/<see cref="ParticleList3D"/> (<c>ObjParticleList</c>) -
/// a hardware-instanced quad drawn <c>InstanceCount</c> times with per-instance color/position/
/// scale/angle. Unlike <see cref="PrimitiveBase"/>, ParticleList2D and ParticleList3D (Graphics/
/// RenderObject.hpp) are unrelated concrete classes with no common base sharing method
/// signatures, so the native side discriminates with an explicit is3D flag rather than virtual
/// dispatch - see GcLib/DxScriptInterop.hpp's Dnh_ParticleList_* comment.
/// </summary>
public abstract partial class ParticleListBase : DanmakufuObject
{
    private readonly int _is3D;

    protected ParticleListBase(int handle, bool is3D) : base(handle) => _is3D = is3D ? 1 : 0;

    public RectF SourceRect
    {
        get;
        set
        {
            field = value;
            Dnh_ParticleList_SetSourceRect(Handle, _is3D, value.X, value.Y, value.Width, value.Height);
        }
    }

    public RectF DestRect
    {
        get;
        set
        {
            field = value;
            Dnh_ParticleList_SetDestRect(Handle, _is3D, value.X, value.Y, value.Width, value.Height);
        }
    }

    public void ClearInstance() => Dnh_ParticleList_ClearInstance(Handle, _is3D);

    /// <summary>
    /// Appends one instance. <paramref name="posExtra"/>/<paramref name="scaleExtra"/>/
    /// <paramref name="angleExtra"/>'s W component maps onto InstanceData's extraX/Y/Z
    /// (Graphics/Vertex.hpp) - free per-instance floats the built-in instanced shaders don't
    /// interpret themselves, available for a custom shader (see <see cref="DanmakufuObject.SetShader"/>) to read.
    /// </summary>
    public void AddInstance(Rgba color, Vector4 posExtra, Vector4 scaleExtra, Vector4 angleExtra) =>
        Dnh_ParticleList_AddInstance(
            Handle, _is3D, color.R, color.G, color.B, color.A, posExtra.X, posExtra.Y, posExtra.Z, posExtra.W,
            scaleExtra.X, scaleExtra.Y, scaleExtra.Z, scaleExtra.W, angleExtra.X, angleExtra.Y, angleExtra.Z,
            angleExtra.W
        );

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_ParticleList_SetSourceRect(int handle, int is3D, float x, float y, float w, float h);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_ParticleList_SetDestRect(int handle, int is3D, float x, float y, float w, float h);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_ParticleList_ClearInstance(int handle, int is3D);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_ParticleList_AddInstance(
        int handle, int is3D, int r, int g, int b, int a, float x, float y, float z, float extraX, float sx,
        float sy, float sz, float extraY, float ax, float ay, float az, float extraZ
    );
}

/// <summary>Managed wrapper over the 2D <c>ObjParticleList</c>.</summary>
public sealed partial class ParticleList2D : ParticleListBase
{
    public ParticleList2D() : base(Dnh_ParticleList2D_Create(), is3D: false) { }

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_ParticleList2D_Create();
}

/// <summary>Managed wrapper over the 3D <c>ObjParticleList</c>.</summary>
public sealed partial class ParticleList3D : ParticleListBase
{
    public ParticleList3D() : base(Dnh_ParticleList3D_Create(), is3D: true) { }

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_ParticleList3D_Create();
}
