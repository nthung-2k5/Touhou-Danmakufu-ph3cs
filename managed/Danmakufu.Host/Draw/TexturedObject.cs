namespace Danmakufu.Host;

/// <summary>
/// A drawn object that shows a picture: <see cref="Sprite2D"/>, <see cref="Sprite3D"/>, <see cref="SpriteList2D"/>,
/// <see cref="Primitive2D"/>, <see cref="Primitive3D"/>, <see cref="ParticleList2D"/>, <see cref="ParticleList3D"/> and
/// <see cref="Trajectory3D"/>. (A <see cref="Mesh"/> takes its textures from its model file, and a <see cref="Text"/> draws its letters.)
/// </summary>
public abstract partial class TexturedObject : DanmakufuObject
{
    private protected TexturedObject(int handle) : base(handle) { }

    /// <summary>
    /// ObjPrim_SetTexture: the picture file the object draws; loaded now if it was not loaded before. A name starting with <c>__</c> is
    /// a render target instead (see <see cref="RenderTexture"/>).
    /// </summary>
    public void SetTexture(string path) => Dnh_Object_SetTexture(Handle, path);

    /// <summary>
    /// ObjRender_SetTextureFilterMin / Mag / Mip: how the picture is sampled when it is shrunk, enlarged and between its mip levels.
    /// Until it is called: <see cref="TextureFilter.Linear"/> shrunk and enlarged, and no mipmaps (<see cref="TextureFilter.None"/>).
    /// </summary>
    public void SetTextureFilter(TextureFilter min, TextureFilter magnify, TextureFilter mip = TextureFilter.Linear) =>
        Dnh_Object_SetTextureFilter(Handle, (int)min, (int)magnify, (int)mip);

    /// <summary>The same filter for all three.</summary>
    public void SetTextureFilter(TextureFilter filter) => SetTextureFilter(filter, filter, filter);
}

/// <summary>
/// A textured object drawn as quads, each showing a rectangle of its picture: <see cref="Sprite2D"/>, <see cref="Sprite3D"/>,
/// <see cref="SpriteList2D"/> (the next quad it adds), <see cref="ParticleList2D"/> and <see cref="ParticleList3D"/> (the quad every
/// particle is). <see cref="SourceRect"/> picks the part of the texture, <see cref="DestRect"/> the place and size it is drawn at.
/// </summary>
public abstract partial class QuadObject : TexturedObject
{
    private RectF? _sourceRect, _destRect; // null until set: what is drawn then is the engine's (UnsetRects)

    private protected QuadObject(int handle) : base(handle) { }

    /// <summary>
    /// ObjSprite2D_SetSourceRect (and the same of the other kinds): the part of the texture drawn, in texture pixels (x, y, width,
    /// height). The whole texture until it is set, except on particle lists: empty (all 0) there. Fractions are kept: a background
    /// scrolled by moving it half a pixel a frame moves smoothly, and an edge between two texture pixels is a blend of both (with the
    /// default linear filter).
    /// </summary>
    public RectF SourceRect
    {
        get => _sourceRect ?? UnsetRects().Source;
        set
        {
            _sourceRect = value;
            PushSourceRect(value);
        }
    }

    /// <summary>
    /// ObjSprite2D_SetDestRect (and the same of the other kinds): where the picture is drawn, relative to
    /// the object's <c>Position</c> (x, y, width, height), in pixels for a 2D object and world units for a 3D one. Until it is
    /// set, as large as <see cref="SourceRect"/>, to the right and down from the position; one unit (0, 0, 1, 1) without a texture. On
    /// particle lists empty (all 0) until set: nothing is seen then.
    /// </summary>
    public RectF DestRect
    {
        get => _destRect ?? UnsetRects().Destination;
        set
        {
            _destRect = value;
            PushDestRect(value);
        }
    }

    /// <summary>
    /// ObjSprite2D_SetDestCenter: draws the picture centred on the object's position, at the size of <see cref="SourceRect"/>: set that
    /// first, if it is not the whole texture. On a <see cref="Sprite2D"/> and a <see cref="SpriteList2D"/> it follows the source rectangle
    /// from then on, a texture given later included; on the others it is worked out once, now.
    /// </summary>
    public void SetDestCenter()
    {
        if (PushDestCenter())
        {
            _destRect = null;
            return;
        }
        RectF source = SourceRect;
        DestRect = new RectF(-source.Width / 2, -source.Height / 2, source.Width, source.Height);
    }

    /// <summary>
    /// ObjSprite3D_SetSourceDestRect: shows the part <paramref name="rect"/> of the texture centred on the object's position, at its size
    /// (<see cref="SourceRect"/> then <see cref="SetDestCenter"/>).
    /// </summary>
    public void SetSourceDestRect(RectF rect)
    {
        SourceRect = rect;
        SetDestCenter();
    }

    // The rectangles the engine draws with when the script set none
    private protected virtual SpriteRects UnsetRects() => SpriteRects.Read(Handle);

    private protected abstract void PushSourceRect(RectF rect);
    private protected abstract void PushDestRect(RectF rect);

    // The engine's own ObjSprite2D_SetDestCenter, where there is one: false if not
    private protected virtual bool PushDestCenter() => false;
}
