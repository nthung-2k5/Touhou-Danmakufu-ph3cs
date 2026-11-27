using System.Numerics;
using Danmakufu.Host;

namespace HelloSprite;

/// <summary>
/// The smallest script that shows something: its main loop orbits a sprite, and partway through it starts a second task that
/// orbits a second sprite the other way for a while. A task started mid-run first runs on the NEXT frame, like in the original Danmakufu.
/// </summary>
[Script(ScriptType.Single, Title = "HelloSprite (C#)", Text = "Orbiting sprites: the C# scripting proof of concept.", Stage = false)]
public sealed class HelloSpriteScript : DanmakufuScript
{
    private const float CenterX = 240, CenterY = 240;

    private static Vector3 OrbitPosition(float degrees, float radius)
    {
        var (sin, cos) = MathDeg.SinCos(degrees);
        return new Vector3(CenterX + cos * radius, CenterY + sin * radius, 0);
    }

    private Sprite2D NewSprite()
    {
        var sprite = new Sprite2D { SourceRect = new RectF(0, 0, 64, 64), DestRect = new RectF(-32, -32, 64, 64) };
        sprite.SetTexture(ScriptDirectory + "HelloSprite.png");
        return sprite;
    }

    // A standalone task: orbits a sprite of its own around the screen centre for the given number of frames. `using` deletes the sprite
    // when the task ends - and also if the task is stopped early (CloseScript), as the task's pending using runs then too.
    private IEnumerable<Yield> Orbit(float radius, float degreesPerFrame, int frames)
    {
        using Sprite2D sprite = NewSprite();
        float angle = 0;
        for (int i = 0; i < frames; i++)
        {
            angle = (angle + degreesPerFrame) % 360;
            sprite.Position = OrbitPosition(angle, radius);
            sprite.AngleZ = angle;
            yield return Wait.Frame;
        }
    }

    public override IEnumerable<Yield> MainLoop()
    {
        // Load the picture in the background first: the game keeps running while it decodes, and the sprites below find it ready
        Texture.PreloadAsync(ScriptDirectory + "HelloSprite.png");
        yield return Wait.Until(() => Texture.Pending == 0);

        Sprite2D sprite = NewSprite();
        int frame = 0;
        float angle = 0;

        while (true)
        {
            // 90 frames in, a second sprite orbits as a task of its own (it starts moving on frame 91) and disappears 150 frames later
            if (frame == 90) AddTask(Orbit(96, -2, 150));

            angle = (angle + 1) % 360;
            sprite.Position = OrbitPosition(angle, 64);
            sprite.AngleZ = angle;

            frame++;
            yield return Wait.Frame;
        }
    }
}
