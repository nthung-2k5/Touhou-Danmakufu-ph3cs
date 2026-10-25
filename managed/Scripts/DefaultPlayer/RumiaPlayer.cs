using System.Numerics;
using Danmakufu.Host;

namespace DefaultPlayer;

/// <summary>
/// Port of script/player/default_player/Default_Player_Rumia.txt - the player every stage gets unless a script
/// brings its own: sprite that leans with the arrow keys, a tiny hit circle, the burst-fire shot controller (a held
/// Z fires a 30-frame burst, shots every 5th frame; slow movement narrows the spread and adds a homing shot), the
/// ring that circles the player while invincible, the explosion when hit and the bomb.
/// </summary>
[Script(
    ScriptType.Player,
    Id = "Default_Rumia",
    Title = "ルーミア",
    Text = "プレイヤーサンプルです。闇符",
    Image = "./Default_Player_Rumia_Select.png",
    ReplayName = "Rumia")]
public sealed class RumiaPlayer : PlayerScript
{
    private const string Dir = "script/player/default_player/";

    // World sub-layer above everything of the game objects but under the HUD (the original used render priority 60)
    private const int EffectSubLayer = 48;

    // Source rectangles of the three poses (old rects were left/top/right/bottom).
    private static readonly RectF Left = RectF.FromLTRB(1, 133, 49, 188);
    private static readonly RectF Right = RectF.FromLTRB(1, 69, 49, 124);
    private static readonly RectF Idle = RectF.FromLTRB(1, 5, 49, 60);

    private TaskManager _tasks = null!;
    private Shot? _homingShot;

    public override void Create()
    {
        Shot.LoadPlayerShotData(Dir + "Default_Player_RumiaShotData.txt");

        Player = Player.Create();
        Player.SetTexture(Dir + "Default_Player_Rumia.png");
        Player.AddIntersectionCircle(0, 0, 1, 20); // hit circle radius 1, graze ring 20 outside it
    }

    /// <summary>Starts the player's tasks in <paramref name="tasks"/> (the stage framework's).</summary>
    public override void Run(TaskManager tasks)
    {
        _tasks = tasks;
        tasks.Add(Image());
        tasks.Add(MagicCircle());
    }

    // TImage + TShot + the event handling run side by side every frame; one routine drives them so the player stays in step.
    private IEnumerable<object?> Image()
    {
        int shotCount = -1;     // frames into the current burst (-1 = not firing)
        bool nextShot = false;  // a tap still fires a full burst

        // Debug aid for trying scripts out hands-off: DNH_INVINCIBLE=1 keeps the player from ever being hit.
        bool invincible = Environment.GetEnvironmentVariable("DNH_INVINCIBLE") == "1";

        PlayerState lastState = Player.State;

        while (true)
        {
            if (invincible) Player.SetInvincibilityFrame(600);

            // --- EV_REQUEST_SPELL: the native player already checked the stock and honoured a deathbomb ---
            if (Player.ConsumeSpellRequest())
            {
                StageFramework.PlayerBombs++;
                lastState = Player.State; // saved from the hit: not a miss
                _tasks.Add(Spell());
            }

            // --- EV_HIT / EV_PLAYER_SHOOTDOWN / EV_PLAYER_REBIRTH, from the state changes ---
            PlayerState state = Player.State;
            if (state != lastState)
            {
                if (state == PlayerState.Hit) _tasks.Add(Explosion());

                // The hit was not saved by a bomb: it counts as a miss once the player goes down
                if (state is PlayerState.Down or PlayerState.End && lastState is not (PlayerState.Down or PlayerState.End))
                    StageFramework.PlayerShootdowns++;

                // Back in play after a miss: a fresh bomb stock and a moment of invincibility
                if (state == PlayerState.Normal && lastState == PlayerState.Down)
                {
                    Player.Spell = 3;
                    Player.SetInvincibilityFrame(180);
                }
                lastState = state;
            }

            // --- TImage: pose from the horizontal input, sprite centred on the player ---
            RectF source = Idle;
            if (Pressed(VirtualKey.Left)) source = Left;
            else if (Pressed(VirtualKey.Right)) source = Right;
            Player.SetSourceRect(source);
            Player.SetDestRect(new RectF(-source.Width / 2, -source.Height / 2, source.Width, source.Height));

            // --- TShot ---
            if (Player.State == PlayerState.Normal)
            {
                bool shotKey = Pressed(VirtualKey.Shot);
                if ((shotKey || nextShot) && shotCount == -1)
                {
                    shotCount = 0;
                    nextShot = false;
                }
                if (Player.GetKeyState(VirtualKey.Shot) == KeyState.Hold && shotCount > 0) nextShot = true;

                float x = Player.X, y = Player.Y - 16;
                bool slow = Pressed(VirtualKey.SlowMove);
                if (slow)
                {
                    if (shotCount != -1) StartHomingShot();
                    if (shotCount >= 0 && shotCount % 5 == 0)
                    {
                        Shot.CreatePlayerShot(x, y, 15, 265, 1.3, 2, 1);
                        Shot.CreatePlayerShot(x, y, 15, 270, 1.5, 3, 1);
                        Shot.CreatePlayerShot(x, y, 15, 275, 1.3, 2, 1);
                    }
                }
                else
                {
                    // The homing shot only lives while moving slowly
                    if (_homingShot is { IsDeleted: false }) _homingShot.Delete();
                    if (shotCount >= 0 && shotCount % 5 == 0)
                    {
                        Shot.CreatePlayerShot(x, y, 15, 255, 1.3, 1, 1);
                        Shot.CreatePlayerShot(x, y, 15, 265, 1.5, 2, 1);
                        Shot.CreatePlayerShot(x, y, 15, 270, 1.7, 3, 1);
                        Shot.CreatePlayerShot(x, y, 15, 275, 1.5, 2, 1);
                        Shot.CreatePlayerShot(x, y, 15, 285, 1.3, 1, 1);
                    }
                }

                if (shotCount >= 0) shotCount++;
                if (shotCount == 30) shotCount = -1;
            }

            yield return null;
        }
    }

