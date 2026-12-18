using System.Numerics;
using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>How an object's pixels are combined with what is already drawn (the old <c>BLEND_*</c>).</summary>
public enum BlendMode
{
    /// <summary>No blend mode given (<c>BLEND_NONE</c>).</summary>
    None = 0,
    /// <summary>Ordinary transparency by alpha (<c>BLEND_ALPHA</c>).</summary>
    Alpha = 1,
    /// <summary>Adds the colour, ignoring alpha: glows (<c>BLEND_ADD_RGB</c>).</summary>
    AddRgb = 2,
    /// <summary>Adds the colour scaled by alpha (<c>BLEND_ADD_ARGB</c>).</summary>
    AddArgb = 3,
    /// <summary>Multiplies what is below by the colour: darkens (<c>BLEND_MULTIPLY</c>).</summary>
    Multiply = 4,
    /// <summary>Subtracts the colour from what is below (<c>BLEND_SUBTRACT</c>).</summary>
    Subtract = 5,
    /// <summary>Darkens what is below by the picture's shape, as a shadow (<c>BLEND_SHADOW</c>).</summary>
    Shadow = 6,
    /// <summary>Inverts the colours of what is below (<c>BLEND_INV_DESTRGB</c>).</summary>
    InvDestRgb = 7,
    /// <summary>Transparency by alpha with the colours inverted (<c>BLEND_ALPHA_INV</c>).</summary>
    AlphaInv = 8,
}

/// <summary>How a picture is sampled (ObjRender_SetTextureFilter).</summary>
public enum TextureFilter
{
    /// <summary>No filtering (as a mip filter: no mipmaps) (<c>FILTER_NONE</c>).</summary>
    None = 0,
    /// <summary>The nearest pixel: sharp, blocky pixels (<c>FILTER_POINT</c>).</summary>
    Point = 1,
    /// <summary>Blends the neighbouring pixels: smooth (<c>FILTER_LINEAR</c>).</summary>
    Linear = 2,
    /// <summary>Linear, and sharper on surfaces seen at a slant (<c>FILTER_ANISOTROPIC</c>).</summary>
    Anisotropic = 3,
}

/// <summary>Mirrors danmakufu::RenderLayer (Graphics/RenderLayer.hpp); scripts use named draw layers (<see cref="Layers"/>).</summary>
internal enum RenderLayer
{
    Background = 0,
    World = 1,
    Stage = 2,
}

/// <summary>Which triangles of a 3D object are not drawn, by the order of their corners on screen (ObjRender_SetCullingMode).</summary>
public enum CullMode
{
    /// <summary>Both sides are drawn (<c>CULL_NONE</c>).</summary>
    None = 0,
    /// <summary>Triangles whose corners run clockwise are skipped (<c>CULL_CW</c>).</summary>
    Clockwise = 1,
    /// <summary>Triangles whose corners run counter-clockwise are skipped (<c>CULL_CCW</c>).</summary>
    CounterClockwise = 2,
}

// Maintainer notes: DanmakufuObject is the base class for every wrapper over a GcLib/DxScriptInterop.hpp handle - it holds the handle and
// the "Tier 1" (any object) / "Tier 2" (DxScriptPrimitiveObject-backed types only, silently a
// no-op otherwise - see the native header) properties/methods shared by every concrete object
// type, mirroring the DxScriptRenderObject/DxScriptPrimitiveObject split in GcLib/DxObject.hpp.
// Subclasses provide their own Create() (each maps to a different native factory
// function) and family-specific members.
//
// Property setters use C# 14's field keyword to cache the value locally (no separately
// declared backing fields) and push it to the native side; getters read the cache back rather
// than round-tripping through native - there is no native-side getter for any of these (the old
// D3D9 script API didn't expose one either for most of them). This is safe as long as nothing
// on the native side silently clamps/transforms what was set - if that ever stops holding for a
// given property, its cache would need replacing with a real native getter.
/// <summary>
/// An object a script makes to draw with (the old <c>ObjRender_*</c> / <c>Obj_*</c> functions): <see cref="Sprite2D"/>,
/// <see cref="Sprite3D"/>, <see cref="SpriteList2D"/>, <see cref="Primitive2D"/>, <see cref="Primitive3D"/>, <see cref="Mesh"/>,
/// <see cref="Text"/>, <see cref="ParticleList2D"/>, <see cref="ParticleList3D"/> and <see cref="Trajectory3D"/>.
/// <para>
/// It stays until <see cref="Delete"/> or the end of the stage; letting go of the variable deletes nothing. Its properties read back
/// what the script set. Make one with its constructor and place it with <see cref="DrawLayer"/>.
/// </para>
/// </summary>
public abstract partial class DanmakufuObject : ITaskOwner
{
    /// <summary>The engine's number for the object (the old object ID).</summary>
    protected internal readonly int Handle;

    /// <summary>Wraps an object the engine already made; <paramref name="handle"/> is its number.</summary>
    protected DanmakufuObject(int handle) => Handle = handle;

