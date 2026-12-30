using static Danmakufu.Host.Native;

namespace Danmakufu.Host;

/// <summary>
/// A number in a bullet description: a constant (a plain <c>float</c> converts to one) or a range each bullet draws its own number
/// from when it is fired (<see cref="Rng.Range"/>), from the stage's random generator, so replays stay the same.
/// </summary>
/// <example>
/// <code>
/// Num speed = 3;                 // the same for every bullet
/// Num scattered = Rng.Range(2, 4);   // drawn anew for each bullet
/// Shot.Fire(Boss.X, Boss.Y, DS.BALL_S_RED, Motion.Linear(speed), Shape.Ring(8));
/// Shot.Fire(Boss.X, Boss.Y, DS.BALL_S_BLUE, Motion.Linear(scattered), Shape.Ring(8));
/// </code>
/// </example>
public readonly record struct Num
{
    internal enum Kind : byte { Constant = 0, Random = 1, Unset = 2 }

    internal Kind Mode { get; }
    internal double A { get; }
    internal double B { get; }

    private Num(Kind mode, double a, double b)
    {
        Mode = mode;
        A = a;
        B = b;
    }

    /// <summary>A constant.</summary>
    public static implicit operator Num(float value) => new(Kind.Constant, value, 0);
    /// <summary>A constant.</summary>
    public static implicit operator Num(double value) => new(Kind.Constant, value, 0);
    /// <summary>A constant.</summary>
    public static implicit operator Num(int value) => new(Kind.Constant, value, 0);

    internal static Num Range(double min, double max) => new(Kind.Random, min, max);
    internal static Num Unset => new(Kind.Unset, 0, 0);

    internal bool IsConstant(out double value)
    {
        value = A;
        return Mode == Kind.Constant;
    }
}

/// <summary>Random numbers inside a bullet description, drawn per bullet: <c>Motion.Linear(speed: Rng.Range(0.5f, 1.5f), angle: Rng.Angle())</c>.</summary>
/// <example>
/// <code>
/// // Every bullet of the ring gets a speed of its own, from the stage's random generator
/// Shot.Fire(Boss.X, Boss.Y, DS.BALL_S_RED, Motion.Linear(speed: Rng.Range(1, 3), angle: Rng.Angle()), Shape.Ring(12));
/// </code>
/// </example>
public static class Rng
{
    /// <summary>A number in [min, max], drawn per bullet.</summary>
    public static Num Range(double min, double max) => Num.Range(min, max);

    /// <summary>An angle in [0, 360], drawn per bullet.</summary>
    public static Num Angle() => Num.Range(0, 360);
}

/// <summary>
/// How a bullet moves, as a value: built once, fired as often as you like (<see cref="Shot.Fire(float, float, BulletStyle, Motion, Shape, ShotOwner)"/>, <see cref="StgObject.Emit"/>). It
/// starts as <see cref="Linear"/> or <see cref="Accel"/> and may change later with <see cref="After"/>, counting from when the bullet
/// is fired. Any number may be an <see cref="Rng.Range"/>.
/// <code>Motion.Accel(speed: 5, angle: 90, accel: -0.08f, max: 0).After(60, Motion.Linear(speed: 5, angle: 135))</code>
/// A bullet made this way moves as the old CreateShotA1 / A2 and ObjMove_AddPatternA1..A5 did with the same numbers.
/// </summary>
public sealed class Motion
{
    // Kinds, as the engine numbers them (Stg/StgFire.hpp)
    internal enum Kind : byte { Linear = 0, Accel = 1, Reset = 2, Change = 3 }

    private const double Uncapped = 0x1000000;

    internal Kind MotionKind { get; private init; }
    internal int Frame { get; private init; }
    internal bool Aim { get; private init; }
    internal Num Speed { get; private init; } = Num.Unset;
    internal Num Angle { get; private init; } = Num.Unset;
    internal Num Acceleration { get; private init; } = Num.Unset;
    internal Num MaxSpeed { get; private init; } = Num.Unset;
    internal Num AngularVelocity { get; private init; } = Num.Unset;
    internal IReadOnlyList<Motion> Changes { get; private init; } = [];