    // TSlowShot: the single homing shot of slow movement - it chases the nearest enemy (or circles back to the player)
    private void StartHomingShot()
    {
        if (_homingShot is { IsDeleted: false }) return; // only one exists at a time

        Shot? shot = Shot.CreatePlayerShot(Player.X, Player.Y, 5, 270, 2, 1_000_000, 2);
        if (shot is null) return;

        _homingShot = shot;
        _tasks.Add(HomingLoop(shot));
    }

    private IEnumerable<object?> HomingLoop(Shot shot)
    {
        while (!shot.IsDeleted)
        {
            float sx = shot.X, sy = shot.Y;
            float tx = Player.X, ty = Player.Y;
            if (Stage.NearestEnemyPosition(sx, sy) is { } enemy)
            {
                tx = enemy.X;
                ty = enemy.Y;
            }
            shot.DirectionAngle = Deg.Atan2(ty - sy, tx - sx);
            yield return null;
        }
    }

    // TMagicCircle: while invincible a ring of runes spins around the player and shrinks with the time left
    private IEnumerable<object?> MagicCircle()
    {
        const int vertexCount = 64; // odd vertices: the outer edge, even: the inner edge
        const float maxRadius = 128;

        var radius = new float[vertexCount];
        var ring = new Primitive2D
        {
            PrimitiveType = PrimitiveType.TriangleStrip,
            BlendMode = BlendMode.AddRgb,
            Layer = RenderLayer.World,
            SubLayer = EffectSubLayer,
            Visible = false,
        };
        ring.SetTexture(Dir + "Default_Player_MagicCircle.png");
        ring.VertexCount = vertexCount;
        for (int i = 0; i < vertexCount / 2; i++)
        {
            ring.SetVertexUVT(i * 2, i * 128, 0);
            ring.SetVertexUVT(i * 2 + 1, i * 128, 64);
        }

        float alpha = 0;
        int frame = 0;
        float angleRender = 0;
        int invincibleOld = 0;

        while (true)
        {
            int invincible = Player.InvincibilityFrame;
            if (invincible <= 0)
            {
                ring.Visible = false;
                invincibleOld = 0;
            }
            else
            {
                if (invincibleOld == 0)
                {
                    Array.Clear(radius);
                    alpha = 0;
                    frame = 0;
                }
                invincibleOld = invincible;

                alpha = Math.Min(alpha + 1f / 120, 1);
                angleRender += 360f / vertexCount / 2;
                ring.Visible = true;

                float rate = Math.Min(invincible, 100) / 100f;
                for (int i = 0; i < vertexCount / 2; i++)
                {
                    int index = i * 2;
                    float angle = 360f / (vertexCount / 2 - 1) * i;
                    float c = (float)Deg.Cos(angle), s = (float)Deg.Sin(angle);
                    ring.SetVertexPosition(index, radius[index] * c, radius[index] * s, 0);
                    ring.SetVertexPosition(index + 1, radius[index + 1] * c, radius[index + 1] * s, 0);

                    radius[index] += (maxRadius * rate - radius[index]) / 8; // the outer edge grows at once
                    if (frame > 10)
                    {
                        float rateIn = Math.Max(rate - 0.12f, 0);
                        radius[index + 1] += (maxRadius * rateIn - radius[index + 1]) / 16; // the inner edge follows
                    }
                }

                ring.Color = new Rgb((byte)(192 * alpha), (byte)(192 * alpha), (byte)(255 * alpha));
                ring.Position = new Vector3(Player.X, Player.Y, 0);
                ring.AngleZ = angleRender;
                frame++;
            }

            yield return null;
        }
    }