    /// <summary>ObjRender_SetPosition: where the object is drawn: frame pixels for 2D objects in the stage frame, world units in 3D. 0, 0, 0 at first.</summary>
    public Vector3 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, value.Z);
        }
    }

    /// <summary>ObjRender_SetAngleXYZ: the rotation about all three axes at once, in degrees (the same as setting <see cref="AngleX"/>, <see cref="AngleY"/> and <see cref="AngleZ"/>). 0, 0, 0 at first.</summary>
    public Vector3 Angle
    {
        get => new(AngleX, AngleY, AngleZ);
        set => (AngleX, AngleY, AngleZ) = (value.X, value.Y, value.Z);
    }

    /// <summary>ObjRender_SetAngleX: rotation about the X axis, in degrees. 0 at first.</summary>
    public float AngleX
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetAngleX(Handle, value);
        }
    }

    /// <summary>ObjRender_SetAngleY: rotation about the Y axis, in degrees. 0 at first.</summary>
    public float AngleY
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetAngleY(Handle, value);
        }
    }

    /// <summary>ObjRender_SetAngleZ: rotation about the Z axis, in degrees; for a 2D object, its turn on screen (clockwise). 0 at first.</summary>
    public float AngleZ
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetAngleZ(Handle, value);
        }
    }

    /// <summary>ObjRender_SetScaleXYZ: the size factor along each axis (1 is the natural size). 1, 1, 1 at first.</summary>
    public Vector3 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, value.Z);
        }
    } = Vector3.One;

    /// <summary>ObjRender_SetColor: the colour the picture is multiplied by. White (255, 255, 255) at first, which leaves it as it is.</summary>
    public Rgb Color
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetColor(Handle, value.R, value.G, value.B);
        }
    } = new(255, 255, 255);

    /// <summary>ObjRender_SetAlpha: opacity, 0 (invisible) to 255 (opaque). 255 at first.</summary>
    public int Alpha
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetAlpha(Handle, value);
        }
    } = 255;

    /// <summary>ObjRender_SetBlendType: how the object is combined with what is drawn below it. <see cref="Host.BlendMode.Alpha"/> at first.</summary>
    public BlendMode BlendMode
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetBlendMode(Handle, (int)value);
        }
    } = BlendMode.Alpha;

    /// <summary>ObjRender_SetZWrite: whether the object writes its depth, so that 3D objects drawn later hide behind it. True at first for a <see cref="Mesh"/>, false for everything else.</summary>
    public bool ZWrite
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetZWrite(Handle, value ? 1 : 0);
        }
    }

    /// <summary>ObjRender_SetZTest: whether the object is hidden behind 3D objects drawn before it that wrote their depth. True at first for <see cref="Mesh"/>, <see cref="Sprite3D"/>, <see cref="Primitive3D"/> and <see cref="ParticleList3D"/>, false for everything else.</summary>
    public bool ZTest
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetZTest(Handle, value ? 1 : 0);
        }
    }

    /// <summary>ObjRender_SetCullingMode: which sides of the object's triangles are not drawn. <see cref="CullMode.None"/> at first.</summary>
    public CullMode CullingMode
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetCullingMode(Handle, (int)value);
        }
    } = CullMode.None;

    /// <summary>
    /// The named draw layer the object is drawn on (see <see cref="Layers"/>), <c>DrawLayer = "effects"</c>. Null until set; a new
    /// object is drawn where the engine puts it (in the frame, with the bullets). Throws for a name that was never defined.
    /// </summary>
    public string? DrawLayer
    {
        get => _drawLayer;
        set
        {
            ArgumentNullException.ThrowIfNull(value);
            (RenderLayer layer, int order) = Layers.Place(value);
            _drawLayer = value;
            Dnh_Object_SetRenderLayer(Handle, (int)layer, order);
        }
    }

    private string? _drawLayer;

    /// <summary>
    /// The object's place among the others on its <see cref="DrawLayer"/>: a higher number is in front (any number; 0 at first). Equal
    /// ones are drawn in the order they were made, unless <see cref="BringToFront"/>, <see cref="SendToBack"/>,
    /// <see cref="BringInFrontOf"/> or <see cref="SendBehind"/> moved them. Bullets, items, enemies and the player are drawn just in front
    /// of the 0s of their layer. It only decides what covers what: objects are updated in the order they were made all the same.
    /// </summary>
    public double DrawOrder
    {
        get => Dnh_Object_GetDrawOrder(Handle);
        set => Dnh_Object_SetDrawOrder(Handle, value);
    }

    /// <summary>
    /// Puts the object in front of every other one on its layer; it takes the highest <see cref="DrawOrder"/> there, nobody else's
    /// changes. Done once: what is made or moved later can go in front of it again.
    /// </summary>
    public void BringToFront() => Dnh_Object_BringToFront(Handle);

    /// <summary>Puts the object behind every other one on its layer; it takes the lowest <see cref="DrawOrder"/> there. Done once, as <see cref="BringToFront"/>.</summary>
    public void SendToBack() => Dnh_Object_SendToBack(Handle);

    /// <summary>
    /// Puts the object just in front of <paramref name="target"/>, joining its <see cref="DrawLayer"/> and its <see cref="DrawOrder"/>.
    /// Done once: it does not follow the target afterwards. Nothing happens if the target was deleted.
    /// <code>label.BringInFrontOf(panel);</code>
    /// </summary>
    public void BringInFrontOf(DanmakufuObject target)
    {
        ArgumentNullException.ThrowIfNull(target);
        if (Dnh_Object_BringInFrontOf(Handle, target.Handle) != 0) _drawLayer = target._drawLayer;
    }

    /// <summary>Puts the object just behind <paramref name="target"/>, joining its layer and its <see cref="DrawOrder"/>. Done once, as <see cref="BringInFrontOf"/>.</summary>
    public void SendBehind(DanmakufuObject target)
    {
        ArgumentNullException.ThrowIfNull(target);
        if (Dnh_Object_SendBehind(Handle, target.Handle) != 0) _drawLayer = target._drawLayer;
    }

    /// <summary>Obj_SetVisible: whether the object is drawn. A hidden object still exists and still moves. True at first.</summary>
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
    /// ObjRender_SetRelativeObject: draws this object relative to another one, its <see cref="Position"/>, <see cref="Angle"/> and
    /// <see cref="Scale"/> taken in the other's place, turn and size every frame (a trail following a moving sprite, for instance). Once
    /// the other object is deleted this one is drawn as if it had none; null detaches it. Null at first.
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

    /// <summary>
    /// ObjRender_SetShaderO: draws the object with a shader of your own, a file in the engine's shader language or GLSL, or
    /// <c>"builtin:&lt;name&gt;"</c> (see <see cref="Shader"/>). Set its values with <see cref="Shader"/>, or use <see cref="SetMaterial"/>
    /// for values of this object's own.
    /// </summary>
    public void SetShader(string path) => Dnh_Object_SetShader(Handle, path);

    /// <summary>ObjShader_ResetShader: back to the engine's own shader (also takes a material off).</summary>
    public void ResetShader() => Dnh_Object_ResetShader(Handle);

    /// <summary>Draws the object with a material: its shader with the material's values. True if it took it; <see cref="ResetShader"/> takes it off.</summary>
    public bool SetMaterial(Material material) => Dnh_Object_SetMaterial(Handle, material.Handle) != 0;

    /// <summary>
    /// ObjPrim_SetTexture: the picture file the object draws; loaded now if it was not loaded
    /// before. Sprites, primitives, sprite and particle lists and trajectories have one; on a <see cref="Mesh"/> or <see cref="Text"/>
    /// it does nothing.
    /// </summary>
    public void SetTexture(string path) => Dnh_Object_SetTexture(Handle, path);

    /// <summary>Obj_GetExistFrame: the frames the object has lived.</summary>
    public int ExistFrame => Dnh_Object_GetExistFrame(Handle);

    /// <summary>
    /// ObjRender_SetTextureFilterMin / Mag / Mip: how the picture is sampled when it is shrunk, enlarged and between its mip levels
    /// (sprites, primitives, particle lists and trajectories). Until it is called: <see cref="TextureFilter.Linear"/> shrunk and
    /// enlarged, and no mipmaps (<see cref="TextureFilter.None"/>).
    /// </summary>
    public void SetTextureFilter(TextureFilter min, TextureFilter magnify, TextureFilter mip = TextureFilter.Linear) =>
        Dnh_Object_SetTextureFilter(Handle, (int)min, (int)magnify, (int)mip);

    /// <summary>The same filter for all three.</summary>
    public void SetTextureFilter(TextureFilter filter) => SetTextureFilter(filter, filter, filter);

    /// <summary>Obj_Delete: removes the object. Using it afterwards does nothing.</summary>
    public void Delete() => Dnh_Object_Delete(Handle);

    /// <summary>
    /// Obj_IsDeleted: true once the object was deleted, by <see cref="Delete"/> (or <c>Dispose</c>) or at the end of the stage. The
    /// tasks and connections that belong to it end then (see <see cref="ITaskOwner"/>).
    /// </summary>
    public bool IsDeleted => Dnh_Object_IsDeleted(Handle) != 0;

    /// <summary>Something to wait for: done once the object is deleted. <c>yield return sprite.Deleted;</c></summary>
    public Yield Deleted => Wait.Until(() => IsDeleted);

    /// <summary>
    /// The running task belongs to this object from here on (instead of the one it belonged to, if any): it ends at its next wait once
    /// the object is deleted. If the object is already gone the task ends right here.
    /// <code>
    /// yield return title.OwnTask(); // the rest only runs while the title is there
    /// </code>
    /// </summary>
    public Yield OwnTask() => TaskManager.TakeOwnership(this);
}
