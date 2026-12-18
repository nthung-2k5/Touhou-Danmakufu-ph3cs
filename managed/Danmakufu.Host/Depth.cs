namespace Danmakufu.Host;

// The depth settings belong to the objects drawn in 3D: Sprite3D, Primitive3D, ParticleList3D, Trajectory3D and Mesh. 2D objects are
// drawn without depth, so they have none. The five do not share a base class between them and DanmakufuObject (Sprite3D is a quad
// like Sprite2D, Primitive3D a primitive like Primitive2D ...), so the values are kept here and each of them makes them public.
public abstract partial class DanmakufuObject
{
    private protected bool ZWriteValue
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetZWrite(Handle, value ? 1 : 0);
        }
    }

    private protected bool ZTestValue
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetZTest(Handle, value ? 1 : 0);
        }
    }

    private protected CullMode CullingModeValue
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetCullingMode(Handle, (int)value);
        }
    } = CullMode.None;
}

public sealed partial class Sprite3D
{
    /// <summary>ObjRender_SetZWrite: whether the sprite writes its depth, so that 3D objects drawn later hide behind it. False at first.</summary>
    public bool ZWrite { get => ZWriteValue; set => ZWriteValue = value; }

    /// <summary>ObjRender_SetZTest: whether the sprite is hidden behind 3D objects drawn before it that wrote their depth. True at first.</summary>
    public bool ZTest { get => ZTestValue; set => ZTestValue = value; }

    /// <summary>ObjRender_SetCullingMode: which side of the quad is not drawn. <see cref="CullMode.None"/> at first.</summary>
    public CullMode CullingMode { get => CullingModeValue; set => CullingModeValue = value; }
}

public sealed partial class Primitive3D
{
    /// <summary>ObjRender_SetZWrite: whether the primitive writes its depth, so that 3D objects drawn later hide behind it. False at first.</summary>
    public bool ZWrite { get => ZWriteValue; set => ZWriteValue = value; }

    /// <summary>ObjRender_SetZTest: whether the primitive is hidden behind 3D objects drawn before it that wrote their depth. True at first.</summary>
    public bool ZTest { get => ZTestValue; set => ZTestValue = value; }

    /// <summary>ObjRender_SetCullingMode: which sides of its triangles are not drawn. <see cref="CullMode.None"/> at first.</summary>
    public CullMode CullingMode { get => CullingModeValue; set => CullingModeValue = value; }
}

public sealed partial class ParticleList3D
{
    /// <summary>ObjRender_SetZWrite: whether the particles write their depth, so that 3D objects drawn later hide behind them. False at first.</summary>
    public bool ZWrite { get => ZWriteValue; set => ZWriteValue = value; }

    /// <summary>ObjRender_SetZTest: whether the particles are hidden behind 3D objects drawn before them that wrote their depth. True at first.</summary>
    public bool ZTest { get => ZTestValue; set => ZTestValue = value; }

    /// <summary>ObjRender_SetCullingMode: which side of each particle's quad is not drawn. <see cref="CullMode.None"/> at first.</summary>
    public CullMode CullingMode { get => CullingModeValue; set => CullingModeValue = value; }
}

public sealed partial class Trajectory3D
{
    /// <summary>ObjRender_SetZWrite: whether the ribbon writes its depth, so that 3D objects drawn later hide behind it. False at first.</summary>
    public bool ZWrite { get => ZWriteValue; set => ZWriteValue = value; }

    /// <summary>ObjRender_SetZTest: whether the ribbon is hidden behind 3D objects drawn before it that wrote their depth. False at first.</summary>
    public bool ZTest { get => ZTestValue; set => ZTestValue = value; }

    /// <summary>ObjRender_SetCullingMode: which side of the ribbon is not drawn. <see cref="CullMode.None"/> at first.</summary>
    public CullMode CullingMode { get => CullingModeValue; set => CullingModeValue = value; }
}

public sealed partial class Mesh
{
    /// <summary>ObjRender_SetZWrite: whether the model writes its depth, so that 3D objects drawn later hide behind it. True at first.</summary>
    public bool ZWrite { get => ZWriteValue; set => ZWriteValue = value; }

    /// <summary>ObjRender_SetZTest: whether the model is hidden behind 3D objects drawn before it that wrote their depth. True at first.</summary>
    public bool ZTest { get => ZTestValue; set => ZTestValue = value; }

    /// <summary>ObjRender_SetCullingMode: which sides of its triangles are not drawn. <see cref="CullMode.None"/> at first.</summary>
    public CullMode CullingMode { get => CullingModeValue; set => CullingModeValue = value; }
}