    // TExplosion: a flash that grows and fades where the player was hit
    private IEnumerable<object?> Explosion()
    {
        var flash = new Sprite2D
        {
            BlendMode = BlendMode.AddRgb,
            Layer = RenderLayer.World,
            SubLayer = EffectSubLayer,
            SourceRect = RectF.FromLTRB(192, 0, 255, 63),
            DestRect = RectF.FromLTRB(-32, -32, 32, 32),
        };
        flash.SetTexture(Dir + "Default_Player_Rumia.png");

        float alpha = 255;
        float scale = 0;
        for (int i = 0; i < 30; i++)
        {
            scale += 0.2f;
            alpha -= 8;
            byte v = (byte)Math.Clamp(alpha, 0, 255);
            flash.Color = new Rgb(v, v, v);
            flash.Position = new Vector3(Player.X, Player.Y, 0);
            flash.Scale = new Vector3(scale, scale, 1);
            yield return null;
        }
        flash.Delete();
    }

    // TSpell: the bomb. Two spinning light fans do the damage (and erase shots); a wide one centred on the player, or -
    // while moving slowly - a narrow one on the nearest enemy. The screen shakes meanwhile.
    private IEnumerable<object?> Spell()
    {
        const int duration = 220;

        Player.SetInvincibilityFrame(300);
        bool slow = Pressed(VirtualKey.SlowMove);
        var bomb = new Bomb(slow, new Vector2(Player.X, Player.Y));

        _tasks.Add(Shake(bomb));
        _tasks.Add(Effect(bomb, 0));
        _tasks.Add(Effect(bomb, 1));

        for (int i = 0; i < duration; i++)
        {
            // The enemy the narrow bomb sits on (or the player when there is none)
            Vector2 target = new(Player.X, Player.Y);
            if (Stage.NearestEnemyPosition(target.X, target.Y) is { } enemy) target = new Vector2(enemy.X, enemy.Y);
            bomb.Target = target;
            yield return null;
        }

        bomb.Done = true;
        Player.EndSpell();
    }

    private sealed class Bomb(bool slow, Vector2 target)
    {
        public bool Slow { get; } = slow;
        public Vector2 Target { get; set; } = target;
        public bool Done { get; set; }
    }

    private static IEnumerable<object?> Shake(Bomb bomb)
    {
        while (!bomb.Done)
        {
            Stage.Shake((float)Stage.Rand(-8, 8), (float)Stage.Rand(-8, 8));
            yield return null;
        }
        Stage.Shake(0, 0);
    }

