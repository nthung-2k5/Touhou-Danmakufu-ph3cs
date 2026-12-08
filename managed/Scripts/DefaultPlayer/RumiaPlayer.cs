using System.Numerics;
using Danmakufu.Host;

namespace DefaultPlayer;

/// <summary>
/// Port of script/player/default_player/Default_Player_Rumia.txt - the player every stage gets unless a script
/// brings its own, configured from parts: the sprite leans with the arrow keys (Rumia.anim), a tiny hit circle, a burst
/// shot controller (a held Z fires a 30-frame burst, a volley every 5th frame; focus narrows the spread and adds a homing
/// shot), the ring that circles the player while invincible, the explosion when hit, and the bomb, a scene of its own.
/// It follows the stage's events through their signals (<see cref="Events"/>).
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

    // The bomb's light is drawn just under the player's other effects (which are on "effects")
    private const string BombLayer = "player.bomb";

    // The volleys of the burst, fired in this order
    private static readonly VolleyShot[] Spread =
    [
        new(15, 255, 1.3, 1, 1), new(15, 265, 1.5, 2, 1), new(15, 270, 1.7, 3, 1), new(15, 275, 1.5, 2, 1), new(15, 285, 1.3, 1, 1),
    ];
    private static readonly VolleyShot[] FocusedSpread = [new(15, 265, 1.3, 2, 1), new(15, 270, 1.5, 3, 1), new(15, 275, 1.3, 2, 1)];

    private BurstFire _shot = null!;
    private Shot? _homingShot;

    public override void Create()
    {
        Layers.Define(BombLayer, RenderLayer.World, 59);
        Shot.LoadPlayerShotData(Dir + "Default_Player_RumiaShotData.txt");

        Player = Player.Create();
        Player.Animate(Dir + "Rumia.anim"); // the sprite and its lean
        Player.Collider(Collider.Circle(1), graze: 20); // hit circle radius 1, graze ring 20 outside it

        // The burst shot controller (TShot): focus narrows the spread and keeps a homing shot out, which only lives while focused
        _shot = new BurstFire
        {
            Period = 5,
            Length = 30,
            OffsetY = -16,
            Unfocused = Spread,
            Focused = FocusedSpread,
            OnFocusedBurst = StartHomingShot,
            OnUnfocused = () =>
            {
                if (_homingShot is { IsDeleted: false }) _homingShot.Delete();
            },
        };

        // EV_REQUEST_SPELL: the native player already checked the stock and honoured a deathbomb. The bomb is a scene: its effects,
        // its damage areas and the screen shake are its own, and end with it.
        Events.PlayerSpell.Connect(() =>
        {
            StageFramework.PlayerBombs++;
            StartScene(new RumiaBomb(Player, Actions.Focus.IsDown));
        });

        // EV_HIT: a hit the player saved with a bomb in the very same frame is already back to normal
        Events.PlayerHit.Connect(_ =>
        {
            if (Player.State == PlayerState.Hit) Tasks.Add(Explosion());
        });

        // EV_PLAYER_SHOOTDOWN: the hit was not saved by a bomb - it counts as a miss
        Events.PlayerShootdown.Connect(() => StageFramework.PlayerShootdowns++);

        // EV_PLAYER_REBIRTH: back in play after a miss - a fresh bomb stock and a moment of invincibility
        Events.PlayerRebirth.Connect(() =>
        {
            Player.Spell = 3;
            Player.SetInvincibilityFrame(180);
        });
    }

    /// <summary>Starts the player's tasks in <paramref name="tasks"/> (the stage framework's).</summary>
    public override void Run(TaskManager tasks)
    {
        tasks.Add(_shot.Run(Player));
        tasks.Add(MagicCircle());
    }

    // TSlowShot: the single homing shot of slow movement - it chases the nearest enemy (or circles back to the player)
    private void StartHomingShot()
    {
        if (_homingShot is { IsDeleted: false }) return; // only one exists at a time

        Shot? shot = Shot.CreatePlayerShot(Player.X, Player.Y, 5, 270, 2, 1_000_000, 2);
        if (shot is null) return;

        _homingShot = shot;
        Tasks.Add(HomingLoop(shot), owner: shot); // ends when the shot does
    }

    private IEnumerable<Yield> HomingLoop(Shot shot)
    {
        while (true)
        {
            float sx = shot.X, sy = shot.Y;
            float tx = Player.X, ty = Player.Y;
            if (Stage.NearestEnemyPosition(sx, sy) is { } enemy)
            {
                tx = enemy.X;
                ty = enemy.Y;
            }
            shot.DirectionAngle = Deg.Atan2(ty - sy, tx - sx);
            yield return Wait.Frame;
        }
    }

    // TMagicCircle: while invincible a ring of runes spins around the player and shrinks with the time left
    private IEnumerable<Yield> MagicCircle()
    {
        const int vertexCount = 64; // odd vertices: the outer edge, even: the inner edge
        const float maxRadius = 128;

        var radius = new float[vertexCount];
        var ring = new Primitive2D
        {
            PrimitiveType = PrimitiveType.TriangleStrip,
            BlendMode = BlendMode.AddRgb,
            DrawLayer = "effects",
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

            yield return Wait.Frame;
        }
    }

    // TExplosion: a flash that grows and fades where the player was hit
    private IEnumerable<Yield> Explosion()
    {
        var flash = new Sprite2D
        {
            BlendMode = BlendMode.AddRgb,
            DrawLayer = "effects",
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
            yield return Wait.Frame;
        }
        flash.Delete();
    }

    // TSpell: the bomb, a scene. Two spinning light fans do the damage (and erase shots); a wide one centred on the player,
    // or - focused - a narrow one on the nearest enemy. The screen shakes meanwhile. Its result: whether it was the focused one.
    private sealed class RumiaBomb(Player player, bool slow) : Scene<bool>
    {
        protected override async DanmakuTask<bool> Play()
        {
            const int duration = 220;
            player.SetInvincibilityFrame(300);
            var bomb = new Bomb(slow, new Vector2(player.X, player.Y));

            AddTask(Shake(bomb));
            AddTask(Effect(bomb, 0));
            AddTask(Effect(bomb, 1));

            for (int i = 0; i < duration; i++)
            {
                // The enemy the narrow bomb sits on (or the player when there is none)
                Vector2 target = new(player.X, player.Y);
                if (Stage.NearestEnemyPosition(target.X, target.Y) is { } enemy) target = new Vector2(enemy.X, enemy.Y);
                bomb.Target = target;
                await Wait.Frame;
            }

            bomb.Done = true;
            player.EndSpell();
            return slow;
        }

        private sealed class Bomb(bool slow, Vector2 target)
        {
            public bool Slow { get; } = slow;
            public Vector2 Target { get; set; } = target;
            public bool Done { get; set; }
        }

        private static IEnumerable<Yield> Shake(Bomb bomb)
        {
            while (!bomb.Done)
            {
                Stage.Shake((float)Stage.Rand(-8, 8), (float)Stage.Rand(-8, 8));
                yield return Wait.Frame;
            }
            Stage.Shake(0, 0);
        }

        private IEnumerable<Yield> Effect(Bomb bomb, int number)
        {
            float tv = 0;
            float angle = 0;
            float alpha = 0;
            var alphaTask = AlphaState();
            AddTask(alphaTask);
            if (bomb.Slow) AddTask(LineEffects(bomb));

            // The damage area
            SpellArea? area = SpellArea.Create();
            if (area is not null) area.Damage = bomb.Slow ? 5 : 2;

            var fan = new Primitive2D
            {
                PrimitiveType = PrimitiveType.TriangleStrip,
                BlendMode = BlendMode.AddRgb,
                DrawLayer = BombLayer,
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

                Vector2 center = bomb.Slow ? bomb.Target : new Vector2(player.X, player.Y);
                fan.Position = new Vector3(center.X, center.Y, 0);
                area?.SetCircle(center.X, center.Y, bomb.Slow ? 81 : 256);

                int a255 = (int)Math.Clamp(alpha, 0, 255);
                for (int i = 0; i < 5; i++)
                {
                    fan.SetVertexUVT(i * 2, 16 * i, tv);
                    fan.SetVertexUVT(i * 2 + 1, 32, 64 + tv);
                    fan.SetVertexColor(i * 2 + 1, a255, a255, a255);
                }
                yield return Wait.Frame;
            }

            fan.Delete();
            area?.Delete();

            // Fades in, holds, then fades out once the bomb ends
            IEnumerable<Yield> AlphaState()
            {
                for (int i = 0; i < 256 / 3; i++)
                {
                    alpha += 3;
                    yield return Wait.Frame;
                }
                for (int i = 0; i < 90; i++) yield return Wait.Frame;
                while (!bomb.Done)
                {
                    alpha -= 8;
                    yield return Wait.Frame;
                }
            }
        }

        // concentrationLine x120: streaks that shrink in towards the bomb's centre
        private IEnumerable<Yield> LineEffects(Bomb bomb)
        {
            for (int i = 0; i < 120 && !bomb.Done; i++)
            {
                AddTask(ConcentrationLine(bomb));
                yield return Wait.Frame;
            }
        }

        private static IEnumerable<Yield> ConcentrationLine(Bomb bomb)
        {
            float angle = (float)Stage.Rand(0, 360);
            float alpha = 0;
            float scale = 3;

            var line = new Primitive2D
            {
                PrimitiveType = PrimitiveType.TriangleList,
                BlendMode = BlendMode.AddRgb,
                DrawLayer = BombLayer,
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
                yield return Wait.Frame;
            }
            line.Delete();
        }
    }
}
