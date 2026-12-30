namespace Danmakufu.Host;

/// <summary>What a held transition picture covers (<see cref="Transition.Hold"/>).</summary>
public enum TransitionArea
{
    /// <summary>The whole screen.</summary>
    Screen,

    /// <summary>Only the stage frame, where it is when the picture is taken: what is around it, a package's <see cref="Hud"/> say, stays live.</summary>
    Frame,
}

/// <summary>
/// Scene transitions (the old <c>RenderSceneToTransitionTexture</c>): the picture on screen is kept, to be drawn over what comes next
/// and faded away.
/// </summary>
/// <example>
/// <code>
/// Transition.Capture();                 // the screen as it is
/// Transition.Hold();                    // it stays while the next screen is built
/// yield return Wait.Frames(2);
/// Transition.Release(fadeFrames: 30);   // and fades away
/// </code>
/// </example>
public static class Transition
{
    /// <summary>The name of the kept picture, for <see cref="TexturedObject.SetTexture"/> (GetTransitionRenderTargetName).</summary>
    public const string Texture = "__SCENE_TRANSITION__";

    /// <summary>Keeps the picture on screen: the last one drawn. What is made before the next one is drawn is not in it.</summary>
    public static void Capture() => Dnh_Graphics_CaptureTransition();

    /// <summary>
    /// Captures the last drawn frame and holds it at full opacity in the engine's transition overlay until
    /// <see cref="Release"/> is called. Survives stage teardowns so loading or priming the next stage never flashes black.
    /// A picture already held is kept: <see cref="TransitionArea.Screen"/> then widens it, <see cref="TransitionArea.Frame"/> does not narrow it.
    /// </summary>
    public static void Hold(TransitionArea area = TransitionArea.Screen) => Dnh_Graphics_HoldTransition((int)area);

    /// <summary>Begins fading a held transition out over <paramref name="fadeFrames"/> frames (&lt;= 0 clears immediately).</summary>
    public static void Release(int fadeFrames = 16) => Dnh_Graphics_ReleaseTransition(fadeFrames);

    /// <summary>Immediately clears any held or fading engine transition overlay.</summary>
    public static void Clear() => Dnh_Graphics_ClearTransition();

    /// <summary>
    /// Captures now, and returns a routine that fades the picture out over whatever replaces it, taking <paramref name="alphaStep"/>
    /// from its alpha every frame (16: a quarter of a second). Call it as the next scene starts, in the same frame:
    /// <c>AddTask(Transition.FadeOut());</c>. The picture is only removed by running the routine.
    /// </summary>
    public static IEnumerable<Yield> FadeOut(int alphaStep = 16)
    {
        // Not part of the iterator: it has to happen now, not when the task first runs
        Capture();

        (int width, int height) = GameSystem.RenderSize;
        var picture = new Sprite2D { DrawLayer = Layers.Default.Transition };
        picture.SetTexture(Texture);
        picture.SourceRect = new RectF(0, 0, width, height);
        picture.DestRect = new RectF(0, 0, width, height);
        return Fade(picture, Math.Max(alphaStep, 1));
    }

    private static IEnumerable<Yield> Fade(Sprite2D picture, int alphaStep)
    {
        using Sprite2D shown = picture;
        for (int alpha = 255; alpha > 0; alpha -= alphaStep)
        {
            shown.Alpha = alpha;
            yield return Wait.Frame;
        }
    }
}