    private Motion() { }

    /// <summary>Straight on at <paramref name="speed"/> toward <paramref name="angle"/> (degrees). With <paramref name="aim"/>, the angle is from the line to the player.</summary>
    public static Motion Linear(Num speed, Num angle = default, bool aim = false) =>
        new() { MotionKind = Kind.Linear, Speed = speed, Angle = OrZero(angle), Aim = aim };

    /// <summary>
    /// Speeding up by <paramref name="accel"/> each frame (slowing down if negative) until <paramref name="max"/>, turning by
    /// <paramref name="spin"/> degrees a frame. Without a max a bullet that slows down stops at 0 and one that speeds up has no cap.
    /// </summary>
    public static Motion Accel(Num speed, Num angle = default, Num accel = default, Num? max = null, Num spin = default, bool aim = false)
    {
        accel = OrZero(accel);
        Num cap = max ?? (accel.IsConstant(out double a) && a > 0 ? Uncapped : 0);
        return new()
        {
            MotionKind = Kind.Accel, Speed = speed, Angle = OrZero(angle), Acceleration = accel, MaxSpeed = cap,
            AngularVelocity = OrZero(spin), Aim = aim,
        };
    }

    /// <summary>For <see cref="After"/> only: changes just what is given, leaving the rest (the old ObjMove_AddPatternA2..A5). With <paramref name="aim"/>, the angle is from the line to the player at that moment.</summary>
    public static Motion Change(Num? speed = null, Num? angle = null, Num? accel = null, Num? max = null, Num? spin = null, bool aim = false) =>
        new()
        {
            MotionKind = Kind.Change, Speed = speed ?? Num.Unset, Angle = angle ?? Num.Unset, Acceleration = accel ?? Num.Unset,
            MaxSpeed = max ?? Num.Unset, AngularVelocity = spin ?? Num.Unset, Aim = aim,
        };

    /// <summary>
    /// A copy that changes to <paramref name="motion"/> <paramref name="frames"/> frames after the bullet is fired. A
    /// <see cref="Linear"/> there zeroes everything it does not set; <see cref="Accel"/> sets all five numbers; <see cref="Change"/>
    /// only what it gives.
    /// </summary>
    /// <exception cref="ArgumentOutOfRangeException"><paramref name="frames"/> is negative.</exception>
    /// <exception cref="ArgumentException"><paramref name="motion"/> has changes of its own.</exception>
    public Motion After(int frames, Motion motion)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(frames);
        if (motion.Changes.Count > 0) throw new ArgumentException("A motion given to After cannot have changes of its own.", nameof(motion));
        Motion change = new()
        {
            MotionKind = motion.MotionKind switch { Kind.Linear => Kind.Reset, Kind.Accel => Kind.Change, var k => k },
            Frame = frames, Aim = motion.Aim, Speed = motion.Speed, Angle = motion.Angle, Acceleration = motion.Acceleration,
            MaxSpeed = motion.MaxSpeed, AngularVelocity = motion.AngularVelocity,
        };
        return new()
        {
            MotionKind = MotionKind, Frame = Frame, Aim = Aim, Speed = Speed, Angle = Angle, Acceleration = Acceleration,
            MaxSpeed = MaxSpeed, AngularVelocity = AngularVelocity, Changes = [.. Changes, change],
        };
    }

    private static Num OrZero(Num value) => value.Mode == Num.Kind.Unset || value == default ? (Num)0 : value;

    internal void Encode(List<double> into)
    {
        EncodeOne(into, this);
        foreach (Motion change in Changes) EncodeOne(into, change);
    }

    private static void EncodeOne(List<double> into, Motion m)
    {
        into.Add((double)m.MotionKind);
        into.Add(m.Frame);
        into.Add(m.Aim ? 1 : 0);
        foreach (Num n in (ReadOnlySpan<Num>)[m.Speed, m.Angle, m.Acceleration, m.MaxSpeed, m.AngularVelocity])
        {
            into.Add((double)n.Mode);
            into.Add(n.A);
            into.Add(n.B);
        }
    }
}

