using System.Numerics;

namespace Danmakufu.Host;

/// <summary>How the 3D camera works (the old <c>SetCameraMode</c>).</summary>
public enum CameraMode
{
    /// <summary>It orbits <see cref="Camera.Focus"/> at <see cref="Camera.Radius"/> (the default).</summary>
    Orbit = 0,
    /// <summary>It stands at <see cref="Camera.Focus"/> and looks at the point given to <see cref="Camera.SetLookAt"/>.</summary>
    LookAt = 1,
}

/// <summary>
/// The 3D camera 3D objects of the world layer are seen through (the old <c>SetCameraFocusX/Y/Z</c>, <c>SetCameraRadius</c>,
/// <c>SetCameraElevationAngle</c> and <c>SetCameraAzimuthAngle</c>): it orbits <see cref="Focus"/> at <see cref="Radius"/>.
/// The stage puts it back to its defaults when it ends. See <see cref="Camera2D"/> for the camera of the 2D playfield.
/// </summary>
/// <example>
/// <code>
/// Camera.Set(focus: new(0, 0, 0), radius: 400, elevationDegrees: 30, azimuthDegrees: -90);
/// Camera.SetPerspectiveClip(10, 3000);
/// while (true)
/// {
///     Camera.AzimuthAngle += 0.2f;   // around the focus
///     yield return Wait.Frame;
/// }
/// </code>
/// </example>
public static partial class Camera
{
    private static readonly Vector3 DefaultFocus = Vector3.Zero;
    private const float DefaultRadius = 500, DefaultElevation = 45, DefaultAzimuth = 15;

    private static Vector3 _focus = DefaultFocus;
    private static float _radius = DefaultRadius;
    private static float _elevation = DefaultElevation;
    private static float _azimuth = DefaultAzimuth;

    /// <summary>The point the camera looks at.</summary>
    public static Vector3 Focus
    {
        get => _focus;
        set
        {
            _focus = value;
            Apply();
        }
    }

    /// <summary>Distance from <see cref="Focus"/>.</summary>
    public static float Radius
    {
        get => _radius;
        set
        {
            _radius = value;
            Apply();
        }
    }

    /// <summary>Angle above the ground plane, in degrees.</summary>
    public static float ElevationAngle
    {
        get => _elevation;
        set
        {
            _elevation = value;
            Apply();
        }
    }

    /// <summary>Angle around the vertical axis, in degrees.</summary>
    public static float AzimuthAngle
    {
        get => _azimuth;
        set
        {
            _azimuth = value;
            Apply();
        }
    }

    /// <summary>Sets the four above at once.</summary>
    public static void Set(Vector3 focus, float radius, float elevationDegrees, float azimuthDegrees)
    {
        (_focus, _radius, _elevation, _azimuth) = (focus, radius, elevationDegrees, azimuthDegrees);
        Apply();
    }

    private static void Apply() => Dnh_Camera_Set(_focus.X, _focus.Y, _focus.Z, _radius, _elevation, _azimuth);

    // The engine reset its camera (a stage ended): what is remembered here has to be what it has again
    internal static void ForgetSettings() =>
        (_focus, _radius, _elevation, _azimuth) = (DefaultFocus, DefaultRadius, DefaultElevation, DefaultAzimuth);

    /// <summary>The 3D camera, the 2D camera and the fog back to what a stage starts with.</summary>
    public static void Reset()
    {
        ForgetSettings();
        Dnh_ResetCameraAndFog();
    }

    /// <summary>SetCameraMode.</summary>
    public static void SetMode(CameraMode mode) => Dnh_Camera_SetMode((int)mode);

    /// <summary>SetCameraPosLookAt: the point a <see cref="CameraMode.LookAt"/> camera looks at.</summary>
    public static void SetLookAt(Vector3 point) => Dnh_Camera_SetLookAt(point.X, point.Y, point.Z);

    // ---- turning the camera where it stands, whatever its mode (degrees) ----

    /// <summary>SetCameraYaw / GetCameraYaw.</summary>
    public static float Yaw
    {
        get => Angles().X;
        set => Dnh_Camera_SetYaw(value);
    }

    /// <summary>SetCameraPitch / GetCameraPitch.</summary>
    public static float Pitch
    {
        get => Angles().Y;
        set => Dnh_Camera_SetPitch(value);
    }

    /// <summary>SetCameraRoll / GetCameraRoll.</summary>
    public static float Roll
    {
        get => Angles().Z;
        set => Dnh_Camera_SetRoll(value);
    }

    private static unsafe Vector3 Angles()
    {
        float* v = stackalloc float[3];
        return Dnh_Camera_GetAngles(v) != 0 ? new Vector3(v[0], v[1], v[2]) : default;
    }

