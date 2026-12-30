namespace Danmakufu.Host.Tests;

/// <summary>
/// The flat description C# sends the engine for Shot.Fire and Emit. Its layout is the one FireSpec::parse reads (stage/Fire.hpp) and
/// the Luau library writes: version, graphic, delay, owner, the shape's seven numbers, then 18 numbers per motion (kind, frame, aim,
/// and mode, a, b for speed, angle, acceleration, max speed and angular velocity).
/// </summary>
public class BulletSpecTests
{
    private const int Header = 11;
    private const int PerMotion = 18;
    private const double Constant = 0, Random = 1, Unset = 2;

    private static double[] Motion(double[] data, int index) => data[(Header + PerMotion * index)..(Header + PerMotion * (index + 1))];

    [Fact]
    public void The_header_carries_the_style_the_owner_and_the_shape()
    {
        double[] data = BulletSpec.Encode(new BulletStyle(42, Delay: 30), Danmakufu.Motion.Linear(speed: 3), Shape.Spread(5, arc: 60, angle: 10, radius: 4, stack: 2, stackSpeed: 0.5), ShotOwner.Player);

        Assert.Equal([1, 42, 30, 0, 2, 5, 60, 10, 4, 2, 0.5], data[..Header]);
        Assert.Equal(Header + PerMotion, data.Length);
    }

    [Fact]
    public void The_default_shape_is_one_bullet_and_a_bare_id_is_a_style_without_delay()
    {
        double[] data = BulletSpec.Encode(7, Danmakufu.Motion.Linear(speed: 3), default, ShotOwner.Enemy);
        Assert.Equal([1, 7, 0, 1, 0, 1, 0, 0, 0, 1, 0], data[..Header]);
        Assert.Equal(1, default(Shape).Count);
        Assert.Equal(6, Shape.Ring(3, stack: 2).Count);
    }

    [Fact]
    public void A_linear_start_sets_speed_and_angle_and_leaves_the_rest_unset()
    {
        double[] start = Motion(BulletSpec.Encode(1, Danmakufu.Motion.Linear(speed: 3, angle: 90, aim: true), default, ShotOwner.Enemy), 0);
        Assert.Equal(
            [0, 0, 1, Constant, 3, 0, Constant, 90, 0, Unset, 0, 0, Unset, 0, 0, Unset, 0, 0],
            start);
    }

    [Fact]
    public void Random_numbers_travel_as_ranges()
    {
        double[] start = Motion(BulletSpec.Encode(1, Danmakufu.Motion.Linear(speed: Rng.Range(0.5, 1.5), angle: Rng.Angle()), default, ShotOwner.Enemy), 0);
        Assert.Equal([Random, 0.5, 1.5], start[3..6]);
        Assert.Equal([Random, 0, 360], start[6..9]);
    }

    [Fact]
    public void An_accelerating_start_without_a_cap_stops_when_slowing_and_has_none_when_speeding_up()
    {
        double[] slowing = Motion(BulletSpec.Encode(1, Danmakufu.Motion.Accel(speed: 5, accel: -0.1f), default, ShotOwner.Enemy), 0);
        double[] speeding = Motion(BulletSpec.Encode(1, Danmakufu.Motion.Accel(speed: 1, accel: 0.1f), default, ShotOwner.Enemy), 0);

        Assert.Equal(1, slowing[0]);
        Assert.Equal([Constant, 0], slowing[12..14]);
        Assert.Equal([Constant, 0x1000000], speeding[12..14]);
        Assert.Equal([Constant, 0], slowing[15..17]); // no spin
    }

    [Fact]
    public void Later_changes_follow_in_order_as_reset_or_partial_changes()
    {
        Motion motion = Danmakufu.Motion.Accel(speed: 5, angle: 10, accel: -0.08f, max: 0)
            .After(60, Danmakufu.Motion.Linear(speed: 5, angle: 135))
            .After(80, Danmakufu.Motion.Change(accel: 0.05f, aim: true))
            .After(90, Danmakufu.Motion.Accel(speed: 2));
        double[] data = BulletSpec.Encode(1, motion, default, ShotOwner.Enemy);

        Assert.Equal(Header + PerMotion * 4, data.Length);
        Assert.Equal([2, 60, 0], Motion(data, 1)[..3]); // linear later = reset (AddPatternA1)
        Assert.Equal([3, 80, 1], Motion(data, 2)[..3]); // change = AddPattern
        Assert.Equal([Unset, 0, 0], Motion(data, 2)[3..6]); // speed left as it is
        Assert.Equal([3, 90, 0], Motion(data, 3)[..3]); // accel later = a change of all five
        Assert.Equal(Constant, Motion(data, 3)[9]);
    }

    [Fact]
    public void A_motion_is_a_value_After_leaves_the_original_alone()
    {
        Motion start = Danmakufu.Motion.Linear(speed: 3);
        Motion later = start.After(60, Danmakufu.Motion.Linear(speed: 1));

        Assert.Equal(Header + PerMotion, BulletSpec.Encode(1, start, default, ShotOwner.Enemy).Length);
        Assert.Equal(Header + PerMotion * 2, BulletSpec.Encode(1, later, default, ShotOwner.Enemy).Length);
        Assert.Throws<ArgumentException>(() => start.After(10, later));
        Assert.Throws<ArgumentOutOfRangeException>(() => start.After(-1, start));
        Assert.Throws<ArgumentOutOfRangeException>(() => Shape.Ring(0));
    }
}
