namespace Danmakufu.Host;

/// <summary>
/// The engine's own HUD, a port of script/default_system/Default_System.txt. It has two parts, and a package's HUD can replace either: the
/// panel (the frame artwork around the playfield and the Score / Graze / Player / Spell counters on its right), and the boss part (life
/// bar, timer and spell-bonus text while a <see cref="BossScene"/> runs). A stage without a package's <see cref="Hud"/> gets one of its own.
/// <para>
/// Everything is drawn with ordinary render objects on named draw layers (<see cref="Layers"/>): the panel in background space (screen
/// coordinates), the boss part in frame space (inside the stage frame, frame-local coordinates).
/// </para>
/// </summary>
/// <example>
/// <code>
/// public sealed class QuietHud : DefaultHud
/// {
///     protected override void OnSpellGained(long bonus) { }   // no "Spell card bonus" text
/// }
/// </code>
/// </example>
public class DefaultHud : Hud
{
    private const string Dir = StageFramework.DefaultSystemDirectory + "img/";
    private const int DigitCellWidth = 36;
    private const int DigitCellHeight = 32;

    // What the two parts made; null when a derived HUD makes its own
    private Counters? _counters;
    private BossPart? _boss;

    private sealed record Counters(DigitRow Score, DigitRow Graze, DigitRow Life, DigitRow Spell);

    private sealed class BossPart
    {
        public readonly DigitRow Timer = new(2, 352, 0, "hud.top");
        public readonly SpriteList2D Life = new();
        public BossScene? Scene;
        public int Remaining = -1;
        public float LifeRate;
    }

    /// <summary>A row of digits drawn from the digit sheet, additively, like the original's ObjSpriteList2D.</summary>
    private sealed class DigitRow
    {
        private readonly SpriteList2D _list = new();
        private readonly int _count;
        private readonly int _x;

