using System.Numerics;
using Danmakufu.Host;

namespace Samples;

/// <summary>SampleE01: the SampleA03 ring attack with a motion blur over the whole playfield (render-to-texture).</summary>
[Script(
    ScriptType.Single,
    Title = "SampleE01",
    Text = "SampleE01：モーションブラー",
    Background = "script/default_system/Default_Background_IceMountain.txt")]
public sealed class SampleE01 : SampleBoss
{
    private int _frame;
    private Player _player = null!;

    protected override float RestY => 120;

    public override void Initialize()
    {
        _player = Player.Current!;
        base.Initialize();
        AddTask(MotionBlur());
    }

    protected override void Attack(float ex, float ey)
    {
        if (_frame == 180)
        {
            for (int angle = 0; angle < 360; angle += 15)
            {
                Shot? shot = Shot.CreateA2(ex, ey, 5, angle, -0.10f, 1, DS.RICE_S_BLUE, 30);
                shot?.AddPattern(60, speed: 3, angle: 0, acceleration: 0, maxSpeed: 3, angularVelocity: 0, relativeTo: _player);
            }
            _frame = 0;
        }
        _frame++;
    }

    // TMotionBlur: the playfield is drawn into one of two textures, the previous frame's texture is drawn over it
    // half transparent, and the result is what the player sees.
    private IEnumerable<object?> MotionBlur()
    {
        string[] renderTexture = [RenderTexture.Reserved(0), RenderTexture.Reserved(1)];

        // The playfield itself is replaced by the textured sprite below, so hide the normal drawing
        // (everything in the world layer: the old priorities 20-79)
        RenderTexture.SetSubLayersVisible(RenderLayer.World, 0, 99, false);

        // Shows the current frame
        var currentFrame = new Sprite2D { Layer = RenderLayer.Stage, SubLayer = 5 };

        // The previous frame, drawn into the current one - never drawn directly
        var oldFrame = new Sprite2D { Alpha = 224, Visible = false }; // the alpha is the strength of the blur

        RectF playfield = Stage.Frame;

        int frame = 0;
        while (Boss.Life > 0)
        {
            string currentTexture = renderTexture[frame % 2];

            // The whole playfield into the texture
            RenderTexture.Render(currentTexture, RenderLayer.World, 0, 99, clear: true);

            if (frame >= 1)
            {
                // Previous frame over it, half transparent (nothing to draw on frame 0)
                oldFrame.SetTexture(renderTexture[(frame - 1) % 2]);
                oldFrame.SourceRect = playfield;
                oldFrame.DestRect = playfield;
                RenderTexture.RenderObject(currentTexture, oldFrame, clear: false);
            }

            currentFrame.SetTexture(currentTexture);
            currentFrame.SourceRect = playfield;
            currentFrame.DestRect = playfield;

            frame++;
            yield return null;
        }

        currentFrame.Delete();
        oldFrame.Delete();
        RenderTexture.ClearHiddenSubLayers();
    }
}

/// <summary>SampleE02: a wavering distortion of the background around the boss (render-to-texture + textured meshes).</summary>
[Script(
    ScriptType.Single,
    Title = "SampleE02",
    Text = "SampleE02：ボス周囲のゆらぎエフェクト",
    Background = "script/default_system/Default_Background_IceMountain.txt")]
public sealed class SampleE02 : SampleBoss
{
    private int _frame;
    private Player _player = null!;

    protected override float RestY => 120;

    public override void Initialize()
    {
        _player = Player.Current!;
        base.Initialize();
        AddTask(WaveCircle());
    }

    protected override void Attack(float ex, float ey)
    {
        if (_frame == 90)
        {
            // Wander to a random spot
            Boss.MoveTo((float)Stage.Rand(192 - 100, 192 + 100), (float)Stage.Rand(50, 200), 60);
        }

        if (_frame == 180)
        {
            for (int angle = 0; angle < 360; angle += 15)
            {
                Shot? shot = Shot.CreateA2(ex, ey, 5, angle, -0.10f, 1, DS.RICE_S_BLUE, 30);
                shot?.AddPattern(60, speed: 3, angle: 0, acceleration: 0, maxSpeed: 3, angularVelocity: 0, relativeTo: _player);
            }
            _frame = 0;
        }
        _frame++;
    }