    private IEnumerable<object?> Effect(Bomb bomb, int number)
    {
        float tv = 0;
        float angle = 0;
        float alpha = 0;
        var alphaTask = AlphaState();
        _tasks.Add(alphaTask);
        if (bomb.Slow) _tasks.Add(LineEffects(bomb));

        // The damage area
        SpellArea? area = SpellArea.Create();
        if (area is not null) area.Damage = bomb.Slow ? 5 : 2;

        var fan = new Primitive2D
        {
            PrimitiveType = PrimitiveType.TriangleStrip,
            BlendMode = BlendMode.AddRgb,
            Layer = RenderLayer.World,
            SubLayer = EffectSubLayer - 1,
        };
        fan.SetTexture(Dir + "Default_Player_RumiaSpell.png");
        fan.VertexCount = 10;

        float reach = bomb.Slow ? 192 : 512; // the narrow bomb has a short range
        for (int i = 0; i < 5; i++)
        {
            double a = -45 + i * 90;
            fan.SetVertexPosition(i * 2, reach * (float)Deg.Cos(a), reach * (float)Deg.Sin(a), 0);
            fan.SetVertexPosition(i * 2 + 1, 0, 0, 0);
            fan.SetVertexColor(i * 2, 0, 0, 0);
        }

        while (!bomb.Done)
        {
            tv -= 1;
            angle += number == 0 ? 1 : -1;
            fan.AngleZ = angle;

            Vector2 center = bomb.Slow ? bomb.Target : new Vector2(Player.X, Player.Y);
            fan.Position = new Vector3(center.X, center.Y, 0);
            area?.SetCircle(center.X, center.Y, bomb.Slow ? 81 : 256);

            int a255 = (int)Math.Clamp(alpha, 0, 255);
            for (int i = 0; i < 5; i++)
            {
                fan.SetVertexUVT(i * 2, 16 * i, tv);
                fan.SetVertexUVT(i * 2 + 1, 32, 64 + tv);
                fan.SetVertexColor(i * 2 + 1, a255, a255, a255);
            }
            yield return null;
        }

        fan.Delete();
        area?.Delete();

        // Fades in, holds, then fades out once the bomb ends
        IEnumerable<object?> AlphaState()
        {
            for (int i = 0; i < 256 / 3; i++)
            {
                alpha += 3;
                yield return null;
            }
            for (int i = 0; i < 90; i++) yield return null;
            while (!bomb.Done)
            {
                alpha -= 8;
                yield return null;
            }
        }
    }

    // concentrationLine x120: streaks that shrink in towards the bomb's centre
    private IEnumerable<object?> LineEffects(Bomb bomb)
    {
        for (int i = 0; i < 120 && !bomb.Done; i++)
        {
            _tasks.Add(ConcentrationLine(bomb));
            yield return null;
        }
    }

    private static IEnumerable<object?> ConcentrationLine(Bomb bomb)
    {
        float angle = (float)Stage.Rand(0, 360);
        float alpha = 0;
        float scale = 3;

        var line = new Primitive2D
        {
            PrimitiveType = PrimitiveType.TriangleList,
            BlendMode = BlendMode.AddRgb,
            Layer = RenderLayer.World,
            SubLayer = EffectSubLayer - 1,
            AngleZ = angle,
        };
        line.SetTexture(Dir + "Default_Player_RumiaSpell.png");
        line.VertexCount = 3;
        line.SetVertexPosition(0, 0, 10, 0);
        line.SetVertexPosition(1, -10, 50, 0);
        line.SetVertexPosition(2, 10, 50, 0);
        line.SetVertexUVT(0, 10, 10);
        line.SetVertexUVT(1, 0, 50);
        line.SetVertexUVT(2, 20, 50);
        line.SetVertexColor(1, 0, 0, 0);
        line.SetVertexColor(2, 0, 0, 0);

        for (int i = 0; i < 60; i++)
        {
            scale -= 3f / 60;
            alpha += 5;
            int v = (int)Math.Clamp(alpha, 0, 255);
            line.SetVertexColor(0, v, 0, v);
            line.Scale = new Vector3(scale, scale * 3, 1);
            line.Position = new Vector3(bomb.Target.X, bomb.Target.Y, 0);
            yield return null;
        }
        line.Delete();
    }

    private static bool Pressed(VirtualKey key) =>
        Player.GetKeyState(key) is KeyState.Push or KeyState.Hold;
}
