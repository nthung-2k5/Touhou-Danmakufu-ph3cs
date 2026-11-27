namespace Danmakufu.Host;

/// <summary>
/// Port of script/default_system/Default_System.txt - the frame artwork around the playfield and the
/// Score / Graze / Player / Spell counters on its right (the boss life bar, timer and spell-bonus text join in
/// with the boss scene, see <see cref="BossScene"/>). Everything is drawn with ordinary render objects; the old
/// render priorities map onto the new layers: below 20 = <see cref="RenderLayer.Background"/> (screen
/// coordinates), 20-80 = <see cref="RenderLayer.World"/> (inside the stage frame, frame-local coordinates).
/// </summary>
internal sealed class SystemHud
{
    private const string Dir = StageFramework.DefaultSystemDirectory + "img/";
    private const int DigitCellWidth = 36;
    private const int DigitCellHeight = 32;

    private readonly DigitRow _score = new(12, 440, 72);
    private readonly DigitRow _graze = new(5, 440, 122);
    private readonly DigitRow _life = new(2, 440, 174);
    private readonly DigitRow _spell = new(2, 440, 226);

    // Boss HUD: inside the stage frame (World layer, frame-local coordinates)
    private readonly DigitRow _timer = new(2, 352, 0, RenderLayer.World, 55);
    private readonly SpriteList2D _bossLife = new();
    private readonly TaskManager _effects = new(); // short-lived things such as the spell bonus text
    private BossScene? _subscribedScene;
    private int _lastRemainingSteps = -1;
    private float _lifeRateRender;

    /// <summary>A row of digits drawn from the digit sheet, additively, like the original's ObjSpriteList2D.</summary>
    private sealed class DigitRow
    {
        private readonly SpriteList2D _list = new();
        private readonly int _count;
        private readonly int _x;

        public DigitRow(int count, int x, int y, RenderLayer layer = RenderLayer.Background, int renderPriority = 10)
        {
            _count = count;
            _x = x;

            _list.SetTexture(Dir + "Default_SystemDigit.png");
            _list.BlendMode = BlendMode.AddRgb;
            _list.Layer = layer;
            _list.RenderPriority = renderPriority;
            _list.Position = new System.Numerics.Vector3(0, y, 0);
        }

        /// <summary>Rebuilds the quads for <paramref name="value"/>, zero-padded to the row width.</summary>
        public void Show(long value, bool hidden = false)
        {
            _list.ClearVertexCount();
            if (hidden) return;

            long v = Math.Max(0, value);
            Span<int> digits = stackalloc int[_count];
            for (int i = _count - 1; i >= 0; i--)
            {
                digits[i] = (int)(v % 10);
                v /= 10;
            }

            for (int i = 0; i < _count; i++)
            {
                _list.Position = new System.Numerics.Vector3(_x + i * 14, _list.Position.Y, 0);
                _list.SourceRect = new RectF(digits[i] * DigitCellWidth, 0, DigitCellWidth, DigitCellHeight);
                _list.DestRect = new RectF(0, 0, 16, 24);
                _list.AddVertex();
            }
        }
    }

    public IEnumerable<Yield> Run()
    {
        // Frame artwork: the full 640x480 sheet behind everything
        var frame = new Sprite2D { SourceRect = new RectF(0, 0, 640, 480), DestRect = new RectF(0, 0, 640, 480) };
        frame.SetTexture(Dir + "Default_SystemBackground.png");
        frame.Layer = RenderLayer.Background;
        frame.RenderPriority = 1;

        _bossLife.SetTexture(Dir + "Default_System.png");
        _bossLife.Layer = RenderLayer.World;
        _bossLife.RenderPriority = 50;

        Label("Score", 48);
        Label("Graze", 98);
        Label("Player", 150);
        Label("Spell", 202);

        while (true)
        {
            Player? player = Player.Current;

            _score.Show(Stage.Score);
            _graze.Show(Math.Min(Stage.Graze, 99999));
            _life.Show(player is null ? 0 : (long)Math.Clamp(player.Life, 0, 99));
            _spell.Show(player is null ? 0 : (long)Math.Clamp(player.Spell, 0, 99));

            ShowBoss(BossScene.Current);
            _effects.Tick();

            yield return Wait.Frame;
        }
    }