        public DigitRow(int count, int x, int y, string drawLayer = "panel.text")
        {
            _count = count;
            _x = x;

            _list.SetTexture(Dir + "Default_SystemDigit.png");
            _list.BlendMode = BlendMode.AddRgb;
            _list.DrawLayer = drawLayer;
            _list.Position = new System.Numerics.Vector2(0, y);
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
                _list.Position = new System.Numerics.Vector2(_x + i * 14, _list.Position.Y);
                _list.SourceRect = new RectF(digits[i] * DigitCellWidth, 0, DigitCellWidth, DigitCellHeight);
                _list.DestRect = new RectF(0, 0, 16, 24);
                _list.AddVertex();
            }
        }
    }

    /// <summary>Makes both parts: <see cref="CreatePanel"/>, then <see cref="CreateBoss"/>.</summary>
    protected override void Create()
    {
        CreatePanel();
        CreateBoss();
    }

    /// <summary>Updates both parts: <see cref="UpdatePanel"/>, then <see cref="UpdateBoss"/>.</summary>
    protected override void Update(HudState state)
    {
        UpdatePanel(state);
        UpdateBoss(state);
    }

    /// <summary>Makes the panel: the frame artwork, the labels and the counters.</summary>
    protected virtual void CreatePanel()
    {
        _counters = new Counters(new(12, 440, 72), new(5, 440, 122), new(2, 440, 174), new(2, 440, 226));

        // Frame artwork: the full 640x480 sheet behind everything
        var frame = new Sprite2D { SourceRect = new RectF(0, 0, 640, 480), DestRect = new RectF(0, 0, 640, 480) };
        frame.SetTexture(Dir + "Default_SystemBackground.png");
        frame.DrawLayer = Layers.Default.Backdrop;

        Label("Score", 48);
        Label("Graze", 98);
        Label("Player", 150);
        Label("Spell", 202);
    }

    /// <summary>Shows the numbers on the panel. Does nothing when <see cref="CreatePanel"/> was replaced.</summary>
    protected virtual void UpdatePanel(HudState state)
    {
        if (_counters is not { } counters) return;
        counters.Score.Show(state.Score);
        counters.Graze.Show(Math.Min(state.Graze, 99999));
        counters.Life.Show((long)Math.Clamp(state.Life, 0, 99));
        counters.Spell.Show((long)Math.Clamp(state.Spell, 0, 99));
    }

    /// <summary>Makes the boss part: the life bar and the timer.</summary>
    protected virtual void CreateBoss()
    {
        _boss = new BossPart();
        _boss.Life.SetTexture(Dir + "Default_System.png");
        _boss.Life.DrawLayer = Layers.Default.Hud;
    }

    /// <summary>A spell card was captured, for <paramref name="bonus"/> points: shows the bonus for two seconds.</summary>
    protected virtual void OnSpellGained(long bonus) => AddTask(SpellBonusText(bonus));

    /// <summary>
    /// Shows the boss's life (a bar with dividers between its steps, and a mark per bar to come) and the time left; nothing outside a
    /// fight. Does nothing when <see cref="CreateBoss"/> was replaced.
    /// </summary>
    protected virtual void UpdateBoss(HudState state)
    {
        if (_boss is not { } boss) return;
        BossScene? scene = state.Boss;
        if (scene != boss.Scene)
        {
            boss.Scene = scene;
            if (scene is not null) scene.SpellGained += bonus => InScope(() => OnSpellGained(bonus));
        }

        boss.Life.ClearVertexCount();

        if (scene is null || scene.IsDeleted || !scene.IsActive)
        {
            boss.Timer.Show(0, hidden: true);
            return;
        }

        int remaining = scene.RemainingSteps;
        if (boss.Remaining != remaining) boss.LifeRate = 0; // a new step: refill the bar
        boss.Remaining = remaining;

        double max = scene.ActiveStepTotalMaxLife;
        double total = scene.ActiveStepTotalLife;
        float lifeRate = (float)Math.Min(max > 0 ? total / max : 0, boss.LifeRate);

        boss.Life.SourceRect = RectF.FromLTRB(1, 1, 127, 11);
        boss.Life.DestRect = RectF.FromLTRB(72, 8, 72 + 270 * lifeRate, 12);
        boss.Life.AddVertex();

        // Dividers between the steps of this life bar
        boss.Life.SourceRect = RectF.FromLTRB(132, 1, 137, 11);
        foreach (double rate in new[] { 0.0 }.Concat(scene.ActiveStepLifeRates))
        {
            float x = (float)(72 + 270 * (1 - rate));
            boss.Life.DestRect = RectF.FromLTRB(x - 1, 4, x + 1, 14);
            boss.Life.AddVertex();
        }

        // One mark per remaining life bar
        boss.Life.SourceRect = RectF.FromLTRB(1, 1, 127, 11);
        for (int i = 0; i < remaining; i++)
        {
            float step = 58f / remaining;
            boss.Life.DestRect = RectF.FromLTRB(4 + i * step + 2, 8, 4 + (i + 1) * step, 12);
            boss.Life.AddVertex();
        }

        boss.LifeRate = Math.Min(boss.LifeRate + 0.01f, 1);

        boss.Timer.Show(Math.Min(scene.TimerSeconds, 99));
    }

    // TGainSpell: "Spell Card Bonus!" and the bonus for two seconds, or until the next stage
    private IEnumerable<Yield> SpellBonusText(long score)
    {
        var title = BonusText("Spell Card Bonus!", 32, 98, new Rgb(128, 128, 255));
        var points = BonusText("+" + score, 180, 140, new Rgb(255, 128, 128));

        object? stage = CurrentStage;
        for (int i = 0; i < 120 && CurrentStage == stage; i++) yield return Wait.Frame;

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
        DrawLayer = Layers.Default.Effects,
        Position = new System.Numerics.Vector2(x, y),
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
            DrawLayer = Layers.Default.Panel,
            Position = new System.Numerics.Vector2(428, y),
        };
    }
}
