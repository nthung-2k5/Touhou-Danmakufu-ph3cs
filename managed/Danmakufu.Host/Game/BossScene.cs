namespace Danmakufu.Host;

/// <summary>
/// One step of a boss fight - what the old language called a Single script run inside an <c>ObjEnemyBossScene</c>
/// (a non-spell attack, a spell card ...). The scene asks it for its life, timer and spell data (the old
/// <c>@Event EV_REQUEST_*</c> answers, here plain virtual properties), creates the boss <see cref="Enemy"/> objects
/// for it, then runs its <see cref="DanmakufuScript.Initialize"/>/<see cref="DanmakufuScript.MainLoop"/> like any
/// script. The step ends when its boss(es) are down and the script has deleted them; the scene then moves on.
/// </summary>
/// <example>
/// <code>
/// [Script(ScriptType.Single, Id = "spell", Title = "Spell card", Text = "")]
/// public sealed class Spell : BossStep
/// {
///     public override double Life =&gt; 2000;
///     public override double TimerSeconds =&gt; 60;
///     public override bool IsSpell =&gt; true;
///     public override long SpellScore =&gt; 1000000;
///
///     public override IEnumerable&lt;Yield&gt; MainLoop()
///     {
///         yield return Boss.Defeated;   // by shots, or because the time ran out
///         Boss.Delete();                // the step ends once the boss is gone
///     }
/// }
/// </code>
/// </example>
public abstract class BossStep : DanmakufuScript
{
    /// <summary>EV_REQUEST_LIFE for a single boss.</summary>
    public virtual double Life => 100;

    /// <summary>EV_REQUEST_LIFE when the step has several bosses (one entry each).</summary>
    public virtual IReadOnlyList<double> Lives => [Life];

    /// <summary>EV_REQUEST_TIMER: time limit in seconds (0 = none). When it runs out the boss life is set to 0.</summary>
    public virtual double TimerSeconds => 0;

    /// <summary>EV_REQUEST_IS_SPELL. A step may also become a spell card later by calling <see cref="StartSpell"/>.</summary>
    public virtual bool IsSpell => false;

    /// <summary>EV_REQUEST_SPELL_SCORE: the bonus for capturing the spell card.</summary>
    public virtual long SpellScore => 0;

    /// <summary>EV_REQUEST_IS_LAST_SPELL: the last spell card of the fight (the HUD and effects may treat it differently).</summary>
    public virtual bool IsLastSpell => false;

    /// <summary>A durable spell keeps its full bonus no matter how long it took.</summary>
    public virtual bool IsDurable => false;

    /// <summary>True: every boss must be down to end the step; false: one is enough.</summary>
    public virtual bool RequireAllDown => true;

    /// <summary>
    /// Whether the spell card counts as captured, asked when its bosses are down. Override it for other rules; as it is: in time (a
    /// durable spell may time out), with no bomb and no miss.
    /// </summary>
    /// <example>
    /// <code>
    /// public override bool IsCaptured =&gt; !Scene.IsTimedOut &amp;&amp; Scene.ShootdownCount == 0;   // bombs are allowed
    /// </code>
    /// </example>
    public virtual bool IsCaptured => (IsDurable || !Scene.IsTimedOut) && Scene.ShootdownCount == 0 && Scene.BombCount == 0;

    /// <summary>
    /// The bonus the spell is worth right now. Override it for other rules; as it is: <see cref="SpellScore"/>, shrinking with the
    /// clock unless the spell is durable or has no time limit. It is never more than the full bonus.
    /// </summary>
    public virtual long CurrentBonus => IsDurable || Scene.OriginalTimerFrames <= 0
        ? SpellScore
        : (long)(SpellScore * Math.Min((double)Scene.TimerFrames / Scene.OriginalTimerFrames, 1));

    /// <summary>
    /// The step's clock: given the frames that are left, returns how many are left after this frame (fractions count; at 0 the time is
    /// up). Asked every frame while there is time left. Override it to pause the clock, or to run it at another speed.
    /// </summary>
    /// <example>
    /// <code>
    /// public override double NextTimer(double frames) =&gt; Boss.Y &lt; 0 ? frames : base.NextTimer(frames);   // waits for the boss
    /// </code>
    /// </example>
    public virtual double NextTimer(double frames) => frames - 1;

    /// <summary>The scene running this step.</summary>
    public BossScene Scene { get; internal set; } = null!;

