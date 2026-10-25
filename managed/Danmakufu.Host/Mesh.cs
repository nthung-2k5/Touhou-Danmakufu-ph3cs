using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Managed wrapper over <c>ObjMesh</c> - a static 3D model loaded through Assimp (Graphics/
/// Mesh.hpp - glTF/.glb/.fbx/.obj/... but not Metasequoia .mqo, which is dropped). No per-mesh
/// texture setter (unlike <see cref="DanmakufuObject.SetTexture"/> on the primitive-backed
/// types) - each material bucket's texture comes from the model file itself.
/// </summary>
public sealed partial class Mesh : DanmakufuObject
{
    public Mesh() : base(Dnh_Mesh_Create()) { }

    /// <returns>true if the model loaded successfully.</returns>
    public bool Load(string path) => Dnh_Mesh_Load(Handle, path) != 0;
}
