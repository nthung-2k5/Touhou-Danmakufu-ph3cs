using System.Reflection;

namespace Danmakufu.Host.Tests;

/// <summary>
/// Each kind of object has only what it uses: a texture where a picture is drawn, rectangles where quads are, depth where the object
/// is drawn in 3D, sprite members on the stage objects drawn from a picture of their own. (Checked by reflection: nothing here runs
/// the natives.)
/// </summary>
public class ObjectHierarchyTests
{
    private static bool Has(Type type, string member) =>
        type.GetMember(member, BindingFlags.Public | BindingFlags.Instance).Length > 0;

    public static TheoryData<Type> Textured =>
        [typeof(Sprite2D), typeof(Sprite3D), typeof(SpriteList2D), typeof(Primitive2D), typeof(Primitive3D), typeof(ParticleList2D),
         typeof(ParticleList3D), typeof(Trajectory3D)];

    public static TheoryData<Type> Quads =>
        [typeof(Sprite2D), typeof(Sprite3D), typeof(SpriteList2D), typeof(ParticleList2D), typeof(ParticleList3D)];

    public static TheoryData<Type> Drawn3D =>
        [typeof(Sprite3D), typeof(Primitive3D), typeof(ParticleList3D), typeof(Trajectory3D), typeof(Mesh)];

    public static TheoryData<Type> Drawn2D =>
        [typeof(Sprite2D), typeof(SpriteList2D), typeof(Primitive2D), typeof(ParticleList2D), typeof(Text)];

    [Theory]
    [MemberData(nameof(Textured))]
    public void TexturedObjectsTakeATexture(Type type)
    {
        Assert.True(type.IsSubclassOf(typeof(TexturedObject)));
        Assert.True(Has(type, nameof(TexturedObject.SetTexture)));
        Assert.True(Has(type, nameof(TexturedObject.SetTextureFilter)));
    }

    [Theory]
    [InlineData(typeof(Text))]
    [InlineData(typeof(Mesh))]
    public void TextAndMeshesHaveNoTexture(Type type)
    {
        Assert.False(type.IsSubclassOf(typeof(TexturedObject)));
        Assert.False(Has(type, "SetTexture"));
        Assert.False(Has(type, "SetTextureFilter"));
    }

    [Theory]
    [MemberData(nameof(Quads))]
    public void QuadsHaveTheirRectangles(Type type)
    {
        Assert.True(type.IsSubclassOf(typeof(QuadObject)));
        foreach (string member in new[] { "SourceRect", "DestRect", "SetDestCenter", "SetSourceDestRect" })
            Assert.Equal(typeof(QuadObject), type.GetMember(member, BindingFlags.Public | BindingFlags.Instance).Single().DeclaringType);
    }

    [Theory]
    [MemberData(nameof(Drawn3D))]
    public void ObjectsDrawnIn3DHaveDepth(Type type)
    {
        foreach (string member in new[] { "ZWrite", "ZTest", "CullingMode" }) Assert.True(Has(type, member), $"{type.Name}.{member}");
    }

    [Theory]
    [MemberData(nameof(Drawn2D))]
    public void ObjectsDrawnIn2DHaveNoDepth(Type type)
    {
        foreach (string member in new[] { "ZWrite", "ZTest", "CullingMode" }) Assert.False(Has(type, member), $"{type.Name}.{member}");
    }

    [Fact]
    public void EveryDrawnObjectIsDisposable() => Assert.True(typeof(IDisposable).IsAssignableFrom(typeof(DanmakufuObject)));

    [Theory]
    [InlineData(typeof(Enemy), true)]
    [InlineData(typeof(Player), true)]
    [InlineData(typeof(Shot), false)]
    [InlineData(typeof(Item), false)]
    public void OnlyEnemiesAndThePlayerAreSprites(Type type, bool sprite)
    {
        Assert.Equal(sprite, type.IsSubclassOf(typeof(StgSpriteObject)));
        foreach (string member in new[] { "SetTexture", "SetSourceRect", "SetDestRect", "SetDestCenter", "Animate", "StopAnimating", "Anim" })
            Assert.Equal(sprite, Has(type, member));
    }
}