    /// <summary>The boss objects the scene created for this step (<see cref="Lives"/> entries), already in the stage.</summary>
    public IReadOnlyList<Enemy> Bosses { get; internal set; } = [];

    /// <summary>The first (usually only) boss - the old <c>ObjEnemy_Create(OBJ_ENEMY_BOSS)</c> object.</summary>
    protected Enemy Boss => Bosses[0];

    /// <summary>ObjEnemyBossScene_StartSpell: this step is now a spell card (the HUD announces it, the bonus rules apply).</summary>
    protected void StartSpell() => Scene.StartSpell();

    // What the scene tells its step. The old EV_START_BOSS_STEP has no method here: that is Initialize.

    /// <summary>
    /// This step became a spell card (EV_START_BOSS_SPELL). With <see cref="IsSpell"/> it comes right after
    /// <see cref="DanmakufuScript.Initialize"/>; otherwise it is called from inside <see cref="StartSpell"/>.
    /// </summary>
    public virtual void OnSpellStarted() { }

    /// <summary>
    /// The timer ran out (EV_TIMEOUT). The bosses' life has just been set to 0, which ends the step; a durable spell can still be captured
    /// (<see cref="OnSpellGained"/> follows in the same frame).
    /// </summary>
    public virtual void OnTimeout() { }

    /// <summary>This spell card was captured (EV_GAIN_SPELL); <paramref name="bonus"/> is already added to the score.</summary>
    public virtual void OnSpellGained(long bonus) { }

    /// <summary>
    /// The scene is done with this step (EV_END_BOSS_STEP): its bosses are deleted and the next step, if any, is about to start. Tasks of
    /// this step, those started here included, still run until they end. Not called when the whole stage is stopped in the middle of a step.
    /// </summary>
    public virtual void OnStepEnded() { }
}

/// <summary>
/// ObjEnemyBossScene: runs boss steps one after another (several steps with the same group number are fought together
/// in order, then the next group), keeps the spell-card timer, applies the capture-bonus rules and feeds the HUD
/// (boss life bar, timer, spell announcements). Add it to a script with <c>AddTask(scene.Run())</c>.
/// </summary>
/// <example>
/// <code>
/// IReadOnlyList&lt;StepResult&gt; results = await BossScene.Fight(new Attack(), new Spell());
/// if (results.All(step =&gt; !step.Spell || step.Captured)) Stage.AddScore(1000000);
/// </code>
/// </example>
public sealed class BossScene
{
    private const int StandardFps = 60;
    private const int MaxReadyFrames = 10 * StandardFps;

    // Debug aid for trying fights hands-off: DNH_BOSS_LIFE=0.02 scales every boss's life.
    private static readonly double DebugLifeScale =
        double.TryParse(Environment.GetEnvironmentVariable("DNH_BOSS_LIFE"), System.Globalization.CultureInfo.InvariantCulture, out double v) ? v : 1;

    /// <summary>The scene currently running (what the HUD shows); null outside boss fights.</summary>
    public static BossScene? Current { get; private set; }

    /// <summary>The stage is over: a scene stopped in the middle of a fight must not stay current for the next one.</summary>
    internal static void ForgetCurrent() => Current = null;

    private sealed class Running
    {
        public required BossStep Step;
        public required TaskManager Tasks;
        public required List<Enemy> Bosses;
        public double Timer; // frames, in fractions if the step's clock counts so
        public required List<(float X, float Y)> LastPositions; // where each boss was last seen (a deleted boss can't be asked)
        public int OriginalTimer;
        public bool RanOut; // the timer reached 0
        public bool ClockFailed; // the step's NextTimer threw: the time runs as usual
        public bool Spell;
        public bool ReadyNext;
        public int ReadyFrames; // since ReadyNext
        public int ShootdownsAtStart;
        public int BombsAtStart;
    }

    private readonly List<List<BossStep>> _groups = [];
    private readonly List<Running> _running = [];
    private Running? _active;
    private int _group;
    private int _index = -1;

    private readonly List<StepResult> _results = [];

    /// <summary>How each step that has ended went, in order (<see cref="Fight"/> returns them).</summary>
    public IReadOnlyList<StepResult> Results => _results;

