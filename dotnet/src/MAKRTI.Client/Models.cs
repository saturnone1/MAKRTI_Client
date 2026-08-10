namespace MakRti;

public enum EntityStatus
{
    Unknown = 0,
    Active = 1,
    Damaged = 2,
    Destroyed = 3,
}

public enum ObjectEvent
{
    Discovered = 0,
    Updated = 1,
    Removed = 2,
}

public sealed record Aircraft(
    int EntityId,
    double PositionX,
    double PositionY,
    double PositionZ,
    string Callsign,
    EntityStatus Status);

public sealed record WeaponFire(
    int ShooterId,
    int TargetId,
    long EventId,
    string WeaponType);

public sealed record AircraftObject(ulong Handle, string InstanceName);

public sealed class MakRtiException : Exception
{
    internal MakRtiException(NativeResult result, string message) : base(message)
    {
        ResultCode = (int)result;
    }

    public int ResultCode { get; }
}
