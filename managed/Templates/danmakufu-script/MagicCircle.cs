using System.Numerics;
using Danmakufu.Host;

namespace MyScript;

/// <summary>
/// A spell card's magic circle: a rotating ring of runes around the boss that shrinks with the timer; on a capture it drifts to the
/// player and fades out. (A port of the original's script/default_system/Default_System_MagicCircle.txt, whose picture and sounds it
/// uses.) The engine draws none itself: this file belongs to the script, to change or to leave out.
/// </summary>
/// <remarks>
/// A boss step starts it in its <c>Initialize</c>, and waits for it before it closes, or the end of the animation would be cut off:
/// <code>
/// _circle = AddTask(MagicCircle.Run(Scene));
/// ...
/// yield return Wait.Until(() => _circle.IsDone);
/// CloseScript();
/// </code>
/// </remarks>
public static class MagicCircle
{
    private const string Dir = "script/default_system/";
    private const int VertexCount = 64; // odd vertices: the outer edge, even: the inner edge
    private const float MaxRadius = 256 * 1.2f;

    private const int Failed = 1;
    private const int Success = 2;

    /// <summary>
    /// The circle of the step <paramref name="scene"/> is playing: waits until it is a spell card, and ends with the animation (or with
    /// the step, if it never was one).
    /// </summary>
    public static IEnumerable<Yield> Run(BossScene scene)
    {
        int typeEnd = 0;
        void OnGained(long score) => typeEnd = Success;
        void OnStepEnded()
        {
            if (typeEnd == 0) typeEnd = Failed; // the spell card was not captured
        }
        scene.SpellGained += OnGained;
        scene.StepEnded += OnStepEnded;
        void Disconnect()
        {
            scene.SpellGained -= OnGained;
            scene.StepEnded -= OnStepEnded;
        }

        while (typeEnd == 0 && !scene.IsSpell) yield return Wait.Frame;
        if (typeEnd != 0)
        {
            Disconnect();
            yield break;
        }

        var radius = new float[VertexCount];

        var obj = new Primitive2D
        {
            PrimitiveType = PrimitiveType.TriangleStrip,
            BlendMode = BlendMode.AddRgb,
            DrawLayer = Layers.Default.MagicCircle,
        };
        obj.SetTexture(Dir + "img/Default_MagicCircle.png");
        obj.VertexCount = VertexCount;
        for (int i = 0; i < VertexCount / 2; i++)
        {
            float left = i * 128;
            obj.SetVertexUVT(i * 2, left, 0);
            obj.SetVertexUVT(i * 2 + 1, left, 64);
        }

        float timerOrg = Math.Max(scene.OriginalTimerFrames, 1);
        bool lastSpell = scene.IsLastSpell;

        float cx = 0, cy = 0;
        float alpha = 0;
        int frame = 0;
        float angleRender = 0;

        void UpdateVertex()
        {
            obj.Color = lastSpell
                ? new Rgb((byte)(255 * alpha), (byte)(192 * alpha), (byte)(192 * alpha))
                : new Rgb((byte)(192 * alpha), (byte)(192 * alpha), (byte)(255 * alpha));
            obj.Position = new Vector2(cx, cy);
            obj.AngleZ = angleRender;
        }

        void SetVertices()
        {
            for (int i = 0; i < VertexCount / 2; i++)
            {
                int index = i * 2;
                float angle = 360f / (VertexCount / 2 - 1) * i;
                float c = (float)Deg.Cos(angle), s = (float)Deg.Sin(angle);
                obj.SetVertexPosition(index, radius[index] * c, radius[index] * s, 0);
                obj.SetVertexPosition(index + 1, radius[index + 1] * c, radius[index + 1] * s, 0);
            }
        }

        Sound.PlaySe(Dir + "se/seUseSpellCard.wav");

        while (typeEnd == 0)
        {
            Enemy? boss = scene.PrimaryBoss;
            if (boss is not null)
            {
                cx = boss.X;
                cy = boss.Y;
            }

            alpha = Math.Min(alpha + 1f / 120, 1);
            angleRender += 360f / VertexCount / 4;

            float rRate = scene.TimerFrames / timerOrg;
            bool miss = scene.ShootdownCount > 0 || scene.BombCount > 0;

            for (int i = 0; i < VertexCount / 2; i++)
            {
                int index = i * 2;
                float angle = 360f / (VertexCount / 2 - 1) * i;
                float c = (float)Deg.Cos(angle), s = (float)Deg.Sin(angle);
                obj.SetVertexPosition(index, radius[index] * c, radius[index] * s, 0);
                obj.SetVertexPosition(index + 1, radius[index + 1] * c, radius[index + 1] * s, 0);

                // The circle grows: the outer edge at once, the inner edge a little later
                radius[index] += (MaxRadius * rRate - radius[index]) / 16;
                if (frame > 45)
                {
                    float rRateIn = rRate - (miss ? 0.04f : 0.08f);
                    if (rRateIn < 0) rRateIn = 0;
                    radius[index + 1] += (MaxRadius * rRateIn - radius[index + 1]) / 64;
                }
            }

            UpdateVertex();
            frame++;
            yield return Wait.Frame;
        }

        Disconnect();

        if (typeEnd == Failed)
        {
            obj.Delete();
            yield break;
        }

        // Captured: the circle swings over to the player and dissolves
        Sound.PlaySe(Dir + "se/seGetSpellCardBonus.wav");

        float rate = 1f;
        frame = 0;
        alpha = 1;
        Player player = Player.Current!;
        for (int n = 0; n < 105; n++)
        {
            angleRender += 360f / VertexCount / 4;
            cx += (player.X - cx) / 16;
            cy += (player.Y - cy) / 16;
            if (frame >= 45) alpha = Math.Max(alpha - 1f / 45, 0);

            SetVertices();

            for (int i = 0; i < VertexCount / 2; i++)
            {
                int index = i * 2;
                float angle = 360f / (VertexCount / 2 - 1) * i;

                float drOut, drIn;
                if (frame <= 45)
                {
                    drOut = (MaxRadius - radius[index]) / 8;
                    drIn = (MaxRadius * 0.92f - radius[index + 1]) / 8;
                }
                else
                {
                    cx = player.X;
                    cy = player.Y;

                    rate -= 1f / 60;
                    float rateOut = rate * (float)Deg.Sin(angle % 60);
                    drOut = (MaxRadius * rateOut - radius[index]) / 16;

                    float rateIn = Math.Max(rate * (float)Deg.Sin(angle % 60) - 0.08f, 0);
                    drIn = (MaxRadius * rateIn - radius[index + 1]) / 16;
                }
                radius[index] += drOut;
                radius[index + 1] += drIn;
            }

            UpdateVertex();
            frame++;
            yield return Wait.Frame;
        }

        obj.Delete();
    }
}
