using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// A 3D model (the old <c>ObjMesh_*</c> functions), loaded from glTF (.gltf, .glb), FBX, OBJ and the other formats Assimp reads;
/// Metasequoia .mqo files are not read (convert them, for example with the engine's <c>tools/mqo2obj.py</c>). Its textures come from
/// the model file, so <see cref="DanmakufuObject.SetTexture"/> does nothing on a mesh.
/// </summary>
public sealed partial class Mesh : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    /// <summary>ObjMesh_Create: makes an empty mesh; load a model into it.</summary>
    public Mesh() : base(Dnh_Mesh_Create()) => ZWrite = ZTest = true; // (as the engine makes it)

    /// <returns>true if the model loaded successfully.</returns>
    public bool Load(string path) => Dnh_Mesh_Load(Handle, path) != 0;

    /// <summary>Loads a model now and keeps it, so that the mesh that asks for it later does not stall a frame. False if it cannot.</summary>
    public static bool Preload(string path) => Dnh_Mesh_Preload(path) != 0;

    /// <summary>ObjMesh_SetCoordinate2D: placed like a sprite - pixels of its layer, y down - instead of in the 3D world. False at first.</summary>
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
