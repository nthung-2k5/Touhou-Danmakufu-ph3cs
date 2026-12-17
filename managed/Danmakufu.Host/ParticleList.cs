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
public abstract partial class ParticleListBase : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    private readonly int _is3D;

    /// <summary>Wraps a particle list the engine made.</summary>
    protected ParticleListBase(int handle, bool is3D) : base(handle) => _is3D = is3D ? 1 : 0;

    /// <summary>The part of the texture each particle shows, in texture pixels (x, y, width, height). Empty (all 0) at first.</summary>
    public RectF SourceRect
    {
        get;
        set
        {
            field = value;
            Dnh_ParticleList_SetSourceRect(Handle, _is3D, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>The size and offset of each particle's quad, around its position, in pixels (x, y, width, height). Empty (all 0) at first: nothing is seen until it is set.</summary>
    public RectF DestRect
    {
        get;
        set
        {
            field = value;
            Dnh_ParticleList_SetDestRect(Handle, _is3D, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>ObjParticleList_ClearInstance: removes every particle added so far.</summary>
    public void ClearInstance() => Dnh_ParticleList_ClearInstance(Handle, _is3D);

    /// <summary>
    /// ObjParticleList_AddInstance: adds one particle of <paramref name="color"/> with the position, scale and angle (degrees) in X, Y and Z
    /// of the three vectors. Their W parts are free numbers the built-in shaders ignore, for a shader of your own
    /// (<see cref="DanmakufuObject.SetShader"/>) to read.
    /// </summary>
    public void AddInstance(Rgba color, Vector4 posExtra, Vector4 scaleExtra, Vector4 angleExtra) =>
        Dnh_ParticleList_AddInstance(
            Handle, _is3D, color.R, color.G, color.B, color.A, posExtra.X, posExtra.Y, posExtra.Z, posExtra.W,
            scaleExtra.X, scaleExtra.Y, scaleExtra.Z, scaleExtra.W, angleExtra.X, angleExtra.Y, angleExtra.Z,
            angleExtra.W
        );
}

/// <summary>Many copies of one quad drawn in 2D in one go, each with its own colour, position, scale and angle (<c>ObjParticleList</c>, 2D).</summary>
public sealed partial class ParticleList2D : ParticleListBase
{
    /// <summary>ObjParticleList_Create(OBJ_PARTICLE_LIST_2D): makes an empty 2D particle list.</summary>
    public ParticleList2D() : base(Dnh_ParticleList2D_Create(), is3D: false) { }
}

/// <summary>Many copies of one quad drawn in the 3D scene in one go (<c>ObjParticleList</c>, 3D).</summary>
public sealed partial class ParticleList3D : ParticleListBase
{
    /// <summary>ObjParticleList_Create(OBJ_PARTICLE_LIST_3D): makes an empty 3D particle list.</summary>
    public ParticleList3D() : base(Dnh_ParticleList3D_Create(), is3D: true) => ZTest = true; // (as the engine makes it)
}
