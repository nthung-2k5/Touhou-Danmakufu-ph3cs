namespace Danmakufu.Host;

/// <summary>
/// One node of a curve laser: a point of the trail, the heading the laser had there (degrees), how wide it is there (1 = as drawn)
/// and its colour.
/// </summary>
/// <param name="X">Position across the frame.</param>
/// <param name="Y">Position down the frame.</param>
/// <param name="Angle">The laser's heading there, in degrees.</param>
/// <param name="WidthScale">The width there, as a fraction of the laser's width.</param>
/// <param name="Color">The colour there.</param>
/// <example>
/// <code>
/// Shot? laser = Shot.CreateCurveLaser(Boss.X, Boss.Y, 3, 90, length: 60, width: 16, DS.BEAM_RED, delay: 10);
/// if (laser?.GetNode(0) is { } head) Shot.FireOne(head.X, head.Y, DS.BALL_S_RED, Motion.Linear(2, head.Angle));
/// </code>
/// </example>
public readonly record struct LaserNode(float X, float Y, double Angle, float WidthScale, Rgba Color);

/// <summary>The laser side of <see cref="Shot"/>. These do nothing on a shot that is not the kind of laser they are for.</summary>
public sealed partial class Shot
{
    /// <summary>
    /// A laser's length, drawn width and hurting width in pixels (ObjLaser_SetLength / SetRenderWidth / SetIntersectionWidth) and,
    /// for a straight laser, its direction in degrees (ObjStLaser_SetAngle).
    /// </summary>
    public void ConfigureLaser(int length, int renderWidth, int hitWidth, double angleDegrees) =>
        Stg_Laser_Configure(Handle, length, renderWidth, hitWidth, angleDegrees);

    /// <summary>ObjStLaser_SetSource: whether a straight laser draws the round bullet at its start (on by default).</summary>
    public void SetLaserSource(bool visible) => Stg_Laser_SetSourceEnable(Handle, visible ? 1 : 0);

    // ---- curve lasers (ObjCrLaser_*). Node 0 is the head, the newest. The chain moves every frame, so an index is good
    // ---- for the frame it was looked up in.

    /// <summary>How many nodes the curve laser has now (0 for anything else).</summary>
    public int NodeCount => Stg_CrLaser_GetNodeCount(Handle);

    /// <summary>The node at <paramref name="index"/>, or null if there is none.</summary>
    public unsafe LaserNode? GetNode(int index)
    {
        double* v = stackalloc double[5]; // x, y, heading, width factor, ARGB
        if (Stg_CrLaser_GetNode(Handle, index, v) == 0) return null;
        return new LaserNode((float)v[0], (float)v[1], v[2], (float)v[3], Rgba.FromArgb((uint)v[4]));
    }

    /// <summary>GetNodePointerList: every node, from the head.</summary>
    public LaserNode[] Nodes()
    {
        var nodes = new List<LaserNode>(NodeCount);
        for (int i = 0; GetNode(i) is { } node; i++) nodes.Add(node);
        return [.. nodes];
    }

    /// <summary>ObjCrLaser_SetNode: replaces a node.</summary>
    public void SetNode(int index, LaserNode node) =>
        Stg_CrLaser_SetNode(Handle, index, node.X, node.Y, node.Angle, node.Color.ToArgb(), node.WidthScale);

    /// <summary>ObjCrLaser_SetNodePosition: moves node <paramref name="index"/> (from 0 at the head).</summary>
    public void SetNodePosition(int index, float x, float y) => Stg_CrLaser_SetNodePosition(Handle, index, x, y);

    /// <summary>ObjCrLaser_SetNodeAngle: the direction of node <paramref name="index"/>, in degrees.</summary>
    public void SetNodeAngle(int index, double degrees) => Stg_CrLaser_SetNodeAngle(Handle, index, degrees);

    /// <summary>ObjCrLaser_SetNodeWidthScale: the width of the laser at node <paramref name="index"/>, as a fraction of its width.</summary>
    public void SetNodeWidthScale(int index, float scale) => Stg_CrLaser_SetNodeWidthFactor(Handle, index, scale);

    /// <summary>ObjCrLaser_SetNodeColor: the colour of node <paramref name="index"/>.</summary>
    public void SetNodeColor(int index, Rgba color) => Stg_CrLaser_SetNodeColor(Handle, index, color.ToArgb());

    /// <summary>ObjCrLaser_AddNode: a new head. The oldest node is dropped when the laser is already at its length.</summary>
    public void AddNode(LaserNode node) =>
        Stg_CrLaser_AddNode(Handle, node.X, node.Y, node.Angle, node.Color.ToArgb(), node.WidthScale);

    /// <summary>ObjCrLaser_SetTipDecrement: how much of the tail's width is shaved off.</summary>
    public void SetTipDecrement(float decrement) => Stg_CrLaser_SetTipDecrement(Handle, decrement);

    /// <summary>ObjCrLaser_SetTipCapping: whether the tip is closed off.</summary>
    public void SetTipCapping(bool enable) => Stg_CrLaser_SetTipCapping(Handle, enable ? 1 : 0);

    /// <summary>ObjLaser_SetItemDistance: how far apart the items a laser leaves are when it turns into items (at least 0.1).</summary>
    public void SetItemDistance(float distance) => Stg_Laser_SetItemDistance(Handle, distance);

    /// <summary>
    /// ObjStLaser_SetEnd / SetEndGraphic: whether a straight laser draws a cloud at its far end too (off by default), and with which
    /// shot-data id (the start cloud's when null).
    /// </summary>
    public void SetLaserEnd(bool visible, int? graphic = null)
    {
        Stg_StLaser_SetEndEnable(Handle, visible ? 1 : 0);
        if (graphic is { } id) Stg_StLaser_SetEndGraphic(Handle, id);
    }

    /// <summary>ObjStLaser_SetDelayScale: the size of a straight laser's start and end clouds (1 and 1 by default).</summary>
    public void SetLaserDelayScale(float sourceScale, float endScale) => Stg_StLaser_SetDelayScale(Handle, sourceScale, endScale);

    /// <summary>
    /// ObjStLaser_SetPermitExpand / GetPermitExpand: whether a straight laser widens to its full width once its delay is over (true by
    /// default; false keeps it a thin warning line).
    /// </summary>
    public bool LaserExpand
    {
        get => Stg_StLaser_GetPermitExpand(Handle) != 0;
        set => Stg_StLaser_SetPermitExpand(Handle, value ? 1 : 0);
    }

    /// <summary>ObjStLaser_GetAngle: the heading of a straight laser in degrees (set it with <see cref="ConfigureLaser"/>).</summary>
    public double LaserAngle => Stg_StLaser_GetAngle(Handle);

    /// <summary>ObjLaser_GetLength: a laser's length in pixels (set it with <see cref="ConfigureLaser"/>).</summary>
    public int LaserLength => Stg_Laser_GetLength(Handle);

    /// <summary>ObjLaser_GetRenderWidth: a laser's drawn width in pixels.</summary>
    public int LaserWidth => Stg_Laser_GetRenderWidth(Handle);

    /// <summary>ObjLaser_GetIntersectionWidth: the width of a laser that hurts, in pixels.</summary>
    public int LaserHitWidth => Stg_Laser_GetIntersectionWidth(Handle);
}