/// <summary>
/// Where the bullets of one fire go: their count and angles (added to the motion's angle), how far from the fire point they start,
/// and copies of each (<c>stack</c>), each <c>stackSpeed</c> faster.
/// <code>Shape.Ring(24)   Shape.Spread(5, arc: 60)   Shape.Ring(12, stack: 3, stackSpeed: 0.5f, radius: 16)</code>
/// </summary>
public readonly record struct Shape
{
    internal enum Kind : byte { Single = 0, Ring = 1, Spread = 2 }

    internal Kind ShapeKind { get; private init; }
    /// <summary>Bullets per fire across (the <c>n</c> of <see cref="Ring"/> and <see cref="Spread"/>).</summary>
    public int Ways { get; private init; }
    /// <summary>The fan of a <see cref="Spread"/>, in degrees (0 for the others).</summary>
    public double Arc { get; private init; }
    /// <summary>Turns the whole shape, in degrees, added to the motion's angle.</summary>
    public double Angle { get; private init; }
    /// <summary>How far from the fire point the bullets start, in pixels, along their own direction.</summary>
    public double Radius { get; private init; }
    /// <summary>Copies of each bullet (1: none).</summary>
    public int Stack { get; private init; }
    /// <summary>How much faster each copy is than the one before, in pixels a frame.</summary>
    public double StackSpeed { get; private init; }

    /// <summary>How many bullets one fire makes.</summary>
    public int Count => Math.Max(1, Ways) * Math.Max(1, Stack);

    /// <summary>One bullet (the default), turned by <paramref name="angle"/>.</summary>
    public static Shape Single(double angle = 0, double radius = 0) =>
        new() { ShapeKind = Kind.Single, Ways = 1, Angle = angle, Radius = radius, Stack = 1 };

    /// <summary><paramref name="n"/> bullets evenly around a circle, the first at <paramref name="angle"/>.</summary>
    /// <exception cref="ArgumentOutOfRangeException"><paramref name="n"/> or <paramref name="stack"/> is below 1.</exception>
    public static Shape Ring(int n, double angle = 0, double radius = 0, int stack = 1, double stackSpeed = 0) =>
        Make(Kind.Ring, n, 0, angle, radius, stack, stackSpeed);

    /// <summary><paramref name="n"/> bullets fanned over <paramref name="arc"/> degrees, centred on <paramref name="angle"/>.</summary>
    /// <exception cref="ArgumentOutOfRangeException"><paramref name="n"/> or <paramref name="stack"/> is below 1.</exception>
    public static Shape Spread(int n, double arc, double angle = 0, double radius = 0, int stack = 1, double stackSpeed = 0) =>
        Make(Kind.Spread, n, arc, angle, radius, stack, stackSpeed);

    private static Shape Make(Kind kind, int n, double arc, double angle, double radius, int stack, double stackSpeed)
    {
        ArgumentOutOfRangeException.ThrowIfLessThan(n, 1);
        ArgumentOutOfRangeException.ThrowIfLessThan(stack, 1);
        return new() { ShapeKind = kind, Ways = n, Arc = arc, Angle = angle, Radius = radius, Stack = stack, StackSpeed = stackSpeed };
    }

    internal void Encode(List<double> into)
    {
        Shape s = Ways == 0 ? Single() : this; // default(Shape) is one bullet
        into.AddRange([(double)s.ShapeKind, s.Ways, s.Arc, s.Angle, s.Radius, s.Stack, s.StackSpeed]);
    }
}