    // TWaveCircle
    private IEnumerable<object?> WaveCircle()
    {
        string renderTexture = RenderTexture.Reserved(0);

        const float baseEffectRadius = 144; // the effect's usual radius
        const float outerFluct = 16; // how far the radius swings
        const int circleVertexCount = 16; // corners of the circle
        const int innerCircleCount = 4; // rings inside the circle

        // The background band, which the effect is applied to
        int bandMin = IceMountainBackground.BandMin;
        int bandMax = IceMountainBackground.BandMax;

        // Only the background is distorted and it is redrawn by the effect meshes, so the normal drawing of the band is off
        RenderTexture.SetSubLayersVisible(RenderLayer.World, bandMin, bandMax, false);

        RectF playfield = Stage.Frame;
        float frameLeft = playfield.X;
        float frameTop = playfield.Y;
        float frameRight = frameLeft + playfield.Width;
        float frameBottom = frameTop + playfield.Height;

        // Round shadow (inside the band, so it is part of what gets distorted)
        var shadow = new Sprite2D { Layer = RenderLayer.World, SubLayer = bandMax - 3 };
        shadow.SetTexture(ScriptDirectory + "Effect02.png");
        shadow.BlendMode = BlendMode.Multiply;
        shadow.SourceRect = RectF.FromLTRB(1, 1, 255, 255);
        shadow.SetDestCenter();
        shadow.Scale = new Vector3(1.2f, 1.2f, 0);

        // Meshes drawn just above the band: the wavering inside of the circle, the area from the circle to the
        // enclosing rectangle, and the four rectangles outside of that
        const int effectLayer = 9;

        var innerCircle = new Primitive2D { Layer = RenderLayer.World, SubLayer = effectLayer };
        innerCircle.SetTexture(renderTexture);
        innerCircle.PrimitiveType = PrimitiveType.TriangleList;
        innerCircle.VertexCount = 6 * circleVertexCount * innerCircleCount;
        innerCircle.Position = new Vector3(-frameLeft, -frameTop, 0);

        var outerCircle = new Primitive2D { Layer = RenderLayer.World, SubLayer = effectLayer };
        outerCircle.SetTexture(renderTexture);
        outerCircle.PrimitiveType = PrimitiveType.TriangleList;
        outerCircle.VertexCount = 3 * circleVertexCount;
        outerCircle.Position = new Vector3(-frameLeft, -frameTop, 0);

        var outerRects = new SpriteList2D { Layer = RenderLayer.World, SubLayer = effectLayer };
        outerRects.SetTexture(renderTexture);

        Enemy boss = Boss;
        for (int frame = 0; boss.Life > 0; frame++)
        {
            float effectRadius = baseEffectRadius + outerFluct * (float)Deg.Sin(frame * 4);

            float enemyX = boss.X;
            float enemyY = boss.Y;
            float circleLeft = enemyX - effectRadius + frameLeft;
            float circleRight = enemyX + effectRadius + frameLeft;
            float circleTop = enemyY - effectRadius + frameTop;
            float circleBottom = enemyY + effectRadius + frameTop;

            // The background into the texture
            RenderTexture.Render(renderTexture, RenderLayer.World, bandMin, bandMax, clear: true);

            shadow.Position = new Vector3(enemyX, enemyY, 0);

            // Inside of the circle: each of the rings is a ring of quads; texture coordinates and positions drift
            // against each other, which is what makes the waver
            float leftBias = enemyX + frameLeft;
            float topBias = enemyY + frameTop;
            for (int i = 0; i < circleVertexCount; i++)
            {
                float xyOldRadius = 0;
                for (int ring = 0; ring < innerCircleCount; ring++)
                {
                    int vertexIndex = (i * innerCircleCount + ring) * 6;
                    double angle1 = i * (360.0 / circleVertexCount);
                    double angle2 = (i + 1) * (360.0 / circleVertexCount);

                    // Texture coordinates
                    float uvRadius1 = ring * effectRadius / innerCircleCount;
                    float uvRadius2 = (ring + 1) * effectRadius / innerCircleCount;

                    // Positions
                    float xyRadius1t = ring * effectRadius / innerCircleCount;
                    float xyRadius2t = (ring + 1) * effectRadius / innerCircleCount;
                    float xyRadius1 = xyOldRadius;
                    float xyBias = (xyRadius2t - xyRadius1t) / 2
                        + (xyRadius2t - xyRadius1t) * (float)Deg.Sin(frame * 16 + ring * 360.0 / innerCircleCount) / 4;
                    float xyRadius2 = xyRadius2t + xyBias / ((innerCircleCount - ring + 1) / 2f);

                    xyOldRadius = xyRadius2;
                    if (ring == innerCircleCount - 1) xyRadius2 = uvRadius2; // the outermost ring meets the outside exactly

                    float c1 = (float)Deg.Cos(angle1), s1 = (float)Deg.Sin(angle1);
                    float c2 = (float)Deg.Cos(angle2), s2 = (float)Deg.Sin(angle2);

                    innerCircle.SetVertexPosition(vertexIndex, leftBias + xyRadius1 * c1, topBias + xyRadius1 * s1, 0);
                    innerCircle.SetVertexPosition(vertexIndex + 1, leftBias + xyRadius2 * c1, topBias + xyRadius2 * s1, 0);
                    innerCircle.SetVertexPosition(vertexIndex + 2, leftBias + xyRadius1 * c2, topBias + xyRadius1 * s2, 0);

                    innerCircle.SetVertexPosition(vertexIndex + 3, leftBias + xyRadius1 * c2, topBias + xyRadius1 * s2, 0);
                    innerCircle.SetVertexPosition(vertexIndex + 4, leftBias + xyRadius2 * c1, topBias + xyRadius2 * s1, 0);
                    innerCircle.SetVertexPosition(vertexIndex + 5, leftBias + xyRadius2 * c2, topBias + xyRadius2 * s2, 0);

                    innerCircle.SetVertexUVT(vertexIndex, leftBias + uvRadius1 * c1, topBias + uvRadius1 * s1);
                    innerCircle.SetVertexUVT(vertexIndex + 1, leftBias + uvRadius2 * c1, topBias + uvRadius2 * s1);
                    innerCircle.SetVertexUVT(vertexIndex + 2, leftBias + uvRadius1 * c2, topBias + uvRadius1 * s2);

                    innerCircle.SetVertexUVT(vertexIndex + 3, leftBias + uvRadius1 * c2, topBias + uvRadius1 * s2);
                    innerCircle.SetVertexUVT(vertexIndex + 4, leftBias + uvRadius2 * c1, topBias + uvRadius2 * s1);
                    innerCircle.SetVertexUVT(vertexIndex + 5, leftBias + uvRadius2 * c2, topBias + uvRadius2 * s2);
                }
            }

            // Between the circle and the rectangle around it: a triangle from each edge of the circle to the rectangle's corner
            for (int i = 0; i < circleVertexCount; i++)
            {
                double angle1 = i * (360.0 / circleVertexCount);
                double angle2 = (i + 1) * (360.0 / circleVertexCount);

                float rectX, rectY;
                if (angle1 < 90) { rectX = circleRight; rectY = circleBottom; }
                else if (angle1 < 180) { rectX = circleLeft; rectY = circleBottom; }
                else if (angle1 < 270) { rectX = circleLeft; rectY = circleTop; }
                else { rectX = circleRight; rectY = circleTop; }

                float x1 = enemyX + effectRadius * (float)Deg.Cos(angle1) + frameLeft;
                float y1 = enemyY + effectRadius * (float)Deg.Sin(angle1) + frameTop;
                float x2 = enemyX + effectRadius * (float)Deg.Cos(angle2) + frameLeft;
                float y2 = enemyY + effectRadius * (float)Deg.Sin(angle2) + frameTop;

                int vertexIndex = i * 3;
                outerCircle.SetVertexPosition(vertexIndex, x1, y1, 0);
                outerCircle.SetVertexPosition(vertexIndex + 1, rectX, rectY, 0);
                outerCircle.SetVertexPosition(vertexIndex + 2, x2, y2, 0);

                outerCircle.SetVertexUVT(vertexIndex, x1, y1);
                outerCircle.SetVertexUVT(vertexIndex + 1, rectX, rectY);
                outerCircle.SetVertexUVT(vertexIndex + 2, x2, y2);
            }

            // Outside of that rectangle: the four plain pieces of the playfield (above, left, right, below). The
            // sprites sit at the frame's origin (their rectangles are in screen coordinates).
            outerRects.ClearVertexCount();
            outerRects.Position = new Vector3(-frameLeft, -frameTop, 0);
            AddRect(outerRects, frameLeft, frameTop, frameRight, circleTop + 1);
            AddRect(outerRects, frameLeft, circleTop, circleLeft + 1, circleBottom);
            AddRect(outerRects, circleRight, circleTop, frameRight, circleBottom);
            AddRect(outerRects, frameLeft, circleBottom, frameRight, frameBottom);

            yield return null;
        }

        innerCircle.Delete();
        outerCircle.Delete();
        outerRects.Delete();
        shadow.Delete();
        RenderTexture.ClearHiddenSubLayers();
    }

    private static void AddRect(SpriteList2D list, float left, float top, float right, float bottom)
    {
        RectF rect = RectF.FromLTRB(left, top, right, bottom);
        list.SourceRect = rect;
        list.DestRect = rect;
        list.AddVertex();
    }
}
