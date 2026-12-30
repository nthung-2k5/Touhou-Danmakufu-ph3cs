using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// A 3D model (the old <c>ObjMesh_*</c> functions), loaded from glTF (.gltf, .glb), FBX, OBJ and the other formats Assimp reads;
/// Metasequoia .mqo files are not read (convert them, for example with the engine's <c>tools/mqo2obj.py</c>). Its textures come from
/// the model file, so it has no <c>SetTexture</c>.
/// </summary>
/// <example>
/// <code>
/// var temple = new Mesh { Position = new(0, 0, 300), Scale = new(10, 10, 10), DrawLayer = Layers.Default.Background };
/// if (!temple.Load(ScriptDirectory + "temple.glb")) temple.Delete();   // the reason is in the log
/// </code>
/// </example>
public sealed partial class Mesh : DanmakufuObject
{
    /// <summary>ObjMesh_Create: makes an empty mesh; load a model into it.</summary>
    public Mesh() : base(Dnh_Mesh_Create()) => ZWrite = ZTest = true; // (as the engine makes it)

    /// <returns>true if the model loaded successfully.</returns>
    public bool Load(string path) => Dnh_Mesh_Load(Handle, path) != 0;

    /// <summary>Loads a model now and keeps it, so that the mesh that asks for it later does not stall a frame. False if it cannot.</summary>
    public static bool Preload(string path) => Dnh_Mesh_Preload(path) != 0;

    /// <summary>
    /// Starts loading a model in the background: it is read, and its pictures are decoded, on a worker thread, so the game keeps running.
    /// Wait for the load that is returned before using the model (a <see cref="Load"/> of it earlier still works, but its frame waits for
    /// the file); it also says whether the model could be loaded. Asking for a model that is already loaded or on its way is harmless.
    /// </summary>
    public static AssetLoad PreloadAsync(string path)
    {
        Dnh_Mesh_PreloadAsync(path);
        return new AssetLoad(path, Dnh_Mesh_PreloadState);
    }

    /// <summary>
    /// Lets go of a model kept by <see cref="Preload"/>, <see cref="PreloadAsync"/> or <see cref="Load"/>. The meshes that show it stay as
    /// they are.
    /// </summary>
    public static void Unload(string path) => Dnh_Mesh_Unload(path);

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
