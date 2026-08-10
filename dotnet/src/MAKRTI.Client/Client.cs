using System.Runtime.InteropServices;

namespace MakRti;

public sealed class Client : IDisposable
{
    private readonly object sync = new();
    private readonly List<ManagedSubscription> subscriptions = [];
    private ClientHandle handle;
    private bool disposed;

    private Client(ClientHandle handle) => this.handle = handle;

    public static Client CreateMock(string configurationPath)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(configurationPath);
        var path = Marshal.StringToCoTaskMemUTF8(configurationPath);
        try
        {
            Check(NativeMethods.ClientCreateMock(path, out var handle));
            return new Client(handle);
        }
        finally
        {
            Marshal.FreeCoTaskMem(path);
        }
    }

    public static string NativeVersion => Utf8(NativeMethods.Version());

    public bool IsConnected
    {
        get
        {
            ThrowIfDisposed();
            return NativeMethods.ClientIsConnected(handle) != 0;
        }
    }

    public event EventHandler<Exception>? CallbackError;

    public void Connect()
    {
        ThrowIfDisposed();
        Check(NativeMethods.ClientConnect(handle));
    }

    public void Disconnect()
    {
        if (!disposed) NativeMethods.ClientDisconnect(handle);
    }

    public AircraftObject RegisterAircraft(string instanceName)
    {
        ThrowIfDisposed();
        ArgumentException.ThrowIfNullOrWhiteSpace(instanceName);
        var name = Marshal.StringToCoTaskMemUTF8(instanceName);
        try
        {
            Check(NativeMethods.ClientRegisterAircraft(handle, name, out var objectHandle));
            return new AircraftObject(objectHandle, instanceName);
        }
        finally
        {
            Marshal.FreeCoTaskMem(name);
        }
    }

    public void UpdateAircraft(AircraftObject instance, Aircraft value)
    {
        ThrowIfDisposed();
        ArgumentNullException.ThrowIfNull(instance);
        ArgumentNullException.ThrowIfNull(value);
        var name = Marshal.StringToCoTaskMemUTF8(instance.InstanceName);
        var callsign = Marshal.StringToCoTaskMemUTF8(value.Callsign);
        try
        {
            var native = new NativeAircraft
            {
                EntityId = value.EntityId,
                PositionX = value.PositionX,
                PositionY = value.PositionY,
                PositionZ = value.PositionZ,
                Callsign = callsign,
                Status = (int)value.Status,
            };
            Check(NativeMethods.ClientUpdateAircraft(handle, instance.Handle, name, in native));
        }
        finally
        {
            Marshal.FreeCoTaskMem(callsign);
            Marshal.FreeCoTaskMem(name);
        }
    }

    public void DeleteAircraft(AircraftObject instance)
    {
        ThrowIfDisposed();
        ArgumentNullException.ThrowIfNull(instance);
        var name = Marshal.StringToCoTaskMemUTF8(instance.InstanceName);
        try
        {
            Check(NativeMethods.ClientDeleteAircraft(handle, instance.Handle, name));
        }
        finally
        {
            Marshal.FreeCoTaskMem(name);
        }
    }

    public void SendWeaponFire(WeaponFire value)
    {
        ThrowIfDisposed();
        ArgumentNullException.ThrowIfNull(value);
        var weaponType = Marshal.StringToCoTaskMemUTF8(value.WeaponType);
        try
        {
            var native = new NativeWeaponFire
            {
                ShooterId = value.ShooterId,
                TargetId = value.TargetId,
                EventId = value.EventId,
                WeaponType = weaponType,
            };
            Check(NativeMethods.ClientSendWeaponFire(handle, in native));
        }
        finally
        {
            Marshal.FreeCoTaskMem(weaponType);
        }
    }

    public IDisposable SubscribeAircraft(
        Action<ObjectEvent, ulong, string, Aircraft?> callback)
    {
        ThrowIfDisposed();
        ArgumentNullException.ThrowIfNull(callback);
        NativeAircraftCallback nativeCallback = (_, @event, objectHandle, instanceName, value) =>
        {
            try
            {
                Aircraft? aircraft = null;
                if (value != IntPtr.Zero)
                {
                    var native = Marshal.PtrToStructure<NativeAircraft>(value);
                    aircraft = new Aircraft(native.EntityId, native.PositionX, native.PositionY,
                                            native.PositionZ, Utf8(native.Callsign),
                                            (EntityStatus)native.Status);
                }
                callback(@event, objectHandle, Utf8(instanceName), aircraft);
            }
            catch (Exception error)
            {
                ReportCallbackError(error);
            }
        };
        Check(NativeMethods.ClientSubscribeAircraft(handle, nativeCallback, IntPtr.Zero,
                                                     out var subscription));
        return AddSubscription(subscription, nativeCallback);
    }

    public IDisposable SubscribeWeaponFire(Action<WeaponFire> callback)
    {
        ThrowIfDisposed();
        ArgumentNullException.ThrowIfNull(callback);
        NativeWeaponFireCallback nativeCallback = (_, value) =>
        {
            try
            {
                var native = Marshal.PtrToStructure<NativeWeaponFire>(value);
                callback(new WeaponFire(native.ShooterId, native.TargetId, native.EventId,
                                        Utf8(native.WeaponType)));
            }
            catch (Exception error)
            {
                ReportCallbackError(error);
            }
        };
        Check(NativeMethods.ClientSubscribeWeaponFire(handle, nativeCallback, IntPtr.Zero,
                                                      out var subscription));
        return AddSubscription(subscription, nativeCallback);
    }

    public void Dispose()
    {
        lock (sync)
        {
            if (disposed) return;
            disposed = true;
            foreach (var subscription in subscriptions.ToArray()) subscription.DisposeCore();
            subscriptions.Clear();
            NativeMethods.ClientDisconnect(handle);
            handle.Dispose();
        }
        GC.SuppressFinalize(this);
    }

    private ManagedSubscription AddSubscription(SubscriptionHandle native, Delegate callback)
    {
        var subscription = new ManagedSubscription(this, native, callback);
        lock (sync)
        {
            if (disposed)
            {
                subscription.DisposeCore();
                throw new ObjectDisposedException(nameof(Client));
            }
            subscriptions.Add(subscription);
        }
        return subscription;
    }

    private void Remove(ManagedSubscription subscription)
    {
        lock (sync) subscriptions.Remove(subscription);
    }

    private void ReportCallbackError(Exception error)
    {
        try { CallbackError?.Invoke(this, error); }
        catch { /* Exceptions must never cross the unmanaged callback boundary. */ }
    }

    private void ThrowIfDisposed() => ObjectDisposedException.ThrowIf(disposed, this);

    private static void Check(NativeResult result)
    {
        if (result == NativeResult.Ok) return;
        throw new MakRtiException(result, Utf8(NativeMethods.LastErrorMessage()));
    }

    private static string Utf8(IntPtr value) =>
        value == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(value) ?? string.Empty;

    private sealed class ManagedSubscription : IDisposable
    {
        private Client? owner;
        private SubscriptionHandle? native;
        private Delegate? callback;

        internal ManagedSubscription(Client owner, SubscriptionHandle native, Delegate callback)
        {
            this.owner = owner;
            this.native = native;
            this.callback = callback;
        }

        public void Dispose()
        {
            var currentOwner = owner;
            DisposeCore();
            currentOwner?.Remove(this);
            GC.SuppressFinalize(this);
        }

        internal void DisposeCore()
        {
            native?.Dispose();
            native = null;
            callback = null;
            owner = null;
        }
    }
}
