using System.Numerics;

namespace Danmakufu.Host;

/// <summary>
/// The default stage background (script/default_system/Default_Background_IceMountain.txt): three copies of a mountain
/// range scrolling towards the camera through fog, seen from a 3D camera. During a spell card the mountains disappear
/// after a moment and two scrolling textures take over. Everything lives in the frame's draw layers from "background" to
/// "background.top" (<see cref="Band"/>), which is what a script applying an effect to "the background" renders into a texture.
/// </summary>
/// <example>
/// <code>
/// AddTask(IceMountainBackground.Run());   // draws the background as long as the task runs
/// </code>
/// </example>
public static class IceMountainBackground
{
    /// <summary>The draw layers a script treats as "the background" (the original's priorities 20-28).</summary>
    public static LayerRange Band => LayerRange.Between("background", "background.top");

    /// <summary>The spell card pictures, over the mountains and inside the band (the original: priority 0.21).</summary>
    public const string SpellLayer = "icemountain.spell"; // (Layers defines it)

    private const string Dir = StageFramework.DefaultSystemDirectory + "img/";

    private const float TileLength = 1000;

    /// <summary>Draws the scrolling background for as long as the task that runs it lives: <c>AddTask(IceMountainBackground.Run());</c>.</summary>
    public static IEnumerable<Yield> Run()
    {
        // The camera looks at the range from above and slightly behind, down its length; the fog hides where it ends
        Camera.Set(Vector3.Zero, radius: 550, elevationDegrees: 35, azimuthDegrees: 90);
        Fog.Set(0, 1000, 32, 32, 32);

        var mountains = new List<Mesh>();
        var z = new float[3];
        for (int i = 0; i < 3; i++)
        {
            var mesh = new Mesh { DrawLayer = Layers.Default.Background, ZWrite = true, ZTest = true };
            mesh.Load(Dir + "Default_Background_IceMountain.obj");
            mesh.SetShader("builtin:unlit3d"); // plain textured, no lighting - just the fog
            mountains.Add(mesh);
            z[i] = (i - 1) * TileLength;
        }

        (Sprite2D spellA, Sprite2D spellB) = CreateSpellSprites();
        float u2 = 0, v2 = 0, v1 = 0;
        float speedU2 = (float)Stage.Rand(0.25, 1);
        float speedV2 = (float)Stage.Rand(0.25, 1);
        int alpha = 0;
        int invisibleFrames = 0;

        while (true)
        {
            bool spell = BossScene.Current is { IsActive: true, IsSpell: true };

            // --- the mountains: scroll, and leave during a spell card ---
            invisibleFrames = spell ? invisibleFrames + 1 : 0;
            bool visible = !(spell && invisibleFrames >= 60);
            for (int i = 0; i < 3; i++)
            {
                mountains[i].Visible = visible;
                mountains[i].Position = new Vector3(0, 0, z[i]);
                z[i]++;
                if (z[i] > TileLength) z[i] -= 3 * TileLength;
            }

            // --- the spell card's textures, fading in ---
            alpha = spell ? alpha + 4 : 0;
            int shown = Math.Min(alpha, 255);

            // The first scrolls down; the second drifts about
            v1 -= 1;
            if (v1 < 256) v1 += 256;
            u2 += speedU2;
            if ((speedU2 > 0 && u2 > 256) || (speedU2 < 0 && u2 < -256))
            {
                u2 = 0;
                speedU2 = (float)Stage.Rand(0.25, 1);
                if (Stage.Rand(0, 1) < 0.5) speedU2 = -speedU2;
            }
            v2 += speedV2;
            if ((speedV2 > 0 && v2 > 256) || (speedV2 < 0 && v2 < -256))
            {
                v2 = 0;
                speedV2 = (float)Stage.Rand(0.25, 1);
                if (Stage.Rand(0, 1) < 0.5) speedV2 = -speedV2;
            }

            spellA.Alpha = shown;
            spellA.Visible = shown > 0;
            spellA.SourceRect = RectF.FromLTRB(0, v1, 255, v1 + 255);

            spellB.Color = new Rgb((byte)shown, (byte)shown, (byte)shown);
            spellB.Visible = shown > 0;
            spellB.SourceRect = RectF.FromLTRB(u2, v2, u2 + 255, v2 + 255);

            yield return Wait.Frame;
        }
    }

    private static (Sprite2D, Sprite2D) CreateSpellSprites()
    {
        Sprite2D Make(string file, BlendMode blend)
        {
            var sprite = new Sprite2D
            {
                DrawLayer = SpellLayer,
                BlendMode = blend,
                DestRect = RectF.FromLTRB(0, 0, 384, 448),
                Visible = false,
            };
            sprite.SetTexture(Dir + file);
            return sprite;
        }

        return (Make("Default_Background_IceMountain_Spell01.png", BlendMode.Alpha),
                Make("Default_Background_IceMountain_Spell02.png", BlendMode.AddRgb));
    }
}