    /// <summary>
    /// Plays a boss fight of <paramref name="steps"/>, one after the other, and returns how each step ended, in order:
    /// <c>IReadOnlyList&lt;StepResult&gt; results = await BossScene.Fight(new Attack(), new Spell());</c>.
    /// </summary>
    public static async DanmakuTask<IReadOnlyList<StepResult>> Fight(params BossStep[] steps)
    {
        var scene = new BossScene();
        foreach (BossStep step in steps) scene.Add(0, step);
        await scene.Run();
        return scene.Results;
    }

    /// <summary>True once every step has been played (the old <c>Obj_IsDeleted(scene)</c>); steps may still be finishing.</summary>
    public bool IsDeleted { get; private set; }

    /// <summary>A spell card begins (<see cref="BossStep.IsSpell"/> or <c>StartSpell()</c>).</summary>
    public event Action? SpellStarted;

    /// <summary>A spell card was captured; the argument is the bonus (already added to the score).</summary>
    public event Action<long>? SpellGained;

    /// <summary>The active step ended and the next one is about to start.</summary>
    public event Action? StepEnded;

    /// <summary>ObjEnemyBossScene_Add: adds a step to group <paramref name="group"/> (from 0). The steps of a group play one after another, its bosses sharing the life bar; the groups follow each other.</summary>
    public void Add(int group, BossStep step)
    {
        while (_groups.Count <= group) _groups.Add([]);
        _groups[group].Add(step);
    }

    // --- Information for the HUD (the old INFO_* values) ---
    /// <summary>Whether a step is being played.</summary>
    public bool IsActive => _active is not null;
    /// <summary>The step being played, if any (it receives the stage's events).</summary>
    internal BossStep? ActiveStep => _active?.Step;
    /// <summary>Whether the step being played is a spell card (INFO_IS_SPELL).</summary>
    public bool IsSpell => _active?.Spell ?? false;
    /// <summary>Whether the step being played is the last spell (INFO_IS_LAST_SPELL).</summary>
    public bool IsLastSpell => _active?.Step.IsLastSpell ?? false;
    /// <summary>Whether the step being played is a durable spell (INFO_IS_DURABLE_SPELL).</summary>
    public bool IsDurable => _active?.Step.IsDurable ?? false;
    /// <summary>The first boss of the active step (what a magic circle follows, say), if it still exists.</summary>
    public Enemy? PrimaryBoss => _active is { Bosses: [var boss, ..] } && !boss.IsDeleted ? boss : null;

    /// <summary>How often the player was hit / used a bomb during the active step (INFO_PLAYER_SHOOTDOWN_COUNT / SPELL_COUNT).</summary>
    public int ShootdownCount => _active is null ? 0 : StageFramework.PlayerShootdowns - _active.ShootdownsAtStart;

    /// <summary>How often the player bombed during the active step (INFO_PLAYER_SPELL_COUNT).</summary>
    public int BombCount => _active is null ? 0 : StageFramework.PlayerBombs - _active.BombsAtStart;

    /// <summary>Frames left on the active step's timer (INFO_TIMERF).</summary>
    public int TimerFrames => (int)Math.Ceiling(_active?.Timer ?? 0);
    /// <summary>The active step's full timer, in frames (INFO_ORGTIMERF).</summary>
    public int OriginalTimerFrames => _active?.OriginalTimer ?? 0;

    /// <summary>Whole seconds left (INFO_TIMER).</summary>
    public int TimerSeconds => TimerFrames / StandardFps;

    /// <summary>
    /// ObjEnemyBossScene_SetSpellTimer: sets what is left of the active step's time, in frames. More than the step began with does not
    /// raise the bonus above the full one.
    /// </summary>
    public void SetTimer(int frames)
    {
        if (_active is not null) _active.Timer = frames;
    }

    /// <summary>Whether the active step's time is up. Never true for a step without a time limit.</summary>
    public bool IsTimedOut => _active is { Timer: <= 0 } active && (active.OriginalTimer > 0 || active.RanOut);

    /// <summary>The bonus the spell is worth right now (the step's <see cref="BossStep.CurrentBonus"/>).</summary>
    public long SpellScore => _active?.Step.CurrentBonus ?? 0;

    /// <summary>How many step groups are still to come after the current one.</summary>
    public int RemainingSteps => Math.Max(_groups.Count - _group - 1, 0);

    /// <summary>The full life of the current group's steps added up (INFO_ACTIVE_STEP_TOTAL_MAX_LIFE): the length of the life bar.</summary>
    public double ActiveStepTotalMaxLife => _group < _groups.Count ? _groups[_group].Sum(s => s.Lives.Sum()) : 0;

