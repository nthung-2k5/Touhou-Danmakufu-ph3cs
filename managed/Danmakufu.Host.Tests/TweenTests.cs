using System.Globalization;
using System.Numerics;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

/// <summary>
/// Tween and Ease, on a TaskManager ticked by hand (frame 1 is the first Tick). The frame numbers are the contract both languages keep
/// (tests/native/StdlibTweenTest.cpp checks the same cases for Luau's @std/tween):
/// <list type="bullet">
/// <item>yielded, 0 to 10 in 5 frames, from frame 1: 2, 4, 6, 8, 10 on frames 1 .. 5; the task goes on on frame 5</item>
/// <item>started as a task of its own on frame 1: 2 .. 10 on frames 2 .. 6; a task waiting for it sees it done on frame 7</item>
/// <item>Delay(2): the first step 2 frames later; Repeat(1): 2 .. 10 twice; Repeat(1).Yoyo(): 2 .. 10, then 8, 6, 4, 2, 0</item>
/// <item>0 frames: the target at once</item>
/// </list>
/// </summary>
public class TweenTests
{
    public TweenTests() => CultureInfo.CurrentCulture = CultureInfo.InvariantCulture; // 6.25, not 6,25

    /// <summary>Runs <paramref name="body"/> as the first task, with the number of the frame being run, for <paramref name="frames"/> frames.</summary>
    private static List<string> Run(Func<Func<int>, List<string>, IEnumerable<Yield>> body, int frames)
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        int frame = 0;
        tasks.Add(body(() => frame, log));
        for (int i = 0; i < frames; i++)
        {
            frame++;
            tasks.Tick();
        }
        return log;
    }

    private sealed class Owner : ITaskOwner
    {
        public bool IsDeleted { get; set; }
    }

    [Fact]
    public void A_yielded_tween_steps_in_the_running_task_from_the_frame_it_is_reached()
    {
        List<string> log = Run((frame, log) => Body(frame, log), 7);
        Assert.Equal(["2 1", "4 2", "6 3", "8 4", "10 5", "after 5"], log);

        static IEnumerable<Yield> Body(Func<int> frame, List<string> log)
        {
            yield return Tween.Value(0f, 10f, 5, v => log.Add($"{v} {frame()}"));
            log.Add($"after {frame()}");
        }
    }

    [Fact]
    public void A_started_tween_is_a_task_of_its_own_that_makes_its_first_step_at_once()
    {
        List<string> log = Run((frame, log) => Body(frame, log), 8);
        // the same frames as a yielded tween; the body sees it done a frame later, as it runs before the tween in a frame
        Assert.Equal(["2 1", "4 2", "6 3", "8 4", "10 5", "awaited 6"], log);

        static IEnumerable<Yield> Body(Func<int> frame, List<string> log)
        {
            TaskHandle t = Tween.Value(0f, 10f, 5, v => log.Add($"{v} {frame()}")).Start();
            yield return Wait.Until(() => t.IsDone);
            log.Add($"awaited {frame()}");
        }
    }

    [Fact]
    public void Delay_repeat_and_yoyo()
    {
        List<string> log = Run((frame, log) => Body(frame, log), 30);
        Assert.Equal(["2 3", "4 4", "6 5", "8 6", "10 7", "-", "5 7", "10 8", "5 9", "10 10", "-",
            "2 10", "4 11", "6 12", "8 13", "10 14", "8 15", "6 16", "4 17", "2 18", "0 19"], log);

        static IEnumerable<Yield> Body(Func<int> frame, List<string> log)
        {
            void Put(float v) => log.Add($"{v} {frame()}");
            yield return Tween.Value(0f, 10f, 5, Put).Delay(2);
            log.Add("-");
            yield return Tween.Value(0f, 10f, 2, Put).Repeat(1);
            log.Add("-");
            yield return Tween.Value(0f, 10f, 5, Put).Repeat(1).Yoyo();
        }
    }

    [Fact]
    public void Zero_frames_sets_the_target_at_once_and_a_stopped_tween_leaves_the_value_where_it_is()
    {
        List<string> log = Run((frame, log) => Body(frame, log), 12);
        Assert.Equal(["10 1", "stopped 4 4"], log); // the endless one went 2 4 2 0 2 4 on frames 1 to 6, and stays at 4

        static IEnumerable<Yield> Body(Func<int> frame, List<string> log)
        {
            yield return Tween.Value(0f, 10f, 0, v => log.Add($"{v} {frame()}"));
            float last = 0;
            TaskHandle forever = Tween.Value(0f, 4f, 2, v => last = v).Repeat(-1).Yoyo().Start();
            yield return Wait.Frames(6);
            forever.Stop();
            float stopped = last;
            yield return Wait.Frames(3);
            log.Add($"stopped {stopped} {last}");
        }
    }

    [Fact]
    public void The_curve_bends_the_steps_the_ends_are_exact_and_values_blend_by_their_parts()
    {
        List<string> log = Run((frame, log) => Body(frame, log), 20);
        Assert.Equal(["6.25 1", "25 2", "56.25 3", "100 4", "0.25 4", "1 5", "<2, 4, 0> 5", "<4, 8, 0> 6",
            "128 2 50 6", "255 3 100 7"], log);

        static IEnumerable<Yield> Body(Func<int> frame, List<string> log)
        {
            yield return Tween.Value(0f, 100f, 4, v => log.Add($"{v} {frame()}"), Ease.InQuad);
            yield return Tween.Value(0f, 1f, 2, v => log.Add($"{v} {frame()}"), Ease.From(LerpType.Accelerate));
            yield return Tween.Value(Vector3.Zero, new Vector3(4, 8, 0), 2, v => log.Add($"{v} {frame()}"));
            // colours round to bytes, half to even: 127.5 -> 128, 1.5 -> 2
            yield return Tween.Value(new Rgb(0), new Rgb(255, 3, 100), 2, c => log.Add($"{c.R} {c.G} {c.B} {frame()}"));
        }
    }

    [Fact]
    public void Whole_numbers_round_half_to_even()
    {
        var values = new List<int>();
        var tasks = new TaskManager();
        tasks.Add(Tween.Value(0, 5, 2, values.Add)); // 2.5 -> 2
        tasks.Add(Tween.Value(0, 7, 2, values.Add)); // 3.5 -> 4
        for (int i = 0; i < 3; i++) tasks.Tick();
        Assert.Equal([2, 4, 5, 7], values);
    }

    [Fact]
    public void Tweens_run_side_by_side_under_Wait_All()
    {
        List<string> log = Run((frame, log) => Body(frame, log), 10);
        Assert.Equal(["a 1", "b 1", "a 2", "b 2", "b 3", "both 3"], log);

        static IEnumerable<Yield> Body(Func<int> frame, List<string> log)
        {
            yield return Wait.All(Tween.Value(0f, 1f, 2, _ => log.Add($"a {frame()}")), Tween.Value(0f, 1f, 3, _ => log.Add($"b {frame()}")));
            log.Add($"both {frame()}");
        }
    }

    [Fact]
    public void A_tween_of_an_object_ends_with_it_and_a_newer_one_of_the_same_property_takes_over()
    {
        var target = new Owner();
        var key = (Tween.DrawnKind, 7, "Alpha");
        float value = 0;
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Body()
        {
            TaskHandle first = Tween.Of(target, key.DrawnKind, key.Item2, key.Item3, () => value, v => { value = v; log.Add($"first {v}"); }, 80f, 8, null, Tween.Lerp).Start();
            yield return Wait.Frames(3); // the first runs on frames 1 .. 3
            TaskHandle second = Tween.Of(target, key.DrawnKind, key.Item2, key.Item3, () => value, v => { value = v; log.Add($"second {v}"); }, 0f, 4, null, Tween.Lerp).Start();
            yield return Wait.Frames(3);
            log.Add($"first done {first.IsDone}");
            target.IsDeleted = true;
            yield return Wait.Frames(2);
            log.Add($"second done {second.IsDone} at {value}");
        }

        tasks.Add(Body());
        for (int i = 0; i < 12; i++) tasks.Tick();
        // the second starts from 30, where the first left it, and takes over: the first never changes it again. Deleting the object
        // ends the second where it was (the body runs before the tweens in a frame, so it sees them end a frame later).
        Assert.Equal(["first 10", "first 20", "first 30", "second 22.5", "second 15", "second 7.5", "first done True",
            "second done True at 7.5"], log);
    }

    [Fact]
    public void A_value_tween_belongs_to_its_owner_or_to_what_the_running_task_belongs_to()
    {
        var owner = new Owner();
        int seen = 0;
        var tasks = new TaskManager();

        IEnumerable<Yield> Body()
        {
            Tween.Value(0f, 10f, 10, _ => seen++).Start(owner); // its own owner
            yield return Wait.Frames(3);
            owner.IsDeleted = true;
        }

        tasks.Add(Body());
        for (int i = 0; i < 12; i++) tasks.Tick();
        Assert.Equal(3, seen); // frames 1 to 3: on frame 4 the owner goes before the tween comes up (the body runs first)
    }

    [Fact]
    public void Start_outside_a_task_is_an_error()
    {
        var e = Assert.Throws<InvalidOperationException>(() => Tween.Value(0f, 1f, 5, _ => { }).Start());
        Assert.Contains("inside a task", e.Message);
    }

    [Fact]
    public void Options_give_a_new_tween_and_leave_the_old_one_as_it_is()
    {
        var values = new List<float>();
        Tween<float> plain = Tween.Value(0f, 10f, 2, values.Add);
        Tween<float> other = plain.Delay(5).Repeat(3).Yoyo().From(4);
        var tasks = new TaskManager();
        tasks.Add(plain);
        tasks.Add(plain); // and a tween can be run more than once
        for (int i = 0; i < 3; i++) tasks.Tick();
        Assert.Equal([5f, 5f, 10f, 10f], values);
        Assert.NotSame(plain, other);
    }

    public static TheoryData<string, Easing> Curves => new()
    {
        { "Linear", Ease.Linear }, { "Smooth", Ease.Smooth }, { "Smoother", Ease.Smoother },
        { "InQuad", Ease.InQuad }, { "OutQuad", Ease.OutQuad }, { "InOutQuad", Ease.InOutQuad },
        { "InCubic", Ease.InCubic }, { "OutCubic", Ease.OutCubic }, { "InOutCubic", Ease.InOutCubic },
        { "InQuart", Ease.InQuart }, { "OutQuart", Ease.OutQuart }, { "InOutQuart", Ease.InOutQuart },
        { "InQuint", Ease.InQuint }, { "OutQuint", Ease.OutQuint }, { "InOutQuint", Ease.InOutQuint },
        { "InSine", Ease.InSine }, { "OutSine", Ease.OutSine }, { "InOutSine", Ease.InOutSine },
        { "InExpo", Ease.InExpo }, { "OutExpo", Ease.OutExpo }, { "InOutExpo", Ease.InOutExpo },
        { "InCirc", Ease.InCirc }, { "OutCirc", Ease.OutCirc }, { "InOutCirc", Ease.InOutCirc },
        { "InBack", Ease.InBack }, { "OutBack", Ease.OutBack }, { "InOutBack", Ease.InOutBack },
        { "InElastic", Ease.InElastic }, { "OutElastic", Ease.OutElastic }, { "InOutElastic", Ease.InOutElastic },
        { "InBounce", Ease.InBounce }, { "OutBounce", Ease.OutBounce }, { "InOutBounce", Ease.InOutBounce },
    };

    [Theory]
    [MemberData(nameof(Curves))]
    public void Every_curve_starts_at_0_and_ends_at_1(string name, Easing curve)
    {
        Assert.True(MathF.Abs(curve(0)) < 1e-5f, $"{name}(0) = {curve(0)}");
        Assert.True(MathF.Abs(curve(1) - 1) < 1e-5f, $"{name}(1) = {curve(1)}");
    }

    /// <summary>The same values as the Luau curves (worked out in double; float is near enough), at the quarters.</summary>
    [Theory]
    [InlineData("InOutQuad", 0.125, 0.5, 0.875)]
    [InlineData("OutCubic", 0.578125, 0.875, 0.984375)]
    [InlineData("InOutSine", 0.14644660940672624, 0.5, 0.8535533905932737)]
    [InlineData("OutBack", 0.8174096875, 1.0876975, 1.0641365625)]
    [InlineData("OutBounce", 0.47265625, 0.765625, 0.97265625)]
    [InlineData("InOutExpo", 0.015625, 0.5, 0.984375)]
    public void The_curves_are_the_usual_ones(string name, double quarter, double half, double threeQuarters)
    {
        Easing curve = (Easing)typeof(Ease).GetField(name)!.GetValue(null)!;
        Assert.Equal(quarter, curve(0.25f), 4);
        Assert.Equal(half, curve(0.5f), 4);
        Assert.Equal(threeQuarters, curve(0.75f), 4);
    }

    /// <summary>The LerpType curves at the quarters: the table of tests/native/MathTest.cpp (the engine's) and StdlibTweenTest.cpp (Luau's).</summary>
    [Theory]
    [InlineData(LerpType.Linear, 0.25, 0.5, 0.75)]
    [InlineData(LerpType.Smooth, 0.15625, 0.5, 0.84375)]
    [InlineData(LerpType.Smoother, 0.103515625, 0.5, 0.896484375)]
    [InlineData(LerpType.Accelerate, 0.0625, 0.25, 0.5625)]
    [InlineData(LerpType.Decelerate, 0.4375, 0.75, 0.9375)]
    [InlineData(LerpType.CubicIn, 0.015625, 0.125, 0.421875)]
    [InlineData(LerpType.CubicOut, 0.578125, 0.875, 0.984375)]
    [InlineData(LerpType.SineIn, 0.07612046748871326, 0.2928932188134524, 0.6173165676349102)]
    [InlineData(LerpType.SineOut, 0.3826834323650898, 0.7071067811865476, 0.9238795325112867)]
    public void The_LerpType_curves_at_the_quarters(LerpType type, double quarter, double half, double threeQuarters)
    {
        Easing curve = Ease.From(type);
        Assert.Equal(quarter, curve(0.25f), 5);
        Assert.Equal(half, curve(0.5f), 5);
        Assert.Equal(threeQuarters, curve(0.75f), 5);
    }

    [Fact]
    public void The_LerpType_curves_are_MoveTo_s()
    {
        // the old LERP_* formulas, by number
        Func<float, float>[] old =
        [
            x => x, x => x * x * (3 - 2 * x), x => x * x * x * (x * (x * 6 - 15) + 10), x => x * x, x => 1 - (1 - x) * (1 - x),
            x => x * x * x, x => 1 - (1 - x) * (1 - x) * (1 - x), x => 1 - MathF.Cos(x * MathF.PI / 2), x => MathF.Sin(x * MathF.PI / 2),
        ];
        for (int lerp = 0; lerp < old.Length; lerp++)
        {
            for (int i = 0; i <= 64; i++)
            {
                Assert.Equal(old[lerp](i / 64f), Ease.From((LerpType)lerp)(i / 64f), 5);
            }
        }
        Assert.Same(Ease.Linear, Ease.From((LerpType)99));
    }
}
