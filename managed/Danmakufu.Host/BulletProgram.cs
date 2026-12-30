using System.Collections;
using System.Reflection;
using static Danmakufu.Host.Native;

namespace Danmakufu.Host;

/// <summary>
/// A bullet program (docs/scripting/bullet-programs.md): a small program in its own language that runs natively on
/// every bullet it drives, each frame, with no script call per bullet. Load it once, then fire bullets with it
/// (<see cref="Shot.Fire(float, float, BulletStyle, BulletProgram, Shape, Motion?, ProgramUniforms?, ProgramGroup?, ShotOwner)"/>).
/// Programs name shot styles by the <see cref="DS"/> names (<c>style BALL_S_RED</c>); <see cref="DefineStyle"/> adds others.
/// </summary>
/// <example>
/// <code>
/// BulletProgram wave = BulletProgram.Source("""
///     uniform amplitude = 30
///     fn update()
///         ANGLE += amplitude * 0.1 * cos(AGE * 6)
///     """);
/// Shot.Fire(Boss.X, Boss.Y, DS.RICE_S_BLUE, wave, Shape.Ring(24), Motion.Linear(speed: 2), new() { { "amplitude", 40.0 } });
/// </code>
/// </example>
public sealed class BulletProgram
{
    static BulletProgram()
    {
        foreach (FieldInfo field in typeof(DS).GetFields(BindingFlags.Public | BindingFlags.Static))
        {
            if (field.IsLiteral && field.FieldType == typeof(int)) Stg_Program_DefineStyle(field.Name, (int)field.GetRawConstantValue()!);
        }
    }

    private BulletProgram(int id, string name)
    {
        Id = id;
        Name = name;
    }

    internal int Id { get; }

    /// <summary>The file it was loaded from, or "&lt;inline&gt;".</summary>
    public string Name { get; }

    private static BulletProgram Wrap(int id, string name) =>
        id >= 0 ? new BulletProgram(id, name)
                : throw new InvalidOperationException($"bullet program {name} does not compile:\n{LastErrors()}");

    // The errors of the last load that failed, one per line
    private static unsafe string LastErrors()
    {
        var bytes = new byte[Stg_Program_LastErrorsLength()];
        int count;
        fixed (byte* p = bytes) count = Stg_Program_CopyLastErrors(p, bytes.Length);
        return System.Text.Encoding.UTF8.GetString(bytes, 0, count);
    }


    /// <summary>A program file, loaded once: loading it again gives the same program.</summary>
    /// <exception cref="InvalidOperationException">The file is missing or does not compile; the message holds the errors.</exception>
    public static BulletProgram Load(string path) => Wrap(Stg_Program_Load(path), path);

    /// <summary>A program from its text.</summary>
    /// <exception cref="InvalidOperationException">The text does not compile; the message holds the errors.</exception>
    public static BulletProgram Source(string text) => Wrap(Stg_Program_Source(text), "<inline>");

    /// <summary>
    /// The built-in program the Motion presets compile to: every bullet fired without a program runs it. It has no hooks (the
    /// engine's movement does it all) and, unlike other programs, keeps the motion's later changes.
    /// </summary>
    public static BulletProgram MotionPreset => Wrap(Stg_Program_MotionPreset(), "<motion>");

    /// <summary>A style name programs may use, for a shot-data id.</summary>
    public static void DefineStyle(string name, BulletStyle style)
    {
        Stg_Program_DefineStyle(name, style.Graphic);
    }

    /// <summary>How many programmed bullets are alive.</summary>
    public static int BulletCount => Stg_Program_BulletCount();

    /// <summary>How many emits the emit limit or the shot cap dropped this stage.</summary>
    public static int DroppedEmits => Stg_Program_DroppedEmits();

    /// <summary>
    /// Drives a shot that already exists with this program from now on: a laser program a straight or loose laser
    /// (<c>Shot.CreateStraightLaser</c> / <c>Shot.CreateLooseLaser</c>), a motion program any other shot but a curvy laser. The
    /// program starts over on it (AGE 0, spawn() next frame). Throws if the program cannot drive that shot (the reason is logged).
    /// </summary>
    /// <exception cref="InvalidOperationException">The program cannot drive that shot (the reason is in the log).</exception>
    /// <exception cref="ArgumentException">A uniform the program does not have, or one that belongs to the group.</exception>
    public unsafe void Drive(Shot shot, ProgramUniforms? uniforms = null, ProgramGroup? group = null)
    {
        ArgumentNullException.ThrowIfNull(shot);
        var section = new List<double>();
        Encode(section, uniforms, group);
        double[] values = [.. section];
        int ok;
        fixed (double* p = values) ok = Stg_Program_Bind(shot.Handle, p, values.Length);
        if (ok == 0) throw new InvalidOperationException($"{Name} cannot drive that shot (the reason is in the log)");
    }

