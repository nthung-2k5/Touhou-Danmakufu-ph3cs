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
public sealed partial class Trajectory3D : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    public Trajectory3D() : base(Dnh_Trajectory3D_Create()) { }

    /// <summary>0 = uniform opacity along the whole trail; 1 = the tail fades fully to transparent.</summary>
    /// <summary>The points the ribbon has recorded: the two of the initial line, then one for every frame the object has lived.</summary>
    public int PointCount => Dnh_Trajectory3D_GetPointCount(Handle);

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
}