    /// <summary>The life left in the current group, the step being played and those after it (INFO_ACTIVE_STEP_TOTAL_LIFE).</summary>
    public double ActiveStepTotalLife
    {
        get
        {
            if (_group >= _groups.Count) return 0;
            double total = 0;
            for (int i = Math.Max(_index, 0); i < _groups[_group].Count; i++)
            {
                if (i == _index && _active is not null) total += _active.Bosses.Sum(b => b.Life);
                else total += _groups[_group][i].Lives.Sum();
            }
            return total;
        }
    }

    /// <summary>Cumulative life share at the end of each step of the group (for the bar's dividers).</summary>
    public IReadOnlyList<double> ActiveStepLifeRates
    {
        get
        {
            if (_group >= _groups.Count) return [];
            double max = ActiveStepTotalMaxLife;
            double rate = 0;
            var result = new List<double>();
            foreach (BossStep step in _groups[_group])
            {
                rate += max > 0 ? step.Lives.Sum() / max : 0;
                result.Add(rate);
            }
            return result;
        }
    }

    internal void StartSpell()
    {
        if (_active is null || _active.Spell) return;
        _active.Spell = true;
        ScriptCall.Guarded(_active.Step, nameof(BossStep.OnSpellStarted), _active.Step.OnSpellStarted);
        SpellStarted?.Invoke();
    }

    /// <summary>Runs the whole fight; ends once every step has been played and all their tasks have finished.</summary>
    public IEnumerable<Yield> Run()
    {
        Current = this;
        try
        {
            if (!NextStep()) IsDeleted = true;

            while (true)
            {
                foreach (Running r in _running.ToArray())
                {
                    r.Tasks.Tick();
                    // The active step stays even with no task left: one of its handlers can still start one
                    if (r.Tasks.Count == 0 && r != _active) _running.Remove(r);
                }

                if (!IsDeleted) Work();
                if (IsDeleted && _running.Count == 0) break;

                yield return Wait.Frame;
            }
        }
        finally
        {
            // Also when the scene is stopped mid-fight. The steps' tasks are the scene's to stop: their using and finally blocks run from here
            foreach (Running r in _running.ToArray()) r.Tasks.Clear();
            _running.Clear();
            if (Current == this) Current = null;
        }
    }

    // What the step's own clock makes of the time left. One that fails is not asked again: the time runs as usual then.
    private static double NextTimer(Running cur)
    {
        double left = cur.Timer - 1;
        if (!cur.ClockFailed)
        {
            cur.ClockFailed = true;
            ScriptCall.Guarded(cur.Step, nameof(BossStep.NextTimer), () =>
            {
                double next = cur.Step.NextTimer(cur.Timer);
                if (!double.IsFinite(next)) throw new InvalidOperationException($"it has to return a number of frames, not {next}");
                left = next;
                cur.ClockFailed = false;
            });
        }
        return Math.Max(left, 0);
    }

    private void Work()
    {
        Running cur = _active!;
        for (int i = 0; i < cur.Bosses.Count; i++)
        {
            if (!cur.Bosses[i].IsDeleted) cur.LastPositions[i] = (cur.Bosses[i].X, cur.Bosses[i].Y);
        }

        if (cur.ReadyNext)
        {
            // Wait until the step's script has removed its bosses, then start the next one. A script that has failed (an exception in its
            // end sequence) would never remove them and the fight would stand still for good: after ten seconds they are removed here.
            if (++cur.ReadyFrames > MaxReadyFrames)
            {
                foreach (Enemy boss in cur.Bosses.Where(b => !b.IsDeleted))
                {
                    ScriptLog.Warning($"{cur.Step.GetType().Name} did not remove its boss in ten seconds: removing it");
                    boss.Delete();
                }
            }
            if (cur.Bosses.All(b => b.IsDeleted) && !NextStep()) IsDeleted = true;
            return;
        }

        bool zeroTimer = false;
        if (cur.Timer > 0)
        {
            cur.Timer = NextTimer(cur);
            if (cur.Timer <= 0) zeroTimer = cur.RanOut = true;
        }

        bool endLastSpell = cur.Step.IsLastSpell && StageFramework.PlayerShootdowns > cur.ShootdownsAtStart;

        if (zeroTimer || endLastSpell)
        {
            foreach (Enemy boss in cur.Bosses) boss.Life = 0;
        }
        if (zeroTimer) ScriptCall.Guarded(cur.Step, nameof(BossStep.OnTimeout), cur.Step.OnTimeout);

        bool ready = cur.Step.RequireAllDown
            ? cur.Bosses.All(b => b.IsDeleted || b.Life <= 0)
            : cur.Bosses.Any(b => b.IsDeleted || b.Life <= 0);

        if (!ready) return;

        bool captured = false;
        long bonus = 0;
        if (cur.Spell)
        {
            // The step may have rules of its own; an exception in them loses the capture
            long score = 0;
            ScriptCall.Guarded(cur.Step, nameof(BossStep.IsCaptured), () =>
            {
                if (!cur.Step.IsCaptured) return;
                score = cur.Step.CurrentBonus;
                captured = true;
            });
            if (captured)
            {
                bonus = score;
                Stage.AddScore(score);
                ScriptCall.Guarded(cur.Step, nameof(BossStep.OnSpellGained), () => cur.Step.OnSpellGained(score));
                SpellGained?.Invoke(score);
            }
        }
        _results.Add(new StepResult(cur.Step, cur.Spell, captured, bonus));
        cur.ReadyNext = true;
    }