    /// <summary>SetCameraPerspectiveClip: the nearest and the farthest distance that is drawn (at least 1).</summary>
    public static void SetPerspectiveClip(float nearPlane, float farPlane) => Dnh_Camera_SetPerspectiveClip(nearPlane, farPlane);

    /// <summary>GetCameraX/Y/Z: where the camera is.</summary>
    public static unsafe Vector3 Position
    {
        get
        {
            float* v = stackalloc float[3];
            return Dnh_Camera_GetPosition(v) != 0 ? new Vector3(v[0], v[1], v[2]) : default;
        }
    }

    // The matrices are in System.Numerics' own layout (row by row, for row vectors; left-handed, depth 0..1 - Direct3D's)

    /// <summary>GetCameraViewMatrix.</summary>
    public static Matrix4x4 ViewMatrix => Matrix(0);

    /// <summary>GetCameraProjectionMatrix.</summary>
    public static Matrix4x4 ProjectionMatrix => Matrix(1);

    /// <summary>GetCameraViewProjectionMatrix.</summary>
    public static Matrix4x4 ViewProjectionMatrix => Matrix(2);

    private static unsafe Matrix4x4 Matrix(int which)
    {
        Matrix4x4 matrix = default;
        return Dnh_Camera_GetMatrix(which, (float*)&matrix) != 0 ? matrix : Matrix4x4.Identity;
    }
}

/// <summary>
/// The camera of the 2D playfield (the old <c>Set2DCamera...</c>): it looks at a point of the stage frame, turns and scales, and moves
/// everything drawn on the frame's draw layers that follow the camera (<see cref="Layers.Describe"/>); the rest, like the HUD, stays put.
/// It starts again with every stage: looking at the middle of the frame, not turned, at ratio 1.
/// </summary>
/// <example>
/// <code>
/// Camera2D.Ratio = new(1.5f, 1.5f);   // closer
/// yield return Wait.Frames(60);
/// Camera2D.Reset();
/// </code>
/// </example>
public static partial class Camera2D
{
    private readonly record struct State(float X, float Y, float Angle, float RatioX, float RatioY);

    private static unsafe State Read()
    {
        float* v = stackalloc float[5];
        return Dnh_Camera2D_Get(v) != 0 ? new State(v[0], v[1], v[2], v[3], v[4]) : new State(0, 0, 0, 1, 1);
    }

    private static void Write(State s) => Dnh_Camera2D_Set(s.X, s.Y, s.Angle, s.RatioX, s.RatioY);

    /// <summary>The point looked at, in the frame's own coordinates.</summary>
    public static Vector2 Focus
    {
        get => Read() is var s ? new Vector2(s.X, s.Y) : default;
        set => Write(Read() with { X = value.X, Y = value.Y });
    }

    /// <summary>Set2DCameraAngleZ, in degrees.</summary>
    public static float AngleZ
    {
        get => Read().Angle;
        set => Write(Read() with { Angle = value });
    }

    /// <summary>The scale across and down: 2 shows the frame twice as big.</summary>
    public static Vector2 Ratio
    {
        get => Read() is var s ? new Vector2(s.RatioX, s.RatioY) : default;
        set => Write(Read() with { RatioX = value.X, RatioY = value.Y });
    }

    /// <summary>Reset2DCamera.</summary>
    public static void Reset() => Dnh_Camera2D_Reset();

    /// <summary>The matrix the camera makes now: a point of the frame times it is where that point is drawn.</summary>
    public static unsafe Matrix4x4 Matrix
    {
        get
        {
            Matrix4x4 matrix = default;
            return Dnh_Camera2D_GetMatrix((float*)&matrix) != 0 ? matrix : Matrix4x4.Identity;
        }
    }
}

/// <summary>Linear fog for 3D objects: the colour fades in between <c>start</c> and <c>end</c> (the old <c>SetFogParam</c>).</summary>
/// <example>
/// <code>
/// Fog.Set(start: 400, end: 1500, red: 16, green: 16, blue: 48);
/// yield return Wait.Frames(600);
/// Fog.Disable();
/// </code>
/// </example>
public static partial class Fog
{
    /// <summary>SetFogParam: turns fog on, from <paramref name="start"/> to <paramref name="end"/> (distances from the camera), in that colour.</summary>
    public static void Set(float start, float end, byte red, byte green, byte blue) =>
        Dnh_Fog_Set(1, start, end, red, green, blue);

    /// <summary>SetFogEnable(false): turns fog off.</summary>
    public static void Disable() => Dnh_Fog_Set(0, 0, 1, 0, 0, 0);
}
