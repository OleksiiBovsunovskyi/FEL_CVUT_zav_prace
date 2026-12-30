using System.Numerics;

namespace AppHost.Objects;

public static class EulerRotation
{
    private const double GimbalLockSine = 0.9999999;

    /// ~0.001 degrees
    private const float SameRotationDistance = 1e-5f;

    private const int DegreeDecimals = 3;

    public static Quaternion ToQuaternion(Vector3 degrees)
    {
        (double sinX, double cosX) = Math.SinCos(double.DegreesToRadians(degrees.X) / 2);
        (double sinY, double cosY) = Math.SinCos(double.DegreesToRadians(degrees.Y) / 2);
        (double sinZ, double cosZ) = Math.SinCos(double.DegreesToRadians(degrees.Z) / 2);
        return new Quaternion(
            (float)(sinX * cosY * cosZ - cosX * sinY * sinZ),
            (float)(cosX * sinY * cosZ + sinX * cosY * sinZ),
            (float)(cosX * cosY * sinZ - sinX * sinY * cosZ),
            (float)(cosX * cosY * cosZ + sinX * sinY * sinZ));
    }

    public static Vector3 ToDegrees(Quaternion rotation)
    {
        (double x, double y, double z, double w) = (rotation.X, rotation.Y, rotation.Z, rotation.W);
        double sinY = Math.Clamp(2 * (w * y - z * x), -1, 1);
        if (Math.Abs(sinY) > GimbalLockSine)
            return new Vector3(Rounded(2 * Math.Atan2(x, w)), Rounded(Math.CopySign(Math.PI / 2, sinY)), 0);

        return new Vector3(
            Rounded(Math.Atan2(2 * (w * x + y * z), 1 - 2 * (x * x + y * y))),
            Rounded(Math.Asin(sinY)),
            Rounded(Math.Atan2(2 * (w * z + x * y), 1 - 2 * (y * y + z * z))));
    }

    /// <returns>true when degrees and the unit quaternion are the same rotation</returns>
    public static bool Describes(Vector3 degrees, Quaternion rotation)
    {
        Quaternion described = ToQuaternion(degrees);
        return (described - rotation).Length() < SameRotationDistance ||
               (described + rotation).Length() < SameRotationDistance;
    }

    private static float Rounded(double radians) =>
        (float)Math.Round(double.RadiansToDegrees(radians), DegreeDecimals);
}