/// <summary>How a bullet looks: a graphic of the loaded shot sheet and the frames of its spawn effect. A bare graphic id converts to one.</summary>
/// <param name="Graphic">The graphic id in the loaded shot sheet (<see cref="DS"/> for the default one).</param>
/// <param name="Delay">Frames of spawn effect before the bullet acts (0: none).</param>
/// <example>
/// <code>
/// BulletStyle small = DS.BALL_S_RED;                 // a graphic, no delay
/// Shot.FireOne(Boss.X, Boss.Y, small.WithDelay(10), Motion.Linear(2, 90));
/// </code>
/// </example>
public readonly record struct BulletStyle(int Graphic, int Delay = 0)
{
    /// <summary>A graphic with no spawn effect: <c>DS.BALL_M_RED</c> wherever a style is asked for.</summary>
    public static implicit operator BulletStyle(int graphic) => new(graphic);

    /// <summary>This style with another delay.</summary>
    public BulletStyle WithDelay(int delay) => this with { Delay = delay };
}

internal static class BulletSpec
{
    private const int Version = 1;
    private const int VersionProgram = 2;

    public static double[] Encode(BulletStyle style, Motion motion, Shape shape, ShotOwner owner) =>
        Encode(style, motion, shape, owner, null, null, null);

    public static double[] Encode(BulletStyle style, Motion? motion, Shape shape, ShotOwner owner, BulletProgram? program,
                                  ProgramUniforms? uniforms, ProgramGroup? group)
    {
        // A programmed bullet may start at rest and take its speed from spawn()
        motion ??= program != null ? Motion.Linear(0) : null;
        ArgumentNullException.ThrowIfNull(motion);
        var data = new List<double>(32) { program != null ? VersionProgram : Version, style.Graphic, style.Delay, (int)owner };
        shape.Encode(data);
        program?.Encode(data, uniforms, group);
        motion.Encode(data);
        return [.. data];
    }
}

/// <summary>Fires a description from an object on its own, natively: see <see cref="StgObject.Emit"/>.</summary>
/// <example>
/// <code>
/// Shot ball = Shot.FireOne(Boss.X, Boss.Y, DS.BALL_L_RED, Motion.Linear(2, 90));
/// Emitter trail = ball.Emit(DS.BALL_S_RED, Motion.Linear(speed: Rng.Range(0.5, 1.5), angle: Rng.Angle()), every: 3);
/// yield return Wait.Frames(120);
/// trail.Stop();   // the ball flies on
/// </code>
/// </example>
public sealed class Emitter
{
    internal Emitter(int id) => Id = id;

    internal int Id { get; }

    /// <summary>True while it has fires left and its object exists.</summary>
    public bool IsActive => Id != 0 && Stg_Emitter_IsActive(Id) != 0;

    /// <summary>Stops it; it fires no more.</summary>
    public void Stop() => Stg_Emitter_Stop(Id);

    /// <summary>A wait: done once it is no longer active.</summary>
    public Yield Done => Wait.Until(() => !IsActive);
}

public sealed partial class Shot
{
    /// <summary>
    /// Fires a description from (x, y) in one native call, whatever the bullet count, and returns the shots it made (fewer if the shot
    /// cap was reached). Rng numbers are drawn per bullet, in shape order.
    /// <code>Shot.Fire(x, y, ShotData.RiceSBlue, Motion.Linear(speed: 3), Shape.Ring(24));</code>
    /// </summary>
    public static unsafe Shot[] Fire(float x, float y, BulletStyle style, Motion motion, Shape shape = default, ShotOwner owner = ShotOwner.Enemy)
    {
        double[] data = BulletSpec.Encode(style, motion, shape, owner);
        int capacity = shape.Ways == 0 ? 1 : shape.Count;
        Span<int> ids = capacity <= 256 ? stackalloc int[capacity] : new int[capacity];
        int made;
        fixed (double* spec = data)
        fixed (int* p = ids)
        {
            made = Stg_Fire(spec, data.Length, x, y, p, capacity);
        }
        var shots = new Shot[made];
        for (int i = 0; i < made; i++) shots[i] = new Shot(ids[i]);
        return shots;
    }

