using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Many 2D quads of one texture drawn in one go (the old <c>ObjSpriteList2D_*</c> functions): set the position, angle, scale and colour
/// (the members of <see cref="DanmakufuObject"/>) and the rectangles, call <see cref="AddVertex"/> to add a quad there, repeat, then
/// <see cref="CloseVertex"/> if you like.
/// </summary>
/// <example>
/// <code>
/// var stars = new SpriteList2D { DrawLayer = Layers.Default.Background, AutoClearVertices = true };
/// stars.SetTexture(ScriptDirectory + "star.png");
/// stars.SetDestCenter();
/// while (true)
/// {
///     for (int i = 0; i &lt; 100; i++)
///     {
///         stars.Position = new(i * 37 % 384, (i * 53 + Stage.CurrentFrame) % 448);
///         stars.AddVertex();   // a quad as the object is set now
///     }
///     yield return Wait.Frame;
/// }
/// </code>
/// </example>
public sealed partial class SpriteList2D : QuadObject
{
    /// <summary>ObjPrim_Create(OBJ_SPRITE_LIST_2D): makes an empty list of quads drawn in one go.</summary>
    public SpriteList2D() : base(Dnh_SpriteList2D_Create()) { }

    /// <summary>ObjSpriteList2D_SetAutoClearVertexCount: the quads are forgotten after every frame they were drawn in. False at first.</summary>
    public bool AutoClearVertices
    {
        get;
        set
        {
            field = value;
            Dnh_SpriteList2D_SetAutoClearVertexCount(Handle, value ? 1 : 0);
        }
    }

    private protected override void PushSourceRect(RectF rect) => Dnh_SpriteList2D_SetSourceRect(Handle, rect.X, rect.Y, rect.Width, rect.Height);
    private protected override void PushDestRect(RectF rect) => Dnh_SpriteList2D_SetDestRect(Handle, rect.X, rect.Y, rect.Width, rect.Height);

    private protected override bool PushDestCenter()
    {
        Dnh_SpriteList2D_SetDestCenter(Handle);
        return true;
    }

    /// <summary>
    /// Bakes the object's current Position, AngleZ, Scale, Color and Alpha (see <see cref="DanmakufuObject"/>) as the next quad in the
    /// batch. Setting them afterwards does not change the quads already added.
    /// </summary>
    public void AddVertex() => Dnh_SpriteList2D_AddVertex(Handle);

    /// <summary>ObjSpriteList2D_ClearVertexCount: drops every baked quad - call each frame before re-adding them.</summary>
    public void ClearVertexCount() => Dnh_SpriteList2D_ClearVertexCount(Handle);

    /// <summary>ObjSpriteList2D_CloseVertex: ends the batch and puts the position, angle and scale back to where they started.</summary>
    public void CloseVertex() => Dnh_SpriteList2D_CloseVertex(Handle);
}