    private bool NextStep()
    {
        Running? old = _active;
        if (old is not null)
        {
            ScriptCall.Guarded(old.Step, nameof(BossStep.OnStepEnded), old.Step.OnStepEnded);
            StepEnded?.Invoke();
            if (old.Tasks.Count == 0) _running.Remove(old); // now, so that the scene ends in the frame its last step does
        }

        _index++;
        if (_group >= _groups.Count)
        {
            _active = null;
            return false;
        }
        if (_index >= _groups[_group].Count)
        {
            _index = 0;
            do
            {
                _group++;
                if (_group >= _groups.Count)
                {
                    _active = null;
                    return false;
                }
            }
            while (_groups[_group].Count == 0);
        }

        BossStep step = _groups[_group][_index];

        // The step's bosses: one per entry of Lives, continuing from where the previous step's bosses were.
        var bosses = new List<Enemy>();
        IReadOnlyList<double> lives = step.Lives;
        for (int i = 0; i < lives.Count; i++)
        {
            Enemy boss = Enemy.Create(isBoss: true);
            boss.Life = lives[i] * DebugLifeScale;
            // The next boss appears where the previous one was (even though that one is gone by now)
            (float X, float Y) at = old is not null && i < old.LastPositions.Count ? old.LastPositions[i] : (0, 0);
            if (old is not null && i < old.LastPositions.Count)
            {
                boss.X = at.X;
                boss.Y = at.Y;
            }
            bosses.Add(boss);
        }

        var tasks = new TaskManager();
        step.Attach(tasks, Scheduler.ScriptDirectoryOf(step.GetType().Assembly));
        step.Scene = this;
        step.Bosses = bosses;

        int timer = (int)Math.Round(step.TimerSeconds * StandardFps);
        _active = new Running
        {
            Step = step,
            Tasks = tasks,
            Bosses = bosses,
            LastPositions = bosses.Select(b => (b.X, b.Y)).ToList(),
            Timer = timer,
            OriginalTimer = timer,
            Spell = false,
            ShootdownsAtStart = StageFramework.PlayerShootdowns,
            BombsAtStart = StageFramework.PlayerBombs,
        };
        _running.Add(_active);

        TaskManager.RunScriptCode(step.Initialize);
        tasks.AddNextFrame(step.MainLoop());

        if (step.IsSpell) StartSpell();
        return true;
    }
}

/// <summary>How a step of a boss fight ended: was it a spell card, was it captured, and the bonus that added (0 when not captured).</summary>
/// <param name="Step">The step that was played.</param>
/// <param name="Spell">Whether it was a spell card.</param>
/// <param name="Captured">Whether the spell card was captured: see <see cref="BossStep.IsCaptured"/>.</param>
/// <param name="Bonus">The bonus added to the score; 0 when not captured.</param>
/// <example>
/// <code>
/// foreach (StepResult step in await BossScene.Fight(new Attack(), new Spell()))
/// {
///     if (step is { Spell: true, Captured: true }) Stage.AddScore(step.Bonus);
/// }
/// </code>
/// </example>
public sealed record StepResult(BossStep Step, bool Spell, bool Captured, long Bonus);
