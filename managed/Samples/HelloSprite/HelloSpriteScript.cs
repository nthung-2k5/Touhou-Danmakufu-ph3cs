using System.Numerics;
using Danmakufu.Host;

namespace HelloSprite;

/// <summary>
/// End-to-end proof of the scripting pipeline: hostfxr loads Danmakufu.Host.dll, which loads this
/// assembly into its own AssemblyLoadContext, which the Scheduler drives one frame at a time.
/// MainLoop orbits its own sprite directly and spawns a second, independently-orbiting sprite as
/// a separate task via <see cref="AddTask"/> partway through - proving both the per-frame
/// coroutine scheduling and that a task spawned mid-run joins the FIFO order on the NEXT frame
/// (see TaskManager), matching original Danmakufu's task-spawning behavior rather than
/// "catching up" within the same frame.
/// </summary>
[Script(ScriptType.Single, Title = "HelloSprite", Text = "Orbiting sprites: the managed scripting proof of concept.", Stage = false)]
public sealed class HelloSpriteScript : DanmakufuScript
{
    public override IEnumerable<object?> MainLoop()
    {
        var sprite = new Sprite2D
        {
            SourceRect = new RectF(0, 0, 64, 64),
            DestRect = new RectF(-32, -32, 64, 64),
        };
        sprite.SetTexture("data/HelloSprite.png");

        int frame = 0;
        float angleDegrees = 0f;
        const float radius = 64f;

        while (true)
        {
            // 90 frames in, spawn a second, independently-orbiting sprite as its own task -
            // Orbit()'s IEnumerator is created once by AddTask/TaskManager.Add and kept alive
            // across every subsequent Tick(), so its own `angleDegrees` local persists exactly
            // like MainLoop's own - it starts running next frame (91), never this one.
            if (frame == 90)
            {
                var second = new Sprite2D { SourceRect = sprite.SourceRect, DestRect = sprite.DestRect };
                second.SetTexture("data/HelloSprite.png");
                AddTask(Orbit(second, radius: 96f, degreesPerFrame: -2f));
            }

            angleDegrees = (angleDegrees + 1f) % 360f;
            OrbitPosition(angleDegrees, radius, out Vector3 position);
            sprite.Position = position;
            sprite.AngleZ = angleDegrees;

            frame++;
            yield return null;
        }
        // ReSharper disable once IteratorNeverReturns - intentional: the script runs until
        // DotNetHost::unloadScript() (or the process exits), matching a real Danmakufu
        // @MainLoop that never falls through.
    }

    /// <summary>A standalone task: orbits <paramref name="sprite"/> around the screen center forever at the given radius/speed.</summary>
    private static IEnumerable<object?> Orbit(Sprite2D sprite, float radius, float degreesPerFrame)
    {
        float angleDegrees = 0f;
        while (true)
        {
            angleDegrees = (angleDegrees + degreesPerFrame) % 360f;
            OrbitPosition(angleDegrees, radius, out Vector3 position);
            sprite.Position = position;
            sprite.AngleZ = angleDegrees;

            yield return null;
        }
    }

    private static void OrbitPosition(float angleDegrees, float radius, out Vector3 position)
    {
        const float centerX = 240f;
        const float centerY = 240f;
        float radians = angleDegrees * MathF.PI / 180f;
        position = new Vector3(centerX + MathF.Cos(radians) * radius, centerY + MathF.Sin(radians) * radius, 0f);
    }
}
