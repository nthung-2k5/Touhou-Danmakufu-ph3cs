using System.Numerics;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class PlacementTests
{
    private static readonly Type[] DrawnKinds = typeof(DanmakufuObject).Assembly.GetTypes()
        .Where(t => t.IsSubclassOf(typeof(DanmakufuObject)) && !t.IsAbstract).ToArray();

    [Fact]
    public void Every_drawn_kind_is_placed_in_2D_or_in_3D_never_both()
    {
        Assert.NotEmpty(DrawnKinds);
        foreach (Type kind in DrawnKinds)
        {
            bool flat = typeof(IObject2D).IsAssignableFrom(kind), deep = typeof(IObject3D).IsAssignableFrom(kind);
            Assert.True(flat ^ deep, $"{kind.Name} must be exactly one of IObject2D and IObject3D");
        }
    }

    [Theory]
    [InlineData(typeof(Sprite2D), typeof(Vector2))]
    [InlineData(typeof(SpriteList2D), typeof(Vector2))]
    [InlineData(typeof(Primitive2D), typeof(Vector2))]
    [InlineData(typeof(Text), typeof(Vector2))]
    [InlineData(typeof(ParticleList2D), typeof(Vector2))]
    [InlineData(typeof(Sprite3D), typeof(Vector3))]
    [InlineData(typeof(Primitive3D), typeof(Vector3))]
    [InlineData(typeof(Mesh), typeof(Vector3))]
    [InlineData(typeof(Trajectory3D), typeof(Vector3))]
    [InlineData(typeof(ParticleList3D), typeof(Vector3))]
    public void Position_and_scale_have_the_kinds_own_dimensions(Type kind, Type vector)
    {
        Assert.Equal(vector, kind.GetProperty("Position")!.PropertyType);
        Assert.Equal(vector, kind.GetProperty("Scale")!.PropertyType);
    }

    [Fact]
    public void The_base_has_no_position_of_its_own() =>
        Assert.Null(typeof(DanmakufuObject).GetProperty("Position"));
}
