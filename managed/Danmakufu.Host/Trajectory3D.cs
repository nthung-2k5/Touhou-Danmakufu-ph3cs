using System.Numerics;
using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// A trail in 3D (the old <c>ObjTrajectory3D_*</c> functions): it records where the object is once a frame (relative to
/// <see cref="DanmakufuObject.RelativeObject"/> if it has one) and draws a ribbon through those points, smoothed by
/// <see cref="ComplementCount"/> and fading towards its tail by <see cref="AlphaVariation"/>.
/// </summary>
public sealed partial class Trajectory3D : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    /// <summary>ObjTrajectory3D_Create: makes an empty trail.</summary>
    public Trajectory3D() : base(Dnh_Trajectory3D_Create()) { }

    /// <summary>0 = uniform opacity along the whole trail; 1 = the tail fades fully to transparent.</summary>
    /// <summary>The points the ribbon has recorded: the two of the initial line, then one for every frame the object has lived.</summary>
    public int PointCount => Dnh_Trajectory3D_GetPointCount(Handle);

    /// <summary>ObjTrajectory3D_SetAlphaVariation: how much the trail fades towards its tail, 0 (not at all) to 1 (invisible at the end); the head is opaque.</summary>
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
