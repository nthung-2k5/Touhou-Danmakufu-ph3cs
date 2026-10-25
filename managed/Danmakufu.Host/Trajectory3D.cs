using System.Numerics;
using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Managed wrapper over <c>ObjTrajectory3D</c> - a 3D line-strip trail that records this object's
/// own position (see <see cref="DanmakufuObject.Position"/>) once per frame, or - once
/// relative-object support lands, see the native header's Dnh_Object_SetRelativeObject comment -
/// another object's live position. Smoothed via Catmull-Rom interpolation (<see cref="ComplementCount"/>)
/// and a head-to-tail alpha fade (<see cref="AlphaVariation"/>).
/// </summary>
public sealed partial class Trajectory3D : DanmakufuObject
{
    public Trajectory3D() : base(Dnh_Trajectory3D_Create()) { }

    /// <summary>0 = uniform opacity along the whole trail; 1 = the tail fades fully to transparent.</summary>
    public float AlphaVariation
    {
        get;
        set
        {
            field = value;
            Dnh_Trajectory3D_SetAlphaVariation(Handle, value);
        }
    }

    /// <summary>Number of Catmull-Rom sub-points inserted between each pair of recorded points.</summary>
    public int ComplementCount
    {
        get;
        set
        {
            field = value;
            Dnh_Trajectory3D_SetComplementCount(Handle, value);
        }
    }

    /// <summary>Seeds the point history with two initial points before the object starts moving, avoiding a pop-in - an action, run once at setup.</summary>
    public void SetInitialLine(Vector3 point1, Vector3 point2) =>
        Dnh_Trajectory3D_SetInitialLine(Handle, point1.X, point1.Y, point1.Z, point2.X, point2.Y, point2.Z);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_Trajectory3D_Create();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Trajectory3D_SetInitialLine(
        int handle, float x1, float y1, float z1, float x2, float y2, float z2
    );

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Trajectory3D_SetAlphaVariation(int handle, float variation);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Trajectory3D_SetComplementCount(int handle, int count);
}