    // TBossLife + TBossTimer: life bar with dividers and remaining-step marks, and the time left
    private void ShowBoss(BossScene? scene)
    {
        if (scene != _subscribedScene)
        {
            _subscribedScene = scene;
            if (scene is not null) scene.SpellGained += OnSpellGained;
        }

        _bossLife.ClearVertexCount();

        if (scene is null || scene.IsDeleted || !scene.IsActive)
        {
            _timer.Show(0, hidden: true);
            return;
        }

        int remaining = scene.RemainingSteps;
        if (_lastRemainingSteps != remaining) _lifeRateRender = 0; // a new step: refill the bar
        _lastRemainingSteps = remaining;

        double max = scene.ActiveStepTotalMaxLife;
        double total = scene.ActiveStepTotalLife;
        float lifeRate = (float)Math.Min(max > 0 ? total / max : 0, _lifeRateRender);

        _bossLife.SourceRect = RectF.FromLTRB(1, 1, 127, 11);
        _bossLife.DestRect = RectF.FromLTRB(72, 8, 72 + 270 * lifeRate, 12);
        _bossLife.AddVertex();

        // Dividers between the steps of this life bar
        _bossLife.SourceRect = RectF.FromLTRB(132, 1, 137, 11);
        foreach (double rate in new[] { 0.0 }.Concat(scene.ActiveStepLifeRates))
        {
            float x = (float)(72 + 270 * (1 - rate));
            _bossLife.DestRect = RectF.FromLTRB(x - 1, 4, x + 1, 14);
            _bossLife.AddVertex();
        }

        // One mark per remaining life bar
        _bossLife.SourceRect = RectF.FromLTRB(1, 1, 127, 11);
        for (int i = 0; i < remaining; i++)
        {
            float step = 58f / remaining;
            _bossLife.DestRect = RectF.FromLTRB(4 + i * step + 2, 8, 4 + (i + 1) * step, 12);
            _bossLife.AddVertex();
        }

        _lifeRateRender = Math.Min(_lifeRateRender + 0.01f, 1);

        _timer.Show(Math.Min(scene.TimerSeconds, 99));
    }

    // TGainSpell: "Spell Card Bonus!" and the bonus for two seconds
    private void OnSpellGained(long score) => _effects.Add(SpellBonusText(score));

    private static IEnumerable<Yield> SpellBonusText(long score)
    {
        var title = BonusText("Spell Card Bonus!", 32, 98, new Rgb(128, 128, 255));
        var points = BonusText("+" + score, 180, 140, new Rgb(255, 128, 128));

        for (int i = 0; i < 120; i++) yield return Wait.Frame;

        title.Delete();
        points.Delete();
    }

    private static Text BonusText(string text, float x, float y, Rgb bottom) => new()
    {
        Content = text,
        FontSize = 32,
        FontBold = true,
        FontColorTop = new Rgb(255, 255, 255),
        FontColorBottom = bottom,
        FontBorderType = TextBorderType.Full,
        FontBorderColor = new Rgb(255, 255, 255),
        FontBorderWidth = 1,
        Layer = RenderLayer.World,
        RenderPriority = 40,
        Position = new System.Numerics.Vector3(x, y, 0),
    };

    private static void Label(string text, int y)
    {
        var label = new Text
        {
            Content = text,
            FontSize = 20,
            FontBold = true,
            FontColorTop = new Rgb(255, 255, 255),
            FontColorBottom = new Rgb(255, 255, 255),
            FontBorderType = TextBorderType.Full,
            FontBorderColor = new Rgb(128, 128, 128),
            FontBorderWidth = 2,
            Layer = RenderLayer.Background,
            RenderPriority = 5,
            Position = new System.Numerics.Vector3(428, y, 0),
        };
    }
}