    /// <summary>
    /// Fires bullets a bullet program drives (in place of the motion's later changes): <paramref name="motion"/> is how they start
    /// (at rest if left out), <paramref name="uniforms"/> the program's batch uniforms for this fire, <paramref name="group"/> a
    /// group whose group uniforms they read (a new one of their own by default).
    /// <code>Shot.Fire(x, y, DS.RICE_S_BLUE, wave, Shape.Ring(24), uniforms: new() { { "amplitude", 40.0 } });</code>
    /// </summary>
    /// <exception cref="ArgumentException">A uniform the program does not have, or one that belongs to the group.</exception>
    public static unsafe Shot[] Fire(float x, float y, BulletStyle style, BulletProgram program, Shape shape = default,
                                     Motion? motion = null, ProgramUniforms? uniforms = null, ProgramGroup? group = null,
                                     ShotOwner owner = ShotOwner.Enemy)
    {
        ArgumentNullException.ThrowIfNull(program);
        double[] data = BulletSpec.Encode(style, motion, shape, owner, program, uniforms, group);
        int capacity = shape.Ways == 0 ? 1 : shape.Count;
        Span<int> ids = capacity <= 256 ? stackalloc int[capacity] : new int[capacity];
        int made;
        fixed (double* spec = data)
        fixed (int* p = ids)
        {
            made = Stg_Fire(spec, data.Length, x, y, p, capacity);
        }
        var shots = new Shot[made];
        for (int i = 0; i < made; i++) shots[i] = new Shot(ids[i]);
        return shots;
    }

    /// <summary><see cref="Fire(float, float, BulletStyle, Motion, Shape, ShotOwner)"/> for one bullet: the shot, or a dead one (deleted; every call does nothing) at the shot cap - never null.</summary>
    public static unsafe Shot FireOne(float x, float y, BulletStyle style, Motion motion, ShotOwner owner = ShotOwner.Enemy)
    {
        double[] data = BulletSpec.Encode(style, motion, default, owner);
        int id = -1;
        fixed (double* spec = data)
        {
            if (Stg_Fire(spec, data.Length, x, y, &id, 1) == 0) id = -1;
        }
        return new Shot(id);
    }
}

public abstract partial class StgObject
{
    /// <summary>
    /// Fires a description from this object's position every <paramref name="every"/> frames, <paramref name="times"/> times (0:
    /// until stopped), for as long as the object exists - natively, with no script call per bullet. The first fire is in this frame,
    /// after the scripts. Called from a task, the emitter counts as that task's work: the script is not over while it still fires.
    /// <code>ball.Emit(small, Motion.Linear(speed: Rng.Range(0.5, 1.5), angle: Rng.Angle()), times: 300);</code>
    /// </summary>
    /// <exception cref="ArgumentOutOfRangeException"><paramref name="every"/> is below 1.</exception>
    public unsafe Emitter Emit(BulletStyle style, Motion motion, Shape shape = default, int every = 1, int times = 0, ShotOwner owner = ShotOwner.Enemy)
    {
        ArgumentOutOfRangeException.ThrowIfLessThan(every, 1);
        double[] data = BulletSpec.Encode(style, motion, shape, owner);
        int id;
        fixed (double* spec = data) id = Stg_Emitter_Create(spec, data.Length, Handle, every, times);
        var emitter = new Emitter(id);
        if (id != 0) TaskManager.Current?.Add(Watch(emitter));
        return emitter;
    }

    private static IEnumerable<Yield> Watch(Emitter emitter)
    {
        while (emitter.IsActive) yield return Wait.Frame;
    }
}
