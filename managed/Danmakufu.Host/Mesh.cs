using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Managed wrapper over <c>ObjMesh</c> - a static 3D model loaded through Assimp (Graphics/
/// Mesh.hpp - glTF/.glb/.fbx/.obj/... but not Metasequoia .mqo, which is dropped). No per-mesh
/// texture setter (unlike <see cref="DanmakufuObject.SetTexture"/> on the primitive-backed
/// types) - each material bucket's texture comes from the model file itself.
/// </summary>
public sealed partial class Mesh : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    public Mesh() : base(Dnh_Mesh_Create()) { }

    /// <returns>true if the model loaded successfully.</returns>
    public bool Load(string path) => Dnh_Mesh_Load(Handle, path) != 0;

    /// <summary>Loads a model now and keeps it, so that the mesh that asks for it later does not stall a frame. False if it cannot.</summary>
    public static bool Preload(string path) => Dnh_Mesh_Preload(path) != 0;

    /// <summary>ObjMesh_SetCoordinate2D: placed like a sprite - pixels of its layer, y down - instead of in the 3D world.</summary>
    public bool Coordinate2D
    {
        get;
        set
        {
            field = value;
            Dnh_Mesh_SetCoordinate2D(Handle, value ? 1 : 0);
        }
    }
}
