using System.Numerics;
using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// The 3D camera 3D objects of the world layer are seen through (the old <c>SetCameraFocusX/Y/Z</c>, <c>SetCameraRadius</c>,
/// <c>SetCameraElevationAngle</c> and <c>SetCameraAzimuthAngle</c>): it orbits <see cref="Focus"/> at <see cref="Radius"/>.
/// The stage puts it back to its defaults when it ends.
/// </summary>
public static partial class Camera
{
    private static Vector3 _focus;
    private static float _radius = 500;
    private static float _elevation = 45;
    private static float _azimuth = 15;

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

    /// <summary>Sets everything at once.</summary>
    public static void Set(Vector3 focus, float radius, float elevationDegrees, float azimuthDegrees)
    {
        (_focus, _radius, _elevation, _azimuth) = (focus, radius, elevationDegrees, azimuthDegrees);
        Apply();
    }

    private static void Apply() => Dnh_Camera_Set(_focus.X, _focus.Y, _focus.Z, _radius, _elevation, _azimuth);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Camera_Set(
        float focusX, float focusY, float focusZ, float radius, float elevationDegrees, float azimuthDegrees);
}

/// <summary>Linear fog for 3D objects: the colour fades in between <c>start</c> and <c>end</c> (the old <c>SetFogParam</c>).</summary>
public static partial class Fog
{
    public static void Set(float start, float end, byte red, byte green, byte blue) =>
        Dnh_Fog_Set(1, start, end, red, green, blue);

    public static void Disable() => Dnh_Fog_Set(0, 0, 1, 0, 0, 0);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Fog_Set(int enable, float start, float end, int red, int green, int blue);
}