    internal void Encode(List<double> into, ProgramUniforms? uniforms, ProgramGroup? group)
    {
        var section = new List<double>();
        if (uniforms != null)
        {
            foreach ((string name, double[] values) in uniforms)
            {
                int index = Stg_Program_UniformIndex(Id, name);
                if (index < 0) throw new ArgumentException($"{Name} has no uniform {name}");
                if (Stg_Program_UniformIsGroup(Id, index) != 0)
                    throw new ArgumentException($"{name} is a group uniform of {Name}: set it on a group");
                int lanes = Stg_Program_UniformLanes(Id, index);
                section.Add(index);
                section.Add(lanes);
                for (int i = 0; i < lanes; i++) section.Add(i < values.Length ? values[i] : 0);
            }
        }
        into.Add(Id);
        into.Add(group?.Id ?? 0);
        into.Add(section.Count);
        into.AddRange(section);
    }
}

/// <summary>
/// The batch uniforms of one fire, by name: <c>new() { { "amplitude", 40.0 }, { "direction", 1, 0 }, { "mirrored", true } }</c>.
/// </summary>
public sealed class ProgramUniforms : IEnumerable<(string Name, double[] Values)>
{
    private readonly List<(string, double[])> _values = [];

    /// <summary>Adds a number uniform.</summary>
    public void Add(string name, double value) => _values.Add((name, [value]));
    /// <summary>Adds a true/false uniform (1 or 0).</summary>
    public void Add(string name, bool value) => _values.Add((name, [value ? 1 : 0]));
    /// <summary>Adds a style uniform: its graphic id.</summary>
    public void Add(string name, BulletStyle style) => _values.Add((name, [style.Graphic]));
    /// <summary>Adds a two-number uniform.</summary>
    public void Add(string name, double x, double y) => _values.Add((name, [x, y]));
    /// <summary>Adds a three-number uniform.</summary>
    public void Add(string name, double x, double y, double z) => _values.Add((name, [x, y, z]));

    /// <summary>The uniforms in the order added.</summary>
    public IEnumerator<(string Name, double[] Values)> GetEnumerator() => _values.GetEnumerator();
    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
}

/// <summary>A group: one handle steers the group uniforms of every bullet fired into it, at any time. It belongs to the stage.</summary>
public sealed class ProgramGroup
{
    /// <summary>A new group for this stage.</summary>
    public ProgramGroup() => Id = Stg_ProgramGroup_Create();

    internal int Id { get; }

    /// <summary>Sets a group uniform (1 to 3 numbers) of every program its bullets run, from their next hook on.</summary>
    public unsafe void Set(string name, params ReadOnlySpan<double> values)
    {
        fixed (double* p = values) Stg_ProgramGroup_Set(Id, name, p, values.Length);
    }

    /// <summary>Sets a true/false group uniform (1 or 0).</summary>
    public void Set(string name, bool value) => Set(name, value ? 1 : 0);

    /// <summary>The numbers last set (empty if never set).</summary>
    public unsafe double[] Get(string name)
    {
        double* buffer = stackalloc double[3];
        int count = Stg_ProgramGroup_Get(Id, name, buffer, 3);
        return new ReadOnlySpan<double>(buffer, count).ToArray();
    }

    /// <summary>How many of its bullets are alive.</summary>
    public int Count => Stg_ProgramGroup_Count(Id);

    /// <summary>Deletes its bullets (with the delete effect unless <paramref name="immediate"/>); returns how many.</summary>
    public int DeleteBullets(bool immediate = false) => Stg_ProgramGroup_DeleteBullets(Id, immediate ? 0 : 1);
}

public sealed partial class Shot
{
    /// <summary>
    /// The manual tier of bullet programs: pauses the shot's program (its hooks stop; AGE and state are kept) so the script moves it
    /// itself, until <see cref="Release"/>. False if the shot runs no program.
    /// </summary>
    public bool TakeControl() => Stg_Program_TakeControl(Handle) != 0;

    /// <summary>
    /// Hands the shot back after <see cref="TakeControl"/>: with no program, or the one it ran, that program resumes where it
    /// stopped; with another, that one starts over on it (AGE 0), as <see cref="BulletProgram.Drive"/>. False if the shot runs no
    /// program.
    /// </summary>
    public bool Release(BulletProgram? program = null, ProgramUniforms? uniforms = null, ProgramGroup? group = null)
    {
        if (program is null || program.Id == Stg_Program_Of(Handle)) return Stg_Program_Release(Handle) != 0;
        program.Drive(this, uniforms, group);
        return true;
    }

    /// <summary>Whether a script has the shot (<see cref="TakeControl"/>, until <see cref="Release"/>).</summary>
    public bool IsControlled => Stg_Program_IsControlled(Handle) != 0;
}
