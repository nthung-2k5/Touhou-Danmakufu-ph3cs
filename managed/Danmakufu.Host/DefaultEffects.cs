namespace Danmakufu.Host;

/// <summary>Port of script/default_system/Default_Effect.txt - the effects stage scripts commonly use.</summary>
public static class DefaultEffects
{
    /// <summary>
    /// TExplosionA: a white flash that grows and fades at (x, y). <paramref name="dAlpha"/> is how much brightness
    /// is lost per frame (of 255), <paramref name="dScale"/> how much it grows per frame. Add it as a task:
    /// <c>AddTask(DefaultEffects.ExplosionA(x, y, 10, 0.6f));</c>
    /// </summary>
    public static IEnumerable<Yield> ExplosionA(float x, float y, float dAlpha, float dScale)
    {
        var sprite = new Sprite2D { SourceRect = RectF.FromLTRB(1, 1, 63, 63) };
        sprite.SetTexture(StageFramework.DefaultSystemDirectory + "img/Default_Effect.png");
        sprite.Layer = RenderLayer.World;
        sprite.RenderPriority = 45;
        sprite.BlendMode = BlendMode.AddRgb;
        sprite.DestRect = new RectF(-31, -31, 62, 62);
        sprite.Position = new System.Numerics.Vector3(x, y, 0);

        float scale = 0;
        float alpha = 255;
        while (alpha > 0)
        {
            byte c = (byte)Math.Clamp(alpha, 0, 255);
            sprite.Color = new Rgb(c, c, c);
            sprite.Scale = new System.Numerics.Vector3(scale, scale, 1);

            scale += dScale;
            alpha -= dAlpha;
            yield return Wait.Frame;
        }
        sprite.Delete();
    }
}
